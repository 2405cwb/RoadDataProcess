#include "hnImageStitchingDialog.h"
#include "hnAssemblyThread.h"
#include "hnAssemblyReport.h"
#include "hnAssemblyHostGuard.h"
#include "hnAssemblyBrightnessWidget.h"
#include "hnAssemblyIO.h"
#include "hnAssemblyReplaceService.h"
#include <QCloseEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QTextDocument>
#include <QTimer>
#include <QFileInfo>
#include <QStyle>
#include <QIcon>
#include <QFont>

hnImageStitchingDialog::hnImageStitchingDialog(QWidget *pParent)
    : QDialog(pParent), m_pPath(new QLineEdit(this)),
      m_pSelect(new QPushButton(QStringLiteral("选择目录…"), this)),
      m_pStart(new QPushButton(QStringLiteral("开始拼接"), this)),
      m_pRebuild(new QPushButton(QStringLiteral("重新拼接"), this)),
      m_pCancel(new QPushButton(QStringLiteral("停止"), this)),
      m_pSaveLog(new QPushButton(QStringLiteral("保存日志…"), this)),
      m_pClose(new QPushButton(QStringLiteral("关闭"), this)),
      m_pThreads(new QSpinBox(this)), m_pQuality(new QSpinBox(this)),
      m_pStatus(new QLabel(QStringLiteral("请选择项目目录，或包含多个项目的父目录。"), this)),
      m_pCounts(new QLabel(this)), m_pOverallProgress(new QProgressBar(this)),
      m_pProjectProgress(new QProgressBar(this)), m_pLog(new QPlainTextEdit(this)),
      m_pHeartbeat(new QTimer(this)), m_lastProgress(), m_taskTimer(), m_stageTimer(),
      m_pThread(0), m_bCloseRequested(false), m_loadedProjectDirectories(),
      m_brightness(new hnAssemblyBrightnessWidget(this)), m_brightnessDirectory()
{
    // 参数、线程和进度事件保持与独立拼接工具一致，仅调整宿主窗口样式。
    qRegisterMetaType<hnAssemblyProgress>("hnAssemblyProgress");
    setWindowTitle(QStringLiteral("影像拼接"));
    setFont(QFont(QStringLiteral("Microsoft YaHei"), 9));
    setWindowIcon(QIcon(QStringLiteral(":/icons/iconsNew/影像拼接.png")));
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
    setStyleSheet(QStringLiteral(
        "QDialog{background:#f5f7fa;}"
        "QLabel{color:#263746;}"
        "QLineEdit,QSpinBox,QPlainTextEdit{background:white;border:1px solid #dce2ea;border-radius:3px;padding:5px;color:#263746;}"
        "QLineEdit:disabled,QSpinBox:disabled{background:#eef1f5;color:#7c8995;}"
        "QPushButton{min-height:24px;padding:5px 16px;border:1px solid #cad4df;border-radius:4px;background:white;color:#263746;}"
        "QPushButton:hover{background:#edf5fd;border-color:#2878c8;}"
        "QPushButton:disabled{background:#eef1f5;color:#98a3af;border-color:#dce2ea;}"
        "QPushButton#assemblyStart{background:#2878c8;color:white;border-color:#2878c8;}"
        "QPushButton#assemblyStart:hover{background:#216bb5;}"
        "QPushButton#assemblyStart:disabled{background:#a9bfd7;border-color:#a9bfd7;}"
        "QProgressBar{border:1px solid #dce2ea;border-radius:4px;background:white;text-align:center;min-height:22px;color:#263746;}"
        "QProgressBar::chunk{background:#2878c8;}"
        "QLabel#assemblyFlow{color:#677584;}"));
    resize(1100, 800);
    setMinimumSize(900, 680);
    m_pPath->setPlaceholderText(QStringLiteral("项目包含 RoadImg/Camera0 和 Camera1"));
    m_pThreads->setRange(1, 8);
    m_pThreads->setValue(8);
    m_pQuality->setRange(1, 100);
    m_pQuality->setValue(95);
    m_pCancel->setEnabled(false);
    m_pStart->setObjectName(QStringLiteral("assemblyStart"));
    m_pRebuild->setObjectName(QStringLiteral("assemblyRebuild"));
    m_pRebuild->setAutoDefault(false);
    m_pRebuild->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    m_pRebuild->setToolTip(QStringLiteral("从原始备份完整重新生成，不跳过已有图片"));
    m_pSelect->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    m_pStart->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    m_pCancel->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    m_pSaveLog->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    m_pClose->setIcon(style()->standardIcon(QStyle::SP_DialogCloseButton));
    m_pStart->setAutoDefault(false);
    m_pCancel->setAutoDefault(false);
    m_pClose->setAutoDefault(false);
    m_pSelect->setAutoDefault(false);
    m_pSaveLog->setAutoDefault(false);
    m_pLog->setReadOnly(true);
    m_pLog->document()->setMaximumBlockCount(10000);
    m_pStatus->setWordWrap(true);
    m_pCounts->setWordWrap(true);
    m_pHeartbeat->setInterval(250);
    connect(m_pHeartbeat, &QTimer::timeout, this, &hnImageStitchingDialog::refreshProgress);
    m_pOverallProgress->setObjectName(QStringLiteral("assemblyProgress"));
    m_pProjectProgress->setObjectName(QStringLiteral("stageProgress"));
    m_pStatus->setObjectName(QStringLiteral("stageStatus"));
    m_pOverallProgress->setValue(0);
    m_pProjectProgress->setValue(0);
    QGridLayout *pLayout = new QGridLayout(this);
    pLayout->setContentsMargins(16, 16, 16, 16);
    pLayout->setVerticalSpacing(8);
    pLayout->addWidget(m_pPath, 0, 0, 1, 5);
    pLayout->addWidget(m_pSelect, 0, 5);
    pLayout->addWidget(new QLabel(QStringLiteral("并行写入"), this), 1, 0);
    pLayout->addWidget(m_pThreads, 1, 1);
    pLayout->addWidget(new QLabel(QStringLiteral("JPEG 质量"), this), 1, 2);
    pLayout->addWidget(m_pQuality, 1, 3);
    pLayout->addWidget(m_pStart, 1, 4);
    pLayout->addWidget(m_pCancel, 1, 5);
    pLayout->addWidget(m_pStatus, 2, 0, 1, 6);
    pLayout->addWidget(new QLabel(QStringLiteral("拼接总体"), this), 3, 0);
    pLayout->addWidget(m_pOverallProgress, 3, 1, 1, 5);
    pLayout->addWidget(new QLabel(QStringLiteral("当前阶段"), this), 4, 0);
    pLayout->addWidget(m_pProjectProgress, 4, 1, 1, 5);
    pLayout->addWidget(m_pCounts, 5, 0, 1, 6);
    pLayout->addWidget(m_brightness, 6, 0, 1, 6);
    m_pLog->setMinimumHeight(40);
    m_pLog->setMaximumHeight(75);
    pLayout->addWidget(m_pLog, 7, 0, 1, 6);
    QLabel *pFlow = new QLabel(QStringLiteral("图片全部就绪后：备份原始目录 → 安装新 Camera0/SYN。原数据保存在 RoadImg/原始数据，不删除。"), this);
    pFlow->setWordWrap(true);
    pFlow->setObjectName(QStringLiteral("assemblyFlow"));
    pLayout->addWidget(pFlow, 8, 0, 1, 5);
    pLayout->addWidget(m_pSaveLog, 8, 5);
    pLayout->addWidget(m_pRebuild, 9, 4);
    pLayout->addWidget(m_pClose, 9, 5);
    pLayout->setRowStretch(6, 1);
    connect(m_pSelect, &QPushButton::clicked, this, &hnImageStitchingDialog::selectDirectory);
    connect(m_pPath, &QLineEdit::editingFinished, this, &hnImageStitchingDialog::loadBrightnessProjects);
    connect(m_pStart, &QPushButton::clicked, this, &hnImageStitchingDialog::start);
    connect(m_pRebuild, &QPushButton::clicked, this, &hnImageStitchingDialog::rebuild);
    connect(m_pCancel, &QPushButton::clicked, this, &hnImageStitchingDialog::cancel);
    connect(m_pSaveLog, &QPushButton::clicked, this, &hnImageStitchingDialog::saveLog);
    connect(m_pClose, &QPushButton::clicked, this, &hnImageStitchingDialog::reject);
}

void hnImageStitchingDialog::setInputDirectory(const QString& qstrDirectory)
{
    if (!m_pThread) { m_pPath->setText(qstrDirectory); loadBrightnessProjects(); }
}

void hnImageStitchingDialog::loadBrightnessProjects()
{
    if (m_pThread || m_brightnessDirectory == m_pPath->text().trimmed()) return;
    m_brightnessDirectory = m_pPath->text().trimmed();
    m_brightness->loadDirectory(m_brightnessDirectory);
}

void hnImageStitchingDialog::setLoadedProjectDirectories(const QStringList& directories)
{
    // 模态窗口运行期间宿主工程集合不变，开始前统一核对所有加载目录。
    if (!m_pThread) m_loadedProjectDirectories = directories;
}

void hnImageStitchingDialog::selectDirectory()
{
    QString qstrPath = QFileDialog::getExistingDirectory(this, QStringLiteral("选择项目或项目集合目录"), m_pPath->text());
    if (!qstrPath.isEmpty())
    {
        m_pPath->setText(qstrPath);
        loadBrightnessProjects();
    }
}

void hnImageStitchingDialog::start()
{
    startTask(false);
}

void hnImageStitchingDialog::rebuild()
{
    if (m_pThread) return;
    QStringList projects = hnAssemblyIO().findProjects(m_pPath->text().trimmed());
    QStringList missing;
    if (projects.isEmpty()) missing.append(QStringLiteral("未找到工程或缺失备份数据"));
    foreach (const QString &path, projects)
    {
        QString error;
        if (!hnAssemblyReplaceService().preflightBackup(path, &error)) missing.append(QDir(path).dirName() + QStringLiteral("：") + error);
    }
    if (!missing.isEmpty())
    {
        QMessageBox::warning(this, QStringLiteral("无法重新拼接"), missing.join(QStringLiteral("\n")));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认重新拼接"),
        QStringLiteral("将从 RoadImg/原始数据 的双相机备份重新读取图片和拼接参数，完全重新生成，从第 0 帧开始，不跳过任何已有图片。\n\n全部生成成功后替换当前 Camera0/SYN 成果，原始备份保持不变。是否继续？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    startTask(true);
}

void hnImageStitchingDialog::startTask(bool rebuild)
{
    if (m_pThread)
    {
        return;
    }
    if (m_pPath->text().trimmed().isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择项目目录。"));
        return;
    }
    QStringList conflicts = hnAssemblyHostGuard().conflictingProjects(m_pPath->text().trimmed(), m_loadedProjectDirectories);
    if (!conflicts.isEmpty())
    {
        const QMessageBox::StandardButton answer = QMessageBox::question(this, QStringLiteral("工程正在使用"),
            QStringLiteral("以下工程已在二三维软件中加载，正在读取路面影像：\n%1\n\n是否关闭软件中所有已加载工程并继续拼接？工程文件不会被删除，拼接结束后需重新导入工程。")
                .arg(conflicts.join(QStringLiteral("\n"))), QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        emit closeLoadedProjectsRequested();
        // 宿主完成关闭后清空占用列表，未接入关闭处理的窗口仍禁止替换。
        if (!hnAssemblyHostGuard().conflictingProjects(m_pPath->text().trimmed(), m_loadedProjectDirectories).isEmpty())
            return;
    }
    hnAssemblyOptions options;
    options.bRebuild = rebuild;
    loadBrightnessProjects();
    if (m_brightness->hasErrors())
    {
        QMessageBox::warning(this, QStringLiteral("亮度配置无效"), QStringLiteral("请先检查工程中的 ImageStitching.json，未开始拼接。"));
        return;
    }
    options.projectBrightness = m_brightness->settings();
    m_brightness->setProcessing(true);
    options.bPreview = true;
    options.qstrInputDirectory = m_pPath->text().trimmed();
    options.nWriterThreads = m_pThreads->value();
    options.nJpegQuality = m_pQuality->value();
    m_pLog->clear();
    m_pLog->appendPlainText(QStringLiteral("已启用分阶段性能统计；结束或停止时自动保存 JSON 性能报告。"));
    m_pCounts->clear();
    m_pStatus->setText(QStringLiteral("正在扫描项目和图片…"));
    m_pOverallProgress->setRange(0, 0);
    m_pProjectProgress->setRange(0, 0);
    m_pStart->setEnabled(false);
    m_pRebuild->setEnabled(false);
    m_pSelect->setEnabled(false);
    m_pPath->setEnabled(false);
    m_pThreads->setEnabled(false);
    m_pQuality->setEnabled(false);
    m_pCancel->setEnabled(true);
    m_pThread = new hnAssemblyThread(options, this);
    connect(m_pThread, &hnAssemblyThread::imageReady, m_brightness, &hnAssemblyBrightnessWidget::showOutput, Qt::QueuedConnection);
    connect(m_pThread, &hnAssemblyThread::progressChanged, this, &hnImageStitchingDialog::onProgress);
    connect(m_pThread, &hnAssemblyThread::message, m_pLog, &QPlainTextEdit::appendPlainText);
    connect(m_pThread, &QThread::finished, this, &hnImageStitchingDialog::onFinished);
    m_lastProgress = hnAssemblyProgress();
    m_lastProgress.qstrStage = QStringLiteral("扫描项目");
    m_taskTimer.start();
    m_stageTimer.start();
    m_pHeartbeat->start();
    m_pThread->start();
}

void hnImageStitchingDialog::cancel()
{
    // 不强制终止线程，等待正在写入的图片完成原子提交。
    if (m_pThread)
    {
        m_pThread->cancel();
        m_pCancel->setEnabled(false);
        m_pStatus->setText(QStringLiteral("正在停止，等待图片保存或目录提交/回滚完成…"));
    }
}

void hnImageStitchingDialog::closeEvent(QCloseEvent *pEvent)
{
    if (m_pThread)
    {
        m_bCloseRequested = true;
        cancel();
        pEvent->ignore();
        return;
    }
    QDialog::closeEvent(pEvent);
}

void hnImageStitchingDialog::reject()
{
    // Esc、关闭按钮与标题栏关闭均等待写入及目录提交安全结束。
    if (m_pThread)
    {
        m_bCloseRequested = true;
        cancel();
        return;
    }
    QDialog::reject();
}

void hnImageStitchingDialog::done(int result)
{
    // 防止模态对话框在后台线程仍运行时结束并被宿主析构。
    if (m_pThread)
    {
        m_bCloseRequested = true;
        cancel();
        return;
    }
    QDialog::done(result);
}

void hnImageStitchingDialog::refreshProgress()
{
    if (!m_pThread) { return; }
    hnAssemblyProgress progress = m_lastProgress;
    progress.nElapsedMs = m_taskTimer.elapsed();
    onProgress(progress);
}

void hnImageStitchingDialog::onProgress(const hnAssemblyProgress &progress)
{
    if (m_lastProgress.qstrStage != progress.qstrStage || !m_stageTimer.isValid())
    {
        m_stageTimer.start();
    }
    m_lastProgress = progress;
    m_pOverallProgress->setRange(0, progress.nOverallTotal > 0 ? progress.nOverallTotal : 0);
    m_pOverallProgress->setValue(progress.nOverallDone);
    m_pOverallProgress->setFormat(QStringLiteral("拼接 %p%"));
    m_pProjectProgress->setRange(0, progress.nStageTotal);
    m_pProjectProgress->setValue(progress.nStageDone);
    m_pProjectProgress->setFormat(progress.qstrStage + QStringLiteral(" %p%"));
    QString current = progress.nStageTotal > 0
        ? QStringLiteral("%1/%2").arg(progress.nStageDone).arg(progress.nStageTotal) : QStringLiteral("正在处理");
    QString status = QStringLiteral("项目 %1/%2：%3　%4　%5")
        .arg(progress.nProjectIndex).arg(progress.nProjectCount).arg(progress.qstrProject, progress.qstrStage, current);
    if (!progress.qstrCurrentFile.isEmpty())
    {
        status += QStringLiteral("　") + QFileInfo(progress.qstrCurrentFile).fileName();
    }
    if (m_pThread && !m_pCancel->isEnabled())
    {
        status = QStringLiteral("正在停止，等待当前操作安全结束：") + status;
    }
    status += QStringLiteral("；断点复用 %1 张").arg(progress.nResumed);
    m_pStatus->setText(status);
    m_pCounts->setText(QStringLiteral("拼接已处理 %1/%2　成功 %3　跳过 %4　补黑 %5；当前阶段 %6，阶段耗时 %7 秒，总耗时 %8 秒")
        .arg(progress.nOverallDone).arg(progress.nOverallTotal).arg(progress.nCompleted)
        .arg(progress.nSkipped).arg(progress.nBlackFilled).arg(current)
        .arg(m_stageTimer.elapsed() / 1000.0, 0, 'f', 1).arg(progress.nElapsedMs / 1000.0, 0, 'f', 1));
}

void hnImageStitchingDialog::onFinished()
{
    m_brightness->setProcessing(false);
    // finished 后后台已完全退出，此时允许重新开始、关闭或销毁线程对象。
    m_pHeartbeat->stop();
    hnAssemblyResult result = m_pThread->result();
    m_pThread->deleteLater();
    m_pThread = 0;
    m_pStart->setEnabled(true);
    m_pRebuild->setEnabled(true);
    m_pSelect->setEnabled(true);
    m_pPath->setEnabled(true);
    m_pThreads->setEnabled(true);
    m_pQuality->setEnabled(true);
    m_pCancel->setEnabled(false);
    m_pOverallProgress->setRange(0, qMax(1, result.nTotal));
    m_pOverallProgress->setValue(result.nCompleted + result.nSkipped);
    m_pProjectProgress->setRange(0, 1);
    m_pProjectProgress->setValue(result.bCanceled || result.nFailedProjects > 0 ? 0 : 1);
    m_pProjectProgress->setFormat(QStringLiteral("任务已结束"));
    QString qstrState = QStringLiteral("处理完成");
    if (result.bCanceled)
    {
        qstrState = QStringLiteral("已停止；未提交替换的项目保留原始双相机数据");
    }
    else if (result.nFailedProjects > 0 || result.nSkipped > 0 || result.nCleanupPendingProjects > 0)
    {
        qstrState = QStringLiteral("处理结束，部分数据存在异常，请查看日志");
    }
    QString qstrSummary = QStringLiteral("%1：成功 %2，跳过 %3，补黑 %4，项目失败 %5，耗时 %6 秒")
                         .arg(qstrState).arg(result.nCompleted).arg(result.nSkipped).arg(result.nBlackFilled)
                         .arg(result.nFailedProjects).arg(result.nElapsedMs / 1000.0, 0, 'f', 2);
    qstrSummary += QStringLiteral("；替换成功 %1，替换失败 %2，后处理未完成 %3")
        .arg(result.nReplacedProjects).arg(result.nReplaceFailedProjects).arg(result.nCleanupPendingProjects);
    qstrSummary += QStringLiteral("；断点复用 %1 张").arg(result.nResumed);
    m_pStatus->setText(qstrState);
    m_pLog->appendPlainText(qstrSummary);
    m_pCounts->setText(qstrSummary);
    if (result.performance.bEnabled)
    {
        QString error;
        QString path = hnAssemblyReport().savePerformance(result, &error);
        m_pLog->appendPlainText(path.isEmpty()
            ? QStringLiteral("性能报告保存失败：") + error : QStringLiteral("性能报告已保存：") + path);
    }
    if (m_bCloseRequested)
    {
        close();
    }
}

void hnImageStitchingDialog::saveLog()
{
    QString qstrPath = QFileDialog::getSaveFileName(this, QStringLiteral("保存拼接日志"), QStringLiteral("拼接日志.txt"), QStringLiteral("文本文件 (*.txt)"));
    if (qstrPath.isEmpty())
    {
        return;
    }
    QSaveFile file(qstrPath);
    file.setDirectWriteFallback(false);
    QByteArray bytes = m_pLog->toPlainText().toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
    {
        QMessageBox::warning(this, QStringLiteral("保存失败"), file.errorString());
    }
}
