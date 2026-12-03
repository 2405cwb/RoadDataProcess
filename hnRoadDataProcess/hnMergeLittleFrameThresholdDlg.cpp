#include "hnMergeLittleFrameThresholdDlg.h"
#include <QSettings>
#include <QFont>
#include <QApplication>
#include <QDesktopWidget>
#include <cmath>

hnMergeLittleFrameThresholdDlg::hnMergeLittleFrameThresholdDlg(QWidget *parent)
    : QDialog(parent), m_hDisThreshold(0), m_vDisThreshold(0), m_isMerge(true), m_isMap(false),
      m_frameType(1), m_scaleX(0.001), m_scaleY(0.001), m_previewBusy(false), ui()
{
    ui.setupUi(this);
    setFont(QFont(QStringLiteral("Microsoft YaHei"), 10));
    setStyleSheet(QStringLiteral(
        "QDialog{background:#f4f6f9;color:#202b3d;} QWidget#bodyContents{background:#f4f6f9;}"
        "QLabel{color:#263449;} QLabel#heading{font-size:22px;font-weight:600;}"
        "QLabel#contextLabel,QLabel#pixelHint,QLabel#ruleHint,QLabel#processingLabel,QLabel#mappingHint,QLabel#writeHint{color:#627084;font-size:12px;}"
        "QGroupBox{background:white;border:1px solid #dce3ec;border-radius:8px;margin-top:10px;padding:18px 14px 12px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:14px;padding:0 5px;color:#263449;font-weight:600;}"
        "QFrame#projectCard{background:#eaf0f8;border:1px solid #dce3ec;border-radius:8px;padding:5px;}"
        "QFrame#previewCard{background:#edf5ff;border:1px solid #cbdff8;border-radius:8px;padding:5px;}"
        "QLabel#sourceCount,QLabel#validCount,QLabel#mergedCount{font-size:24px;font-weight:600;color:#155fc1;}"
        "QLabel#sourceCaption,QLabel#validCaption,QLabel#mergedCaption,QLabel#previewStatus{font-size:12px;color:#526780;}"
        "QDoubleSpinBox,QComboBox{background:white;border:1px solid #c7d2e0;border-radius:5px;padding:7px 8px;min-height:22px;}"
        "QDoubleSpinBox:disabled,QComboBox:disabled{background:#eef1f5;color:#8994a3;}"
        "QPushButton{background:white;border:1px solid #c8d3e1;border-radius:5px;padding:6px 13px;color:#30455e;}"
        "QPushButton:hover{background:#e7f0fc;border-color:#82aee4;} QPushButton:disabled{color:#9aa5b5;background:#edf0f4;}"
        "QPushButton#pushButtonOK{background:#1768cf;color:white;border:1px solid #1768cf;font-weight:600;}"
        "QPushButton#pushButtonOK:hover{background:#0f58b6;} QPushButton#pushButtonOK:disabled{background:#9db6d7;border-color:#9db6d7;}"
        "QCheckBox{spacing:8px;} QCheckBox::indicator{width:16px;height:16px;}"));
    // 用独立槽保持 Qt 5.8 兼容；预估和开始导入由主窗口协调业务服务。
    connect(ui.pushButtonOK, &QPushButton::clicked, this, &hnMergeLittleFrameThresholdDlg::saveAndAccept);
    connect(ui.pushButtonCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui.previewButton, &QPushButton::clicked, this, &hnMergeLittleFrameThresholdDlg::previewRequested);
    connect(ui.strictPreset, &QPushButton::clicked, this, &hnMergeLittleFrameThresholdDlg::applyStrictPreset);
    connect(ui.normalPreset, &QPushButton::clicked, this, &hnMergeLittleFrameThresholdDlg::applyNormalPreset);
    connect(ui.loosePreset, &QPushButton::clicked, this, &hnMergeLittleFrameThresholdDlg::applyLoosePreset);
    connect(ui.hThreshold, SIGNAL(valueChanged(double)), this, SLOT(updateOptions()));
    connect(ui.vThreshold, SIGNAL(valueChanged(double)), this, SLOT(updateOptions()));
    connect(ui.typeScope, SIGNAL(currentIndexChanged(int)), this, SLOT(updateOptions()));
    connect(ui.autoMerge, SIGNAL(toggled(bool)), this, SLOT(updateOptions()));
    connect(ui.sameImage, SIGNAL(toggled(bool)), this, SLOT(updateOptions()));
    resize(740, qMin(880, QApplication::desktop()->availableGeometry(this).height() - 80));
}

hnMergeLittleFrameThresholdDlg::~hnMergeLittleFrameThresholdDlg()
{
}

void hnMergeLittleFrameThresholdDlg::configure(int frameType, double scaleX, double scaleY,
    bool has3d, bool lineCamera, const QString& projectSummary)
{
    // 自动化按厘米保存设置，跨分辨率工程仍保持相同物理含义。
    m_frameType = frameType;
    m_scaleX = scaleX;
    m_scaleY = scaleY;
    m_previewBusy = false;
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("hnRoad"), QStringLiteral("RoadDataProcess"));
    QString group = QStringLiteral("AidcImport/Automatic");
    if (frameType == 0) group = QStringLiteral("AidcImport/Manual");
    settings.beginGroup(group);
    ui.hThreshold->setDecimals(1);
    ui.vThreshold->setDecimals(1);
    ui.hThreshold->setSuffix(QStringLiteral(" cm"));
    ui.vThreshold->setSuffix(QStringLiteral(" cm"));
    ui.hThreshold->setRange(0, 200);
    ui.vThreshold->setRange(0, 500);
    double horizontal = 20.0, vertical = 30.0;
    if (frameType == 0)
    {
        horizontal = 400.0; vertical = 300.0;
        ui.hThreshold->setDecimals(0); ui.vThreshold->setDecimals(0);
        ui.hThreshold->setSuffix(QStringLiteral(" px")); ui.vThreshold->setSuffix(QStringLiteral(" px"));
        ui.hThreshold->setRange(0, 5000); ui.vThreshold->setRange(0, 10000);
    }
    ui.hThreshold->setValue(settings.value(QStringLiteral("Horizontal"), horizontal).toDouble());
    ui.vThreshold->setValue(settings.value(QStringLiteral("Vertical"), vertical).toDouble());
    ui.autoMerge->setChecked(settings.value(QStringLiteral("Merge"), true).toBool());
    ui.typeScope->setCurrentIndex(settings.value(QStringLiteral("AllTypes"), false).toBool());
    ui.sameImage->setChecked(settings.value(QStringLiteral("SameImage"), false).toBool());
    ui.typeScope->setVisible(frameType == 1); ui.scopeLabel->setVisible(frameType == 1);
    ui.sameImage->setVisible(frameType == 1);
    ui.previewCard->setVisible(frameType == 1);
    ui.autoMap->setVisible(has3d && frameType == 0);
    ui.mappingHint->setVisible(has3d);
    ui.autoMap->setChecked(false);
    ui.mappingHint->setText(QStringLiteral("当前导入二维病害；自动化模式不提供额外的三维映射开关。"));
    if (frameType == 0) ui.mappingHint->setText(QStringLiteral("人工模式保留原有合并与映射流程，阈值单位为像素。"));
    ui.projectSummary->setText(projectSummary);
    ui.validCaption->setText(QStringLiteral("有效识别记录"));
    if (lineCamera) ui.validCaption->setText(QStringLiteral("有效区域内"));
    ui.ruleHint->setText(QStringLiteral("默认连接相邻图片中的连续病害。仅合并同类型、同程度、同路面材质及同备注的记录；保留原小框，不补画连接格。"));
    if (frameType == 0) ui.ruleHint->setText(QStringLiteral("人工模式按相邻图片合并纵横向裂缝和修补，保留原有大框合并方式。"));
    ui.processingLabel->setText(QStringLiteral("识别结果 → 小框坐标还原 → 同类病害合并"));
    ui.writeHint->setText(QStringLiteral("请确认工程设置及识别结果正确。导入后刷新病害列表与图像视图。"));
    if (lineCamera && frameType == 1)
    {
        ui.processingLabel->setText(QStringLiteral("整图识别结果 → 有效区域裁剪 → 尺寸重算 → 同类病害合并"));
        ui.writeHint->setText(QStringLiteral("写入前自动备份，保留手绘记录；再次导入替换本版导入记录。"));
    }
    updateOptions();
}

int hnMergeLittleFrameThresholdDlg::hDisThreshold()
{
    // 厘米换算像素时只取整一次，预估和正式导入复用同一结果。
    m_hDisThreshold = qRound(ui.hThreshold->value());
    if (m_frameType == 1 && m_scaleX > 0.0) m_hDisThreshold = qRound(ui.hThreshold->value() / 100.0 / m_scaleX);
    return m_hDisThreshold;
}

int hnMergeLittleFrameThresholdDlg::vDisThreshold()
{
    m_vDisThreshold = qRound(ui.vThreshold->value());
    if (m_frameType == 1 && m_scaleY > 0.0) m_vDisThreshold = qRound(ui.vThreshold->value() / 100.0 / m_scaleY);
    return m_vDisThreshold;
}

int hnMergeLittleFrameThresholdDlg::importMergeFlag()
{
    m_isMerge = ui.autoMerge->isChecked();
    return m_isMerge;
}

int hnMergeLittleFrameThresholdDlg::importMapFlag()
{
    m_isMap = !ui.autoMap->isHidden() && ui.autoMap->isChecked();
    return m_isMap;
}

bool hnMergeLittleFrameThresholdDlg::mergeAllTypes() const
{
    return ui.typeScope->currentIndex() == 1;
}

bool hnMergeLittleFrameThresholdDlg::mergeSameImage() const
{
    return ui.sameImage->isChecked();
}

void hnMergeLittleFrameThresholdDlg::updateOptions()
{
    // 设置变更使旧预估失效，避免将旧计数误认为新参数的结果。
    bool validScale = std::isfinite(m_scaleX) && std::isfinite(m_scaleY) && m_scaleX > 0 && m_scaleY > 0;
    ui.mergeSettings->setEnabled(ui.autoMerge->isChecked() && !m_previewBusy);
    ui.previewButton->setEnabled(validScale && !m_previewBusy);
    ui.pushButtonOK->setEnabled((m_frameType == 0 || validScale) && !m_previewBusy);
    ui.autoMerge->setEnabled(!m_previewBusy);
    ui.sourceCount->setText(QStringLiteral("—")); ui.validCount->setText(QStringLiteral("—")); ui.mergedCount->setText(QStringLiteral("—"));
    ui.previewStatus->setText(QStringLiteral("预估只读取数据，不写成果库。修改参数后请重新预估。"));
    ui.pixelHint->setText(QStringLiteral("按小框边缘间距判断；0 表示仅接触或重叠时合并。"));
    if (m_frameType == 1 && validScale)
    {
        ui.pixelHint->setText(QStringLiteral("当前工程约为横向 %1 px、纵向 %2 px。按小框边缘间距判断，0 表示仅接触或重叠。").arg(hDisThreshold()).arg(vDisThreshold()));
    }
    if (m_frameType == 0) ui.pixelHint->setText(QStringLiteral("人工模式阈值按像素传入原有大框合并算法。"));
    if (!validScale && m_frameType == 1) ui.previewStatus->setText(QStringLiteral("工程像素比例无效，请先检查工程设置。"));
}

void hnMergeLittleFrameThresholdDlg::setPreviewBusy(bool busy)
{
    m_previewBusy = busy;
    updateOptions();
    if (busy) ui.previewStatus->setText(QStringLiteral("正在读取识别结果并计算合并数量…"));
}

void hnMergeLittleFrameThresholdDlg::setPreviewResult(int sourceCount, int validCount, int mergedCount)
{
    ui.sourceCount->setText(QString::number(sourceCount));
    ui.validCount->setText(QString::number(validCount));
    ui.mergedCount->setText(QString::number(mergedCount));
    ui.previewStatus->setText(QStringLiteral("合并减少 %1 条记录，过滤 %2 条记录。本次预估未写入成果库。").arg(validCount - mergedCount).arg(sourceCount - validCount));
}

void hnMergeLittleFrameThresholdDlg::setPreviewError(const QString& error)
{
    ui.previewStatus->setText(error);
}

void hnMergeLittleFrameThresholdDlg::applyStrictPreset()
{
    ui.autoMerge->setChecked(true);
    ui.hThreshold->setValue(10); ui.vThreshold->setValue(10);
    if (m_frameType == 0) { ui.hThreshold->setValue(100); ui.vThreshold->setValue(100); }
}

void hnMergeLittleFrameThresholdDlg::applyNormalPreset()
{
    ui.autoMerge->setChecked(true);
    ui.hThreshold->setValue(20); ui.vThreshold->setValue(30);
    if (m_frameType == 0) { ui.hThreshold->setValue(400); ui.vThreshold->setValue(300); }
}

void hnMergeLittleFrameThresholdDlg::applyLoosePreset()
{
    ui.autoMerge->setChecked(true);
    ui.hThreshold->setValue(40); ui.vThreshold->setValue(70);
    if (m_frameType == 0) { ui.hThreshold->setValue(800); ui.vThreshold->setValue(800); }
}

void hnMergeLittleFrameThresholdDlg::saveAndAccept()
{
    // 只有开始导入才持久化设置；取消不会覆盖上次参数。
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("hnRoad"), QStringLiteral("RoadDataProcess"));
    QString group = QStringLiteral("AidcImport/Automatic");
    if (m_frameType == 0) group = QStringLiteral("AidcImport/Manual");
    settings.beginGroup(group);
    settings.setValue(QStringLiteral("Horizontal"), ui.hThreshold->value());
    settings.setValue(QStringLiteral("Vertical"), ui.vThreshold->value());
    settings.setValue(QStringLiteral("Merge"), ui.autoMerge->isChecked());
    settings.setValue(QStringLiteral("AllTypes"), mergeAllTypes());
    settings.setValue(QStringLiteral("SameImage"), mergeSameImage());
    accept();
}
