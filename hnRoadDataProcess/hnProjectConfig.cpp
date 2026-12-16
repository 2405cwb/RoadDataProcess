#include "../hnQtCommon/hnProgressStyle.h"
#include "../hnQtCommon/hnWindowUiState.h"
#include "hnProjectConfig.h"
#include <QButtonGroup>
#include <QDesktopWidget>
#include <QMessageBox>
#include "..\hnConfigService\HnXRSettings.h"
hnProjectConfig::hnProjectConfig(QWidget *parent)
	: QDialog(parent), m_xrSetting(HnXRSettings::getInstance())
{
	
	ui.setupUi(this);
	ui.okButton->setText(QStringLiteral("保存设置"));
    setStyleSheet(hnProgressStyle::taskDialogStyleSheet());
    new hnWindowUiState(this, QStringLiteral("SoftwareSettings"));
	this->setWindowTitle(QString::fromLocal8Bit("软件设置"));

	ui.autoPlayIntervalSpinBox->setRange(HnXRSettings::MinAutoPlayIntervalMs,
		HnXRSettings::MaxAutoPlayIntervalMs);
	ui.autoPlaySpeedSlider->setRange(HnXRSettings::MinAutoPlayIntervalMs,
		HnXRSettings::MaxAutoPlayIntervalMs);
	// 滑条与间隔框共用毫秒值，反向显示使向右拖动表示加快。
	connect(ui.autoPlaySpeedSlider, &QSlider::valueChanged,
		ui.autoPlayIntervalSpinBox, &QSpinBox::setValue);
	connect(ui.autoPlayIntervalSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
		ui.autoPlaySpeedSlider, &QSlider::setValue);
}

hnProjectConfig::~hnProjectConfig()
{
}

void hnProjectConfig::on_cancelButton_clicked()
{
	this->reject();
}

void hnProjectConfig::on_okButton_clicked()
{
	if (!m_xrSetting->saveUseThumbnailPreview(ui.useThumbnailPreviewCheckBox->isChecked()))
	{
		QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("缩略图设置未保存，请检查用户配置目录的写入权限和磁盘空间。"));
		return;
	}
	emit signal_useThumbnailPreviewChanged(m_xrSetting->useThumbnailPreview());
	if (!m_xrSetting->saveAutoPlayIntervalMs(ui.autoPlayIntervalSpinBox->value()))
	{
		QMessageBox::warning(this, QStringLiteral("保存失败"),
			QStringLiteral("自动播放速度未保存，请检查用户目录中 Playback.ini 的写入权限和磁盘空间。"));
		return;
	}
	emit signal_autoPlayIntervalChanged(m_xrSetting->autoPlayIntervalMs());
	//视图设置
	this->widgetSetting();

	//数据处理设置
	this->dataProcessSetting();

	m_xrSetting->writeData();
	//提示用户设置成功
	QMessageBox::information(nullptr, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("设置成功")
		,QString::fromLocal8Bit("确定"));
	accept();
}

void hnProjectConfig::initWidgetSetting()
{
	ui.useThumbnailPreviewCheckBox->setChecked(m_xrSetting->useThumbnailPreview());
	ui.autoPlayIntervalSpinBox->setValue(m_xrSetting->autoPlayIntervalMs());
	ui.autoPlaySpeedSlider->setValue(m_xrSetting->autoPlayIntervalMs());
	ui.wheelScrollOneImageCheckBox->setChecked(m_xrSetting->wheelScrollOneImage);
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}


	//二维镜像设置
	if (hnDataManager::getDataManager()->getCurrentProject()->get2DProject())
	{
		ui.hMirrored2dCheckBox->setChecked(hnDataManager::getDataManager()->getCurrentProject()->get2DProject()->getIsHMirrored());
		ui.vMirrored2dCheckBox->setChecked(hnDataManager::getDataManager()->getCurrentProject()->get2DProject()->getIsVMirrored());
	}
	//三维镜像设置
	if (hnDataManager::getDataManager()->getCurrentProject()->get3DProject())
	{
		ui.hMirrored3dCheckBox->setChecked(hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getIsHMirrored());
		ui.vMirrored3dCheckBox->setChecked(hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getIsVMirrored());
	}
	//三维路面宽度
	if (hnDataManager::getDataManager()->getCurrentProject()->get3DProject())
	{
		QString roadWidth = QString::number(hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getRoadWidth());
		ui.width3dLineEdit->setText(roadWidth);
	}
}

void hnProjectConfig::initDataProcessSettting()
{
	configService config;
	QString configName = QApplication::applicationDirPath() + "/config/XRSetting.ini";
	config.loadCfg(configName);
	bool value = config.getValueDft("PROJECT", "IS_DEAP_CALCULATE", "0").toInt();
	if (value)
	{
		ui.isDepthCaculateCheckBox->setChecked(value);
	}
}

void hnProjectConfig::widgetSetting()
{
	//镜像设置
	emit signal_Mirrored(ui.hMirrored2dCheckBox->isChecked(), 
		ui.vMirrored2dCheckBox->isChecked(),
		ui.hMirrored3dCheckBox->isChecked(),
		ui.vMirrored3dCheckBox->isChecked());
	//三维路面宽度设置
	if (hnDataManager::getDataManager()->isOpenProject())
	{
		if (hnDataManager::getDataManager()->getCurrentProject()->get3DProject())
		{
			hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->setRoadWidth(ui.width3dLineEdit->text().toDouble());
		}
	}


}

void hnProjectConfig::dataProcessSetting()
{

	configService config;
	QString configName = QApplication::applicationDirPath() + "/config/XRSetting.ini";
	config.loadCfg(configName);
	config.setValue("PROJECT", "IS_DEAP_CALCULATE", QString::number(ui.isDepthCaculateCheckBox->isChecked()));
	emit signal_isDepthCaculate(ui.isDepthCaculateCheckBox->isChecked());

	m_xrSetting->wheelScrollOneImage = ui.wheelScrollOneImageCheckBox->isChecked();
	emit signal_wheelScrollOneImageChanged(m_xrSetting->wheelScrollOneImage);
	
}

void hnProjectConfig::closeEvent(QCloseEvent * event)
{
	event->ignore();
	hide();
}

void hnProjectConfig::showEvent(QShowEvent* event)
{
	QDialog::showEvent(event);
	// 先加载当前设置，等窗口尺寸恢复后再定位。
	initWidgetSetting();
	initDataProcessSettting();
	if (event->spontaneous() || isMaximized())
	{
		return;
	}

	// 复用的对话框可能停在旧屏幕上，始终以主窗口所在屏幕的工作区为准。
	QWidget* pOwner = parentWidget();
	QRect available = QApplication::desktop()->availableGeometry(pOwner);
	QPoint center = available.center();
	if (pOwner && pOwner->isVisible())
	{
		center = pOwner->window()->frameGeometry().center();
	}

	// 包含系统标题栏和边框；切换到小屏时先缩小，再限制左上角。
	QSize border = frameGeometry().size() - size();
	resize(size().boundedTo(available.size() - border));
	QRect frame = frameGeometry();
	frame.moveCenter(center);
	int nMaxX = qMax(available.left(), available.right() - frame.width() + 1);
	int nMaxY = qMax(available.top(), available.bottom() - frame.height() + 1);
	move(qBound(available.left(), frame.left(), nMaxX), qBound(available.top(), frame.top(), nMaxY));
}


