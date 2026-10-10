#include "hnImageAssembler.h"
#include "hnAssemblyIO.h"
#include "hnAssemblyTiming.h"
#include "hnAssemblyReplaceService.h"
#include <QLockFile>
#include <QSharedPointer>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFuture>
#include <QSet>
#include <QThreadPool>
#include <QTime>
#include <QtConcurrentRun>
#include <cstring>
#include <limits>
#include <QImageReader>

// 只保留有限个编码任务，QImage 隐式共享使提交线程池不复制整幅图。
struct hnAssemblyPending
{
    QFuture<hnAssemblyWriteResult> future;
    bool bBlackFilled;
};

hnAssemblyOptions::hnAssemblyOptions() : nJpegQuality(95), nWriterThreads(8), bReplaceOriginal(true), bCollectPerformance(true), bResume(true), bPreview(false), bRebuild(false)
{
}

hnAssemblyProgress::hnAssemblyProgress()
    : nStageDone(0), nStageTotal(0), nProjectIndex(0), nProjectCount(0), nProjectDone(0), nProjectTotal(0),
      nOverallDone(0), nOverallTotal(0), nCompleted(0), nResumed(0), nSkipped(0), nBlackFilled(0), nElapsedMs(0)
{
}

hnAssemblyResult::hnAssemblyResult()
    : nTotal(0), nCompleted(0), nResumed(0), nSkipped(0), nBlackFilled(0), nFailedProjects(0),
      nReplacedProjects(0), nReplaceFailedProjects(0), nCleanupPendingProjects(0),
      bCanceled(false), nElapsedMs(0)
{
}

hnImageAssembler::hnImageAssembler(QObject *pParent) : QObject(pParent), m_nCanceled(0)
{
}

void hnImageAssembler::requestCancel()
{
    // 允许界面线程直接调用，不依赖正忙于处理图像的工作线程事件循环。
    m_nCanceled.storeRelease(1);
}

void hnImageAssembler::resetCancel()
{
    // 仅在上一次 run 返回后调用。
    m_nCanceled.storeRelease(0);
}

void hnImageAssembler::recordMessage(hnAssemblyResult *pResult, const QString &qstrMessage)
{
    pResult->messages.append(qstrMessage);
    emit message(qstrMessage);
}

void hnImageAssembler::publishPreview(const QString &path, const QString &caption, QElapsedTimer *timer, bool force)
{
    if (timer->isValid() && timer->elapsed() < 350 && !force) return;
    QImageReader reader(path);
    QSize size = reader.size();
    if (size.isValid()) reader.setScaledSize(size.scaled(1600, 900, Qt::KeepAspectRatio));
    QImage image = reader.read();
    if (!image.isNull())
    {
        timer->start();
        emit imageReady(image, caption);
    }
}

bool hnImageAssembler::averageTime(const QString &qstrLeft, const QString &qstrRight, QString *pAverage) const
{
    // 使用一天内的毫秒数计算，避免直接平均 HHmmssSSS 整数造成分钟进位错误。
    if (!pAverage || qstrLeft.size() != 9 || qstrRight.size() != 9)
    {
        return false;
    }
    QTime left = QTime::fromString(qstrLeft, QStringLiteral("hhmmsszzz"));
    QTime right = QTime::fromString(qstrRight, QStringLiteral("hhmmsszzz"));
    if (!left.isValid() || !right.isValid())
    {
        return false;
    }
    qint64 nDay = 86400000;
    qint64 nLeft = QTime(0, 0).msecsTo(left);
    qint64 nRight = QTime(0, 0).msecsTo(right);
    if (nLeft - nRight > nDay / 2)
    {
        nRight += nDay;
    }
    else if (nRight - nLeft > nDay / 2)
    {
        nLeft += nDay;
    }
    int nMiddle = static_cast<int>(((nLeft + nRight + 1) / 2) % nDay);
    *pAverage = QTime(0, 0).addMSecs(nMiddle).toString(QStringLiteral("hhmmsszzz"));
    return true;
}

bool hnImageAssembler::assemble(const QImage &left, const QImage &right, const QImage &nextRight,
                               int nDiff, int nRightStart, QImage *pOutput,
                               bool *pBlackFilled, QString *pError) const
{
    if (!pOutput || !pBlackFilled || !pError)
    {
        return false;
    }
    *pBlackFilled = false;
    pError->clear();
    if (left.isNull() || right.isNull() || left.height() != right.height() ||
        nDiff < 0 || nDiff >= left.height() || nRightStart < 0 || nRightStart >= right.width())
    {
        *pError = QStringLiteral("左右图必须等高，且 0 ≤ DiffValue < 图高、0 ≤ RightStartX < 右图宽");
        return false;
    }
    qint64 nWidth = static_cast<qint64>(left.width()) + right.width() - nRightStart;
    // Qt 5.8 的图像字节长度使用 int，检查四字节行对齐后的总大小。
    if (((nWidth + 3) / 4 * 4) * left.height() > std::numeric_limits<int>::max())
    {
        *pError = QStringLiteral("拼接图超过 Qt 5.8 支持的内存大小");
        return false;
    }
    QImage grayLeft = left.format() == QImage::Format_Grayscale8
        ? left : left.convertToFormat(QImage::Format_Grayscale8);
    QImage grayRight = right.format() == QImage::Format_Grayscale8
        ? right : right.convertToFormat(QImage::Format_Grayscale8);
    QImage grayNext;
    if (nDiff > 0 && !nextRight.isNull() && nextRight.size() == right.size())
    {
        grayNext = nextRight.format() == QImage::Format_Grayscale8
            ? nextRight : nextRight.convertToFormat(QImage::Format_Grayscale8);
    }
    QImage output(static_cast<int>(nWidth), left.height(), QImage::Format_Grayscale8);
    if (output.isNull() || grayLeft.isNull() || grayRight.isNull())
    {
        *pError = QStringLiteral("图像内存分配失败");
        return false;
    }
    int nStripWidth = right.width() - nRightStart;
    int nOutputWidth = static_cast<int>(nWidth);
    int nPadding = output.bytesPerLine() - nOutputWidth;
    // 每个有效像素只写一次；行尾对齐字节也初始化，避免编码器读取未初始化内存。
    for (int y = 0; y < output.height(); y++)
    {
        uchar *pTarget = output.scanLine(y);
        std::memcpy(pTarget, grayLeft.constScanLine(y), static_cast<size_t>(left.width()));
        if (y >= nDiff)
        {
            std::memcpy(pTarget + left.width(), grayRight.constScanLine(y - nDiff) + nRightStart,
                        static_cast<size_t>(nStripWidth));
        }
        else if (!grayNext.isNull())
        {
            std::memcpy(pTarget + left.width(),
                        grayNext.constScanLine(right.height() - nDiff + y) + nRightStart,
                        static_cast<size_t>(nStripWidth));
        }
        else
        {
            std::memset(pTarget + left.width(), 0, static_cast<size_t>(nStripWidth));
        }
        if (nPadding > 0)
        {
            std::memset(pTarget + nOutputWidth, 0, static_cast<size_t>(nPadding));
        }
    }
    *pBlackFilled = nDiff > 0 && grayNext.isNull();
    *pOutput = output;
    return true;
}

void hnImageAssembler::finishProjectPerformance(hnAssemblyResult *result, hnAssemblyPerformance *performance, qint64 wallNs)
{
    if (!performance->bEnabled) { return; }
    performance->nWallNs = wallNs + performance->nScanNs + performance->nRecoveryNs;
    result->projectPerformance.append(*performance);
    result->performance.add(*performance);
    recordMessage(result, performance->summary());
}

void hnImageAssembler::finishTaskPerformance(hnAssemblyResult *result, qint64 wallNs, qint64 cpuStartNs)
{
    if (!result->performance.bEnabled) { return; }
    hnAssemblySystemTiming system;
    hnAssemblyPerformance &performance = result->performance;
    performance.nWallNs = wallNs;
    performance.nCompleted = result->nCompleted;
    performance.nSkipped = result->nSkipped;
    bool cpuAvailable = false;
    qint64 cpu = system.processCpuNs(&cpuAvailable);
    performance.bCpuAvailable = performance.bCpuAvailable && cpuAvailable;
    performance.nProcessCpuNs = performance.bCpuAvailable ? qMax<qint64>(0, cpu - cpuStartNs) : 0;
    performance.nProcessPeakWorkingSetBytes = system.processPeakWorkingSetBytes(&performance.bMemoryAvailable);
    recordMessage(result, performance.summary());
    if (performance.bCpuAvailable)
    {
        recordMessage(result, QStringLiteral("进程 CPU 时间 %1 秒，整机容量平均占用 %2%；进程历史工作集峰值 %3 MB")
            .arg(performance.nProcessCpuNs / 1e9, 0, 'f', 3)
            .arg(wallNs > 0 ? performance.nProcessCpuNs * 100.0 / wallNs / performance.nLogicalProcessors : 0.0, 0, 'f', 1)
            .arg(performance.nProcessPeakWorkingSetBytes / 1e6, 0, 'f', 1));
    }
}

hnAssemblyResult hnImageAssembler::run(const hnAssemblyOptions &options)
{
    hnAssemblyResult result;
    QElapsedTimer timer;
    timer.start();
    result.performance.bEnabled = options.bCollectPerformance;
    result.performance.bReplaceOriginal = options.bReplaceOriginal;
    result.performance.nWriterThreads = options.nWriterThreads;
    result.performance.nJpegQuality = options.nJpegQuality;
    hnAssemblySystemTiming system;
    qint64 cpuStart = options.bCollectPerformance ? system.processCpuNs(&result.performance.bCpuAvailable) : 0;
    if (options.nWriterThreads < 1 || options.nWriterThreads > 8 ||
        options.nJpegQuality < 1 || options.nJpegQuality > 100)
    {
        result.nFailedProjects = 1;
        recordMessage(&result, QStringLiteral("写入线程数必须为 1～8，JPEG 质量必须为 1～100"));
        finishTaskPerformance(&result, timer.nsecsElapsed(), cpuStart);
        return result;
    }
    hnAssemblyIO io;
    QElapsedTimer discoveryTimer;
    discoveryTimer.start();
    QStringList paths = io.findProjects(options.qstrInputDirectory);
    if (options.bCollectPerformance) { result.performance.nScanNs += discoveryTimer.nsecsElapsed(); }
    if (paths.isEmpty())
    {
        result.nFailedProjects = 1;
        recordMessage(&result, QStringLiteral("未找到含 RoadImg/Camera0 和 Camera1 的项目：%1").arg(options.qstrInputDirectory));
        finishTaskPerformance(&result, timer.nsecsElapsed(), cpuStart);
        return result;
    }
    QList<hnAssemblyProject> projects;
    QList<QSharedPointer<QLockFile> > locks;
    hnAssemblyReplaceService replacement;
    for (int i = 0; i < paths.size() && !m_nCanceled.loadAcquire(); i++)
    {
        QElapsedTimer scanTimer;
        scanTimer.start();
        qint64 recoveryNs = 0;
        emit message(QStringLiteral("正在扫描项目 %1/%2：%3").arg(i + 1).arg(paths.size()).arg(paths.at(i)));
        hnAssemblyProject project;
        project.qstrPath = paths.at(i);
        project.qstrOutput = QDir(paths.at(i)).filePath(QStringLiteral("RoadImg/AssemblingImg"));
        QSharedPointer<QLockFile> lock(new QLockFile(QDir(paths.at(i)).filePath(QStringLiteral(".image-assembly.lock"))));
        lock->setStaleLockTime(0);
        if (!replacement.validateLocation(paths.at(i), &project.qstrError))
        {
            // 路径安全检查必须先于锁文件创建，避免经由目录联接写入。
        }
        else if (!lock->tryLock(0))
        {
            project.qstrError = QStringLiteral("另一个拼接任务占用此项目");
        }
        else
        {
            locks.append(lock);
            if (!replacement.recoverRebuild(paths.at(i), &project.qstrError) ||
                (options.bRebuild && !replacement.preflightBackup(paths.at(i), &project.qstrError)))
            {
                projects.append(project);
                continue;
            }
            QElapsedTimer recoveryTimer;
            recoveryTimer.start();
            QElapsedTimer recoveryFeedbackTimer;
            recoveryFeedbackTimer.start();
            QString recoveryStage;
            project.nRecovery = replacement.recover(paths.at(i), &project.qstrError, &project.qstrResidual,
                [&](const QString &stage, int done, int total, const QString &file)
                {
                    if (recoveryStage != stage || done == total || recoveryFeedbackTimer.elapsed() >= 100)
                    {
                        recoveryStage = stage;
                        recoveryFeedbackTimer.restart();
                        hnAssemblyProgress feedback;
                        feedback.qstrProject = QDir(paths.at(i)).dirName();
                        feedback.qstrStage = stage;
                        feedback.qstrCurrentFile = file;
                        feedback.nProjectIndex = i + 1;
                        feedback.nProjectCount = paths.size();
                        feedback.nStageDone = done;
                        feedback.nStageTotal = total;
                        feedback.nElapsedMs = timer.elapsed();
                        emit progressChanged(feedback);
                    }
                });
            recoveryNs = recoveryTimer.nsecsElapsed();
            if (project.nRecovery < 0 && project.qstrResidual.isEmpty())
            {
                project.qstrResidual = QDir(paths.at(i)).filePath(QStringLiteral("RoadImg/.assembly-replace.json"));
            }
            if (project.nRecovery == 0 || (options.bRebuild && project.nRecovery > 0))
            {
                project = io.inspectProject(paths.at(i), options.bReplaceOriginal, options.bRebuild);
                if (project.qstrError.isEmpty() && options.bReplaceOriginal)
                {
                    if (options.bRebuild) replacement.preflightBackup(paths.at(i), &project.qstrError);
                    else replacement.preflight(paths.at(i), &project.qstrError);
                }
            }
        }
        project.performance.bEnabled = options.bCollectPerformance;
        project.performance.bReplaceOriginal = options.bReplaceOriginal;
        project.performance.nWriterThreads = options.nWriterThreads;
        project.performance.nJpegQuality = options.nJpegQuality;
        project.performance.qstrProject = project.qstrPath;
        if (options.bCollectPerformance)
        {
            project.performance.nScanNs = qMax<qint64>(0, scanTimer.nsecsElapsed() - recoveryNs);
            project.performance.nRecoveryNs = recoveryNs;
        }
        result.nTotal += project.frameNumbers.size();
        projects.append(project);
    }
    QThreadPool pool;
    pool.setMaxThreadCount(options.nWriterThreads);
    hnAssemblyProgress progress;
    progress.nOverallTotal = result.nTotal;
    progress.nProjectCount = projects.size();
    for (int p = 0; p < projects.size() && !m_nCanceled.loadAcquire(); p++)
    {
        hnAssemblyProject &project = projects[p];
        hnAssemblyPerformance performance = project.performance;
        hnAssemblyPerformance *metrics = options.bCollectPerformance ? &performance : 0;
        QElapsedTimer projectTimer;
        projectTimer.start();
        QString qstrLabel = QDir(project.qstrPath).dirName();
        progress.qstrProject = qstrLabel;
        progress.qstrStage = QStringLiteral("拼接图片");
        progress.nProjectIndex = p + 1;
        progress.nProjectDone = 0;
        progress.nProjectTotal = project.frameNumbers.size();
        progress.nStageDone = 0;
        progress.nStageTotal = progress.nProjectTotal;
        progress.qstrCurrentFile.clear();
        emit progressChanged(progress);
        for (int i = 0; i < project.warnings.size(); i++)
        {
            recordMessage(&result, project.warnings.at(i));
        }
        if (project.nRecovery > 0)
        {
            result.nReplacedProjects++;
            result.outputDirectories.append(QDir(project.qstrPath).filePath(QStringLiteral("RoadImg/Camera0")));
            recordMessage(&result, qstrLabel + QStringLiteral("：已替换项目，保留完成标记，跳过重复拼接"));
            if (project.nRecovery == 2)
            {
                result.nCleanupPendingProjects++;
                result.nFailedProjects++;
                result.residualDirectories.append(project.qstrResidual);
                recordMessage(&result, project.qstrError);
            }
            finishProjectPerformance(&result, &performance, projectTimer.nsecsElapsed());
            continue;
        }
        QString qstrProjectError = project.qstrError;
        hnAssemblyBrightness brightness;
        if (qstrProjectError.isEmpty())
        {
            if (options.projectBrightness.contains(project.qstrPath))
            {
                brightness = options.projectBrightness.value(project.qstrPath);
                brightness.save(project.qstrPath, &qstrProjectError);
            }
            else brightness.load(project.qstrPath, &qstrProjectError);
        }
        if (qstrProjectError.isEmpty() && !QDir().mkpath(project.qstrOutput))
        {
            qstrProjectError = QStringLiteral("无法创建输出目录：%1").arg(project.qstrOutput);
        }
        if (!qstrProjectError.isEmpty())
        {
            result.nFailedProjects++;
            if (options.bReplaceOriginal) { result.nReplaceFailedProjects++; }
            if (!project.qstrResidual.isEmpty()) { result.residualDirectories.append(project.qstrResidual); }
            result.nSkipped += project.frameNumbers.size();
            progress.nProjectDone = progress.nProjectTotal;
            progress.nSkipped = result.nSkipped;
            progress.nOverallDone = result.nCompleted + result.nSkipped;
            progress.nElapsedMs = timer.elapsed();
            recordMessage(&result, qstrLabel + QStringLiteral("：项目停止，") + qstrProjectError);
            emit progressChanged(progress);
            performance.nSkipped = project.frameNumbers.size();
            finishProjectPerformance(&result, &performance, projectTimer.nsecsElapsed());
            continue;
        }
        result.outputDirectories.append(project.qstrOutput);
        recordMessage(&result, QStringLiteral("%1：DiffValue=%2，RightStartX=%3，输出 %4")
                      .arg(qstrLabel).arg(project.nDiff).arg(project.nRightStart).arg(project.qstrOutput));
        int resumedBefore = result.nResumed;
        int completedBefore = result.nCompleted;
        int skippedBefore = result.nSkipped;
        QElapsedTimer previewTimer;
        QList<hnAssemblyPending> pending;
        hnAssemblyFrameKey cachedKey;
        bool bHasCachedRight = false;
        QImage cachedRight;
        QString qstrCachedError;
        QSet<QString> outputNames;
        QSet<QString> readyDirectories;
        int nIndex = 0;
        QElapsedTimer pipelineTimer;
        pipelineTimer.start();
        while (nIndex < project.frameNumbers.size() || !pending.isEmpty())
        {
            int nFinished = -1;
            for (int i = 0; i < pending.size(); i++)
            {
                if (pending.at(i).future.isFinished())
                {
                    nFinished = i;
                    break;
                }
            }
            // 有界流水线：最多保留线程数张待编码输出；取消时等待已提交文件安全完成。
            if (!pending.isEmpty() && (pending.size() >= options.nWriterThreads ||
                nIndex >= project.frameNumbers.size() || m_nCanceled.loadAcquire() || nFinished >= 0))
            {
                // 先收割已完成任务，避免首个慢编码任务堵住其它空闲线程。
                hnAssemblyPending job = pending.takeAt(nFinished >= 0 ? nFinished : 0);
                QElapsedTimer waitTimer;
                bool waiting = options.bCollectPerformance && !job.future.isFinished();
                if (waiting) { waitTimer.start(); }
                hnAssemblyWriteResult write = job.future.result();
                if (waiting) { performance.nQueueWaitNs += waitTimer.nsecsElapsed(); }
                if (metrics) { performance.add(write.performance); }
                if (write.bSuccess)
                {
                    project.completedOutputs.insert(QDir(project.qstrOutput).relativeFilePath(write.qstrOutputPath),
                        write.qstrOutputMetadata);
                    result.nCompleted++;
                    if (options.bPreview) publishPreview(write.qstrOutputPath,
                        qstrLabel + QStringLiteral(" · ") + QFileInfo(write.qstrOutputPath).fileName(), &previewTimer,
                        nIndex >= project.frameNumbers.size() && pending.isEmpty());
                    if (job.bBlackFilled)
                    {
                        result.nBlackFilled++;
                    }
                }
                else
                {
                    result.nSkipped++;
                    recordMessage(&result, write.qstrError);
                }
                progress.nProjectDone++;
            }
            else if (m_nCanceled.loadAcquire())
            {
                break;
            }
            else
            {
                hnAssemblyFrameKey key = project.frameNumbers.at(nIndex++);
                QString qstrFrame = key.nSegment < 0
                    ? QString::number(key.nNumber)
                    : QStringLiteral("Image_%1/%2").arg(key.nSegment, 4, 10, QLatin1Char('0')).arg(key.nNumber);
                hnAssemblyFrame resumeLeft = project.leftFrames.value(key);
                QString relative = QDir(QDir(project.qstrPath).filePath(project.bFromBackup ? QStringLiteral("RoadImg/原始数据/Camera0") : QStringLiteral("RoadImg/Camera0"))).relativeFilePath(resumeLeft.qstrPath);
                hnAssemblyWriteResult reusable;
                bool reusedBlack = false;
                if (options.bResume && !options.bRebuild && io.reuseImage(project, key, &reusable, &reusedBlack))
                {
                    project.completedOutputs.insert(relative, reusable.qstrOutputMetadata);
                    result.nCompleted++;
                    result.nResumed++;
                    if (metrics) { metrics->nResumed++; }
                    if (reusedBlack) { result.nBlackFilled++; }
                    progress.nProjectDone++;
                    progress.nStageDone = progress.nProjectDone;
                    progress.nStageTotal = progress.nProjectTotal;
                    progress.nCompleted = result.nCompleted;
                    progress.nResumed = result.nResumed;
                    progress.nBlackFilled = result.nBlackFilled;
                    progress.nOverallDone = result.nCompleted + result.nSkipped;
                    progress.nElapsedMs = timer.elapsed();
                    emit progressChanged(progress);
                    continue;
                }
                QString qstrError;
                hnAssemblyFrame leftFrame = project.leftFrames.value(key);
                hnAssemblyFrame rightFrame = project.rightFrames.value(key);
                if (leftFrame.qstrPath.isEmpty() || rightFrame.qstrPath.isEmpty())
                {
                    qstrError = QStringLiteral("左右图片缺少配对");
                }
                else if (leftFrame.bDuplicate || rightFrame.bDuplicate)
                {
                    qstrError = QStringLiteral("帧号重复，无法确定配对图片");
                }
                QString qstrTime;
                if (qstrError.isEmpty() && !averageTime(leftFrame.qstrTime, rightFrame.qstrTime, &qstrTime))
                {
                    qstrError = QStringLiteral("时间戳不是有效的 HHmmssSSS");
                }
                QImage left;
                QImage right;
                QImage next;
                if (qstrError.isEmpty())
                {
                    io.readGray(leftFrame.qstrPath, &left, &qstrError, metrics);
                }
                if (qstrError.isEmpty())
                {
                    if (!bHasCachedRight || !(cachedKey == key))
                    {
                        cachedKey = key;
                        bHasCachedRight = true;
                        cachedRight = QImage();
                        qstrCachedError.clear();
                        io.readGray(rightFrame.qstrPath, &cachedRight, &qstrCachedError, metrics);
                    }
                    else if (metrics) { performance.nRightCacheHits++; }
                    right = cachedRight;
                    qstrError = qstrCachedError;
                }
                QString qstrFillReason;
                if (qstrError.isEmpty() && project.nDiff > 0)
                {
                    hnAssemblyFrameKey nextKey;
                    bool bHasNext = io.nextRightFrameKey(project, key, &nextKey);
                    if (bHasNext)
                    {
                        hnAssemblyFrame nextFrame = project.rightFrames.value(nextKey);
                        cachedKey = nextKey;
                        bHasCachedRight = true;
                        cachedRight = QImage();
                        qstrCachedError.clear();
                        if (nextFrame.bDuplicate)
                        {
                            qstrCachedError = QStringLiteral("下一帧右图帧号重复");
                        }
                        else
                        {
                            io.readGray(nextFrame.qstrPath, &cachedRight, &qstrCachedError, metrics);
                        }
                        next = cachedRight;
                        qstrFillReason = qstrCachedError;
                        if (!next.isNull() && next.size() != right.size())
                        {
                            next = QImage();
                            qstrFillReason = QStringLiteral("下一帧右图尺寸与当前右图不一致");
                        }
                    }
                    else
                    {
                        qstrFillReason = QStringLiteral("没有连续的下一帧右图");
                    }
                }
                QImage output;
                bool bBlackFilled = false;
                if (qstrError.isEmpty())
                {
                    hnAssemblyElapsedScope assembleTimer(metrics ? &metrics->nAssembleNs : 0);
                    left = brightness.adjust(left, brightness.leftGain);
                    right = brightness.adjust(right, brightness.rightGain);
                    if (!next.isNull())
                    {
                        next = brightness.adjust(next, brightness.rightGain);
                        if (next.isNull()) qstrError = QStringLiteral("右侧补帧亮度处理失败");
                    }
                    if (qstrError.isEmpty()) assemble(left, right, next, project.nDiff, project.nRightStart, &output, &bBlackFilled, &qstrError);
                }
                if (!qstrError.isEmpty())
                {
                    result.nSkipped++;
                    progress.nProjectDone++;
                    recordMessage(&result, QStringLiteral("%1 帧 %2：跳过，%3").arg(qstrLabel, qstrFrame, qstrError));
                }
                else
                {
                    if (bBlackFilled)
                    {
                        recordMessage(&result, QStringLiteral("%1 帧 %2：右上方 %3 行填黑，%4")
                                      .arg(qstrLabel, qstrFrame).arg(project.nDiff).arg(qstrFillReason));
                    }
                    // 输出目录沿用 Camera0 中该帧的相对目录，不改变原分段名称。
                    QString qstrOutputDirectory = project.qstrOutput;
                    if (!leftFrame.qstrRelativeDirectory.isEmpty() &&
                        leftFrame.qstrRelativeDirectory != QLatin1String("."))
                    {
                        qstrOutputDirectory = QDir(project.qstrOutput).filePath(leftFrame.qstrRelativeDirectory);
                    }
                    QString qstrOutput = QDir(qstrOutputDirectory).filePath(QFileInfo(leftFrame.qstrPath).fileName());
                    if (outputNames.contains(qstrOutput))
                    {
                        result.nSkipped++;
                        progress.nProjectDone++;
                        recordMessage(&result, QStringLiteral("%1 帧 %2：输出文件名重复，跳过：%3")
                                      .arg(qstrLabel, qstrFrame, qstrOutput));
                    }
                    else if (!readyDirectories.contains(qstrOutputDirectory) &&
                             !QDir().mkpath(qstrOutputDirectory))
                    {
                        result.nSkipped++;
                        progress.nProjectDone++;
                        recordMessage(&result, QStringLiteral("%1 帧 %2：无法创建输出目录：%3")
                                      .arg(qstrLabel, qstrFrame, qstrOutputDirectory));
                    }
                    else
                    {
                        readyDirectories.insert(qstrOutputDirectory);
                        outputNames.insert(qstrOutput);
                        if (metrics) { performance.nAssembledBytes += output.byteCount(); }
                        hnAssemblyPending job;
                        job.bBlackFilled = bBlackFilled;
                        job.future = QtConcurrent::run(&pool, &io, &hnAssemblyIO::writeImage, output, qstrOutput, options.nJpegQuality, options.bCollectPerformance);
                        pending.append(job);
                        if (metrics) { performance.nPeakPending = qMax(performance.nPeakPending, pending.size()); }
                    }
                }
            }
            progress.nStageDone = progress.nProjectDone;
            progress.nStageTotal = progress.nProjectTotal;
            progress.nCompleted = result.nCompleted;
            progress.nResumed = result.nResumed;
            progress.nSkipped = result.nSkipped;
            progress.nBlackFilled = result.nBlackFilled;
            progress.nOverallDone = result.nCompleted + result.nSkipped;
            progress.nElapsedMs = timer.elapsed();
            emit progressChanged(progress);
        }
        if (metrics) { performance.nPipelineNs = pipelineTimer.nsecsElapsed(); }
        if (result.nResumed > resumedBefore)
        {
            recordMessage(&result, QStringLiteral("%1：已就绪 %2 张，文件存在直接跳过，不读取/解码图片")
                .arg(qstrLabel).arg(result.nResumed - resumedBefore));
        }
        if (options.bReplaceOriginal && !m_nCanceled.loadAcquire())
        {
            if (result.nSkipped != skippedBefore || result.nCompleted - completedBefore != project.frameNumbers.size())
            {
                result.nReplaceFailedProjects++;
                result.nFailedProjects++;
                recordMessage(&result, qstrLabel + QStringLiteral("：有失败/跳过图片，原始数据保留，禁止替换"));
            }
            else
            {
                QElapsedTimer feedbackTimer;
                feedbackTimer.start();
                QString lastStage;
                hnAssemblyReplaceResult replaced = replacement.replace(project,
                    [&](const QString &stage)
                    {
                        progress.qstrStage = stage;
                        progress.nStageDone = 0;
                        progress.nStageTotal = 0;
                        progress.qstrCurrentFile.clear();
                        progress.nElapsedMs = timer.elapsed();
                        recordMessage(&result, qstrLabel + QStringLiteral("：") + stage);
                        emit progressChanged(progress);
                    }, [this]() { return m_nCanceled.loadAcquire() != 0; }, metrics,
                    [&](const QString &stage, int done, int total, const QString &file)
                    {
                        bool changed = lastStage != stage;
                        if (changed || done == total || feedbackTimer.elapsed() >= 100)
                        {
                            lastStage = stage;
                            feedbackTimer.restart();
                            progress.qstrStage = stage;
                            progress.nStageDone = done;
                            progress.nStageTotal = total;
                            progress.qstrCurrentFile = file;
                            progress.nElapsedMs = timer.elapsed();
                            emit progressChanged(progress);
                        }
                    });
                if (replaced.bReplaced)
                {
                    result.nReplacedProjects++;
                    result.outputDirectories.removeAll(project.qstrOutput);
                    result.outputDirectories.append(QDir(project.qstrPath).filePath(QStringLiteral("RoadImg/Camera0")));
                    recordMessage(&result, qstrLabel + QStringLiteral("：拼接图片已安装到 Camera0，同步数据已复制为 SYN；原 Camera0/Camera1/SYN0/SYN1 保存在 RoadImg/原始数据"));
                }
                else if (!replaced.bCanceled)
                {
                    result.nReplaceFailedProjects++;
                    result.nFailedProjects++;
                }
                if (replaced.bCleanupPending)
                {
                    result.nCleanupPendingProjects++;
                    result.nFailedProjects++;
                }
                if (!replaced.qstrError.isEmpty()) { recordMessage(&result, qstrLabel + QStringLiteral("：") + replaced.qstrError); }
                if (!replaced.qstrResidual.isEmpty()) { result.residualDirectories.append(replaced.qstrResidual); }
            }
        }
        performance.nCompleted = result.nCompleted - completedBefore;
        performance.nSkipped = result.nSkipped - skippedBefore;
        finishProjectPerformance(&result, &performance, projectTimer.nsecsElapsed());
    }
    pool.waitForDone();
    result.bCanceled = m_nCanceled.loadAcquire() != 0;
    result.nElapsedMs = timer.elapsed();
    finishTaskPerformance(&result, timer.nsecsElapsed(), cpuStart);
    return result;
}
