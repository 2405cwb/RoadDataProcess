#include "hnDBManagerDlg.h"
#include "hnProgressStyle.h"
#include "..\hnApplication\hnDataManager.h"
#include "..\hnDataTable\hnDBSqlite.h"
#include <algorithm>
using namespace hnApp;

hnDBManagerDlg::hnDBManagerDlg(QWidget* parent)
    : QDialog(parent), m_busy(false), m_refreshing(false)
{
    m_ui.setupUi(this);
    // 下拉列表按库名选择，编辑框显示可复制的完整路径，不允许手工改成外部库。
    const QList<QComboBox*> selectors = QList<QComboBox*>() << m_ui.sourceDb << m_ui.targetDb;
    for (QComboBox* selector : selectors)
    {
        selector->setEditable(true); selector->lineEdit()->setReadOnly(true);
        selector->setMinimumContentsLength(16);
        selector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    }
    QAction* copy = new QAction(QStringLiteral("复制所选库完整路径"), m_ui.databases);
    m_ui.databases->addAction(copy); m_ui.databases->setContextMenuPolicy(Qt::ActionsContextMenu);
    connect(copy, &QAction::triggered, this, &hnDBManagerDlg::copySelectedDatabase);
    setWindowTitle(QStringLiteral("数据库管理"));
    setStyleSheet(hnProgressStyle::taskDialogStyleSheet());
    setMinimumSize(720, 420); resize(940, 630);
    m_ui.databases->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    m_ui.tabs->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    m_ui.tabs->setMinimumHeight(140);
    m_ui.result->setMinimumHeight(54); m_ui.result->setMaximumHeight(86);
    m_ui.databases->verticalHeader()->hide();
    m_ui.databases->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_ui.databases->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_ui.result->setPlaceholderText(QStringLiteral("操作结果将在这里显示。设置指定库后，需要重新打开工程。"));
    m_ui.footerLayout->setStretch(0, 1);
    connect(m_ui.tabs, SIGNAL(currentChanged(int)), this, SLOT(updateAction()));
    connect(m_ui.sourceDb, SIGNAL(currentIndexChanged(int)), this, SLOT(updateAction()));
    connect(m_ui.targetDb, SIGNAL(currentIndexChanged(int)), this, SLOT(updateAction()));
    connect(m_ui.newName, &QLineEdit::textChanged, this, &hnDBManagerDlg::updateAction);
    connect(m_ui.databases, &QTableWidget::itemSelectionChanged, this, &hnDBManagerDlg::updateAction);
    connect(m_ui.action, &QPushButton::clicked, this, &hnDBManagerDlg::runAction);
    connect(m_ui.close, &QPushButton::clicked, this, &hnDBManagerDlg::reject);
}

void hnDBManagerDlg::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (!m_busy) refreshProject();
    const QRect available = QApplication::desktop()->availableGeometry(this);
    resize(size().boundedTo(QSize(qMax(minimumWidth(), available.width() - 32), qMax(minimumHeight(), available.height() - 56))));
    move(qBound(available.left(), x(), qMax(available.left(), available.right() - width() - 16)),
        qBound(available.top(), y(), qMax(available.top(), available.bottom() - height() - 40)));
}

void hnDBManagerDlg::setPath(QLineEdit* edit, const QString& path)
{
    edit->setText(QDir::toNativeSeparators(path)); edit->setToolTip(edit->text()); edit->setCursorPosition(0);
}

void hnDBManagerDlg::refreshProject()
{
    m_directory.clear(); m_current.clear();
    hnDataManager* manager = hnDataManager::getDataManager();
    if (manager->isHasProject() && manager->getCurrentProject() && manager->getCurrentProject()->getCurDB())
    {
        auto project = manager->getCurrentProject();
        m_directory = m_operations.normalizedPath(project->getDbResultDirPath());
        // 当前库取实际打开连接，不能取尚未生效的 dbSetting.txt。
        m_current = m_operations.normalizedPath(QString::fromLocal8Bit(project->getCurDB()->getDBPath()));
        setPath(m_ui.projectPath, m_directory);
        setPath(m_ui.currentPath, m_current);
        setPath(m_ui.mergeSource, m_current);
    }
    else
    {
        setPath(m_ui.projectPath, QString()); setPath(m_ui.currentPath, QString()); setPath(m_ui.mergeSource, QString());
    }
    refreshDatabases();
}

void hnDBManagerDlg::refreshDatabases()
{
    m_refreshing = true;
    const QString previousSource = m_ui.sourceDb->currentData().toString();
    const QString previousTarget = m_ui.targetDb->currentData().toString();
    const QString previousSelection = selectedDatabase();
    m_ui.databases->setRowCount(0); m_ui.sourceDb->clear(); m_ui.targetDb->clear();
    if (!m_directory.isEmpty())
    {
        const QString next = m_operations.nextDatabase(m_directory); setPath(m_ui.nextPath, next);
        const QFileInfoList files = QDir(m_directory).entryInfoList(QStringList() << "*.db", QDir::Files, QDir::Name);
        for (const QFileInfo& file : files)
        {
            // 临时快照不出现在成果库选择中；当前库即使名称特殊也保留。
            if (!file.fileName().contains(QStringLiteral("成果")) && !m_operations.samePath(file.filePath(), m_current)) continue;
            const QString path = m_operations.normalizedPath(file.filePath());
            const int row = m_ui.databases->rowCount(); m_ui.databases->insertRow(row);
            QStringList state;
            if (m_operations.samePath(path, m_current)) state << QStringLiteral("当前使用");
            if (m_operations.samePath(path, next)) state << QStringLiteral("下次打开");
            const QStringList texts = QStringList() << file.fileName() << state.join(QStringLiteral(" / "))
                << QStringLiteral("%1 MB").arg(file.size() / 1048576.0, 0, 'f', 2) << file.lastModified().toString("yyyy-MM-dd HH:mm:ss");
            for (int col = 0; col < 4; ++col)
            {
                QTableWidgetItem* item = new QTableWidgetItem(texts[col]); item->setToolTip(path); m_ui.databases->setItem(row, col, item);
            }
            m_ui.databases->item(row, 0)->setData(Qt::UserRole, path);
            m_ui.sourceDb->addItem(file.fileName(), path);
            if (!m_operations.samePath(path, m_current)) m_ui.targetDb->addItem(file.fileName(), path);
            if (m_operations.samePath(path, previousSelection.isEmpty() ? next : previousSelection)) m_ui.databases->selectRow(row);
        }
        int source = m_ui.sourceDb->findData(previousSource.isEmpty() ? m_current : previousSource);
        m_ui.sourceDb->setCurrentIndex(source < 0 ? m_ui.sourceDb->findData(m_current) : source);
        const int target = m_ui.targetDb->findData(previousTarget); if (target >= 0) m_ui.targetDb->setCurrentIndex(target);
        if (m_ui.databases->currentRow() < 0 && m_ui.databases->rowCount()) m_ui.databases->selectRow(0);
    }
    else setPath(m_ui.nextPath, QString());
    m_refreshing = false; updateAction();
}

QString hnDBManagerDlg::selectedDatabase() const
{
    const int row = m_ui.databases->currentRow();
    return row < 0 || !m_ui.databases->item(row, 0) ? QString() : m_ui.databases->item(row, 0)->data(Qt::UserRole).toString();
}

void hnDBManagerDlg::copySelectedDatabase()
{
    QApplication::clipboard()->setText(selectedDatabase());
}

void hnDBManagerDlg::updateAction()
{
    if (m_refreshing || m_busy) return;
    const int page = m_ui.tabs->currentIndex();
    const QString source = m_ui.sourceDb->currentData().toString();
    const QString target = m_ui.targetDb->currentData().toString();
    m_ui.sourceDb->setToolTip(source); m_ui.targetDb->setToolTip(target);
    m_ui.sourceDb->setEditText(QDir::toNativeSeparators(source));
    m_ui.targetDb->setEditText(QDir::toNativeSeparators(target));
    const QString name = m_ui.newName->text().trimmed();
    const bool validName = !name.isEmpty() && name.contains(QStringLiteral("成果"))
        && QFileInfo(name).fileName() == name && name.endsWith(".db", Qt::CaseInsensitive)
        && !name.contains(QRegExp("[<>:\"/\\\\|?*]")) && !name.endsWith(' ') && !name.endsWith('.');
    const QString destination = validName && !m_directory.isEmpty() ? QDir(m_directory).filePath(name) : QString();
    setPath(m_ui.destinationPath, destination);
    m_ui.mergeArrow->setText(QStringLiteral("%1 → %2").arg(QFileInfo(m_current).fileName()).arg(QFileInfo(target).fileName()));
    m_ui.mergeArrow->setToolTip(m_current + " → " + target);
    const QStringList actions = QStringList() << QStringLiteral("设为下次打开的成果库") << QStringLiteral("新建空白成果库") << QStringLiteral("合并病害到目标库");
    m_ui.action->setText(actions[page]);
    bool enabled = !m_current.isEmpty();
    if (page == 0) enabled = enabled && !selectedDatabase().isEmpty();
    else if (page == 1) enabled = enabled && validName && !source.isEmpty()
        && !m_operations.samePath(source, destination) && !m_operations.samePath(m_current, destination);
    else enabled = enabled && !target.isEmpty() && !m_operations.samePath(m_current, target);
    m_ui.action->setEnabled(enabled);
    m_ui.status->setText(m_current.isEmpty() ? QStringLiteral("请先打开工程") : page == 1 && !enabled
        ? QStringLiteral("请输入含“成果”的 .db 名称，目标不能是当前库或来源库") : QStringLiteral("指定库需重新打开工程后生效"));
}

void hnDBManagerDlg::setBusy(bool busy, const QString& stage)
{
    m_busy = busy; m_ui.tabs->setEnabled(!busy); m_ui.action->setEnabled(!busy); m_ui.close->setEnabled(!busy);
    if (busy)
    {
        m_ui.status->setText(stage); QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    else updateAction();
}

void hnDBManagerDlg::updateStage(const QString& stage)
{
    m_ui.status->setText(stage);
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

void hnDBManagerDlg::setResult(const QString& result, bool success)
{
    m_ui.result->setPlainText(result); m_ui.status->setText(success ? QStringLiteral("操作完成") : QStringLiteral("操作未完成，请查看原因"));
}

void hnDBManagerDlg::runAction()
{
    if (m_busy || !m_ui.action->isEnabled()) return;
    if (m_ui.tabs->currentIndex() == 0) selectDatabase();
    else if (m_ui.tabs->currentIndex() == 1) createDatabase();
    else mergeDatabase();
}

void hnDBManagerDlg::selectDatabase()
{
    const QString path = selectedDatabase(); QString error;
    auto project = hnDataManager::getDataManager()->getCurrentProject();
    setBusy(true, QStringLiteral("正在检查成果库并写入下次打开配置"));
    const bool ok = m_operations.validate(path, project->getCurDB()->getDiseaseTable()->GetAllDiseaseTableNames(), false, error)
        && m_operations.setNextDatabase(m_directory, path, error);
    setBusy(false); if (ok) refreshDatabases();
    setResult(ok ? QStringLiteral("已指定下次打开的成果库：%1\n重新打开工程后生效。当前使用库：%2").arg(path).arg(m_current) : error, ok);
}

void hnDBManagerDlg::createDatabase()
{
    const QString source = m_ui.sourceDb->currentData().toString();
    const QString target = QDir(m_directory).filePath(m_ui.newName->text().trimmed());
    if (m_operations.samePath(source, target) || m_operations.samePath(m_current, target))
    {
        setResult(QStringLiteral("目标不能是来源库或当前使用库"), false); return;
    }
    if (QFileInfo::exists(target) && QMessageBox::question(this, QStringLiteral("覆盖已有成果库"),
        QStringLiteral("目标：%1\n将保留带时间戳的备份，再用空白成果库替换目标。\n是否继续？").arg(target),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    auto project = hnDataManager::getDataManager()->getCurrentProject();
    QString backup, error;
    setBusy(true, QStringLiteral("正在生成一致性快照、清空并验证新库，随后发布"));
    bool ok = m_operations.createBlank(source, target, project->getCurDB()->getDiseaseTable()->GetAllDiseaseTableNames(), backup, error,
        std::bind(&hnDBManagerDlg::updateStage, this, std::placeholders::_1));
    QString result;
    if (ok)
    {
        result = QStringLiteral("空白成果库已创建：%1\n保留工程信息，已清空新库病害。").arg(target);
        if (!backup.isEmpty()) result += QStringLiteral("\n原目标备份：%1").arg(backup);
        if (m_ui.createNext->isChecked())
        {
            if (m_operations.setNextDatabase(m_directory, target, error)) result += QStringLiteral("\n已设为下次打开的成果库，重新打开工程后生效。");
            else { result += QStringLiteral("\n新库创建成功，但配置未更新：%1").arg(error); ok = false; }
        }
        refreshDatabases();
    }
    else
    {
        result = error;
        if (!backup.isEmpty()) result += QStringLiteral("\n原目标保持不变；备份：%1").arg(backup);
    }
    setBusy(false); setResult(result, ok);
}

void hnDBManagerDlg::mergeDatabase()
{
    const QString target = m_ui.targetDb->currentData().toString(); QString error;
    if (m_operations.samePath(m_current, target)) { setResult(QStringLiteral("不允许合并同一个成果库"), false); return; }
    auto project = hnDataManager::getDataManager()->getCurrentProject();
    const auto tables = project->getCurDB()->getDiseaseTable()->GetAllDiseaseTableNames();
    setBusy(true, QStringLiteral("正在检查成果库并读取待合并病害"));
    bool ok = m_operations.validate(m_current, tables, false, error) && m_operations.validate(target, tables, true, error);
    int added = 0, skipped = 0;
    if (ok)
    {
        try
        {
            const QByteArray filename = target.toLocal8Bit(); hnDBSqlite database(filename.constData());
            ok = database.connectDB(tables);
            QVector<hnCommon::hnRoadDiseaseInfo> incoming, existing;
            if (ok) ok = project->getCurDB()->getDiseaseTable()->readAllDiseases_Service(project->getCurProSetInfo(), incoming, project->getCurrentMarkVector());
            if (ok) ok = database.getDiseaseTable()->readAllDiseases_Service(project->getCurProSetInfo(), existing, project->getCurrentMarkVector());
            if (!ok) error = QStringLiteral("成果库打开或病害读取失败，未执行合并");
            else
            {
                int pending = 0;
                for (const hnCommon::hnRoadDiseaseInfo& item : incoming)
                    if (std::find(existing.constBegin(), existing.constEnd(), item) == existing.constEnd()) ++pending;
                // 确认框期间仍保持忙碌，避免窗口重入或关闭。
                const int choice = QMessageBox::question(this, QStringLiteral("确认合并病害"),
                    QStringLiteral("来源：%1\n目标：%2\n来源 %3 条，预计新增 %4 条、跳过 %5 条。\n确认写入目标库？")
                        .arg(m_current).arg(target).arg(incoming.size()).arg(pending).arg(incoming.size() - pending),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
                if (choice != QMessageBox::Yes) { setBusy(false); setResult(QStringLiteral("已取消合并，目标库保持不变"), false); return; }
                setBusy(true, QStringLiteral("正在合并病害；遇到写入失败将回滚整批操作"));
                ok = database.getDiseaseTable()->mergeDatas_Service(project->getCurProSetInfo(), incoming, existing, &added, &skipped, &error);
            }
        }
        catch (...) { ok = false; error = QStringLiteral("数据库操作异常，合并未完成"); }
    }
    QString result = ok ? QStringLiteral("合并完成：新增 %1 条，跳过 %2 条。\n目标：%3").arg(added).arg(skipped).arg(target) : error;
    if (ok && m_ui.mergeNext->isChecked())
    {
        if (m_operations.setNextDatabase(m_directory, target, error)) result += QStringLiteral("\n已设为下次打开的成果库，重新打开工程后生效。");
        else { result += QStringLiteral("\n合并成功，但配置未更新：%1").arg(error); ok = false; }
    }
    refreshDatabases(); setBusy(false); setResult(result, ok);
}

void hnDBManagerDlg::reject()
{
    if (!m_busy) QDialog::reject();
}
void hnDBManagerDlg::closeEvent(QCloseEvent* event)
{
    if (m_busy) event->ignore(); else QDialog::closeEvent(event);
}
