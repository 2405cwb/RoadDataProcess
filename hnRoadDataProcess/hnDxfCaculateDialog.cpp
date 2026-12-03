#include "hnDxfCaculateDialog.h"
#include "hnProgressStyle.h"
#include <QDesktopServices>
#include <QStandardPaths>
#include <cmath>
#include <algorithm>

hnDxfCaculateDialog::hnDxfCaculateDialog(QWidget* parent)
    : QDialog(parent), m_inputs(new QWidget(this)), m_outputControls(new QWidget(this)), m_mode(new QComboBox(this)),
      m_provincial(new QCheckBox(QStringLiteral("国省道格式"), this)), m_tabs(new QTabWidget(this)),
      m_begin(new QLineEdit(this)), m_end(new QLineEdit(this)), m_width(new QLineEdit(this)),
      m_directory(new QLineEdit(this)), m_issues(new QListWidget(this)), m_status(new QLabel(this)), m_materialPreview(new QLabel(this)),
      m_export(new QPushButton(QStringLiteral("开始导出"), this)), m_close(new QPushButton(QStringLiteral("关闭"), this)),
      m_open(new QPushButton(QStringLiteral("打开输出目录"), this)), m_busy(false), m_manualRange(false), m_manualWidth(false), m_validating(false)
{
    setWindowTitle(QStringLiteral("导出病害展布图"));
    setStyleSheet(hnProgressStyle::taskDialogStyleSheet());
    setMinimumWidth(720);
    resize(960, 650);
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setSizeConstraint(QLayout::SetMinimumSize);
    QVBoxLayout* inputs = new QVBoxLayout(m_inputs);
    inputs->setContentsMargins(0, 0, 0, 0);
    QGroupBox* modeBox = new QGroupBox(QStringLiteral("输出方式"), this);
    QGridLayout* modes = new QGridLayout(modeBox);
    m_mode->addItems(QStringList() << QStringLiteral("双向合并展布") << QStringLiteral("仅上行右半幅") << QStringLiteral("仅下行左半幅"));
    // 显式设置弹出列表的字体与行高，避免原生下拉菜单和软件样式混用时选项挤叠。
    m_mode->setMinimumHeight(32);
    m_mode->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    QListView* modeList = new QListView(m_mode);
    QFont modeFont(QStringLiteral("Microsoft YaHei")); modeFont.setPixelSize(13);
    modeList->setFont(modeFont);
    modeList->setUniformItemSizes(true);
    modeList->setSpacing(2);
    modeList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    modeList->setItemDelegate(new QStyledItemDelegate(modeList));
    m_mode->setView(modeList);
    const int modeRowHeight = qMax(32, QFontMetrics(modeFont).height() + 12);
    for (int row = 0; row < m_mode->count(); ++row)
    {
        m_mode->setItemData(row, modeFont, Qt::FontRole);
        m_mode->setItemData(row, QSize(280, modeRowHeight), Qt::SizeHintRole);
    }
    modes->setContentsMargins(12, 22, 12, 12);
    modes->setHorizontalSpacing(12);
    modes->setVerticalSpacing(10);
    modes->setColumnStretch(0, 1);

    modes->addWidget(m_mode, 0, 0); modes->addWidget(m_provincial, 0, 1);
    QLabel* note = new QLabel(QStringLiteral("国省道格式仅支持等级公路2018，出图耗时较长。双向合并要求上下行车道数相同。"), this);
    note->setWordWrap(true); modes->addWidget(note, 1, 0, 1, 2);
    inputs->addWidget(modeBox);
    inputs->addWidget(new QLabel(QStringLiteral("车道报表（每侧最多八个车道，按列表顺序出图）"), this));
    createLanePage(0); createLanePage(1);
    inputs->addWidget(m_tabs, 1);
    QGroupBox* paramsBox = new QGroupBox(QStringLiteral("输出参数"), this);
    QGridLayout* params = new QGridLayout(paramsBox);
    m_begin->setPlaceholderText(QStringLiteral("141450 或 K141+450"));
    m_end->setPlaceholderText(QStringLiteral("141500 或 K141+500"));
    params->addWidget(new QLabel(QStringLiteral("开始桩号"), this), 0, 0); params->addWidget(m_begin, 0, 1);
    params->addWidget(new QLabel(QStringLiteral("结束桩号"), this), 0, 2); params->addWidget(m_end, 0, 3);
    params->addWidget(new QLabel(QStringLiteral("车道宽度（m）"), this), 1, 0);
    m_width->setPlaceholderText(QStringLiteral("从报表读取"));
    QHBoxLayout* widthControls = new QHBoxLayout;
    widthControls->addWidget(m_width, 1);
    QPushButton* restoreWidthButton = new QPushButton(QStringLiteral("恢复报表宽度"), this);
    widthControls->addWidget(restoreWidthButton);
    params->addLayout(widthControls, 1, 1);
    QPushButton* automatic = new QPushButton(QStringLiteral("恢复自动范围"), this);
    params->addWidget(automatic, 1, 3);
    QLabel* materialNote = new QLabel(QStringLiteral("不同材质自动分别出图，各自使用对应图例；无对应病害的分段不生成空图。"), this);
    materialNote->setWordWrap(true); params->addWidget(materialNote, 2, 0, 1, 4);
    inputs->addWidget(paramsBox);
    // 输出目录是导出的必选项，固定在滚动区域之外，缩小窗口也能直接选择。
    QVBoxLayout* outputLayout = new QVBoxLayout(m_outputControls);
    outputLayout->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout* directory = new QHBoxLayout;
    outputLayout->addLayout(directory);
    directory->setContentsMargins(0, 0, 0, 0);
    m_directory->setPlaceholderText(QStringLiteral("点击右侧“选择目录”设置 DXF 保存位置"));
    directory->addWidget(new QLabel(QStringLiteral("输出目录"), this)); directory->addWidget(m_directory, 1);
    QPushButton* browse = new QPushButton(QStringLiteral("选择目录"), this); directory->addWidget(browse);

    QHBoxLayout* materialPaths = new QHBoxLayout;
    m_materialPreview->setWordWrap(true);
    m_materialPreview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    materialPaths->addWidget(m_materialPreview, 1);
    for (int material = 0; material < 2; ++material)
    {
        m_openMaterial[material] = new QPushButton(material == 0 ? QStringLiteral("打开沥青目录") : QStringLiteral("打开水泥目录"), this);
        m_openMaterial[material]->setProperty("material", material == 0 ? QStringLiteral("沥青") : QStringLiteral("水泥"));
        connect(m_openMaterial[material], &QPushButton::clicked, this, &hnDxfCaculateDialog::openMaterialDirectory);
        materialPaths->addWidget(m_openMaterial[material]);
    }
    outputLayout->addLayout(materialPaths);
    root->addWidget(m_inputs, 1);
    root->addWidget(m_outputControls);
    root->addWidget(new QLabel(QStringLiteral("校验与操作结果"), this));
    QFont resultFont(QStringLiteral("Microsoft YaHei")); resultFont.setPixelSize(13); m_issues->setFont(resultFont);
    m_issues->setMaximumHeight(100); m_issues->setMinimumHeight(54); root->addWidget(m_issues);
    QHBoxLayout* footer = new QHBoxLayout;
    m_status->setWordWrap(true); footer->addWidget(m_status, 1); footer->addWidget(m_open); footer->addWidget(m_export); footer->addWidget(m_close);
    root->addLayout(footer);
    connect(m_mode, SIGNAL(currentIndexChanged(int)), this, SLOT(validateInputs()));
    connect(m_provincial, SIGNAL(toggled(bool)), this, SLOT(validateInputs()));
    connect(m_begin, &QLineEdit::textEdited, this, &hnDxfCaculateDialog::rangeEdited);
    connect(m_end, &QLineEdit::textEdited, this, &hnDxfCaculateDialog::rangeEdited);
    connect(m_width, &QLineEdit::textEdited, this, &hnDxfCaculateDialog::widthEdited);
    connect(restoreWidthButton, &QPushButton::clicked, this, &hnDxfCaculateDialog::restoreWidth);
    connect(m_directory, &QLineEdit::textChanged, this, &hnDxfCaculateDialog::validateInputs);
    connect(automatic, &QPushButton::clicked, this, &hnDxfCaculateDialog::restoreRange);
    connect(browse, &QPushButton::clicked, this, &hnDxfCaculateDialog::chooseDirectory);
    connect(m_export, &QPushButton::clicked, this, &hnDxfCaculateDialog::startExport);
    connect(m_close, &QPushButton::clicked, this, &hnDxfCaculateDialog::reject);
    connect(m_open, &QPushButton::clicked, this, &hnDxfCaculateDialog::openDirectory);
    validateInputs();
}

void hnDxfCaculateDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (!m_busy) validateInputs();
    // 首次打开也按当前屏幕可用区域收缩，避免高缩放时底部操作落到屏幕外。
    const QRect available = QApplication::desktop()->availableGeometry(this);
    resize(size().boundedTo(QSize(qMax(minimumWidth(), available.width() - 32), qMax(minimumHeight(), available.height() - 56))));
    move(qBound(available.left(), x(), qMax(available.left(), available.right() - width() - 16)),
        qBound(available.top(), y(), qMax(available.top(), available.bottom() - height() - 40)));
}

void hnDxfCaculateDialog::createLanePage(int side)
{
    QWidget* page = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(page);
    m_lanes[side] = new QTableWidget(0, 6, page);
    m_lanes[side]->setMinimumHeight(72);
    m_lanes[side]->setHorizontalHeaderLabels(QStringList() << QStringLiteral("顺序") << QStringLiteral("报表文件")
        << QStringLiteral("绘制模式") << QStringLiteral("桩号范围") << QStringLiteral("路面材质") << QStringLiteral("校验状态"));
    m_lanes[side]->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_lanes[side]->setSelectionMode(QAbstractItemView::SingleSelection);
    m_lanes[side]->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_lanes[side]->verticalHeader()->hide();
    m_lanes[side]->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_lanes[side]->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    layout->addWidget(m_lanes[side], 1);
    QHBoxLayout* buttons = new QHBoxLayout;
    m_add[side] = new QPushButton(QStringLiteral("添加车道"), page);
    m_remove[side] = new QPushButton(QStringLiteral("移除选中车道"), page);
    QPushButton* choose = new QPushButton(QStringLiteral("选择 / 替换报表"), page);
    m_add[side]->setProperty("side", side); m_remove[side]->setProperty("side", side); choose->setProperty("side", side);
    QPushButton* copy = new QPushButton(QStringLiteral("复制完整路径"), page);
    copy->setProperty("side", side);
    connect(copy, &QPushButton::clicked, this, &hnDxfCaculateDialog::copyReportPath);
    buttons->addWidget(m_add[side]); buttons->addWidget(m_remove[side]); buttons->addWidget(choose); buttons->addWidget(copy); buttons->addStretch();
    layout->addLayout(buttons);
    connect(m_add[side], &QPushButton::clicked, this, &hnDxfCaculateDialog::addLane);
    connect(m_remove[side], &QPushButton::clicked, this, &hnDxfCaculateDialog::removeLane);
    connect(choose, &QPushButton::clicked, this, &hnDxfCaculateDialog::chooseReport);
    connect(m_lanes[side], &QTableWidget::cellDoubleClicked, this, &hnDxfCaculateDialog::chooseReport);
    m_lanes[side]->setProperty("side", side);
    appendLane(side);
    m_tabs->addTab(page, side == 0 ? QStringLiteral("上行（右半幅）") : QStringLiteral("下行（左半幅）"));
}

void hnDxfCaculateDialog::appendLane(int side)
{
    QTableWidget* table = m_lanes[side];
    if (table->rowCount() >= 8) return;
    const int row = table->rowCount(); table->insertRow(row);
    for (int col = 0; col < 6; ++col) table->setItem(row, col, new QTableWidgetItem);
    table->item(row, 0)->setText(QString::number(row + 1));
    table->item(row, 1)->setText(QStringLiteral("尚未选择报表")); table->selectRow(row);
}

void hnDxfCaculateDialog::addLane()
{
    if (m_busy) return;
    appendLane(sender()->property("side").toInt()); validateInputs();
}

void hnDxfCaculateDialog::removeLane()
{
    if (m_busy) return;
    const int side = sender()->property("side").toInt(); QTableWidget* table = m_lanes[side];
    if (table->currentRow() < 0) return;
    table->removeRow(table->currentRow());
    for (int row = 0; row < table->rowCount(); ++row) table->item(row, 0)->setText(QString::number(row + 1));
    if (table->rowCount()) table->selectRow(table->rowCount() - 1);
    validateInputs();
}

void hnDxfCaculateDialog::chooseReport()
{
    if (m_busy) return;
    const int side = sender()->property("side").toInt(); QTableWidget* table = m_lanes[side];
    if (table->rowCount() == 0) appendLane(side);
    const int row = table->currentRow(); if (row < 0) return;
    const QString previous = table->item(row, 1)->data(Qt::UserRole).toString();
    const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("选择病害面积统计报表"),
        previous.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) : previous, QStringLiteral("Excel 报表 (*.xlsx)"));
    // 取消选择不改变该车道，也不清空后续车道。
    if (file.isEmpty()) return;
    table->item(row, 1)->setData(Qt::UserRole, file);
    table->item(row, 1)->setText(QFileInfo(file).fileName()); table->item(row, 1)->setToolTip(file);
    validateInputs();
}

void hnDxfCaculateDialog::copyReportPath()
{
    const int side = sender()->property("side").toInt();
    const int row = m_lanes[side]->currentRow();
    if (row >= 0) QApplication::clipboard()->setText(m_lanes[side]->item(row, 1)->data(Qt::UserRole).toString());
}

QStringList hnDxfCaculateDialog::selectedFiles(int side) const
{
    QStringList files;
    for (int row = 0; row < m_lanes[side]->rowCount(); ++row)
    {
        const QString path = m_lanes[side]->item(row, 1)->data(Qt::UserRole).toString();
        if (!path.isEmpty()) files << path;
    }
    return files;
}

void hnDxfCaculateDialog::validateInputs()
{
    if (m_validating || m_busy) return;
    m_validating = true;
    QStringList problems;
    QStringList warnings;
    hnDxfInfoPreprocess reader; hnDxfReportInfo first;
    bool hasReport = false, haveRange = false;
    QStringList materials;
    double commonBegin = 0, commonEnd = 0;
    bool widthOk = false;
    const double manualWidth = m_width->text().toDouble(&widthOk);
    const bool validManualWidth = widthOk && std::isfinite(manualWidth) && manualWidth > 0;
    const int mode = m_mode->currentIndex();
    for (int side = 0; side < 2; ++side)
    {
        const bool active = mode == 0 || mode == side + 1;
        m_tabs->setTabEnabled(side, active);
        m_add[side]->setEnabled(m_lanes[side]->rowCount() < 8);
        m_remove[side]->setEnabled(m_lanes[side]->rowCount() > 0);
        if (!active) continue;
        if (m_lanes[side]->rowCount() == 0) problems << (side == 0 ? QStringLiteral("上行至少选择一个车道") : QStringLiteral("下行至少选择一个车道"));
        for (int row = 0; row < m_lanes[side]->rowCount(); ++row)
        {
            QTableWidget* table = m_lanes[side];
            const QString path = table->item(row, 1)->data(Qt::UserRole).toString();
            const QFileInfo file(path);
            const QString stamp = QString::number(file.size()) + ":" + QString::number(file.lastModified().toMSecsSinceEpoch())
                + ":" + QString::number(file.isReadable());
            if (!m_reports.contains(path) || m_reportStamps.value(path) != stamp)
            {
                hnDxfReportInfo inspected; reader.inspectReport(path, inspected);
                m_reports.insert(path, inspected); m_reportStamps.insert(path, stamp);
            }
            const hnDxfReportInfo info = m_reports.value(path);
            table->item(row, 2)->setText(info.mode);
            table->item(row, 3)->setText(info.valid() ? QStringLiteral("%1–%2").arg(info.begin, 0, 'f', 0).arg(info.end, 0, 'f', 0) : QString());
            table->item(row, 4)->setText(info.materials.join(QStringLiteral("＋")));
            table->item(row, 4)->setToolTip(info.materials.size() > 1 ? QStringLiteral("将按材质分别生成 DXF，各自使用对应图例") : info.materials.join(QStringLiteral("＋")));
            QStringList errors;
            if (!info.valid()) errors << info.error;
            else
            {
                if (!hasReport) { first = info; hasReport = true; }
                if (info.standard != first.standard) errors << QStringLiteral("道路标准不一致");
                if (info.mode != first.mode) errors << QStringLiteral("绘制模式不一致");
                for (const QString& material : info.materials) if (!materials.contains(material)) materials << material;
                const double outputWidth = m_manualWidth ? manualWidth : first.width;
                if ((!m_manualWidth || validManualWidth) && !qFuzzyCompare(info.width, outputWidth))
                {
                    warnings << QStringLiteral("提醒：%1第 %2 车道报表宽度为 %3 m，将按 %4 m 导出。")
                        .arg(side == 0 ? QStringLiteral("上行") : QStringLiteral("下行")).arg(row + 1)
                        .arg(info.width, 0, 'g', 15).arg(outputWidth, 0, 'g', 15);
                }
                if (!haveRange) { commonBegin = info.begin; commonEnd = info.end; haveRange = true; }
                else { commonBegin = qMax(commonBegin, info.begin); commonEnd = qMin(commonEnd, info.end); }
            }
            table->item(row, 5)->setText(errors.isEmpty() ? QStringLiteral("通过") : QStringLiteral("待修正"));
            table->item(row, 5)->setToolTip(errors.join(QStringLiteral("；")));
            for (const QString& error : errors) problems << QStringLiteral("%1 第 %2 车道：%3").arg(side == 0 ? QStringLiteral("上行") : QStringLiteral("下行")).arg(row + 1).arg(error);
        }
    }
    if (mode == 0 && m_lanes[0]->rowCount() != m_lanes[1]->rowCount()) problems << QStringLiteral("双向合并要求上下行车道数量相同");
    if (haveRange && commonBegin >= commonEnd) problems << QStringLiteral("所选报表没有公共桩号范围");
    if (!m_manualRange)
    {
        m_begin->setText(haveRange && commonBegin < commonEnd ? QString::number(commonBegin, 'f', 3) : QString());
        m_end->setText(haveRange && commonBegin < commonEnd ? QString::number(commonEnd, 'f', 3) : QString());
    }
    double begin = 0, end = 0;
    if (!reader.parseMileage(m_begin->text(), begin) || !reader.parseMileage(m_end->text(), end) || begin >= end)
        problems << QStringLiteral("请输入有效的开始、结束桩号（支持 K141+450）");
    else if (haveRange && (begin < commonBegin || end > commonEnd)) problems << QStringLiteral("输出范围超出报表公共范围");
    if (!m_manualWidth)
    {
        m_width->setText(hasReport ? QString::number(first.width, 'g', 15) : QString());
    }
    else if (!validManualWidth)
    {
        problems << QStringLiteral("车道宽度必须为正数");
    }
    const QFileInfo dir(m_directory->text());
    if (m_directory->text().trimmed().isEmpty() || !dir.isDir() || !dir.isWritable()) problems << QStringLiteral("请点击“输出目录”右侧的“选择目录”，选择可写的输出目录");
    m_directory->setToolTip(m_directory->text());
    QStringList paths;
    for (int material = 0; material < 2; ++material)
    {
        const QString name = m_openMaterial[material]->property("material").toString();
        const QString path = QDir(m_directory->text()).filePath(name);
        m_openMaterial[material]->setEnabled(!m_directory->text().trimmed().isEmpty() && QDir(path).exists());
        m_openMaterial[material]->setVisible(materials.contains(name) || QDir(path).exists());
        if (materials.contains(name)) paths << QDir::toNativeSeparators(path);
    }
    m_materialPreview->setText(paths.isEmpty() ? QStringLiteral("选取报表后显示材质输出目录")
        : m_directory->text().trimmed().isEmpty() ? QStringLiteral("按材质分别输出：%1").arg(materials.join(QStringLiteral("、")))
        : QStringLiteral("预计输出：%1").arg(paths.join(QStringLiteral("；"))));
    m_materialPreview->setToolTip(paths.join(QStringLiteral("\n")));
    m_issues->clear(); m_issues->addItems(problems);
    m_issues->addItems(warnings);
    if (problems.isEmpty() && warnings.isEmpty()) m_issues->addItem(QStringLiteral("校验通过，可以开始导出。"));
    m_status->setText(!problems.isEmpty() ? QStringLiteral("%1 项问题待处理").arg(problems.size())
        : warnings.isEmpty() ? QStringLiteral("准备就绪") : QStringLiteral("将按 %1 m 车道宽度导出").arg(m_width->text()));
    m_export->setEnabled(problems.isEmpty()); m_open->setEnabled(dir.isDir());
    m_validating = false;
}

void hnDxfCaculateDialog::rangeEdited()
{
    m_manualRange = true; validateInputs();
}
void hnDxfCaculateDialog::restoreRange()
{
    m_manualRange = false; validateInputs();
}
void hnDxfCaculateDialog::widthEdited()
{
    m_manualWidth = true;
    validateInputs();
}
void hnDxfCaculateDialog::restoreWidth()
{
    m_manualWidth = false;
    validateInputs();
}
void hnDxfCaculateDialog::chooseDirectory()
{
    if (m_busy) return;
    const QString directory = QFileDialog::getExistingDirectory(this, QStringLiteral("选择输出目录"), m_directory->text());
    if (!directory.isEmpty()) m_directory->setText(directory);
}
void hnDxfCaculateDialog::setBusy(bool busy)
{
    m_busy = busy; m_inputs->setEnabled(!busy); m_outputControls->setEnabled(!busy); m_close->setEnabled(!busy); m_export->setEnabled(!busy); m_open->setEnabled(!busy);
}
void hnDxfCaculateDialog::updateStage(const QString& text)
{
    m_status->setText(text);
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}
void hnDxfCaculateDialog::startExport()
{
    validateInputs(); if (!m_export->isEnabled() || m_busy) return;
    setBusy(true);
    hnDxfInfoPreprocess process; connect(&process, &hnDxfInfoPreprocess::stageChanged, this, &hnDxfCaculateDialog::updateStage);
    QStringList files;
    const int mode = m_mode->currentIndex();
    if (mode == 0)
    {
        // 保留原有下行逆序在前、上行在后的双向排列。
        files = selectedFiles(1); std::reverse(files.begin(), files.end()); files += selectedFiles(0);
    }
    else files = selectedFiles(mode - 1);
    double begin = 0, end = 0; process.parseMileage(m_begin->text(), begin); process.parseMileage(m_end->text(), end);
    const int result = process.preprocess(m_provincial->isChecked(), files, begin, end, m_directory->text(), m_width->text().toDouble(), mode == 2 ? -1 : 1);
    setBusy(false); validateInputs();
    m_issues->clear();
    m_issues->addItem(QStringLiteral("成功写入 %1 个 DXF 文件；目录：%2").arg(process.writtenFiles()).arg(m_directory->text()));
    const QMap<QString, int> counts = process.materialCounts();
    const QMap<QString, QString> directories = process.materialDirectories();
    for (auto entry = counts.constBegin(); entry != counts.constEnd(); ++entry)
        m_issues->addItem(QStringLiteral("%1：成功 %2 份；目录：%3").arg(entry.key()).arg(entry.value()).arg(QDir::toNativeSeparators(directories.value(entry.key()))));
    if (result != 0) m_issues->addItem(process.lastError());
    else if (process.writtenFiles() == 0) m_issues->addItem(QStringLiteral("所选范围内没有可绘制病害，未生成空图。"));
    m_status->setText(result == 0 ? QStringLiteral("导出完成") : QStringLiteral("导出失败，请查看原因"));
}
void hnDxfCaculateDialog::openDirectory()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_directory->text()));
}
void hnDxfCaculateDialog::openMaterialDirectory()
{
    const QString material = sender()->property("material").toString();
    const QString path = QDir(m_directory->text()).filePath(material);
    if (!m_busy && QDir(path).exists()) QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void hnDxfCaculateDialog::reject()
{
    if (!m_busy) QDialog::reject();
}
void hnDxfCaculateDialog::closeEvent(QCloseEvent* event)
{
    if (m_busy) event->ignore(); else QDialog::closeEvent(event);
}
