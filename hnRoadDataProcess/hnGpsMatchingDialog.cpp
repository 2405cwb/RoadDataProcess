#include "hnGpsMatchingDialog.h"
#include "../hnProject/hnProject.h"
#include "../hnProject/hn2DProject.h"
#include <QApplication>
#include <QClipboard>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSplitter>
#include <QTableWidget>
#include <QTextStream>
#include <QUuid>
#include <QUrl>
#include <QVBoxLayout>
#include <QtMath>
#include <exception>

bool hnGpsMatchContext::report(int value, const QString& message)
{
    if (progress) progress(value, message);
    return !cancelled || !cancelled();
}

void hnGpsMatchResult::offerExceptionTrack(const QStringList& rows, double dProjectDmi, bool bPartial,
    const QString& qstrReason, const QString& qstrSync, const QString& qstrGps)
{
    // 每个工程保留一个有实际位移的候选；完整超差优先于部分轨迹。
    if (rows.size() < 2 || !(dProjectDmi > 0) || !qIsFinite(dProjectDmi) ||
        (!exceptionRows.isEmpty() && (bPartial || !exceptionPartial)))
    {
        return;
    }
    QRegularExpression whitespace(QStringLiteral("\\s+"));
    double dFirst = 0, dLast = 0, dFirstLon = 0, dFirstLat = 0;
    bool bMovement = false;
    for (int i = 0; i < rows.size(); i++)
    {
        const QStringList fields = rows.at(i).split(whitespace, QString::SkipEmptyParts);
        if (fields.size() < 6)
        {
            return;
        }
        bool bLon = false, bLat = false, bDmi = false;
        double dLon = fields.at(1).toDouble(&bLon), dLat = fields.at(2).toDouble(&bLat);
        double dDmi = fields.at(4).toDouble(&bDmi);
        if (!bLon || !bLat || !bDmi || !qIsFinite(dLon) || !qIsFinite(dLat) || !qIsFinite(dDmi) ||
            qAbs(dLon) > 180 || qAbs(dLat) > 90 || dDmi < 0 || dDmi > dProjectDmi + 0.001 || (i > 0 && dDmi <= dLast))
        {
            return;
        }
        if (i == 0)
        {
            dFirst = dDmi;
            dFirstLon = dLon;
            dFirstLat = dLat;
        }
        else
        {
            bMovement |= dLon != dFirstLon || dLat != dFirstLat;
        }
        dLast = dDmi;
    }
    if (!bMovement)
    {
        return;
    }
    exceptionRows = rows;
    exceptionPartial = bPartial;
    QString qstrRisk = QStringLiteral("轨迹长度偏差超过 ±5%，提交可能被退回。");
    if (bPartial)
    {
        qstrRisk = QStringLiteral("这是部分轨迹，不代表工程全程；提交可能被退回。");
    }
    exceptionNote = qstrReason + QStringLiteral("\n工程行驶里程 %1 米；轨迹覆盖累计里程 %2 至 %3 米（%4 米），共 %5 条。\n同步来源：%6；GPS 来源：%7。\n%8\n确认后将写入工程 GPS2Mile.txt，原成果先备份；旧高精度结果将停用。写入不代表预检通过。")
        .arg(dProjectDmi, 0, 'f', 2).arg(dFirst, 0, 'f', 2).arg(dLast, 0, 'f', 2).arg(dLast - dFirst, 0, 'f', 2)
        .arg(rows.size()).arg(qstrSync, qstrGps, qstrRisk);
}

bool hnGpsMatchResult::writeExceptionTrack(QString& qstrBackup, QString& qstrError) const
{
    // 仅允许失败且未取消的工程经确认写入；原成果先保存到既有备份位置。
    qstrBackup.clear();
    qstrError.clear();
    QFileInfo projectInfo(projectRoot);
    if (success || cancelled || exceptionRows.isEmpty() || !projectInfo.isDir())
    {
        qstrError = QStringLiteral("没有可写入的异常轨迹，或工程目录不存在。");
        return false;
    }
    QDir project(projectInfo.absoluteFilePath());
    QString qstrTrackName = QStringLiteral("GPS2Mile.txt");
    QString qstrNoteName = QStringLiteral("GenerateGPSMessage.txt");
    QString qstrHighName = QStringLiteral("HighGps2Mile.txt");
    QString qstrHigh = project.filePath(qstrHighName);
    hnGpsMatchBackup backup;
    if (!backup.prepareFiles(project.absolutePath(), QStringList() << qstrTrackName << qstrNoteName << qstrHighName, qstrError))
    {
        return false;
    }
    qstrBackup = backup.path();
    QString qstrAudit = QStringLiteral("用户确认使用异常 GPS 轨迹（预检未通过）。\n") + exceptionNote;
    if (!qstrBackup.isEmpty())
    {
        qstrAudit += QStringLiteral("\n原成果备份：") + qstrBackup;
    }

    // 两个文件都准备好才提交。轨迹最后发布，失败只回退先变动的说明和旧高精度成果。
    QSaveFile track(project.filePath(qstrTrackName));
    QSaveFile note(project.filePath(qstrNoteName));
    QByteArray trackBytes = (exceptionRows.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
    QByteArray noteBytes = qstrAudit.toUtf8();
    if (!track.open(QIODevice::WriteOnly) || track.write(trackBytes) != trackBytes.size() ||
        !note.open(QIODevice::WriteOnly) || note.write(noteBytes) != noteBytes.size() || !note.commit())
    {
        qstrError = QStringLiteral("无法准备 GPS 轨迹或写入异常说明，未替换原轨迹。");
        return false;
    }
    QStringList changed = QStringList() << qstrNoteName;
    if (QFile::exists(qstrHigh))
    {
        if (QFile::remove(qstrHigh))
        {
            changed << qstrHighName;
        }
        else
        {
            qstrError = QStringLiteral("无法停用旧高精度轨迹。");
        }
    }
    if (qstrError.isEmpty())
    {
        if (track.commit())
        {
            return true;
        }
        qstrError = QStringLiteral("无法替换 GPS2Mile.txt。");
    }
    QString qstrRestoreError;
    if (!backup.restoreFiles(changed, qstrRestoreError))
    {
        qstrError += QStringLiteral("\n%1\n备份：%2").arg(qstrRestoreError, qstrBackup);
    }
    return false;
}

QString hnGpsMatchResult::summary(bool includeProcess) const
{
    QStringList lines;
    // 应急结果始终单独标记，不能与正常定位结果混淆。
    if (success && emergencyUsed) lines << QStringLiteral("匹配成功（应急估算）");
    else if (emergencyPlan) lines << QStringLiteral("待确认应急恢复");
    else lines << (success ? QStringLiteral("匹配成功") : cancelled ? QStringLiteral("已取消") : QStringLiteral("匹配失败"));
    const QDir project(projectRoot);
    if ((success || emergencyPlan) && !triggerPath.isEmpty())
    {
        for (int i = 0; i < rounds.size(); ++i)
        {
            if (rounds.at(i).triggerPath != triggerPath) continue;
            lines << (success ? QStringLiteral("采用轮次：第 %1 轮") : QStringLiteral("候选轮次：第 %1 轮")).arg(i + 1);
            break;
        }
        lines << QStringLiteral("同步来源：%1（%2）").arg(triggerModule, QDir::toNativeSeparators(project.relativeFilePath(triggerPath)));
    }
    if ((success || emergencyPlan) && !gpsPath.isEmpty())
        lines << QStringLiteral("GPS 来源：%1").arg(QDir::toNativeSeparators(project.relativeFilePath(gpsPath)));
    if (success) lines << QStringLiteral("有效 GPS：%1 条；匹配记录：%2 条；桩号范围：%3 → %4 米")
        .arg(validGpsRows).arg(matchedRows).arg(firstPile, 0, 'f', 3).arg(lastPile, 0, 'f', 3);
    if (success && !lengthCheck.isEmpty()) lines << QStringLiteral("长度校验：%1").arg(lengthCheck);
    if (!warnings.isEmpty()) lines << QStringLiteral("数据提示：\n%1").arg(warnings.join(QStringLiteral("\n")));
    if (!error.isEmpty()) lines << QStringLiteral("原因：%1").arg(error);
    if (includeProcess && !rounds.isEmpty())
        lines << QStringLiteral("\n匹配过程\n%1").arg(processText());
    if (includeProcess && !outputs.isEmpty())
        lines << QStringLiteral("\n生成文件：\n%1").arg(outputs.join(QStringLiteral("\n")));
    if (!backupPath.isEmpty() && (includeProcess || !success))
        lines << QStringLiteral("原结果备份：%1").arg(backupPath);
    return lines.join(QStringLiteral("\n"));
}

QString hnGpsMatchResult::processText() const
{
    QStringList lines;
    const QDir project(projectRoot);
    for (int i = 0; i < rounds.size(); ++i)
    {
        const hnGpsMatchRound& round = rounds.at(i);
        const bool selected = (success || emergencyPlan) && round.triggerPath == triggerPath;
        const QString selectedState = success ? (emergencyUsed ? QStringLiteral("已采用（应急估算）") : QStringLiteral("已采用"))
            : QStringLiteral("待确认应急恢复");
        lines << QStringLiteral("第 %1 轮 · %2 · %3").arg(i + 1).arg(round.source,
            selected ? selectedState : round.syncError.isEmpty() ? QStringLiteral("未采用") : QStringLiteral("同步读取失败"));
        lines << QStringLiteral("  同步记录：%1").arg(QDir::toNativeSeparators(project.relativeFilePath(round.triggerPath)));
        if (!round.syncError.isEmpty()) lines << QStringLiteral("  %1").arg(round.syncError);
        for (int j = 0; j < round.attempts.size(); ++j)
        {
            const hnGpsMatchAttempt& attempt = round.attempts.at(j);
            const bool chosen = selected && attempt.gpsPath == gpsPath;
            lines << QStringLiteral("  GPS %1：%2 · %3").arg(j + 1)
                .arg(QDir::toNativeSeparators(project.relativeFilePath(attempt.gpsPath)), chosen ? selectedState :
                    attempt.hasEmergencyCandidate ? QStringLiteral("应急候选，未采用") :
                    attempt.note.isEmpty() ? QStringLiteral("未采用") : QStringLiteral("未通过"));
            if (!attempt.note.isEmpty()) lines << QStringLiteral("    %1").arg(attempt.note);
            if (chosen && success && !emergencyUsed && !lengthCheck.isEmpty())
            {
                lines << QStringLiteral("    长度校验：%1").arg(lengthCheck);
                if (!lengthScope.isEmpty()) lines << QStringLiteral("    %1").arg(lengthScope);
            }
        }
        lines << QString();
    }
    return lines.join(QStringLiteral("\n")).trimmed();
}

bool hnGpsMatchResult::inspectOutputs(const QString& root)
{
    matchedRows = 0;
    validGpsRows = 0;
    outputs.clear();
    QFile result(QDir(root).filePath(QStringLiteral("GPS2Mile.txt")));
    if (!result.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream rows(&result);
    while (!rows.atEnd())
    {
        const QStringList fields = rows.readLine().trimmed().split(QRegularExpression(QStringLiteral("\\s+")), QString::SkipEmptyParts);
        if (fields.size() < 6) return false;
        bool ok = false;
        const double pile = fields.at(5).toDouble(&ok);
        if (!ok || !qIsFinite(pile)) return false;
        if (matchedRows == 0) firstPile = pile;
        lastPile = pile;
        ++matchedRows;
    }
    if (matchedRows == 0) return false;
    QFile gps(QDir(root).filePath(QStringLiteral("GPSInfo.txt")));
    if (!gps.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream source(&gps);
    int previous = -1, offset = 0;
    while (!source.atEnd())
    {
        const QString timeText = source.readLine().trimmed().section(QRegularExpression(QStringLiteral("\\s+")), 0, 0);
        const QTime time = QTime::fromString(timeText, QStringLiteral("HHmmsszzz"));
        if (!time.isValid()) continue;
        int now = time.msecsSinceStartOfDay() + offset;
        if (previous >= 0 && now < previous - 43200000) { offset += 86400000; now += 86400000; }
        if (previous >= 0 && now - previous > 5000)
            warnings << QStringLiteral("GPS 缺测 %1 秒（%2～%3），地图在该区间断开显示。")
                .arg((now - previous) / 1000.0, 0, 'f', 1)
                .arg(QTime::fromMSecsSinceStartOfDay(previous % 86400000).toString(QStringLiteral("HH:mm:ss")), time.toString(QStringLiteral("HH:mm:ss")));
        previous = now;
        ++validGpsRows;
    }
    outputs << QDir(root).filePath(QStringLiteral("GPSTime2Dmi.txt"))
        << QDir(root).filePath(QStringLiteral("GPSInfo.txt")) << result.fileName();
    return true;
}

bool hnGpsMatchBackup::prepare(const QString& root, QString& error)
{
    // 正常匹配事务沿用全套派生文件备份。
    return prepareFiles(root, QStringList() << QStringLiteral("GPSTime2Dmi.txt") << QStringLiteral("GPSInfo.txt")
        << QStringLiteral("GPS2Mile.txt") << QStringLiteral("HighGps2Mile.txt") << QStringLiteral("GenerateGPSMessage.txt"), error);
}

bool hnGpsMatchBackup::prepareFiles(const QString& root, const QStringList& names, QString& error)
{
    // 异常写入只备份请求的文件，路径和备份策略与正常匹配相同。
    m_root = root;
    m_backupPath.clear();
    m_existed.clear();
    for (const QString& name : names) m_existed.insert(name, QFile::exists(QDir(root).filePath(name)));
    if (!m_existed.values().contains(true)) return true;
    m_backupPath = QDir(root).filePath(QStringLiteral("GPS匹配备份/%1_%2")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz")), QUuid::createUuid().toString().mid(1, 8)));
    if (!QDir().mkpath(m_backupPath)) { error = QStringLiteral("无法创建原结果备份目录：%1").arg(m_backupPath); return false; }
    for (auto it = m_existed.constBegin(); it != m_existed.constEnd(); ++it)
    {
        if (it.value() && !QFile::copy(QDir(root).filePath(it.key()), QDir(m_backupPath).filePath(it.key())))
        { error = QStringLiteral("无法备份 %1，本工程未开始匹配。").arg(it.key()); return false; }
    }
    return true;
}

bool hnGpsMatchBackup::restore(QString& error)
{
    // 正常事务恢复整套成果，异常写入可只回退已经改动的文件。
    return restoreFiles(m_existed.keys(), error);
}

bool hnGpsMatchBackup::restoreFiles(const QStringList& names, QString& error)
{
    QStringList failed;
    for (const QString& qstrName : names)
    {
        const QString destination = QDir(m_root).filePath(qstrName);
        if (!m_existed.value(qstrName))
        {
            if (QFile::exists(destination) && !QFile::remove(destination)) failed << destination;
            continue;
        }
        // 以原子方式恢复备份，避免写坏仍能读取的工程成果。
        QFile original(QDir(m_backupPath).filePath(qstrName));
        QSaveFile output(destination);
        if (!original.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly)) { failed << destination; continue; }
        bool copied = true;
        while (!original.atEnd())
        {
            const QByteArray block = original.read(1024 * 1024);
            if (block.isEmpty() || output.write(block) != block.size()) { copied = false; break; }
        }
        if (!copied || !output.commit()) failed << destination;
    }
    if (!failed.isEmpty()) { error = QStringLiteral("原结果恢复失败，请从备份目录恢复：\n%1").arg(failed.join(QStringLiteral("\n"))); return false; }
    return true;
}

hnGpsMatchingDialog::hnGpsMatchingDialog(const QVector<hnPro::hnProject*>& projects, int equipment,
    const Runner& runner, QWidget* parent)
    : QDialog(parent), m_projects(projects), m_results(projects.size()), m_runner(runner),
      m_equipment(new QComboBox(this)), m_table(new QTableWidget(projects.size(), 6, this)),
      m_details(new QPlainTextEdit(this)), m_showProcess(new QCheckBox(QStringLiteral("显示匹配过程"), this)), m_status(new QLabel(this)), m_progress(new QProgressBar(this)),
      m_start(new QPushButton(QStringLiteral("开始匹配"), this)), m_close(new QPushButton(QStringLiteral("关闭"), this)),
      m_pExceptionExport(new QPushButton(QStringLiteral("写入异常轨迹"), this))
{
    setWindowTitle(QStringLiteral("GPS 桩号匹配"));
    setFont(QFont(QStringLiteral("Microsoft YaHei"), 10));
    setMinimumSize(860, 620);
    resize(1120, 780);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setStyleSheet(QStringLiteral("QDialog{background:#f5f7fa;} QTableWidget,QPlainTextEdit{background:white;border:1px solid #dce2ea;} QPushButton{padding:7px 18px;} QProgressBar{border:1px solid #dce2ea;border-radius:4px;background:white;text-align:center;min-height:22px;} QProgressBar::chunk{background:#2878c8;}"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    QLabel* title = new QLabel(QStringLiteral("GPS 桩号匹配"), this);
    title->setStyleSheet(QStringLiteral("font-size:20px;font-weight:600;color:#203955;"));
    layout->addWidget(title);
    QHBoxLayout* options = new QHBoxLayout;
    options->addWidget(new QLabel(QStringLiteral("采集设备"), this));
    m_equipment->addItem(QStringLiteral("二三维一体化设备"), 1);
    m_equipment->addItem(QStringLiteral("模块化设备"), 0);
    m_equipment->setCurrentIndex(equipment == 1 ? 0 : 1);
    m_equipment->setMinimumWidth(240);
    options->addWidget(m_equipment);
    options->addStretch();
    options->addWidget(new QLabel(QStringLiteral("共 %1 个可匹配工程").arg(projects.size()), this));
    layout->addLayout(options);
    m_table->setHorizontalHeaderLabels(QStringList() << QStringLiteral("工程（勾选匹配）") << QStringLiteral("状态")
        << QStringLiteral("同步来源") << QStringLiteral("GPS 来源") << QStringLiteral("结果条数") << QStringLiteral("桩号范围（米）"));
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setStretchLastSection(false);
    for (int i = 0; i < projects.size(); ++i)
    {
        for (int column = 0; column < 6; ++column) m_table->setItem(i, column, new QTableWidgetItem);
        m_table->item(i, 0)->setText(projects[i]->get2DProName());
        m_table->item(i, 0)->setToolTip(projects[i]->get2DProPath());
        m_table->item(i, 0)->setCheckState(Qt::Checked);
        m_table->item(i, 1)->setText(QStringLiteral("待匹配"));
    }
    m_details->setReadOnly(true);
    m_details->setPlaceholderText(QStringLiteral("选中工程查看输入文件、生成结果和处理记录。"));
    QSplitter* splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(m_table);
    QWidget* resultPanel = new QWidget(this);
    QVBoxLayout* resultLayout = new QVBoxLayout(resultPanel);
    resultLayout->setContentsMargins(0, 0, 0, 0);
    resultLayout->addWidget(m_showProcess);
    resultLayout->addWidget(m_details, 1);
    m_showProcess->setEnabled(false);
    splitter->addWidget(resultPanel);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    layout->addWidget(splitter, 1);
    m_status->setWordWrap(true);
    m_status->setText(QStringLiteral("准备就绪。勾选需要匹配的工程，点击“开始匹配”。"));
    layout->addWidget(m_status);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    layout->addWidget(m_progress);
    QPushButton* open = new QPushButton(QStringLiteral("打开工程目录"), this);
    QPushButton* copy = new QPushButton(QStringLiteral("复制结果"), this);
    QHBoxLayout* buttons = new QHBoxLayout;
    // 只为当前选中的失败工程提供另存，正常成果仍沿用原入口。
    m_pExceptionExport->setEnabled(false);
    buttons->addWidget(open); buttons->addWidget(copy); buttons->addWidget(m_pExceptionExport); buttons->addStretch();
    buttons->addWidget(m_start); buttons->addWidget(m_close);
    m_start->setStyleSheet(QStringLiteral("background:#2878c8;color:white;border:0;border-radius:4px;"));
    layout->addLayout(buttons);
    connect(m_start, &QPushButton::clicked, this, &hnGpsMatchingDialog::startMatching);
    connect(m_close, &QPushButton::clicked, this, &hnGpsMatchingDialog::closeOrCancel);
    connect(open, &QPushButton::clicked, this, &hnGpsMatchingDialog::openProjectDirectory);
    connect(copy, &QPushButton::clicked, this, &hnGpsMatchingDialog::copyResults);
    connect(m_pExceptionExport, &QPushButton::clicked, this, &hnGpsMatchingDialog::exportExceptionTrack);
    connect(m_showProcess, &QCheckBox::toggled, this, &hnGpsMatchingDialog::showDetails);
    // 仅切换工程时恢复默认展开状态，手动收起不受详情刷新影响。
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &hnGpsMatchingDialog::resetDetails);
    if (!projects.isEmpty()) m_table->selectRow(0);
    ensurePolished();
}

void hnGpsMatchingDialog::resetDetails()
{
    // 失败时直接展示逐轮原因；成功、取消和没有尝试记录的工程只显示摘要。
    int nRow = m_table->currentRow();
    bool bExpand = false;
    if (!m_busy && nRow >= 0 && nRow < m_results.size())
    {
        const hnGpsMatchResult& result = m_results.at(nRow);
        bExpand = !result.success && !result.cancelled && !result.emergencyPlan && !result.rounds.isEmpty();
    }

    // 状态改变会触发 toggled，状态相同时需主动刷新当前工程。
    if (m_showProcess->isChecked() == bExpand)
    {
        showDetails();
        return;
    }
    m_showProcess->setChecked(bExpand);
}

void hnGpsMatchingDialog::showDetails()
{
    const int row = m_table->currentRow();
    // 批次运行中或没有有效异常候选时，不启用另存。
    m_pExceptionExport->setEnabled(!m_busy && row >= 0 && row < m_results.size() &&
        !m_results[row].success && !m_results[row].cancelled && !m_results[row].exceptionRows.isEmpty());
    if (row < 0 || row >= m_projects.size())
    {
        m_showProcess->setEnabled(false);
        m_details->clear();
        return;
    }
    m_showProcess->setEnabled(!m_busy && !m_results[row].rounds.isEmpty());
    if (m_results[row].success || m_results[row].cancelled || !m_results[row].error.isEmpty())
        m_details->setPlainText(m_results[row].summary(m_showProcess->isChecked()));
    else
    {
        const QString root = m_projects[row]->get2DProPath();
        QStringList files;
        const QStringList candidates = QStringList() << QStringLiteral("RoadImg/SYN/trigger.txt") << QStringLiteral("StreetImg/SYN/trigger.txt")
            << QStringLiteral("GPSModel/gps.txt") << QStringLiteral("gps.dat") << QStringLiteral("RoadImg/SYN/gps.txt")
            << QStringLiteral("StreetImg/SYN/gps.txt") << QStringLiteral("IRIMTD/SYN0/gps.txt") << QStringLiteral("IRIMTD/SYN1/gps.txt")
            << QStringLiteral("camera0/gps.txt") << QStringLiteral("camera1/gps.txt");
        for (const QString& relative : candidates)
        {
            const QString path = QDir(root).filePath(relative);
            files << QStringLiteral("%1  %2").arg(QFile::exists(path) ? QStringLiteral("存在") : QStringLiteral("缺失"), path);
        }
        m_details->setPlainText(QStringLiteral("工程：%1\n目录：%2\n\n输入文件检查（实际采用来源以匹配结果为准）：\n%3")
            .arg(m_projects[row]->get2DProName(), root, files.join(QStringLiteral("\n"))));
    }
}

void hnGpsMatchingDialog::startMatching()
{
    if (m_busy) return;
    QVector<int> selected;
    for (int i = 0; i < m_projects.size(); ++i)
        if (m_table->item(i, 0)->checkState() == Qt::Checked) selected.append(i);
    if (selected.isEmpty()) { m_status->setText(QStringLiteral("请至少勾选一个工程。")); return; }
    m_busy = true; m_cancelled = false; m_completed = 0; m_total = selected.size();
    m_pExceptionExport->setEnabled(false);
    m_equipment->setEnabled(false); m_start->setEnabled(false); m_table->setEnabled(false);
    m_showProcess->setChecked(false);
    m_showProcess->setEnabled(false);
    m_close->setText(QStringLiteral("取消匹配"));
    const int equipment = m_equipment->currentData().toInt();
    int succeeded = 0, failed = 0;
    for (int row : selected)
    {
        m_results[row] = hnGpsMatchResult();
        m_table->item(row, 1)->setText(QStringLiteral("排队中"));
        m_table->item(row, 1)->setForeground(QColor(80, 90, 105));
        for (int column = 2; column < 6; ++column) m_table->item(row, column)->setText(QString());
    }
    for (int row : selected)
    {
        if (m_cancelled) break;
        m_results[row] = hnGpsMatchResult();
        m_table->selectRow(row);
        m_table->item(row, 1)->setText(QStringLiteral("匹配中"));
        m_details->clear();
        m_lastStage.clear();
        hnGpsMatchContext context;
        context.progress = [this](int value, const QString& message) { updateProgress(value, message); };
        context.cancelled = [this]() { return m_cancelled; };
        try
        {
            m_results[row] = m_runner(m_projects[row], equipment, &context);
        }
        catch (const std::exception& exception)
        {
            m_results[row].error = QStringLiteral("匹配任务异常：%1").arg(QString::fromLocal8Bit(exception.what()));
        }
        catch (...)
        {
            m_results[row].error = QStringLiteral("匹配任务发生未知异常。");
        }
        const hnGpsMatchResult& result = m_results[row];
        refreshResult(row);
        showDetails();
        if (result.success) ++succeeded; else if (!result.cancelled) ++failed;
        ++m_completed;
    }
    for (int i = m_completed; i < selected.size(); ++i)
    {
        const int row = selected.at(i);
        m_table->item(row, 1)->setText(QStringLiteral("未执行"));
        m_results[row].cancelled = true;
        m_results[row].error = QStringLiteral("批量任务已取消，本工程未执行，原结果未修改。");
    }
    // 普通匹配全部完成后集中确认一次；默认否，授权只对当前批次候选有效。
    QVector<int> pending;
    QStringList projectNames;
    for (int row : selected)
    {
        if (m_results[row].emergencyPlan)
        {
            pending.append(row);
            if (projectNames.size() < 8) projectNames << m_projects[row]->get2DProName();
        }
    }
    if (pending.size() > 8) projectNames << QStringLiteral("另 %1 个工程，见结果列表。").arg(pending.size() - 8);
    bool approved = false;
    if (!pending.isEmpty() && !m_cancelled)
    {
        approved = QMessageBox::warning(this, QStringLiteral("确认应急恢复"),
            QStringLiteral("本批次 %1 个工程的同步时间与 GPS 时间不重合。\n%2\n\n是否对以上工程执行应急估算恢复？\n这是应急方案，定位存在估算误差。完成后请核对图像与轨迹，并联系售后检查设备授时模块。\n原始 trigger 和 GPS 文件不修改。")
                .arg(pending.size()).arg(projectNames.join(QStringLiteral("\n"))),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    }
    for (int row : pending)
    {
        if (!approved || m_cancelled)
        {
            m_results[row].error = QStringLiteral("未执行应急恢复，原匹配结果保持不变。");
            m_results[row].emergencyPlan.clear();
            refreshResult(row);
            showDetails();
            continue;
        }
        hnGpsMatchContext context;
        context.emergencyApproved = true;
        context.approvedPlan = m_results[row].emergencyPlan;
        context.progress = [this](int value, const QString& message) { updateProgress(value, message); };
        context.cancelled = [this]() { return m_cancelled; };
        try
        {
            hnGpsMatchResult recovered = m_runner(m_projects[row], equipment, &context);
            // 保留常规尝试的轮次；应急成功时在原候选轮标记实际采用的结果。
            recovered.rounds = m_results[row].rounds;
            // 应急确认后若仍失败，保留原来可手动另存的常规候选。
            if (!recovered.success && recovered.exceptionRows.isEmpty())
            {
                recovered.exceptionRows = m_results[row].exceptionRows;
                recovered.exceptionPartial = m_results[row].exceptionPartial;
                recovered.exceptionNote = m_results[row].exceptionNote;
            }
            m_results[row] = recovered;
        }
        catch (...)
        {
            m_results[row].success = false;
            m_results[row].error = QStringLiteral("应急匹配异常，请检查备份并联系售后。");
            m_results[row].emergencyPlan.clear();
        }
        refreshResult(row);
        showDetails();
    }
    // 第二阶段后重新汇总，避免候选仍计入原来的失败数量。
    succeeded = 0; failed = 0;
    for (int row : selected)
    {
        if (m_results[row].success) succeeded++;
        else if (!m_results[row].cancelled) failed++;
    }
    m_busy = false;
    m_equipment->setEnabled(true); m_start->setEnabled(true); m_table->setEnabled(true);
    m_close->setText(QStringLiteral("关闭"));
    m_status->setText(QStringLiteral("%1：成功 %2，失败 %3，取消 / 未执行 %4。选中工程可查看详细结果。")
        .arg(m_cancelled ? QStringLiteral("任务已取消") : QStringLiteral("匹配结束")).arg(succeeded).arg(failed).arg(m_total - succeeded - failed));
    m_progress->setValue(m_cancelled ? m_completed * 100 / m_total : 100);
    // 单工程结束时选中行没有变化，也要应用失败展开规则。
    resetDetails();
}

// 统一刷新两阶段结果，客户可在同一列表查看正常/应急状态和备份。
void hnGpsMatchingDialog::refreshResult(int row)
{
    const hnGpsMatchResult& result = m_results[row];
    QString status = QStringLiteral("失败");
    if (result.success) status = result.emergencyUsed ? QStringLiteral("成功（应急估算）") :
        result.warnings.isEmpty() ? QStringLiteral("成功") : QStringLiteral("成功（有提示）");
    else if (result.emergencyPlan) status = QStringLiteral("待确认应急恢复");
    else if (result.cancelled) status = QStringLiteral("已取消");
    m_table->item(row, 1)->setText(status);
    m_table->item(row, 1)->setForeground(result.emergencyPlan || (result.success && (result.emergencyUsed || !result.warnings.isEmpty()))
        ? QColor(148, 88, 17) : result.success ? QColor(31, 121, 75) : QColor(180, 65, 50));
    m_table->item(row, 2)->setText(result.triggerModule); m_table->item(row, 2)->setToolTip(result.triggerPath);
    m_table->item(row, 3)->setText(result.gpsModule); m_table->item(row, 3)->setToolTip(result.gpsPath);
    m_table->item(row, 4)->setText(result.success ? QString::number(result.matchedRows) : QStringLiteral("—"));
    m_table->item(row, 5)->setText(result.success ? QStringLiteral("%1 → %2").arg(result.firstPile, 0, 'f', 1).arg(result.lastPile, 0, 'f', 1) : QStringLiteral("—"));
}

void hnGpsMatchingDialog::updateProgress(int value, const QString& message)
{
    m_progress->setValue((m_completed * 100 + qBound(0, value, 100)) / qMax(1, m_total));
    m_status->setText(QStringLiteral("工程 %1 / %2：%3").arg(m_completed + 1).arg(m_total).arg(message));
    if (message != m_lastStage)
    {
        m_details->appendPlainText(message);
        m_lastStage = message;
    }
    QApplication::processEvents();
}

void hnGpsMatchingDialog::closeOrCancel()
{
    if (m_busy) { m_cancelled = true; m_status->setText(QStringLiteral("正在取消并恢复本工程原有结果，请稍候……")); }
    else accept();
}
void hnGpsMatchingDialog::reject() { if (m_busy) closeOrCancel(); else QDialog::reject(); }
void hnGpsMatchingDialog::closeEvent(QCloseEvent* event)
{
    if (m_busy) { closeOrCancel(); event->ignore(); } else QDialog::closeEvent(event);
}
void hnGpsMatchingDialog::openProjectDirectory()
{
    const int row = m_table->currentRow();
    if (row >= 0) QDesktopServices::openUrl(QUrl::fromLocalFile(m_projects[row]->get2DProPath()));
}
void hnGpsMatchingDialog::exportExceptionTrack()
{
    // 先说明缺口、提交和替换风险，默认取消；确认后写入当前工程。
    int nRow = m_table->currentRow();
    if (m_busy || nRow < 0 || nRow >= m_results.size())
    {
        return;
    }
    hnGpsMatchResult& result = m_results[nRow];
    if (result.success || result.cancelled || result.exceptionRows.isEmpty())
    {
        return;
    }
    // 弹窗只说问题和风险，完整诊断保留在写入说明中。
    QString qstrProblem = QStringLiteral("GPS 轨迹长度和工程里程差得太多。");
    if (result.exceptionPartial)
    {
        qstrProblem = QStringLiteral("GPS 轨迹不完整。");
    }
    QDialog confirm(this);
    confirm.setWindowTitle(QStringLiteral("确认写入异常轨迹"));
    confirm.resize(420, 151);
    QVBoxLayout* pLayout = new QVBoxLayout(&confirm);
    QLabel* pNote = new QLabel(qstrProblem + QStringLiteral("\n\n继续会替换工程里的 GPS 轨迹。\n提交可能被退回，相关后果由您自行承担。"), &confirm);
    pNote->setWordWrap(true);
    pNote->setTextFormat(Qt::PlainText);
    pLayout->addWidget(pNote);
    QHBoxLayout* pActions = new QHBoxLayout;
    QPushButton* pCancel = new QPushButton(QStringLiteral("取消"), &confirm);
    QPushButton* pAccept = new QPushButton(QStringLiteral("确认写入"), &confirm);
    pAccept->setAutoDefault(false);
    pCancel->setDefault(true);
    pActions->addStretch();
    pActions->addWidget(pCancel);
    pActions->addWidget(pAccept);
    pLayout->addLayout(pActions);
    connect(pCancel, &QPushButton::clicked, &confirm, &QDialog::reject);
    connect(pAccept, &QPushButton::clicked, &confirm, &QDialog::accept);
    pCancel->setFocus();
    if (confirm.exec() != QDialog::Accepted)
    {
        return;
    }
    QString qstrBackup, qstrError;
    if (result.writeExceptionTrack(qstrBackup, qstrError))
    {
        // 保留失败状态，但让依赖缓存的报表立即读取工程中的新轨迹。
        result.exceptionRows.clear();
        result.warnings << QStringLiteral("用户已确认写入 GPS2Mile.txt，预检仍未通过。");
        if (!qstrBackup.isEmpty())
        {
            result.backupPath = qstrBackup;
        }
        m_projects.at(nRow)->get2DProject()->initGpsInfos();
        showDetails();
        QString qstrMessage = QStringLiteral("已写入工程 GPS2Mile.txt，并在 GenerateGPSMessage.txt 中记录异常。");
        if (!qstrBackup.isEmpty())
        {
            qstrMessage += QStringLiteral("\n原成果备份：") + qstrBackup;
        }
        m_status->setText(qstrMessage);
    }
    else
    {
        QMessageBox::warning(this, QStringLiteral("GPS 轨迹写入"), qstrError);
    }
}

void hnGpsMatchingDialog::copyResults()
{
    QStringList results;
    for (int i = 0; i < m_results.size(); ++i)
        if (m_results[i].success || m_results[i].cancelled || !m_results[i].error.isEmpty())
            results << QStringLiteral("工程：%1\n%2").arg(m_projects[i]->get2DProName(), m_results[i].summary());
    QApplication::clipboard()->setText(results.isEmpty() ? m_details->toPlainText() : results.join(QStringLiteral("\n\n--------------------------------\n\n")));
}
