#include "hnAssemblyIO.h"
#include "hnAssemblyTiming.h"
#include "hnAssemblyReplaceService.h"
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QRegExp>
#include <QSaveFile>
#include <QTextCodec>
#include <limits>

hnAssemblyFrame::hnAssemblyFrame() : bDuplicate(false)
{
}

hnAssemblyProject::hnAssemblyProject() : nRecovery(0), nDiff(0), nRightStart(0), bFromBackup(false)
{
}

hnAssemblyWriteResult::hnAssemblyWriteResult() : bSuccess(false)
{
}


bool hnAssemblyIO::nextRightFrameKey(const hnAssemblyProject &project, const hnAssemblyFrameKey &key,
    hnAssemblyFrameKey *next) const
{
    if (key.nNumber < std::numeric_limits<qint64>::max())
    {
        *next = hnAssemblyFrameKey(key.nSegment, key.nNumber + 1);
        if (project.rightFrames.contains(*next)) return true;
    }
    if (key.nSegment >= 0 && key.nSegment < std::numeric_limits<qint64>::max() &&
        key.nNumber == project.lastNumberBySegment.value(key.nSegment))
    {
        *next = hnAssemblyFrameKey(key.nSegment + 1, 0);
        return project.rightFrames.contains(*next);
    }
    return false;
}

bool hnAssemblyIO::reuseImage(const hnAssemblyProject &project, const hnAssemblyFrameKey &key,
    hnAssemblyWriteResult *output, bool *blackFilled) const
{
    hnAssemblyFrame left = project.leftFrames.value(key);
    if (left.qstrPath.isEmpty()) return false;
    QString relative = QDir(QDir(project.qstrPath).filePath(project.bFromBackup ? QStringLiteral("RoadImg/原始数据/Camera0") : QStringLiteral("RoadImg/Camera0"))).relativeFilePath(left.qstrPath);
    QString path = QDir(project.qstrOutput).filePath(relative);
    QFileInfo info(path);
    if (!info.isFile() || info.isSymLink()) return false;
    // 用户要求只按输出文件存在判断，不读取图像文件头、像素或参数记录。
    *blackFilled = false;
    output->bSuccess = true;
    output->qstrOutputPath = path;
    output->qstrOutputMetadata = QString::number(info.size()) + QLatin1Char(':') +
        QString::number(info.lastModified().toMSecsSinceEpoch());
    return true;
}

QStringList hnAssemblyIO::findProjects(const QString &qstrDirectory) const
{
    // 同时接受项目目录、RoadImg 目录、以及包含项目的一层父目录。
    QDir root(qstrDirectory);
    QStringList projects;
    const auto isProjectRoad = [](const QDir &road)
    {
        return (road.exists(QStringLiteral("Camera0")) &&
            (road.exists(QStringLiteral("Camera1")) || road.exists(QStringLiteral("SYN")))) ||
            road.exists(QStringLiteral("原始数据/Camera0")) ||
            road.exists(QStringLiteral(".assembly-replace.json")) ||
            road.exists(QStringLiteral(".assembly-restitch.json"));
    };
    if (qstrDirectory.trimmed().isEmpty() || !root.exists())
    {
        return projects;
    }
    if (root.dirName().compare(QStringLiteral("RoadImg"), Qt::CaseInsensitive) == 0 &&
        isProjectRoad(root))
    {
        root.cdUp();
    }
    if (isProjectRoad(QDir(root.filePath(QStringLiteral("RoadImg")))))
    {
        projects.append(root.absolutePath());
        return projects;
    }
    QFileInfoList children = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (int i = 0; i < children.size(); i++)
    {
        QDir child(children.at(i).absoluteFilePath());
        if (isProjectRoad(QDir(child.filePath(QStringLiteral("RoadImg")))))
        {
            projects.append(child.absolutePath());
        }
    }
    return projects;
}

bool hnAssemblyIO::readSettings(const QString &qstrPath, int *pDiff, int *pRightStart, QString *pError) const
{
    // 支持本地编码及带 BOM 的 UTF-8/UTF-16；中文分号后的说明不参与数值解析。
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly))
    {
        *pError = QStringLiteral("无法读取配置：%1（%2）").arg(qstrPath, file.errorString());
        return false;
    }
    QByteArray bytes = file.readAll();
    QTextCodec *pCodec = QTextCodec::codecForUtfText(bytes, 0);
    QString qstrText;
    if (pCodec)
    {
        qstrText = pCodec->toUnicode(bytes);
    }
    else
    {
        // 采集配置可能是无 BOM UTF-8，不能直接按本地 CP936 解码全角分号。
        QTextCodec::ConverterState state;
        qstrText = QTextCodec::codecForName("UTF-8")->toUnicode(bytes.constData(), bytes.size(), &state);
        if (state.invalidChars != 0)
        {
            qstrText = QTextCodec::codecForName("GB18030")->toUnicode(bytes);
        }
    }
    QStringList lines = qstrText.remove(QChar(0xfeff)).split(QLatin1Char('\n'));
    QString qstrSection;
    bool bHasDiff = false;
    bool bHasStart = false;
    QRegExp integer(QStringLiteral("^([+-]?[0-9]+)\\s*([;；#].*)?$"));
    for (int i = 0; i < lines.size(); i++)
    {
        QString qstrLine = lines.at(i).trimmed();
        if (qstrLine.startsWith(QLatin1Char('[')) && qstrLine.endsWith(QLatin1Char(']')))
        {
            qstrSection = qstrLine.mid(1, qstrLine.size() - 2).trimmed();
            continue;
        }
        int nEquals = qstrLine.indexOf(QLatin1Char('='));
        if (qstrSection != QLatin1String("Cam") || nEquals < 0)
        {
            continue;
        }
        QString qstrKey = qstrLine.left(nEquals).trimmed();
        if (qstrKey != QLatin1String("DiffValue") && qstrKey != QLatin1String("RightStartX"))
        {
            continue;
        }
        bool bOk = false;
        int nValue = -1;
        if (integer.exactMatch(qstrLine.mid(nEquals + 1).trimmed()))
        {
            nValue = integer.cap(1).toInt(&bOk);
        }
        if (!bOk || nValue < 0 || (qstrKey == QLatin1String("DiffValue") && bHasDiff) ||
            (qstrKey == QLatin1String("RightStartX") && bHasStart))
        {
            *pError = QStringLiteral("配置 %1 的 %2 必须是唯一的非负整数").arg(qstrPath, qstrKey);
            return false;
        }
        if (qstrKey == QLatin1String("DiffValue"))
        {
            *pDiff = nValue;
            bHasDiff = true;
        }
        else
        {
            *pRightStart = nValue;
            bHasStart = true;
        }
    }
    if (!bHasDiff || !bHasStart)
    {
        *pError = QStringLiteral("配置 [Cam] 缺少 DiffValue 或 RightStartX：%1").arg(qstrPath);
        return false;
    }
    return true;
}

QMap<hnAssemblyFrameKey, hnAssemblyFrame> hnAssemblyIO::findFrames(const QString &qstrCamera, QStringList *pWarnings) const
{
    // Image_0000、Image_0001 各自从 000 编号；时间戳不参与配对。
    QMap<hnAssemblyFrameKey, hnAssemblyFrame> frames;
    QDir camera(qstrCamera);
    QDirIterator files(qstrCamera, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    QRegExp name(QStringLiteral("^([0-9]+)_([0-9]{9})\\.(jpg|jpeg)$"), Qt::CaseInsensitive);
    QRegExp segmentName(QStringLiteral("^Image_([0-9]+)$"), Qt::CaseInsensitive);
    while (files.hasNext())
    {
        files.next();
        QFileInfo info = files.fileInfo();
        QString qstrSuffix = info.suffix().toLower();
        if (qstrSuffix != QLatin1String("jpg") && qstrSuffix != QLatin1String("jpeg"))
        {
            continue;
        }
        bool bOk = false;
        qint64 nNumber = -1;
        if (name.exactMatch(info.fileName()))
        {
            nNumber = name.cap(1).toLongLong(&bOk);
        }
        if (!bOk)
        {
            pWarnings->append(QStringLiteral("忽略不符合编号_九位时间格式的文件：%1").arg(info.filePath()));
            continue;
        }
        QString qstrRelative = camera.relativeFilePath(info.filePath());
        QStringList parts = QDir::fromNativeSeparators(qstrRelative).split(QLatin1Char('/'));
        qint64 nSegment = -1;
        if (parts.size() > 1)
        {
            bool bSegmentOk = false;
            if (segmentName.exactMatch(parts.first()))
            {
                nSegment = segmentName.cap(1).toLongLong(&bSegmentOk);
            }
            if (!bSegmentOk)
            {
                pWarnings->append(QStringLiteral("忽略不在 Image_数字 分段目录中的图片：%1").arg(info.filePath()));
                continue;
            }
        }
        hnAssemblyFrameKey key(nSegment, nNumber);
        if (frames.contains(key))
        {
            frames[key].bDuplicate = true;
            pWarnings->append(QStringLiteral("同一分段内重复帧号 %1/%2，整帧跳过：%3；%4")
                              .arg(nSegment).arg(nNumber).arg(frames.value(key).qstrPath, info.filePath()));
            continue;
        }
        hnAssemblyFrame frame;
        frame.qstrNumber = name.cap(1);
        frame.qstrTime = name.cap(2);
        frame.qstrPath = info.filePath();
        frame.qstrRelativeDirectory = camera.relativeFilePath(info.absolutePath());
        frames.insert(key, frame);
    }
    return frames;
}

hnAssemblyProject hnAssemblyIO::inspectProject(const QString &qstrDirectory, bool captureSnapshot, bool fromBackup) const
{
    // 所有项目先只读扫描，预先固定总帧数；左右任一侧独有帧也计入跳过统计。
    hnAssemblyProject project;
    project.qstrPath = qstrDirectory;
    project.bFromBackup = fromBackup;
    QDir road(QDir(qstrDirectory).filePath(fromBackup ? QStringLiteral("RoadImg/原始数据") : QStringLiteral("RoadImg")));
    project.qstrOutput = QDir(qstrDirectory).filePath(QStringLiteral("RoadImg/AssemblingImg"));
    if (captureSnapshot && !(fromBackup
        ? hnAssemblyReplaceService().snapshotBackup(qstrDirectory, &project.inputSnapshot, &project.qstrError)
        : hnAssemblyReplaceService().snapshot(qstrDirectory, &project.inputSnapshot, &project.qstrError)))
    {
        return project;
    }
    project.leftFrames = findFrames(road.filePath(QStringLiteral("Camera0")), &project.warnings);
    project.rightFrames = findFrames(road.filePath(QStringLiteral("Camera1")), &project.warnings);
    QMap<hnAssemblyFrameKey, bool> numbers;
    for (auto it = project.leftFrames.constBegin(); it != project.leftFrames.constEnd(); it++)
    {
        numbers.insert(it.key(), true);
    }
    for (auto it = project.rightFrames.constBegin(); it != project.rightFrames.constEnd(); it++)
    {
        numbers.insert(it.key(), true);
    }
    project.frameNumbers = numbers.keys();
    for (int i = 0; i < project.frameNumbers.size(); i++)
    {
        const hnAssemblyFrameKey &key = project.frameNumbers.at(i);
        if (!project.lastNumberBySegment.contains(key.nSegment) ||
            project.lastNumberBySegment.value(key.nSegment) < key.nNumber)
        {
            project.lastNumberBySegment.insert(key.nSegment, key.nNumber);
        }
    }
    readSettings(road.filePath(QStringLiteral("Camera1/LineCamSetting.ini")),
                 &project.nDiff, &project.nRightStart, &project.qstrError);
    if (project.qstrError.isEmpty() && project.frameNumbers.isEmpty())
    {
        project.qstrError = QStringLiteral("没有找到有效编号的 JPEG 图片");
    }
    return project;
}

bool hnAssemblyIO::readGray(const QString &qstrPath, QImage *pImage, QString *pError, hnAssemblyPerformance *performance) const
{
    // 不应用 EXIF 旋转，保持采集图的原始行方向。灰度图尽量直接复用解码缓冲区。
    QElapsedTimer decodeTimer;
    if (performance)
    {
        decodeTimer.start();
        performance->nReadCalls++;
    }
    hnAssemblyMeasuredFile file(qstrPath, performance != 0);
    QImageReader reader(qstrPath);
    if (performance)
    {
        file.open(QIODevice::ReadOnly);
        reader.setDevice(&file);
    }
    reader.setAutoTransform(false);
    QImage decoded = reader.read();
    if (performance)
    {
        performance->nSourceReadNs += file.nReadNs;
        performance->nReadBytes += file.nReadBytes;
        performance->nSourceDecodeNs += qMax<qint64>(0, decodeTimer.nsecsElapsed() - file.nReadNs);
        if (!decoded.isNull())
        {
            performance->nDecodedImages++;
        }
    }
    if (decoded.isNull())
    {
        *pError = QStringLiteral("图像读取失败：%1（%2）").arg(qstrPath, reader.errorString());
        return false;
    }
    hnAssemblyElapsedScope grayTimer(performance ? &performance->nGrayConvertNs : 0);
    *pImage = decoded.format() == QImage::Format_Grayscale8
        ? decoded : decoded.convertToFormat(QImage::Format_Grayscale8);
    if (pImage->isNull())
    {
        *pError = QStringLiteral("图像灰度转换失败：%1").arg(qstrPath);
        return false;
    }
    return true;
}

hnAssemblyWriteResult hnAssemblyIO::writeImage(QImage image, QString qstrPath, int nQuality, bool collectPerformance) const
{
    // 编码期间直接计时原有文件接口，不增加整张 JPEG 的内存缓存或第二次写入。
    hnAssemblyWriteResult result;
    result.performance.bEnabled = collectPerformance;
    result.performance.nWriterJobs = collectPerformance ? 1 : 0;
    QElapsedTimer totalTimer;
    if (collectPerformance)
    {
        totalTimer.start();
    }
    hnAssemblyMeasuredSaveFile file(qstrPath, collectPerformance);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
    {
        result.qstrError = QStringLiteral("无法创建输出：%1（%2）").arg(qstrPath, file.errorString());
        if (collectPerformance) { result.performance.nWriterTaskNs = totalTimer.nsecsElapsed(); }
        return result;
    }
    QImageWriter writer(&file, "jpg");
    writer.setQuality(nQuality);
    QElapsedTimer encodeTimer;
    if (collectPerformance) { encodeTimer.start(); }
    bool encoded = writer.write(image);
    if (collectPerformance)
    {
        result.performance.nEncodeNs = qMax<qint64>(0, encodeTimer.nsecsElapsed() - file.nWriteNs);
    }
    if (!encoded)
    {
        result.qstrError = QStringLiteral("JPEG 编码失败：%1（%2）").arg(qstrPath, writer.errorString());
        file.cancelWriting();
    }
    else
    {
        QElapsedTimer commitTimer;
        if (collectPerformance) { commitTimer.start(); }
        result.bSuccess = file.commit();
        if (collectPerformance) { result.performance.nCommitNs = commitTimer.nsecsElapsed(); }
        if (!result.bSuccess)
        {
            result.qstrError = QStringLiteral("输出替换失败，原文件保留：%1（%2）").arg(qstrPath, file.errorString());
        }
    }
    if (result.bSuccess)
    {
        QFileInfo info(qstrPath);
        result.qstrOutputPath = qstrPath;
        result.qstrOutputMetadata = QString::number(info.size()) + QLatin1Char(':') +
            QString::number(info.lastModified().toMSecsSinceEpoch());
    }
    if (collectPerformance)
    {
        result.performance.nFileWriteNs = file.nWriteNs;
        result.performance.nWrittenBytes = file.nWriteBytes;
        result.performance.nWriterTaskNs = totalTimer.nsecsElapsed();
    }
    return result;
}
