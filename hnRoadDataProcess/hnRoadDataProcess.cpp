#include "hnViewModeHint.h"
#include "hnSurfacePanel.h"
#include "../hnCommon/hnDiseaseFrameMile.h"
#include "../hnApplication/hn2d3dCoordinates.h"
#include "../hnProject/hnPointCloudCamera.h"
#include <QSaveFile>
#include <QTemporaryDir>
#include "../TunnelViewerSDK/include/ViewPerformanceRecorder.h"
#include <exception>
#include <QTimer>
#include <QPushButton>
#define 地图
#include "hnRoadDataProcess.h"
#include "../hnImageStitcher/ui/hnImageStitchingDialog.h"
#include "hnProjectLedgerWriter.h"
#include "hnReportMergeDlg.h"
#include "hnDiseaseSampleExporter.h"
#include "hnRoadDiseaseImageExporter.h"
#include "hnStreetDiseaseImageExporter.h"
#include <QDockWidget>
#include <QTreeWidget>
#include <QDesktopWidget>
#include <QFileDialog>
#include <QComboBox>
#include <QCheckBox>
#include <QDesktopServices>
#include <QString>
#include <QThreadPool>
#include <QApplication>
#include <QElapsedTimer>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSignalBlocker>
#include <QScopedValueRollback>
#include <QTimer>
#include "..\hnQtRibbonUI\hnRibbonBar.h"
#include "..\hnQtRibbonUI\hnRibbonCategory.h"
#include "..\hnQtRibbonUI\hnRibbonPannel.h"
#include "..\hnQtRibbonUI\hnRibbonToolButton.h"
#include "..\QtAdvancedDocking\DockManager.h"
#include "..\hnApplication\hnApplication.h"
#include "..\hdFramework\hdCommand.h"
#include "..\hdFramework/hdCommand.h"
#include "..\hdFramework\hdTool.h"
#include "..\hd3DScene\ISceneView.h"
#include "..\hdFramework\hdCommandDef.h"
#include "..\hnApplication\hnDataManager.h"
#include "..\hd3DScene\hd3DView.h"
#include "hnwidget3dview.h"
#include "..\hnApplication\hn2DCameraView.h"
#include "..\hnApplication\hn3DCameraView.h"
#include "hnMarkInfoDlg.h"
#include "..\hnDataTable\hnRoadDiseaseTable.h"
#include "..\hnIO\hnExcelIO.h"
#include "..\hnConfigService\HnXRSettings.h"
#include "hnOpenProjectDlg.h"
#include "hnLineCameraValidAreaDialog.h"
#include "calculateIrmForm.h"
#include "statusBarWidget.h"
#include "adjustImageWidget.h"
#include "../TunnelViewerSDK/include/ImageDisplayAdjustments.h"
#include <QDir>
#include <QSettings>
#include "hnOutputExcelDialog.h"
#include "hnRoutePhotoExportDialog.h"
#include "hnOutExcelMileManage.h"
#include "..\hnProject\hn3DProject.h"
#include "..\hnQtCommon\MyCommonMethods.h"
#include "hnMileAdjustDlg.h"
#include "..\hnCommon\hnRoadTypeDef.h"
#include <QCursor>
#include "hnRegionJumpDlg.h"	//里程跳转对话框
#include "../QHotkey/qhotkey.h"
#include "mergeAidcDiseases.h"
#include "../hnCommon/hn3dPointDef.h"
#include "../hnCommon/hn3dDiseaseDef.h"
//#include "hnSetPorjectMileForm.h"
#include "../hnDxfIO/hnOutputXR.h" 
#include "../hnQtCommon/GPSInfo.h"
#include "../hnQtCommon/TempGpsStrs.h"
#include "../hnCommon/hnDecimalTriggerParser.h"
#include "../hnQtCommon/SynTrigInfo.h" 
#include "../hnQtCommon/DataIdx.h"
#include "../hnQtCommon/MapGPSMile.h"
#include "xlsxdocument.h"
#include "hnXlsxInterface.h"
#include "hnAboutInfoWidgets.h"
#include "..\hnDBManagerDlg.h" 
#include "hnResultDataDialog.h"
#include "hnProjectDiagnosticService.h"
#include "hnDiagnosticResultDialog.h"
#include "hnProjectImportValidator.h"
#include "hnLineImportRepair.h"
#include "../HighAccuracySettingForm.h"
#include "../hnQtCommon/HighAccuracyInfo.h"
#include "..\hnCommon\hn2dDiseaseDef.h"
#include "..\HighAccConvertPlane\hnHighAcc2Plane.h"
#include "..\HighAccConvertPlane\HighAccuracyPositioning.h" 
#include "..\hnPavementCreate3d\hnPavementCamReader.h"
#include "..\hnPavementCreate3d\hnPavementImageInfo.h"
#include "hnCalRoadGeometry.h"
#include "hnGeometryCalculation.h"
#include <QProgressDialog>
#include <QProgressBar>
#include <QPlainTextEdit>
#include <QLabel>
#include <QRegExp>
#include <QSet>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QTextEdit>
#include <QVBoxLayout>
#include "../hnApplication/hnDiseaseService.h"
#include "../hnQtCommon/hnCenterToast.h"
#include "../hnQtCommon/BusyLoadingDialog.h"
#include "hnGjConvertSourceService.h"
#include "hnGjExportModeDialog.h"
#include "hnGjBatchDialog.h"
#include "hnReportProjectInfo.h"
#include "hn2dDiseaseExchangeService.h"
#include "hnDiseaseSeamRepair.h"
#include "hnDiseaseAreaReview.h"
#include "hnLedgerReportPlan.h"
#include <QDialogButtonBox>
using namespace hnApp;
using namespace hnPro;

static ImageDisplayAdjustments readImageDisplayAdjustments(const QString& projectPath)
{
	ImageDisplayAdjustments adjustments;
	if (projectPath.isEmpty()) return adjustments;
	QSettings settings(QDir(projectPath).filePath(QStringLiteral("ImageDisplayAdjust.ini")), QSettings::IniFormat);
	settings.beginGroup(QStringLiteral("ImageDisplay"));
	adjustments.brightness = qBound(-100, settings.value(QStringLiteral("Brightness"), 0).toInt(), 100);
	adjustments.contrast = qBound(0, settings.value(QStringLiteral("Contrast"), 100).toInt(), 200);
	adjustments.sharpen = qBound(0, settings.value(QStringLiteral("Sharpen"), 0).toInt(), 100);
	settings.endGroup();
	return adjustments;
}

static void writeImageDisplayAdjustments(const QString& projectPath, const ImageDisplayAdjustments& adjustments)
{
	if (projectPath.isEmpty()) return;
	QSettings settings(QDir(projectPath).filePath(QStringLiteral("ImageDisplayAdjust.ini")), QSettings::IniFormat);
	settings.beginGroup(QStringLiteral("ImageDisplay"));
	settings.setValue(QStringLiteral("Brightness"), qBound(-100, adjustments.brightness, 100));
	settings.setValue(QStringLiteral("Contrast"), qBound(0, adjustments.contrast, 200));
	settings.setValue(QStringLiteral("Sharpen"), qBound(0, adjustments.sharpen, 100));
	settings.endGroup();
	settings.sync();
}

static double projectDistanceFromRightEdge(hnPro::hnProject* project, double sourcePixelX)
{
	if (!project)
	{
		return 0.0;
	}
	const double width = project->effectiveRoadWidth();
	const double sourceDistance = project->isLineCameraProject()
		? project->getLineCameraInfo().distanceFromRight(sourcePixelX)
		: qBound(0.0, width - sourcePixelX * project->getCurProSetInfo().dRadioX, width);
	// 与统计表一致，输出病害中心到水平镜像后显示右侧的距离。
	const bool mirrored = project->get2DProject() && project->get2DProject()->getIsHMirrored();
	return mirrored ? qBound(0.0, width - sourceDistance, width) : sourceDistance;
}

static bool ensureLineCameraAreasForRecentProjects(std::vector<hnCommon::hnProjectDataInfo>& projects, QWidget* parent)
{
	QVector<hnPro::hnLineCameraInfo> pendingAreas;
	for (hnCommon::hnProjectDataInfo& data : projects)
	{
		const QString root = QString::fromLocal8Bit(data.strProjectPath);
		const QString twoDRoot = QDir(root).filePath(QString::fromLocal8Bit(data.str2DProName));
		const QString projectRoot = hnPro::hnLineCameraConfig::isLineCameraProject(twoDRoot) ? twoDRoot : root;
		hnPro::hnLineCameraInfo info = hnPro::hnLineCameraConfig::load(projectRoot);
		if (!info.isLineCamera)
		{
			continue;
		}
		const QString projectName = QString::fromLocal8Bit(data.str2DProName);
		if (!info.cameraConfigValid)
		{
			QMessageBox::critical(parent, QStringLiteral("线阵相机配置错误"),
				QStringLiteral("工程【%1】：%2").arg(projectName, info.errorMessage));
			return false;
		}
		if (!info.validAreaConfigured)
		{
			hnLineCameraValidAreaDialog dialog(info, parent);
			if (dialog.exec() != QDialog::Accepted)
			{
				return false;
			}
			info = dialog.selectedInfo();
			pendingAreas.append(info);
		}
		data.proSetInfo.dRoadWidth = info.roadWidthMeters();
	}

	// 所有最近工程的向导均确认后再统一落盘，取消任意一个不会留下前面工程的部分配置。
	for (const hnPro::hnLineCameraInfo& info : qAsConst(pendingAreas))
	{
		QString errorMessage;
		if (!hnPro::hnLineCameraConfig::saveValidArea(info, &errorMessage))
		{
			QMessageBox::critical(parent, QStringLiteral("保存线阵有效区域失败"), errorMessage);
			return false;
		}
	}
	return true;
}

static void normalizePreferredDiseaseDrawMode(std::vector<hnCommon::hnProjectDataInfo>& projects)
{
	for (hnCommon::hnProjectDataInfo& data : projects)
	{
		const QString root = QString::fromLocal8Bit(data.strProjectPath);
		QStringList candidates;
		candidates << QDir(root).filePath(QStringLiteral("ProjectInfo.txt"));
		const QString twoDName = QString::fromLocal8Bit(data.str2DProName);
		if (!twoDName.isEmpty())
		{
			candidates << QDir(QDir(root).filePath(twoDName)).filePath(QStringLiteral("ProjectInfo.txt"));
		}

		for (const QString& path : qAsConst(candidates))
		{
			QFile file(path);
			if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
			{
				continue;
			}
			bool preferredModeFound = false;
			QTextStream stream(&file);
			stream.setCodec("UTF-8");
			QString section;
			while (!stream.atEnd())
			{
				const QString line = stream.readLine().trimmed();
				if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']')))
				{
					section = line.mid(1, line.size() - 2).trimmed();
					continue;
				}
				if (section != QStringLiteral("二三维设置信息")
					|| !line.startsWith(QStringLiteral("病害绘制模式")))
				{
					continue;
				}
				const int colon = qMax(line.indexOf(QStringLiteral("：")), line.indexOf(QLatin1Char(':')));
				bool ok = false;
				const int mode = colon >= 0 ? line.mid(colon + 1).trimmed().toInt(&ok) : -1;
				if (ok && mode >= 0 && mode <= 2)
				{
					data.proSetInfo.nDrawType = mode;
					preferredModeFound = true;
				}
				break;
			}
			if (preferredModeFound)
			{
				break;
			}
		}
	}
}

static bool validateProjectsBeforeOpen(
	std::vector<hnCommon::hnProjectDataInfo>& projects,
	QWidget* parent)
{
	ProjectImportValidationResult validationResult;
	{
		BusyLoadingGuard validationLoading(parent, QStringLiteral("检查工程数据"),
			QStringLiteral("正在检查必需文件和图片索引，请稍后......"));
		hnProjectImportValidator validator;
		validationResult = validator.validate(projects,
			[&validationLoading](int current, int total, const QString& projectName, qint64 imageCount)
			{
				validationLoading.setMessage(
					QStringLiteral("正在检查工程 %1/%2：【%3】\n已扫描图片 %4 张")
					.arg(current).arg(total).arg(projectName).arg(imageCount));
			});
	}

	if (!validationResult.isValid())
	{
		QMessageBox messageBox(parent);
		messageBox.setWindowTitle(QStringLiteral("工程数据检查未通过"));
		messageBox.setIcon(QMessageBox::Critical);
		messageBox.setText(validationResult.errors.first());
		messageBox.setInformativeText(QStringLiteral("共发现 %1 项问题。请展开“详细信息”查看全部工程和完整路径，修复后重新导入。")
			.arg(validationResult.errors.size()));
		messageBox.setDetailedText(validationResult.errors.join(QStringLiteral("\n\n")));
		messageBox.setStandardButtons(QMessageBox::Ok);
		messageBox.setWindowFlags(messageBox.windowFlags() & ~Qt::MSWindowsFixedSizeDialogHint);
		messageBox.setSizeGripEnabled(true);
		messageBox.setMinimumSize(760, 480);
		messageBox.resize(980, 680);
		messageBox.exec();
		return false;
	}

	if (!validationResult.notices.isEmpty())
	{
		// 一个批次只显示一次非阻断提示，关闭提示后继续导入全部工程。
		QMessageBox noticeBox(parent);
		noticeBox.setWindowTitle(QStringLiteral("三维影像数据提示"));
		noticeBox.setIcon(QMessageBox::Warning);
		noticeBox.setText(QStringLiteral("部分二三维工程缺少三维影像索引，三维影像功能可能无法使用。"));
		noticeBox.setInformativeText(QStringLiteral("共发现 %1 项提示。工程将继续导入，二维功能可以正常使用；请展开“详细信息”查看工程和完整路径。")
			.arg(validationResult.notices.size()));
		noticeBox.setDetailedText(validationResult.notices.join(QStringLiteral("\n\n")));
		noticeBox.setStandardButtons(QMessageBox::Ok);
		noticeBox.setWindowFlags(noticeBox.windowFlags() & ~Qt::MSWindowsFixedSizeDialogHint);
		noticeBox.setSizeGripEnabled(true);
		noticeBox.setMinimumSize(760, 480);
		noticeBox.resize(980, 680);
		noticeBox.exec();
	}

	if (!validationResult.warnings.isEmpty())
	{
		QMessageBox warningBox(parent);
		warningBox.setWindowTitle(QStringLiteral("工程数据量较大"));
		warningBox.setIcon(QMessageBox::Warning);
		warningBox.setText(validationResult.warnings.first());
		warningBox.setInformativeText(QStringLiteral("建议减少单次导入的工程数量。是否仍然继续导入？"));
		warningBox.setDetailedText(validationResult.warnings.join(QStringLiteral("\n\n")));
		warningBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
		warningBox.setDefaultButton(QMessageBox::No);
		warningBox.setWindowFlags(warningBox.windowFlags() & ~Qt::MSWindowsFixedSizeDialogHint);
		warningBox.setSizeGripEnabled(true);
		if (warningBox.exec() != QMessageBox::Yes)
		{
			return false;
		}
	}
	// 必需项全部通过后再静默校核和备份，避免无效工程触发写入。
	hnLineImportRepair repair;
	QString qstrError;
	if (!repair.check(projects, qstrError))
	{
		if (!qstrError.isEmpty()) QMessageBox::warning(parent, QStringLiteral("工程里程校核"), qstrError);
		return false;
	}
	return true;
}

hnRoadDataProcess::hnRoadDataProcess(QWidget* parent)
	: hnRibbonMainWindow(parent), m_screenshotMode(false), m_pairAreaIssue(), m_pRel3dView(NULL), m_pHn3dView(NULL), m_DockManager(NULL), m_2dPixScrollWidget(NULL),
	m_3dPixScrollWidget(NULL), m_diseaseListWidgetDockWidget(NULL), m_diseaseListWidget(NULL), m_pStreetViewWidget(NULL)
	, m_projects(NULL), m_outExcelDialog(nullptr), m_projectConfgDialog(nullptr), m_projectDockWidget(NULL), m_projectWidget(NULL), m_IrmShowWidget(NULL), m_mapWidget(NULL)
	, m_stitchImageAct(nullptr), m_exportGJDatasAction(NULL), m_updateAllDiseasesAct(nullptr)
{
	QElapsedTimer startupTimer;
	startupTimer.start();
	qInfo().noquote() << "[HN_STARTUP][MainWindowCtorStart]";
	m_centerToast = new hnCenterToast(this);
	m_DockManager = new hn::CDockManager(this);

	// 创建工具栏
	this->createAction();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=createAction" << "elapsedMs=" << startupTimer.elapsed();

	//初始化工程相关信息
	if (!this->initProject())
	{
		qWarning() << QString::fromLocal8Bit("初始化工程信息失败");
	}
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=initProject" << "elapsedMs=" << startupTimer.elapsed();

	// 创建视图;
	this->createView();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=createView" << "elapsedMs=" << startupTimer.elapsed();

	//初始化对话框
	this->initDlg();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=initDlg" << "elapsedMs=" << startupTimer.elapsed();

	// 创建连接
	this->createConnect();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=createConnect" << "elapsedMs=" << startupTimer.elapsed();

	// 树状视图连接
	this->createTreeConnect();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=createTreeConnect" << "elapsedMs=" << startupTimer.elapsed();

	//初始化快捷键
	this->initShortCuts();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=initShortCuts" << "elapsedMs=" << startupTimer.elapsed();

	//状态栏显示
	this->statusBar()->show();

	//最大化
	this->showMaximized();

	// 读取已有布局，无效，需要实现各个dockpane的存储;
	m_factoryDockLayout = m_DockManager->saveState();
	this->readLayout();
	setupWorkspaceFeedback();
	qInfo().noquote() << "[HN_STARTUP][Step]" << "name=readLayout" << "elapsedMs=" << startupTimer.elapsed();

	//设置软件图标
	this->setWindowIcon(QIcon(":/icons/iconsNew/logo_xroe.ico"));
	qInfo().noquote() << "[HN_STARTUP][MainWindowCtorEnd]" << "totalMs=" << startupTimer.elapsed();

}

hnRoadDataProcess::~hnRoadDataProcess()
{
	// 先销毁导出窗口及其摘要定时器，避免退出时访问已释放的工程管理器。
	if (m_outExcelDialog)
	{
		delete m_outExcelDialog;
		m_outExcelDialog = nullptr;
	}
	if (m_geometryCalculationThread && m_geometryCalculationThread->isRunning())
	{
		m_geometryCalculationThread->requestCancel();
		m_geometryCalculationThread->wait();
	}
	hnDataManager::destoryDataManager();
	if (m_DockManager)
	{
		delete m_DockManager;
		m_DockManager = NULL;
	}
}

bool hnRoadDataProcess::initProject()
{
	//加载根目录  工程相关信息
	if (!loadConfigData())
		return false;
	m_projects = hnDataManager::getDataManager();
	return hnDataManager::getDataManager()->initRoadStandardInfo();

}
void hnRoadDataProcess::widgetviewActive(WId hwnd)
{
	// 当前视图窗口句柄;
	HWND active_view = (HWND)hwnd;

	// 判断当前视图是否为活动视图，如果不是则切换;
	if (hnApplication::getApp()->GetActiveView()->GetHWnd() != active_view)
	{
		// 通过窗口句柄得到当前活动视图;
		IHdView* pView = hnApplication::getApp()->getViewByHwnd(active_view);

		// 设置切换活动视图，不清空视图工具;
		if (pView)
		{
			hnApplication::getApp()->SetActiveView(pView);
			pView->Refresh();
		}
	}
}

void hnRoadDataProcess::closeEvent(QCloseEvent* e)
{
	// 先销毁导出窗口及其摘要定时器，避免退出时访问已释放的工程管理器。
	if (m_outExcelDialog)
	{
		delete m_outExcelDialog;
		m_outExcelDialog = nullptr;
	}
	// QWebEngine starts its global shutdown when the last top-level window
	// closes.  Destroy the map page first so Chromium has no live scheduler
	// clients left when ResourceDispatcherHostImpl::OnShutdown() runs.
	if (m_mapWidget)
	{
		m_mapWidget->shutdownWebEngine();
	}

	if (!m_projects->isOpenProject())
	{
		return;
	}
	hnPro::hnProject* lastProject = hnApp::hnDataManager::getDataManager()->getCurrentProject();
	//记录最后工程帧号
	const int frameNum = m_2dPixScrollWidget->getPixWidget()->getButtomFrameNumber();

	m_xrSetting->lastProjectFn = frameNum;
	m_xrSetting->lastProjectName = lastProject->get2DProName();

	m_projects->closeProject();
	this->saveLayout();

	//保存工程信息 供最近工程使用 
	m_xrSetting->writeData();
}

void hnRoadDataProcess::showEvent(QShowEvent* event)
{
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][MainWindowShow]"
		<< "time=" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz")
		<< "visible=" << isVisible()
		<< "active=" << isActiveWindow()
		<< "minimized=" << isMinimized()
		<< "maximized=" << isMaximized()
		<< "fullScreen=" << isFullScreen()
		<< "geo=" << QString("%1,%2,%3,%4").arg(geometry().x()).arg(geometry().y()).arg(geometry().width()).arg(geometry().height());
#endif
	this->setAttribute(Qt::WA_Mapped);
	QWidget::showEvent(event);
}

void hnRoadDataProcess::saveLayout()
{
	// 设置配置参数路径;
	//QString strAppDirPath = QCoreApplication::applicationDirPath();
	QString strAppDirPath = MyCommonMethods::GetUserPath();
	QString strLayoutPath = strAppDirPath + "/Layout.ini";
	QFile file(strLayoutPath);
	if (file.open(QIODevice::WriteOnly))
	{
		QDataStream out(&file);
		out << m_DockManager->saveState();
		file.close();
	}
}

void hnRoadDataProcess::readLayout()
{
	QString baseAppDirPath = QCoreApplication::applicationDirPath() + "/Layout.ini";
	QString strAppDirPath = MyCommonMethods::GetUserPath();
	QString strLayoutPath = strAppDirPath + "/Layout.ini";
	if (QFileInfo::exists(strLayoutPath) == false)
	{
		//不存在就复制过去
		QFile::copy(baseAppDirPath, strLayoutPath);
		if (QFileInfo::exists(strLayoutPath) == false)
		{
			return;
		}
	}

	// 读取数据;
	QFile file(strLayoutPath);
	if (file.open(QIODevice::ReadOnly))
	{
		QByteArray arry;
		QDataStream out(&file);
		out >> arry;
		file.close();

		m_DockManager->restoreState(arry);
	}
}

// 创建视图
void hnRoadDataProcess::createView()
{
	// 创建局部点云视图;
	if (!m_pRel3dView)
	{
		m_pRel3dView = new hnWidget3DView(this);
	}

	// 创建Dock
	m_Doc3dOtherViewDock = new hn::CDockWidget(QStringLiteral("局部点云视图"), this);

	// 设置对象停靠属性;
	hn::CDockWidget::DockWidgetFeatures tFeatures = hn::CDockWidget::NoDockWidgetFeatures;
	tFeatures |= hn::CDockWidget::DockWidgetFloatable;
	tFeatures |= hn::CDockWidget::DockWidgetMovable;
	tFeatures |= hn::CDockWidget::DockWidgetClosable;


	m_Doc3dOtherViewDock->setFeatures(tFeatures);
	m_Doc3dOtherViewDock->setWidget(m_pRel3dView);
	m_Doc3dOtherViewDock->setHidden(false);

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_Doc3dOtherViewDock);
	m_pShowPaneMenu->addAction(m_Doc3dOtherViewDock->toggleViewAction());

	// 初始化全局点云对象;
	if (m_pRel3dView != NULL)
	{
		// 初始化视图;
		IHdView* pView = hnApplication::getApp()->new3DView((HWND)m_pRel3dView->winId());

		// 初始化失败退出;
		if (pView == NULL)
		{
			QMessageBox::information(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("初始化视图失败"),
				QString::fromLocal8Bit("确定"));
			exit(0);
		}

		// 视图名称设置;
		pView->SetName("局部点云视图");

		// 设置当前视图工具为"hdFramework.hdToolFly";
		hnApplication::getApp()->SetCurrentTool(COMMAND_3D_CAMERA);
	}

	// 三维绝对视图;
	if (!m_pHn3dView)
	{
		m_pHn3dView = new hnWidget3DView(this);
	}

	// 停靠三维绝对视图;
	m_Doc3dViewDock = new hn::CDockWidget(QStringLiteral("全局点云视图"), this);
	m_Doc3dViewDock->setFeatures(tFeatures);
	m_Doc3dViewDock->setWidget(m_pHn3dView);

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_Doc3dViewDock);
	m_pShowPaneMenu->addAction(m_Doc3dViewDock->toggleViewAction());

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_Doc3dViewDock);

	auto action = m_pHn3dView->toggleViewAction();
	action->setText(QStringLiteral("三维绝对视图"));
	m_pShowPaneMenu->addAction(action);

	// 初始化三维widget对象;
	if (m_pHn3dView != NULL)
	{
		// 初始化视图;
		IHdView* pView = hnApplication::getApp()->new3DView((HWND)m_pHn3dView->winId());

		// 初始化失败退出;
		if (pView == NULL)
		{
			QMessageBox::information(this, QString::fromLocal8Bit("警告"),
				QString::fromLocal8Bit("初始化三维绝对视图失败"),
				QString::fromLocal8Bit("确定"));
			exit(0);
		}

		// 视图名称设置;
		pView->SetName("全局点云视图");

		// 设置当前视图工具为"hdFramework.hdToolFly";
		hnApplication::getApp()->SetCurrentTool(COMMAND_3D_CAMERA);
	}

	// 路面破损影像视图;
	if (!m_2dPixScrollWidget)
	{
		//hnApplication::getApp()->newRaodDamageContinousBrowserPixWidget();
		m_2dPixScrollWidget = hnApplication::getApp()->newRaodDamageContinousBrowserPixWidget();
	}
	if (m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
	{
		m_2dPixScrollWidget->getPixWidget()->setSingleFrameNavigationEnabled(m_xrSetting->wheelScrollOneImage);
	}

	// 停靠路面影像视图;
	m_2dPixScrollDocWidget = new hn::CDockWidget(QStringLiteral("路面影像视图"), this);
	m_2dPixScrollDocWidget->setFeatures(tFeatures);
	m_2dPixScrollDocWidget->setWidget(m_2dPixScrollWidget);
	//m_2dPixScrollDocWidget->setMinimumWidth(550);

#if 0
	// 在绘图区上方添加工具按钮
	QToolBar* toolBar = new QToolBar();
	const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
		QIcon(QStringLiteral(":/icons/iconsNew/导入工程.png")));
	QAction* act = new QAction(projectIcon, QStringLiteral("&导入"), this);
	toolBar->addAction(act);
	m_2dPixScrollDocWidget->setToolBar(toolBar);
#endif

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_2dPixScrollDocWidget);
	m_pShowPaneMenu->addAction(m_2dPixScrollDocWidget->toggleViewAction());

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_2dPixScrollDocWidget);
	m_pShowPaneMenu->addAction(m_2dPixScrollDocWidget->toggleViewAction());

	// 点云影像视图;
	if (!m_3dPixScrollWidget)
	{
		m_3dPixScrollWidget = hnApplication::getApp()->new3DImageViewWidget();
	}
	if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
	{
		m_3dPixScrollWidget->getPixWidget()->setSingleFrameNavigationEnabled(m_xrSetting->wheelScrollOneImage);
	}

	// 停靠点云影像视图;
	m_3dPixScrollDocWidget = new hn::CDockWidget(QStringLiteral("点云影像视图"), this);
	m_3dPixScrollDocWidget->setFeatures(tFeatures);
	m_3dPixScrollDocWidget->setWidget(m_3dPixScrollWidget);
    connect(m_3dPixScrollDocWidget, &hn::CDockWidget::viewToggled, this, [this](bool open)
    {
        auto* pix = m_3dPixScrollWidget->getPixWidget();
        pix->setSdkBrowseActive(open);
        if (open && hnDataManager::getDataManager()->isOpenProject())
        {
            auto project = hnDataManager::getDataManager()->getCurrentProject();
            if (project && project->get2DProject() && project->get3DProject())
                pix->scrollBottomToEncoderMile(qMax(0.0, m_2dPixScrollWidget->getPixWidget()->currentBottomEncoderMile() - project->get2d3dMileDiff()));
            pix->refreshSdkDiseaseLayer();
        }
    });
	//m_3dPixScrollDocWidget->setMinimumWidth(550);

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_3dPixScrollDocWidget);
	m_pShowPaneMenu->addAction(m_3dPixScrollDocWidget->toggleViewAction());

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_3dPixScrollDocWidget);
	m_pShowPaneMenu->addAction(m_3dPixScrollDocWidget->toggleViewAction());

    // 分析面板独立于原有局部/全局点云；隐藏时不读取扫描文件。
    auto* pSurfaceDock = new hn::CDockWidget(QStringLiteral("三维路面分析"), this);
    pSurfaceDock->setFeatures(tFeatures);
    hnSurfaceRequest snapshot;
    // 两幅影像缩放比例可能不同，优先跟随用户刚刚滚动的视图，不被程序同步回写。
    auto roadActive = QSharedPointer<bool>::create(false);
    connect(m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::signal_sdkUserBottomEncoderMileChanged,
        pSurfaceDock, [roadActive](double) { *roadActive = true; });
    connect(m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_sdkUserBottomEncoderMileChanged,
        pSurfaceDock, [roadActive](double) { *roadActive = false; });
    auto source = [this, snapshot, roadActive]() mutable -> hnSurfaceRequest
    {
        // 仅在界面线程访问当前工程，按工程缓存帧数和路径，不在滚动时遍历所有影像。
        auto* pManager = hnDataManager::getDataManager();
        auto* pProject = pManager && pManager->isOpenProject() ? pManager->getCurrentProject() : nullptr;
        if (!pProject || !pProject->get3DProject())
        {
            snapshot = hnSurfaceRequest();
            return snapshot;
        }
        auto* pScan = pProject->get3DProject();
        auto* pRoad = pProject->get2DProject();
        QString qstrRoot = QFileInfo(pScan->getXDCloudPath()).absolutePath();
        if (snapshot.root != qstrRoot || (!pRoad && !snapshot.photos.isEmpty()))
        {
            snapshot = hnSurfaceRequest();
            snapshot.root = qstrRoot;
            snapshot.frames = pScan->getAllImage().size();
        }
        snapshot.width3d = pScan->getRoadWidth();
        snapshot.flipX = pScan->getIsHMirrored();
        snapshot.flipY = pScan->getIsVMirrored();
        snapshot.diff = pProject->get2d3dMileDiff();
        if (pRoad)
        {
            snapshot.width2d = pProject->getCurProSetInfo().dRoadWidth;
            snapshot.frameLength = pRoad->_RoadImgDis;
            snapshot.photos = pRoad->getRoadPicturePath();
            QSettings direction(QDir(pProject->get2DProPath()).filePath(QStringLiteral("mirroredSetting.ini")), QSettings::IniFormat);
            snapshot.forward = direction.value(QStringLiteral("CONFIG/RoadYIncreasesWithMileage"),
                direction.value(QStringLiteral("CONFIG/VMirrored"), false)).toBool();
        }
        // 路面影像中心转为三维采集里程，点云中心已在三维坐标系内。
        if (pRoad && (!m_3dPixScrollWidget->isVisible() || (*roadActive && m_2dPixScrollWidget->isVisible())))
        {
            snapshot.center = m_2dPixScrollWidget->getPixWidget()->currentCenterEncoderMile() - snapshot.diff;
        }
        else
        {
            snapshot.center = m_3dPixScrollWidget->getPixWidget()->currentCenterEncoderMile();
        }
        return snapshot;
    };
    auto* pSurface = new hnSurfacePanel(source, pSurfaceDock);
    // 与点云影像共用里程差和工程校桩，未校桩时不将采集距离误作桩号。
    pSurface->stationAt = [this](double dMeters)
    {
        auto* pManager = hnDataManager::getDataManager();
        auto* pProject = pManager && pManager->isOpenProject() ? pManager->getCurrentProject() : nullptr;
        if (!pProject || !pProject->get3DProject() || pProject->getCurrentMilePileVector().isEmpty()) return qQNaN();
        return m_3dPixScrollWidget->getPixWidget()->encoderMileToTrueMile(dMeters);
    };
    // 两个影像窗口均沿用各自 SDK 的帧索引、镜像与人工矫正，不切换原有绘制模式。
    auto bindSurface = [pSurface](hn2d3dPixBaseWidget* pImage)
    {
        hnSurfaceLink link;
        link.owner = pImage;
        link.sample = [pImage](const QPoint& pos, double& dMeters, int& nColumn)
        {
            return pImage->surfaceSampleAt(pos, dMeters, nColumn);
        };
        link.locate = [pImage](double dMeters, int nColumn, QPoint& pos)
        {
            return pImage->surfaceMarkerAt(dMeters, nColumn, pos);
        };
        pSurface->bindImage(link);
    };
    bindSurface(m_2dPixScrollWidget->getPixWidget());
    bindSurface(m_3dPixScrollWidget->getPixWidget());
    // 病害存储的是原图坐标，投影时不再套用屏幕镜像。
    auto projectDisease = [pSurface,source](const hnRoadDiseaseInfo& disease) mutable
    {
        if (!pSurface->isVisible()) return;
        auto state = source();
        if (state.root.isEmpty()) return;
        QVector<QPolygon> shapes;
        QPolygon line;
        bool linear = disease.nDrawType == 3;
        for (const auto& rect : disease.vec3dRect)
        {
            QPolygon poly;
            for (const auto& point : { rect.p0,rect.p1,rect.p2,rect.p3 })
            {
                poly << QPoint(point.x,point.bottomEncoderMile*500+4000-point.y);
                if (linear) break;
            }
            if (linear) line << poly.first();
            else shapes << (poly << poly.first());
        }
        if (disease.vec3dRect.empty() && state.frameLength > 0)
        {
            auto settings = hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo();
            hn2d3dCoordinates coords;
            for (const auto& rect : disease.vec2dRect)
            {
                QPolygon poly;
                for (const auto& point : { rect.p0,rect.p1,rect.p2,rect.p3 })
                {
                    double begin = hnCommon::hnDiseaseFrameMile().restore(point.m_dmi,state.frameLength);
                    int row = state.forward ? point.y+1 : settings.picPixelY-point.y;
                    double dmi = begin + row*settings.dRadioY - state.diff;
                    poly << QPoint(coords.single2dXToSingle3dX(point.x),qRound(dmi*500));
                    if (linear) break;
                }
                if (linear) line << poly.first();
                else shapes << (poly << poly.first());
            }
        }
        if (line.size() > 1) shapes << line;
        pSurface->selectOutline(shapes,linear);
    };
    connect(m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::signal_selectDisease,pSurface,projectDisease);
    connect(m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_selectDisease,pSurface,projectDisease);
    pSurfaceDock->setWidget(pSurface);
    m_DockManager->addDockWidget(hn::RightDockWidgetArea, pSurfaceDock);
    pSurfaceDock->toggleView(false);
    m_pShowPaneMenu->addAction(pSurfaceDock->toggleViewAction());

	//景观影像视图;
	if (!m_pStreetViewWidget)
	{
		m_pStreetViewWidget = new hnStreetWidget();
	}

	//// 景观影像视图
	m_pDocStreetImageViewDock = new hn::CDockWidget(QStringLiteral("景观影像视图"), this);
	m_pDocStreetImageViewDock->setFeatures(tFeatures);
	m_pDocStreetImageViewDock->setWidget(m_pStreetViewWidget);

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_pDocStreetImageViewDock);
	m_pShowPaneMenu->addAction(m_pDocStreetImageViewDock->toggleViewAction());

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_pDocStreetImageViewDock);
	m_pShowPaneMenu->addAction(m_pDocStreetImageViewDock->toggleViewAction());
	//原始比例图片显示窗口
	m_originalWidget = new hnOriginalScalePixShowWidget(this);
	m_originalDocWidget = new hn::CDockWidget(QString::fromLocal8Bit("原始比例显示视图"), this);
	m_originalDocWidget->setFeatures(tFeatures);
	m_originalDocWidget->setWidget(m_originalWidget);
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_originalDocWidget);
	m_pShowPaneMenu->addAction(m_originalDocWidget->toggleViewAction());


	//病害列表窗口
	if (!m_diseaseListWidget)
	{
		m_diseaseListWidget = new hnDiseaseListWidget(this);
		m_diseaseListWidget->setWindowTitle(QStringLiteral("病害管理"));
	}

	m_diseaseListWidgetDockWidget = new hn::CDockWidget(QStringLiteral("病害管理视图"), this);
	m_diseaseListWidgetDockWidget->setFeatures(tFeatures);
	m_diseaseListWidgetDockWidget->setWidget(m_diseaseListWidget);
	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_diseaseListWidgetDockWidget);
	m_pShowPaneMenu->addAction(m_diseaseListWidgetDockWidget->toggleViewAction());


	if (!m_IrmShowWidget)
	{
		m_IrmShowWidget = new IrmActualTimeShow(this);
		m_IrmShowWidget->setWindowTitle(QStringLiteral("IRM界面"));
	}

	m_irmChartDockWidget = new hn::CDockWidget(QStringLiteral("IRM实时显示"), this);
	m_irmChartDockWidget->setFeatures(tFeatures);
	m_irmChartDockWidget->setWidget(m_IrmShowWidget);
	m_DockManager->addDockWidget(hn::BottomDockWidgetArea, m_irmChartDockWidget);
    // 曲线定位使用工程 DMI，而非经校桩舍入后的桩号。
    auto* review = m_IrmShowWidget->review();
    review->mark = [this]() { slot_markInfoSlot(); };
    connect(m_diseaseListWidget, &hnDiseaseListWidget::deleteDisease, pSurface, [pSurface]()
    {
        // 删除后不再保留旧病害的估量和轮廓。
        pSurface->selectOutline(QVector<QPolygon>(),false);
    });
    review->changed = [pSurface](int mode) { pSurface->refreshMetric(mode); };
    review->jump = [this,pSurface,pSurfaceDock](double dmi, int mode, int channel)
    {
        auto* manager = hnDataManager::getDataManager();
        if (!manager->isOpenProject()) return;
        auto* project = manager->getCurrentProject();
        if (!project) return;
        if (project->get2DProject()) m_2dPixScrollWidget->getPixWidget()->scrollToEncoderMile(dmi);
        if (!project->get3DProject()) return;
        double scanDmi = dmi - project->get2d3dMileDiff();
        if (scanDmi >= 0 && scanDmi < project->get3DProject()->getAllImage().size()*8.0)
            m_3dPixScrollWidget->getPixWidget()->scrollToEncoderMile(scanDmi);
        pSurfaceDock->toggleView(true);
        pSurface->seekMetric(dmi,mode,channel);
    };
    pSurface->report = [this,review](double dmi, double begin, double length)
    {
        m_IrmShowWidget->reloadProject();
        review->track(dmi,begin,length);
        return review->summary(dmi);
    };
    connect(m_irmChartDockWidget,&hn::CDockWidget::visibilityChanged,m_IrmShowWidget,[this](bool visible)
    {
        if (visible) m_IrmShowWidget->reloadProject();
    });
	m_pShowPaneMenu->addAction(m_irmChartDockWidget->toggleViewAction());
#ifdef 地图

	if (!m_mapWidget)
	{
		m_mapWidget = new  CustomBaiduMapView(this);
		m_mapWidget->setWindowTitle(QStringLiteral("地图显示"));
	}

	m_winMapDockWidget = new hn::CDockWidget(QStringLiteral("地图显示"), this);
	m_winMapDockWidget->setFeatures(tFeatures);
	m_winMapDockWidget->setWidget(m_mapWidget);
	m_DockManager->addDockWidget(hn::RightDockWidgetArea, m_winMapDockWidget);
	m_pShowPaneMenu->addAction(m_winMapDockWidget->toggleViewAction());
#endif // 地图
	// 创建工程管理树状视图;
	m_projectListTreeWidget = new QTreeWidget(this);
	m_projectListTreeWidget->setContextMenuPolicy(Qt::CustomContextMenu);

	//右键菜单
	m_treeWidgetRightButtonMenu = new QMenu(this);

	// 树状图设置为两列， 第二列记录工程路径并隐藏;
	m_projectListTreeWidget->setColumnCount(2);
	m_projectListTreeWidget->setColumnHidden(1, true);

	m_projectListTreeWidget->setHeaderLabel(QStringLiteral("工程列表"));
	m_projectListTreeWidget->setContextMenuPolicy(Qt::CustomContextMenu);

	// 创建Dock
	m_pDoctreeViewDock = new hn::CDockWidget(QStringLiteral("工程管理视图"), this);
	m_pDoctreeViewDock->setFeatures(tFeatures);
	m_pDoctreeViewDock->setWidget(m_projectListTreeWidget);
	m_pDoctreeViewDock->setHidden(false);

	// 根据设定的停靠位置，将dockpane添加到widget中进行管理;
	m_DockManager->addDockWidget(hn::LeftDockWidgetArea, m_pDoctreeViewDock);
	m_pShowPaneMenu->addAction(m_pDoctreeViewDock->toggleViewAction());



	if (!m_projectWidget)
	{
		m_projectWidget = new projectView(this);

	}

	m_projectDockWidget = new hn::CDockWidget(QStringLiteral("信息_校桩_打标"), this);
	m_projectDockWidget->setFeatures(tFeatures);
	m_projectWidget->setMinimumWidth(0);
	m_projectWidget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_projectDockWidget->setWidget(m_projectWidget);
	m_projectWidget->setHidden(false);
	m_projectDockWidget->setMinimumWidth(260);
	m_DockManager->addDockWidget(hn::LeftDockWidgetArea, m_projectDockWidget);
	m_pShowPaneMenu->addAction(m_projectDockWidget->toggleViewAction());

}

void hnRoadDataProcess::initDlg()
{
	m_adjustImageWidget = new adjustImageWidget(this);
	m_regionJumpDlg = new hnRegionJumpDlg(this);
	m_projectConfgDialog = new hnProjectConfig(this);
	m_dxfExportDialog = new hnDxfCaculateDialog(this);
	m_mergeLittleFrameDlg = new hnMergeLittleFrameThresholdDlg(this);
	connect(m_mergeLittleFrameDlg, &hnMergeLittleFrameThresholdDlg::previewRequested,
		this, &hnRoadDataProcess::slot_previewAidcImport);
}



// 创建工具栏
void hnRoadDataProcess::createAction()
{
	// 软件名称
	//设置主窗口标题
	setWindowTitle(QStringLiteral("公路二三维一体化数据处理平台"));
	//setWindowTitle(QStringLiteral("路况检测数据处理和分析评定系统"));
	//创建一个hnRibbonBar框架
	QSettings presentation(QDir(QCoreApplication::applicationDirPath()).filePath(
		QStringLiteral("config/Presentation.ini")), QSettings::IniFormat);
	m_screenshotMode = presentation.value(QStringLiteral("Presentation/ScreenshotMode"), false).toBool();
	hnRibbonBar* ribbon = ribbonBar();
	//设置字体属性
	QFont f = ribbon->font();
	f.setFamily("Microsoft YaHei");
	f.setPixelSize(15);
	ribbon->setFont(f);
	//ribbon->applitionButton()->setText(QStringLiteral("File"));

	// 工程管理
	//用框架创建一个分类的功能栏tab
	hnRibbonCategory* categoryProject = ribbon->addCategoryPage(QStringLiteral("工程管理"));
	//创建功能栏下的工具栏
	createProCategory(categoryProject);
	// 数据处理
	hnRibbonCategory* categoryGD = ribbon->addCategoryPage(QStringLiteral("病害处理"));
	createDataProcessCategory(categoryGD);
	this->createDataBaseMgrCategory(categoryGD);
	//// 数据库管理
	//hnRibbonCategory* dataBaseMgrCategory = ribbon->addCategoryPage(QStringLiteral("数据库管理"));


	// 数据输出
	hnRibbonCategory* categoryView = ribbon->addCategoryPage(QStringLiteral("数据输出"));
	createOutputCategory(categoryView); 


	if (!m_screenshotMode)
	{
	    hnRibbonCategory* commonPage = ribbon->addCategoryPage(QStringLiteral("公共功能"));
	    hnRibbonPannel* recognition = commonPage->addPannel(QStringLiteral("自动识别工具"));
	    QAction* manualSamples = new QAction(QIcon(QStringLiteral(":/icons/iconsNew/添加病害.png")), QStringLiteral("导出路面人工病害"), this);
	    manualSamples->setToolTip(QStringLiteral("完整导出当前工程数据库，病害仅保留人工路面病害，保存到工程根目录。"));
	    recognition->addLargeAction(manualSamples);
	    connect(manualSamples, &QAction::triggered, this, &hnRoadDataProcess::slot_exportManualRoadDiseases);
	    QAction* negativeSamples = new QAction(QIcon(QStringLiteral(":/icons/iconsNew/删除病害.png")), QStringLiteral("导出路面负样本"), this);
	    negativeSamples->setToolTip(QStringLiteral("完整导出当前工程数据库，病害仅保留用户删除的路面病害，保存到工程根目录。"));
	    recognition->addLargeAction(negativeSamples);
	    connect(negativeSamples, &QAction::triggered, this, &hnRoadDataProcess::slot_exportRoadNegativeSamples);
	}

	// 点云处理
#if 0	//功能暂未实现 暂不显示
	hnRibbonCategory* categoryTool = ribbon->addCategoryPage(QStringLiteral("点云处理"));
	createCloudCategory(categoryTool);
#endif

	//视图管理
	hnRibbonCategory* categoryOView = ribbon->addCategoryPage(QStringLiteral("视图管理"));
	createViewsCategory(categoryOView);

	// 系统
	hnRibbonCategory* categoryHelp = ribbon->addCategoryPage(QStringLiteral("系统"));
	createSystemCategory(categoryHelp);
	this->m_statusBarWidget = new statusBarWidget();
	this->statusBar()->addWidget(m_statusBarWidget, 1);
	m_statusBarWidget->setMinimumWidth(0);
	m_statusBarWidget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_statusBarWidget->setTextFormat(Qt::PlainText);
}

void hnRoadDataProcess::initShortCuts()
{
	//添加病害
	QHotkey* addDiseaseHotKey = new QHotkey(QKeySequence(Qt::Key_F1), true, this);
	connect(addDiseaseHotKey, &QHotkey::activated, this, &hnRoadDataProcess::slot_changeToAddDiseaseMode);

	//删除病害
	QHotkey* deleteDiseaseHotKey = new QHotkey(QKeySequence(Qt::Key_F2), true, this);
	connect(deleteDiseaseHotKey, &QHotkey::activated, this, &hnRoadDataProcess::slot_changeToDeleteDiseaseMode);

	//编辑病害
	QHotkey* editDiseaseHotKey = new QHotkey(QKeySequence(Qt::Key_F3), true, this);
	connect(editDiseaseHotKey, &QHotkey::activated, this, &hnRoadDataProcess::slot_changeToEditDiseaseMode);

	//移动病害
	QHotkey* moveDiseaseHotKey = new QHotkey(QKeySequence(Qt::Key_M | Qt::ShiftModifier), true, this);
	connect(moveDiseaseHotKey, &QHotkey::activated, this, &hnRoadDataProcess::slot_changeToMoveDiseaseMode);


	//合并病害
	QHotkey* mergeDiseaseHotKey = new QHotkey(QKeySequence(Qt::Key_F4), true, this);
	connect(mergeDiseaseHotKey, &QHotkey::activated, this, &hnRoadDataProcess::slot_changeToMergeDiseaseMode);

	//二三维视图矫正
	QHotkey* enterHotKey = new QHotkey(QKeySequence(Qt::Key_C | Qt::ShiftModifier), true, this);

	connect(enterHotKey, &QHotkey::activated, [this]() {

		if (m_2dPixScrollWidget->getPixWidget()->getMode() == hnWorkMode::GET_MILE)
		{
			const double selected2dMile = m_2dPixScrollWidget->getPixWidget()->getEncoderMile();
			const double selected3dMile = m_3dPixScrollWidget->getPixWidget()->getEncoderMile();
			if (selected2dMile < 0.0 || selected3dMile < 0.0)
			{
				QMessageBox::warning(nullptr, QString::fromLocal8Bit("提示"),
					QString::fromLocal8Bit("请先分别点击二维视图和三维视图中的同一位置，再按Shift+C 进行矫正"),
					QString::fromLocal8Bit("确定"));
				return;
			}

			double diff = selected2dMile - selected3dMile;
			auto dataManager = hnDataManager::getDataManager();
			if (dataManager->isOpenProject())
			{
				auto currentProject = dataManager->getCurrentProject();
				if (currentProject && currentProject->get3DProject())
				{
					m_2dPixScrollWidget->getPixWidget()->claerSelectPoint();
					m_3dPixScrollWidget->getPixWidget()->claerSelectPoint();
					currentProject->set2d3dMileDiff(diff);
					m_2dPixScrollWidget->getPixWidget()->refreshSdkViewState();
					m_3dPixScrollWidget->getPixWidget()->refreshSdkViewState();
					const double source2dMile = m_2dPixScrollWidget->getPixWidget()->currentBottomEncoderMile();
					syncContinuousViews(ContinuousViewSyncSource::Road2D, source2dMile);

					QMessageBox::information(nullptr, QString::fromLocal8Bit("提示"),
						QString::fromLocal8Bit("已经对二三维里程差值进行矫正"),
						QString::fromLocal8Bit("确定"));
				}
			}
		}
		});
}

// 创建连接
void hnRoadDataProcess::createConnect()
{
	// 打开工程
	connect(m_openProjectAct, &QAction::triggered, this, &hnRoadDataProcess::openProjectSlot);
	connect(m_lastProjectAct, &QAction::triggered, this, &hnRoadDataProcess::openLastProjectSlot);
	connect(m_checkProAct, &QAction::triggered, this, &hnRoadDataProcess::checkProSlot);
	//connect(m_autoDiseaseMerge, &QAction::triggered, this, &hnRoadDataProcess::slot_mergeAutoDisease);
	connect(m_openCurrentProjectDirAction, &QAction::triggered, this, &hnRoadDataProcess::slot_openCurrentProjectDir);
	connect(m_outSimpleProjectAction, &QAction::triggered, this, &hnRoadDataProcess::slot_outSimpleProject);
	connect(m_gpsMatchingAct, &QAction::triggered, this, &hnRoadDataProcess::slot_gpsMatching);
	connect(m_oShapeViewportAct, &QAction::triggered, this, &hnRoadDataProcess::slot_toStandard2View);
	connect(m_o3ShapeViewportAct, &QAction::triggered, this, &hnRoadDataProcess::slot_toStandard3View);
	connect(m_oDViewportAct, &QAction::triggered, this, &hnRoadDataProcess::slot_toStandard23View);
	connect(m_imageAdjustAct, &QAction::triggered, this, &hnRoadDataProcess::slot_openImageAdjustments);
	connect(m_adjustImageWidget, &adjustImageWidget::signal_adjustmentsPreviewChanged, this,
		[this](bool is2d, int brightness, int contrast, int sharpen) {
			ImageDisplayAdjustments adjustments;
			adjustments.brightness = brightness;
			adjustments.contrast = contrast;
			adjustments.sharpen = sharpen;
			if (is2d && m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
				m_2dPixScrollWidget->getPixWidget()->setSdkImageAdjustments(adjustments);
			if (!is2d && m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
				m_3dPixScrollWidget->getPixWidget()->setSdkImageAdjustments(adjustments);
		});
	connect(m_adjustImageWidget, &adjustImageWidget::signal_adjustmentsSaveRequested,
		this, &hnRoadDataProcess::saveProjectImageAdjustments);
	connect(m_config, &QAction::triggered, this, &hnRoadDataProcess::slot_openConfigWidget);
	connect(m_openUserDirectoryAct, &QAction::triggered, this, &hnRoadDataProcess::slot_openUserDirectory);
	connect(m_AboutInfoAct, &QAction::triggered, this, &hnRoadDataProcess::slot_aboutInfosWidget);
	connect(m_reimportMileagePilesAndMarksAct, &QAction::triggered,
		this, &hnRoadDataProcess::slot_reimportMileagePilesAndMarks);


	connect(m_HelperAct, &QAction::triggered, this, &hnRoadDataProcess::slot_oepnCourseDocument);
	connect(m_outExcel, &QAction::triggered, this, &hnRoadDataProcess::slot_outputExcel);
	connect(m_adjustLineCameraAreaAct, &QAction::triggered, this, &hnRoadDataProcess::slot_adjustLineCameraArea);
	connect(m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::signal_lineCameraAreaAdjustmentStateChanged,
		this, [this](bool active) {
			const bool enabled = !active;
			m_projectListTreeWidget->setEnabled(enabled);
			m_openProjectAct->setEnabled(enabled);
			m_lastProjectAct->setEnabled(enabled);
			m_addDiseaseAct->setEnabled(enabled);
			m_deleteDiseaseAct->setEnabled(enabled);
			m_editDiseaseAct->setEnabled(enabled);
			m_combineDiseaseAct->setEnabled(enabled);
			m_addFacetsDiseaseAct->setEnabled(enabled);
			m_addLineDiseaseAct->setEnabled(enabled);
			m_clearAllDiseasesAct->setEnabled(enabled);
			if (m_updateAllDiseasesAct) m_updateAllDiseasesAct->setEnabled(enabled);
			m_input2dDiseaseAct->setEnabled(enabled);
			m_inputSmartDiseaseAct->setEnabled(enabled);
			m_outExcel->setEnabled(enabled);
			m_adjustLineCameraAreaAct->setEnabled(enabled && hnDataManager::getDataManager()->getCurrentProject() &&
				hnDataManager::getDataManager()->getCurrentProject()->isLineCameraProject());
		});
#ifdef DEBUG
	connect(m_allResultDatasAction, &QAction::triggered, this, &hnRoadDataProcess::slot_outAllResultDatas);

#endif // DEBUG

	connect(m_mergeProjectExcelAct, &QAction::triggered, this, &hnRoadDataProcess::slot_outMergeExcel);

	connect(m_projectListTreeWidget, &QTreeWidget::itemDoubleClicked, this, &hnRoadDataProcess::slot_dClickTreeItem);
	connect(m_projectListTreeWidget, &QTreeWidget::itemSelectionChanged, this, &hnRoadDataProcess::slot_selectNodeChange);
	connect(m_projectListTreeWidget, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(slot_showContextMenu(QPoint)));
	connect(m_markInfoAct, &QAction::triggered, this, &hnRoadDataProcess::slot_markInfoSlot);
	//connect(m_mileCorrectAct, &QAction::triggered, this, &hnRoadDataProcess::slot_mileCorrectSlot);

	connect(m_calculateAct, &QAction::triggered, this, &hnRoadDataProcess::slot_calculateIrm);
	connect(m_clearIRMAct, &QAction::triggered, this, &hnRoadDataProcess::slot_clearIrm);
	connect(m_ComputeGeoaligAction, &QAction::triggered, this, &hnRoadDataProcess::slot_compute);

	//影像生成
	connect(m_stitchImageAct, &QAction::triggered, this, &hnRoadDataProcess::slot_stitchImages);
	connect(m_createImageAct, &QAction::triggered, this, &hnRoadDataProcess::createImageSlot);

	//裁切功能
	connect(m_cutImageAct, &QAction::triggered, this, &hnRoadDataProcess::slot_cutImage);

	//列表删除病害后,界面刷新 
	connect(this->m_diseaseListWidget,
		&hnDiseaseListWidget::deleteDisease,
		this->m_2dPixScrollWidget->getPixWidget(),
		&hn2dPixWidget::slot_deleteDisease
	);
	connect(this->m_diseaseListWidget,
		&hnDiseaseListWidget::deleteDisease,
		this->m_3dPixScrollWidget->getPixWidget(),
		&hn3dPixWidget::slot_deleteDisease
	);

	//添加病害后，病害列表刷新
	//connect(this->m_2dPixScrollWidget->getPixWidget(),
	//	&hn2dPixWidget::signal_addDisease,
	//	this->m_diseaseListWidget,
	//	&hnDiseaseListWidget::addDisease);

	//connect(this->m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_addDisease,
	//	this->m_diseaseListWidget, QOverload<const hnRoadDiseaseInfo &, bool>::of(&hnDiseaseListWidget::addDisease));

	//connect(this->m_pStreetViewWidget, &hnStreetWidget::signal_addDisease,
	//	this->m_diseaseListWidget, &hnDiseaseListWidget::addDisease);



	// 添加病害后， 所有窗口都刷新
	/*connect(this->m_2dPixScrollWidget->getPixWidget(),
		&hn2dPixWidget::signal_addDisease, this, &hnRoadDataProcess::updatePixWidget);
	connect(this->m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_addDisease,
		this, &hnRoadDataProcess::updatePixWidget);
	connect(this->m_pStreetViewWidget, &hnStreetWidget::signal_addDisease,
		this, &hnRoadDataProcess::updatePixWidget);
	*/

	// Sync disease selection to the other view and the list. The source view has
	// already applied the user action and must not rebuild its SDK layer a second time.
	auto syncDiseaseSelectionFromView = [this](const hnRoadDiseaseInfo& disease, bool sourceIs2d)
		{
			if (this->m_isDiseaseSelectionSync)
			{
				return;
			}
			QScopedValueRollback<bool> selectionGuard(this->m_isDiseaseSelectionSync, true);

			if (this->m_diseaseListWidget)
			{
				this->m_diseaseListWidget->slot_selectDisease(disease);
			}
			auto applySelectionToTarget = [&disease](hn2d3dPixBaseWidget* target)
				{
					if (!target)
					{
						return;
					}
					target->setSelectedDisease(disease);
					if (disease.nID >= 0)
					{
						// Existing diseases can be outside the target view's visible mileage range.
						// Center after the selection layer is rebuilt so the visual state is observable.
						QTimer::singleShot(0, target, [target, disease]()
							{
								target->centerSdkDiseaseInView(disease);
							});
					}
				};

			if (!sourceIs2d && this->m_2dPixScrollWidget && this->m_2dPixScrollWidget->getPixWidget())
			{
				applySelectionToTarget(this->m_2dPixScrollWidget->getPixWidget());
			}
			if (sourceIs2d && this->m_3dPixScrollWidget && this->m_3dPixScrollWidget->getPixWidget())
			{
				applySelectionToTarget(this->m_3dPixScrollWidget->getPixWidget());
			}
		};
	connect(this->m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::signal_selectDisease,
		this, [syncDiseaseSelectionFromView](const hnRoadDiseaseInfo& disease)
		{
			syncDiseaseSelectionFromView(disease, true);
		});
	connect(this->m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_selectDisease,
		this, [syncDiseaseSelectionFromView](const hnRoadDiseaseInfo& disease)
		{
			syncDiseaseSelectionFromView(disease, false);
		});


	/*connect(this->m_diseaseListWidget , &hnDiseaseListWidget::signal_updateView, this , &hnRoadDataProcess::updatePixWidget);*/



	//删除病害后，病害列表刷新
	//connect(this->m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_deleteDisease,
	//	this->m_diseaseListWidget, QOverload<const hnRoadDiseaseInfo &>::of(&hnDiseaseListWidget::deleteDisease));
	//connect(this->m_2dPixScrollWidget->getPixWidget(),
	//	&hn2dPixWidget::signal_deleteDisease,
	//	this->m_diseaseListWidget,
	//	&hnDiseaseListWidget::deleteDisease);
	/*connect(this->m_pStreetViewWidget, &hnStreetWidget::signal_deleteDisease,
		this->m_diseaseListWidget, &hnDiseaseListWidget::deleteDisease);*/

		//二维视图滚动条变化，更新打标 较桩界面
	connect(this->m_2dPixScrollWidget, &hn2dPixScrollWidget::signal_roadMileAndDmiChanged,
		m_projectWidget, &projectView::slot_updateMileAndDmi);
	//二维视图滚动条变化，更新IRM界面
	connect(this->m_2dPixScrollWidget, &hn2dPixScrollWidget::signal_roadMileAndDmiChanged,
		m_IrmShowWidget, &IrmActualTimeShow::slot_updateIriFormSlots);

	connect(m_projectWidget, &projectView::signal_updateAllWidget, [this]()
		{

			//// 加载当前工程路面影像
			this->m_2dPixScrollWidget->loadRoadPicture();


			// 加载三维影像
			if (hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_2D_TYPE)
			{
				m_3dPixScrollWidget->load3dImage();
			}
			this->m_diseaseListWidget->updateAllDiseases();
		});

	connect(m_projectWidget, &projectView::signal_updateAllWidget, this, &hnRoadDataProcess::updateAllWidget);

	//病害列表发出帧序号改变的信号   路面显示窗口对应跳转
	connect(this->m_diseaseListWidget, &hnDiseaseListWidget::signal_road2dFrameIdxChanged,
		[this](double encoderMile) {
			ViewPerformanceScope jumpScope(m_2dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder(), QStringLiteral("list_jump"));
			m_2dPixScrollWidget->getPixWidget()->setSdkLinkedNavigationPreview(false);
			const double targetMile = qMax(0.0, encoderMile);
			this->m_2dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(targetMile);
			syncContinuousViews(ContinuousViewSyncSource::Road2D, targetMile);
		});

	connect(this->m_diseaseListWidget, &hnDiseaseListWidget::signal_setDiseaseIsChecked,
		[this](const hnRoadDiseaseInfo& disease) {
			ViewPerformanceScope selectionScope(m_2dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder(), QStringLiteral("list_selection"));
			this->m_2dPixScrollWidget->getPixWidget()->setSelectedDisease(disease);
			this->m_3dPixScrollWidget->getPixWidget()->setSelectedDisease(disease);
			const int ticket = ++m_diseaseNavigationTicket;
			QTimer::singleShot(0, this, [this, disease, ticket]() {
                if (ticket != m_diseaseNavigationTicket
                    || !hnDataManager::getDataManager()->isOpenProject()) return;
				this->m_2dPixScrollWidget->getPixWidget()->centerSdkDiseaseInView(disease);
				this->m_3dPixScrollWidget->getPixWidget()->centerSdkDiseaseInView(disease);
				});
			updatePixWidget();
		});
    connect(m_diseaseListWidget, &hnDiseaseListWidget::signal_navigationPerformance,
        this, [this](double ms)
    {
        auto* recorder = m_2dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder();
        if (!recorder) recorder = m_3dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder();
        if (recorder) recorder->record(QStringLiteral("list_key_navigation"), ms);
    });
    connect(m_diseaseListWidget, &hnDiseaseListWidget::signal_prefetchDiseaseMiles,
        this, [this](const QVector<double>& miles, bool source2d)
    {
        auto project = hnDataManager::getDataManager()->getCurrentProject();
        if (!project) return;
        QVector<double> miles2d;
        QVector<double> miles3d;
        const double diff = project->get2d3dMileDiff();
        for (double mile : miles)
        {
            miles2d.append(qMax(0.0, source2d ? mile : mile + diff));
            miles3d.append(qMax(0.0, source2d ? mile - diff : mile));
        }
        if (project->get2DProject()) m_2dPixScrollWidget->getPixWidget()->prefetchEncoderMiles(miles2d);
        if (project->get3DProject()) m_3dPixScrollWidget->getPixWidget()->prefetchEncoderMiles(miles3d);
    });
	connect(hnDataManager::getDataManager()->getDiseaseService(), &hnDiseaseService::diseaseDeleted,
		this, [this](const hnRoadDiseaseInfo&) {
			this->m_2dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
			this->m_3dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
			updatePixWidget();
		});

	//三维
	connect(m_diseaseListWidget, &hnDiseaseListWidget::signal_road3dFrameIdxChanged, [this](double encoderMile) {
		m_3dPixScrollWidget->getPixWidget()->setSdkLinkedNavigationPreview(false);
		const double targetMile = qMax(0.0, encoderMile);
		m_3dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(targetMile);
		syncContinuousViews(ContinuousViewSyncSource::Road3D, targetMile);
		});

	connect(this->m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::signal_statusInfoChanged,
		this->m_statusBarWidget, QOverload<const QString&>::of(&statusBarWidget::updateLabelTextSlot));
	connect(this->m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_statusInfoChanged,
		this->m_statusBarWidget, QOverload<const QString&>::of(&statusBarWidget::updateLabelTextSlot));

	// 只有用户操作触发跨视图同步，程序滚动产生的普通bottom 信号只用于状态刷新，避免 2D/3D 来回追赶。
	connect(this->m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::signal_sdkUserBottomEncoderMileChanged,
		this, [this](double source2dMile)
		{
			syncContinuousViews(ContinuousViewSyncSource::Road2D, source2dMile);
		});

	connect(this->m_3dPixScrollWidget->getPixWidget(), &hn3dPixWidget::signal_sdkUserBottomEncoderMileChanged,
		this, [this](double source3dMile)
		{
			syncContinuousViews(ContinuousViewSyncSource::Road3D, source3dMile);
		});

	//切换三维浏览模式
	connect(this->m_3dGrayModeAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeGray3dMode);
	connect(this->m_3dRgbModeAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeRgb3dMode);

	//清空所有病害
	connect(this->m_backupsDatabaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_backupsDatabase);
	connect(this->m_viewResultDataAct, &QAction::triggered, this, &hnRoadDataProcess::slot_viewResultData);
	connect(this->m_clearAllDiseasesAct, &QAction::triggered, this, &hnRoadDataProcess::slot_clearAllDiseases);
	//	connect(this->m_updateAllDiseasesAct, &QAction::triggered, this, &hnRoadDataProcess::slot_updateDiseaseDatabase);
	connect(this->m_updateDatabase, &QAction::triggered, this, &hnRoadDataProcess::slot_updateDatabase);

#pragma region SDKViewMapping
	//二维视图滚动条变化，更新三维视图
	connect(this->m_pStreetViewWidget, &hnStreetWidget::signal_imageIdxChanged,
		this, &hnRoadDataProcess::slot_streetWidgetFrameIdxChanged, Qt::UniqueConnection);
#pragma endregion

	//二维三维发送信号，原始比例更新视图
	connect(m_2dPixScrollWidget->getPixWidget(), &hn2dPixWidget::sig_mousePosImageChanged,
		m_originalWidget, &hnOriginalScalePixShowWidget::slot_updatePix);
	connect(m_3dPixScrollWidget->getPixWidget(), &hn2dPixWidget::sig_mousePosImageChanged,
		m_originalWidget, &hnOriginalScalePixShowWidget::slot_updatePix);

	connect(m_pStreetViewWidget->getLeftPixWidget(), &hnStreetCameraView::sig_mousePosImageChanged,
		m_originalWidget, &hnOriginalScalePixShowWidget::slot_updatePix);
	connect(m_pStreetViewWidget->getRightPixWidget(), &hnStreetCameraView::sig_mousePosImageChanged,
		m_originalWidget, &hnOriginalScalePixShowWidget::slot_updatePix);

	//原始比例窗口大小变化，通知二维三维视图
	connect(m_originalWidget, &hnOriginalScalePixShowWidget::sig_widgetSizeChanged, [=](int w, int h) {
		m_3dPixScrollWidget->getPixWidget()->setOriginalWidgetWidthHeight(w, h);
		m_2dPixScrollWidget->getPixWidget()->setOriginalWidgetWidthHeight(w, h);
		m_pStreetViewWidget->getLeftPixWidget()->setOriginalWidgetWidthHeight(w, h);
		m_pStreetViewWidget->getRightPixWidget()->setOriginalWidgetWidthHeight(w, h);
		});




	//二维 对话框对比度调整  对应视图更新
	//里程跳转对话框 发送跳转信号，二维视图跳转
	// todo三维跳转
	connect(m_regionJumpDlg, &hnRegionJumpDlg::signal_updateScrollValue,
		[this](double encoderMile) {
			const double targetMile = qMax(0.0, encoderMile);
			m_2dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(targetMile);
			syncContinuousViews(ContinuousViewSyncSource::Road2D, targetMile);
		});

	connect(m_regionJumpDlg, &hnRegionJumpDlg::signal_road3dFrameIdxChanged,
		[this](double encoderMile) {
			const double targetMile = qMax(0.0, encoderMile);
			m_3dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(targetMile);
			syncContinuousViews(ContinuousViewSyncSource::Road3D, targetMile);
		});

	connect(m_projectWidget, &projectView::signal_jumpToMile, this, &hnRoadDataProcess::slot_jumpToMile);
	connect(m_projectWidget, &projectView::signal_jumpToMark, this, &hnRoadDataProcess::slot_jumpToMark);

	// Old frame-index jump signals are no longer connected; slot_jumpToMile scrolls the SDK view directly.

	connect(this, &hnRoadDataProcess::signal_updateProject, this->m_projectWidget, &projectView::slot_updateProjectSetting);
	//镜像
	connect(m_projectConfgDialog, &hnProjectConfig::signal_Mirrored, this, &hnRoadDataProcess::slot_widgetMirrored);

	//深度计算设置
	connect(m_projectConfgDialog, &hnProjectConfig::signal_isDepthCaculate, this, &hnRoadDataProcess::slot_setDepthCaculate);
	connect(m_projectConfgDialog, &hnProjectConfig::signal_autoPlayIntervalChanged,
		m_2dPixScrollWidget, &hnContinuouslyBrowsePixWidget::setAutoPlayIntervalMs);
	connect(m_projectConfgDialog, &hnProjectConfig::signal_autoPlayIntervalChanged,
		m_3dPixScrollWidget, &hnContinuouslyBrowsePixWidget::setAutoPlayIntervalMs);
	connect(m_projectConfgDialog, &hnProjectConfig::signal_wheelScrollOneImageChanged, this, [this](bool enabled)
		{
			if (m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
			{
				m_2dPixScrollWidget->getPixWidget()->setSingleFrameNavigationEnabled(enabled);
			}
			if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
			{
				m_3dPixScrollWidget->getPixWidget()->setSingleFrameNavigationEnabled(enabled);
			}
		});
	connect(m_projectConfgDialog, &hnProjectConfig::signal_useThumbnailPreviewChanged, this, [this](bool enabled)
	{
		if (m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
			m_2dPixScrollWidget->getPixWidget()->setSdkThumbnailPreviewEnabled(enabled);
		if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
			m_3dPixScrollWidget->getPixWidget()->setSdkThumbnailPreviewEnabled(enabled);
	});

#ifdef 地图

	connect(this, &hnRoadDataProcess::signal_loadBaiduMap, m_mapWidget, &CustomBaiduMapView::signal_loadBaiDuMap);

#endif // 百度地图


}

// 树状视图连接
void hnRoadDataProcess::createTreeConnect()
{

}

// 创建工程管理模块工具栏
hnRibbonPannel* hnRoadDataProcess::createPresentationPannel(hnRibbonCategory* page, const QString& title)
{
	const QStringList visiblePannels = QStringList()
		<< QStringLiteral("工程管理") << QStringLiteral("数据处理")
		<< QStringLiteral("病害交互") << QStringLiteral("报表输出")
		<< QStringLiteral("视图管理") << QStringLiteral("系统");
	// 隐藏的功能组不加入 Ribbon 布局，避免空白和折叠入口。
	if (m_screenshotMode && !visiblePannels.contains(title))
	{
		return nullptr;
	}
	return page->addPannel(title);
}

void hnRoadDataProcess::addPresentationAction(hnRibbonPannel* pannel, QAction* action)
{
	const QStringList visibleActions = QStringList()
		<< QStringLiteral("导入工程") << QStringLiteral("打开工程文件夹")
		<< QStringLiteral("最近工程") << QStringLiteral("导出简易工程")
		<< QStringLiteral("检查数据") << QStringLiteral("GPS桩号匹配")
		<< QStringLiteral("IRM计算") << QStringLiteral("添加病害(F1)")
		<< QStringLiteral("删除病害(F2)") << QStringLiteral("编辑病害(F3)")
		<< QStringLiteral("合并病害(F4)") << QStringLiteral("输出标准报表")
		<< QStringLiteral("恢复默认布局") << QStringLiteral("结束编辑")
		<< QStringLiteral("二维标准视图") << QStringLiteral("三维标准视图")
		<< QStringLiteral("二三维标准视图") << QStringLiteral("软件设置");
	QString label = action->text();
	label.remove(QLatin1Char('&'));
	if (!pannel || (m_screenshotMode && !visibleActions.contains(label)))
	{
		return;
	}
	pannel->addLargeAction(action);
}

void hnRoadDataProcess::createProCategory(hnRibbonCategory* page)
{
	//
	hnRibbonPannel* projectPanel = createPresentationPannel(page, QStringLiteral("工程管理"));

	{// 打开工程

		const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/导入工程.png")));
		m_openProjectAct = new QAction(projectIcon, QStringLiteral("&导入工程"), this);
		addPresentationAction(projectPanel, m_openProjectAct);
	}

	{
		const QIcon openProjectDirIcon = QIcon::fromTheme(QStringLiteral("openProjectDirIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/打开工程文件夹.png")));
		m_openCurrentProjectDirAction = new QAction(openProjectDirIcon, QStringLiteral("&打开工程文件夹"), this);
		addPresentationAction(projectPanel, m_openCurrentProjectDirAction);
	}
	{

		const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/最近工程.png")));
		m_lastProjectAct = new QAction(projectIcon, QStringLiteral("&最近工程"), this);
		addPresentationAction(projectPanel, m_lastProjectAct);
	}
	{
		//导出简易工程
		const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/icons/识别CP3.png")));
		m_outSimpleProjectAction = new QAction(projectIcon, QStringLiteral("&导出简易工程"), this);
		addPresentationAction(projectPanel, m_outSimpleProjectAction);
	}


	hnRibbonPannel* dataHandelPanel = createPresentationPannel(page, QStringLiteral("数据处理"));
	{
		//检查数据
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/icons/识别CP3.png")));
		m_checkProAct = new QAction(projectIcon, QStringLiteral("&检查数据"), this);
		addPresentationAction(dataHandelPanel, m_checkProAct);

	}
	{

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/icons/识别CP3.png")));
		m_gpsMatchingAct = new QAction(projectIcon, QStringLiteral("&GPS桩号匹配"), this);
		addPresentationAction(dataHandelPanel, m_gpsMatchingAct);
	}
	{// irm计算

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/IRM计算.png")));
		m_calculateAct = new QAction(projectIcon, QStringLiteral("&IRM计算"), this);
		addPresentationAction(dataHandelPanel, m_calculateAct);
	}
	{
		// irm计算 
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/IRM计算.png")));
		m_ComputeGeoaligAction = new QAction(projectIcon, QStringLiteral("&计算路面几何状况"), this);
		addPresentationAction(dataHandelPanel, m_ComputeGeoaligAction);
	}
	{// irm计算

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/清空IRM.png")));
		m_clearIRMAct = new QAction(projectIcon, QStringLiteral("&清空IRM"), this);
		addPresentationAction(dataHandelPanel, m_clearIRMAct);
	}



	hnRibbonPannel* projectChangePanel = createPresentationPannel(page, QStringLiteral("工程信息修改"));
	{
		//里程校准
		/*const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/里程校准.png")));
		m_mileCorrectAct = new QAction(projectIcon, QStringLiteral("&里程校准"), this);
		addPresentationAction(projectChangePanel, m_mileCorrectAct);*/

	}
	{

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/采集打标.png")));
		m_markInfoAct = new QAction(projectIcon, QStringLiteral("&打标信息输出"), this);
		addPresentationAction(projectChangePanel, m_markInfoAct);
	}
	{
		//二三维里程矫正
		QIcon mileCorrectIcon = QIcon::fromTheme(QStringLiteral(""),
			QIcon(QStringLiteral(":/icons/iconsNew/里程校正.png")));
		this->m_2d3dMileCorrentAct = new QAction(mileCorrectIcon, QStringLiteral("二三维里程矫正"), this);
		connect(this->m_2d3dMileCorrentAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeTo23dMileCorrectMode);
		addPresentationAction(projectChangePanel, m_2d3dMileCorrentAct);
	}

	{
		//修改工程有效桩号(绘制病害，出表桩号) 
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/icons/识别CP3.png")));
		m_changeProjectOutMileAct = new QAction(projectIcon, QStringLiteral("&多工程桩号设置"), this);
		addPresentationAction(projectChangePanel, m_changeProjectOutMileAct);

	}
	{
		QIcon lineCameraIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/icons/识别CP3.png")));
		m_adjustLineCameraAreaAct = new QAction(lineCameraIcon, QStringLiteral("调整线阵有效区域"), this);
		m_adjustLineCameraAreaAct->setToolTip(QStringLiteral("在线阵二维视图中拖动左右边界，调整有效道路区域"));
		m_adjustLineCameraAreaAct->setEnabled(false);
		// 有效区域统一在导入/打开工程界面调整，不再提供主界面按钮。
	}


	hnRibbonPannel* dataStartHandelPanel = createPresentationPannel(page, QStringLiteral("数据预处理工具"));
	{
		// 双相机拼接入口固定排在影像生成前，二维工程也可使用。
		QIcon stitchIcon(QStringLiteral(":/icons/iconsNew/影像拼接.png"));
		m_stitchImageAct = new QAction(stitchIcon, QStringLiteral("影像拼接"), this);
		m_stitchImageAct->setToolTip(QStringLiteral("双相机影像拼接"));
		addPresentationAction(dataStartHandelPanel, m_stitchImageAct);
	}
	{
		//影像生成
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
			QIcon(QStringLiteral(":/icons/iconsNew/影像生成.png")));
		m_createImageAct = new QAction(projectIcon, QStringLiteral("&影像生成"), this);
		m_createImageAct->setToolTip(QString::fromLocal8Bit("三维影像生成"));
		addPresentationAction(dataStartHandelPanel, m_createImageAct);
	}

	//裁切图片
	QIcon cutImageIcon = QIcon::fromTheme(QStringLiteral("cutImageIcon"),
		QIcon(QStringLiteral(":/icons/iconsNew/影像裁切.png")));
	m_cutImageAct = new QAction(cutImageIcon, QStringLiteral("&影像裁切"), this);
	m_cutImageAct->setToolTip(QStringLiteral("影像裁切"));
	addPresentationAction(dataStartHandelPanel, m_cutImageAct);


	{
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"), QIcon(QStringLiteral(":/Resources/icons/检查数据.png")));
		m_clearProjectAct = new QAction(projectIcon, QStringLiteral("&清除工程"), this);
#if 0	//功能未实现 暂不启用
		addPresentationAction(projectPanel, m_clearProjectAct);
#endif	
	}
	////里程跳转
	//const QIcon rigionJumpIcon = QIcon::fromTheme(QStringLiteral("rigionJumpIcon"), QIcon(QStringLiteral(":/icons/iconsNew/里程跳转.png")));
	//m_regionJumpAct = new QAction(rigionJumpIcon, QStringLiteral("&里程跳转"), this);
	//addPresentationAction(projectPanel, m_regionJumpAct);
	//connect(m_regionJumpAct, &QAction::triggered, this, &hnRoadDataProcess::slot_regionJump); 
}

// 创建数据处理模块工具栏
void hnRoadDataProcess::createDataProcessCategory(hnRibbonCategory* page)
{

	hnRibbonPannel* diseaseRibbonPannel = createPresentationPannel(page, QStringLiteral("病害管理"));
	//导入二维软件病害
	QIcon  twoDDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/导入病害.png")));
	this->m_input2dDiseaseAct = new QAction(twoDDiseaseIcon, QStringLiteral("导入二维软件病害"), this);
	connect(m_input2dDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_import2dDiseases);
	addPresentationAction(diseaseRibbonPannel, m_input2dDiseaseAct);

	//导出二维软件病害

	 QIcon  twoOutDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/导入病害.png")));
	/*this->m_output2dDiseaseAct = new QAction(twoDDiseaseIcon, QStringLiteral("导出二维软件病害"), this);
	connect(m_output2dDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_output2dDiseases);
	addPresentationAction(diseaseRibbonPannel, m_output2dDiseaseAct);*/


	//导入自动识别病害
	QIcon smartDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/导入病害.png")));
	this->m_inputSmartDiseaseAct = new QAction(smartDiseaseIcon, QStringLiteral("导入自动识别病害"), this);
	connect(m_inputSmartDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_importAidcDiseases);
	addPresentationAction(diseaseRibbonPannel, m_inputSmartDiseaseAct);


	hnRibbonPannel* diseaseMgrRibbonPannel = createPresentationPannel(page, QStringLiteral("病害交互"));

	//添加病害
	QIcon addDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/添加病害.png")));
	this->m_addDiseaseAct = new QAction(addDiseaseIcon, QStringLiteral("添加病害(F1)"), this);
	m_addDiseaseAct->setToolTip(QStringLiteral("添加病害（F1）：在影像上绘制病害；使用结束编辑返回浏览。"));
	connect(m_addDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeToAddDiseaseMode);
	addPresentationAction(diseaseMgrRibbonPannel, m_addDiseaseAct);

	//删除病害
	QIcon deleteDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/删除病害.png")));
	this->m_deleteDiseaseAct = new QAction(deleteDiseaseIcon, QStringLiteral("删除病害(F2)"), this);
	m_deleteDiseaseAct->setToolTip(QStringLiteral("删除病害（F2）：点击目标病害执行删除；使用结束编辑返回浏览。"));
	connect(m_deleteDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeToDeleteDiseaseMode);
	addPresentationAction(diseaseMgrRibbonPannel, m_deleteDiseaseAct);

	//编辑病害
	QIcon editDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/编辑病害.png")));

	this->m_editDiseaseAct = new QAction(editDiseaseIcon, QStringLiteral("编辑病害(F3)"), this);
	m_editDiseaseAct->setToolTip(QStringLiteral("F3：单击修改类型；拖动面状病害主体整体移动；拖动四角调整大小"));

	connect(this->m_editDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeToEditDiseaseMode);
	addPresentationAction(diseaseMgrRibbonPannel, m_editDiseaseAct);

	//合并病害
	QIcon combineDiseaseIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/合并病害.png")));
	this->m_combineDiseaseAct = new QAction(combineDiseaseIcon, QStringLiteral("合并病害(F4)"), this);
	m_combineDiseaseAct->setToolTip(QStringLiteral("F4：依次选择两个同绘制类型、同病害表的病害进行合并"));
	connect(this->m_combineDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeToMergeDiseaseMode);
	addPresentationAction(diseaseMgrRibbonPannel, m_combineDiseaseAct);






	hnRibbonPannel* diseaseSjModeRibbonPannel = createPresentationPannel(page, QStringLiteral("设计模式病害处理"));
	//添加控制点
	QIcon addCtrlPointIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/添加控制点.png")));
	m_addCtrlPointAct = new QAction(addCtrlPointIcon, QStringLiteral("添加控制点"), this);
	connect(m_addCtrlPointAct, &QAction::triggered, this, &hnRoadDataProcess::slot_changeAddCtrlPointMode);
	addPresentationAction(diseaseSjModeRibbonPannel, m_addCtrlPointAct);

	// 添加面状病害
	QIcon addFacetsIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/添加病害.png")));
	m_addFacetsDiseaseAct = new QAction(addFacetsIcon, QStringLiteral("添加面状病害"), this);
	addPresentationAction(diseaseSjModeRibbonPannel, m_addFacetsDiseaseAct);
	connect(m_addFacetsDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_addFacetsDiseaseMode);

	// 添加线状病害
	QIcon addLineIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/添加病害.png")));
	m_addLineDiseaseAct = new QAction(addFacetsIcon, QStringLiteral("添加线状病害"), this);
	addPresentationAction(diseaseSjModeRibbonPannel, m_addLineDiseaseAct);
	connect(m_addLineDiseaseAct, &QAction::triggered, this, &hnRoadDataProcess::slot_addLineDiseaseMode);

	// 导入控制点
	QIcon importCtrlPointsIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/导入控制点.png")));
	this->m_importCtrlPointsAction = new QAction(importCtrlPointsIcon, QStringLiteral("导入控制点"), this);
	connect(m_importCtrlPointsAction, &QAction::triggered, this, &hnRoadDataProcess::slot_importCtrlPoints);
	addPresentationAction(diseaseSjModeRibbonPannel, m_importCtrlPointsAction);

	// 导出控制点
	QIcon exportCtrlPointsIcon = QIcon::fromTheme(QStringLiteral(""),
		QIcon(QStringLiteral(":/icons/iconsNew/导出控制点.png")));
	this->m_exportCtrlPointsAction = new QAction(exportCtrlPointsIcon, QStringLiteral("导出控制点"), this);
	connect(m_exportCtrlPointsAction, &QAction::triggered, this, &hnRoadDataProcess::slot_exportCtrlPoints);
	addPresentationAction(diseaseSjModeRibbonPannel, m_exportCtrlPointsAction);
	{
		////检查数据
		//const QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"),
		//	QIcon(QStringLiteral(":/icons/icons/识别CP3.png")));
		//m_autoDiseaseMerge = new QAction(projectIcon, QStringLiteral("&自动病害拼接"), this);
		//addPresentationAction(diseaseMgrRibbonPannel, m_autoDiseaseMerge);
	}




}

void hnRoadDataProcess::createDataBaseMgrCategory(hnRibbonCategory* page)
{
	hnRibbonPannel* dataBaseMgrPanel = createPresentationPannel(page, QStringLiteral("数据库管理"));
	{
		QIcon dataBaseMgrIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/打开工程文件夹.png")));
		this->m_backupsDatabaseAct = new QAction(dataBaseMgrIcon, QStringLiteral("&管理数据库"), this);
		m_backupsDatabaseAct->setToolTip(QString::fromLocal8Bit("备份数据库，支持多人同时操作!"));
		addPresentationAction(dataBaseMgrPanel, this->m_backupsDatabaseAct);
	}
	{
		QIcon viewResultIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/打开工程文件夹.png")));
		this->m_viewResultDataAct = new QAction(viewResultIcon, QStringLiteral("&查看成果数据"), this);
		m_viewResultDataAct->setToolTip(QString::fromLocal8Bit("只读查看当前工程成果库中的工程信息、校桩、打标和 DMI 状态"));
		addPresentationAction(dataBaseMgrPanel, this->m_viewResultDataAct);
	}
	{
		QIcon dataBaseMgrIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/清空病害.png")));
		this->m_clearAllDiseasesAct = new QAction(dataBaseMgrIcon, QStringLiteral("&清空病害"), this);
		m_clearAllDiseasesAct->setToolTip(QString::fromLocal8Bit("清空数据库中的所有病害，请谨慎操作"));
		addPresentationAction(dataBaseMgrPanel, this->m_clearAllDiseasesAct);
	}


	/*const QIcon updateBaseMgrIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/编辑病害.png")));
	this->m_clearAllDiseasesAct = new QAction(updateBaseMgrIcon, QStringLiteral("&恢复已删除病害"), this);
	m_clearAllDiseasesAct->setToolTip(QString::fromLocal8Bit("恢复数据库中所有已删除人工病害，请谨慎操作"));
	addPresentationAction(dataBaseMgrPanel, this->m_clearAllDiseasesAct);*/


	/*const QIcon  dataBaseMgrIcon1 = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/更新病害.png")));
	this->m_updateAllDiseasesAct = new QAction(dataBaseMgrIcon1,QStringLiteral("&更新病害"), this);
	m_updateAllDiseasesAct->setToolTip(QString::fromLocal8Bit("将对数据路中病害几何信息重新计算，请谨慎操作"));
	addPresentationAction(dataBaseMgrPanel, this->m_updateAllDiseasesAct);
*/

	QIcon dataBaseMgrIcon0 = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/icons/移除工程.png")));
	this->m_updateDatabase = new QAction(dataBaseMgrIcon0, QStringLiteral("&更新数据库"), this);
#if 0
	addPresentationAction(dataBaseMgrPanel, this->m_updateDatabase);
#endif 
}

// 创建数据输出模块工具栏
void hnRoadDataProcess::createOutputCategory(hnRibbonCategory* page)
{
	hnRibbonPannel* exportResult = createPresentationPannel(page, QStringLiteral("报表输出"));
    hnRibbonPannel* commonOutput = createPresentationPannel(page, QStringLiteral("公共输出"));
    QAction* ledger = new QAction(QIcon(QStringLiteral(":/icons/iconsNew/project-ledger.png")), QStringLiteral("生成工程台账"), this);
    addPresentationAction(commonOutput, ledger);
    connect(ledger, &QAction::triggered, this, &hnRoadDataProcess::slot_exportProjectLedger);


	QAction* diseaseImages = new QAction(QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")), QStringLiteral("导出路面病害图像"), this);
	diseaseImages->setToolTip(QStringLiteral("按病害逐张导出带病害框和名称的图像，并生成病害信息及 GPS 表。"));
	addPresentationAction(commonOutput, diseaseImages);
	connect(diseaseImages, &QAction::triggered, this, &hnRoadDataProcess::slot_exportRoadDiseaseImages);
	QAction* streetDiseaseImages = new QAction(QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")),
		QStringLiteral("导出景观病害图像"), this);
	addPresentationAction(commonOutput, streetDiseaseImages);
	connect(streetDiseaseImages, &QAction::triggered, this, &hnRoadDataProcess::slot_exportStreetDiseaseImages);
#ifdef DEBUG
	QIcon projectDatasIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")));
	m_allResultDatasAction = new QAction(projectDatasIcon, QStringLiteral("&导出定制报表"), this);
	addPresentationAction(exportResult, m_allResultDatasAction);
#endif // DEBUG

	// 输出报表
	QIcon projectIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")));
	m_outExcel = new QAction(projectIcon, QStringLiteral("&输出标准报表"), this);
	addPresentationAction(exportResult, m_outExcel);
	QAction* routePhotos = new QAction(projectIcon, QStringLiteral("路线实景照片报送"), this);
	addPresentationAction(exportResult, routePhotos);
	connect(routePhotos, &QAction::triggered, this, &hnRoadDataProcess::slot_exportRoutePhotos);



	QAction* customStreetExport = new QAction(projectIcon, QStringLiteral("自定义景观明细"), this);
	connect(customStreetExport, &QAction::triggered, this, &hnRoadDataProcess::slot_outputCustomStreetDiseases);
	addPresentationAction(exportResult, customStreetExport);

    // 将合并操作集中到独立分组，避免与报表生成混淆。
    hnRibbonPannel* mergePanel = createPresentationPannel(page, QStringLiteral("报表合并"));
    QAction* similarReports = new QAction(QIcon(QStringLiteral(":/icons/iconsNew/merge-reports.png")), QStringLiteral("同类报表合并"), this);
    similarReports->setToolTip(QStringLiteral("按文件名关键词查找 Excel，合并指定工作表，可插入道路编号。"));
    addPresentationAction(mergePanel, similarReports);
    connect(similarReports, &QAction::triggered, this, &hnRoadDataProcess::slot_mergeSimilarReports);

	// 多工程报表合并
	QIcon mergeProjectIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")));
	m_mergeProjectExcelAct = new QAction(mergeProjectIcon, QStringLiteral("&多工程合并工具"), this);
	addPresentationAction(mergePanel, m_mergeProjectExcelAct);

	hnRibbonPannel* exportDxfResult = createPresentationPannel(page, QStringLiteral("DXF输出"));
	//导出dxf
	QIcon exportDxfIcon = QIcon::fromTheme("exportDxfIcon", QIcon(QStringLiteral(":/icons/iconsNew/导出dxf.png")));
	m_exportDxfAction = new QAction(exportDxfIcon, QStringLiteral("&导出病害展布图"), this);
	addPresentationAction(exportDxfResult, m_exportDxfAction);
	connect(m_exportDxfAction, &QAction::triggered, this, &hnRoadDataProcess::slot_exportDXf);

	QIcon exportDiseaseDxfIcon = QIcon::fromTheme("exportDxfIcon", QIcon(QStringLiteral(":/icons/iconsNew/导出dxf.png")));
	m_exportDiseaseDxfAction = new QAction(exportDiseaseDxfIcon, QStringLiteral("&导出病害矢量图"), this);
	addPresentationAction(exportDxfResult, m_exportDiseaseDxfAction);
	connect(m_exportDiseaseDxfAction, &QAction::triggered, this, &hnRoadDataProcess::slot_exportDiseaseDXf);

	QIcon exportHighAccuracyDiseaseDxfIcon = QIcon::fromTheme("exportDxfIcon", QIcon(QStringLiteral(":/icons/iconsNew/导出dxf.png")));
	m_exportHighAccuracyDiseaseDxfAction = new QAction(exportHighAccuracyDiseaseDxfIcon, QStringLiteral("&导出高精度病害矢量图"), this);
	addPresentationAction(exportDxfResult, m_exportHighAccuracyDiseaseDxfAction);
	connect(m_exportHighAccuracyDiseaseDxfAction, &QAction::triggered, this, &hnRoadDataProcess::slot_exportHighAccuracyDiseaseDXf);

	hnRibbonPannel* GJOutResult = createPresentationPannel(page, QStringLiteral("国检转换输出"));
	QIcon gjIcon = QIcon::fromTheme("exportDxfIcon", QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")));
	m_exportGJDatasAction = new QAction(gjIcon, QStringLiteral("&计算国检转换中间数据"), this);
	m_exportGJDatasAction->setEnabled(false);
	addPresentationAction(GJOutResult, m_exportGJDatasAction);
	connect(m_exportGJDatasAction, &QAction::triggered, this, &hnRoadDataProcess::slot_exportGjDatas);



	QIcon gjSoftIcon = QIcon::fromTheme("exportDxfIcon", QIcon(QStringLiteral(":/icons/iconsNew/输出报表.png")));
	m_exportGJSoftwareAction = new QAction(gjSoftIcon, QStringLiteral("&国检转换上报软件"), this);
	m_exportGJSoftwareAction->setEnabled(true);
	addPresentationAction(GJOutResult, m_exportGJSoftwareAction);
	connect(m_exportGJSoftwareAction, &QAction::triggered, this, &hnRoadDataProcess::slot_openGjSoftware);
}

// 创建点云处理模块工具栏
void hnRoadDataProcess::createCloudCategory(hnRibbonCategory* page)
{

}

void hnRoadDataProcess::createViewsCategory(hnRibbonCategory* page)
{
	hnRibbonPannel* widgetMgrPanel = createPresentationPannel(page, QStringLiteral("视图管理"));
	{
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"), QIcon(QStringLiteral(":/icons/iconsNew/二三维标准视图.png")));
		QAction* resetLayout = new QAction(projectIcon, QStringLiteral("恢复默认布局"), this);
		resetLayout->setToolTip(QStringLiteral("恢复当前工程类型的标准面板布局；只调整窗口排列。"));
		addPresentationAction(widgetMgrPanel, resetLayout);
		connect(resetLayout, &QAction::triggered, this, &hnRoadDataProcess::restoreDefaultWorkspace);
	}
	{
		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"), QIcon(QStringLiteral(":/icons/iconsNew/合并病害.png")));
		QAction* finish = new QAction(projectIcon, QStringLiteral("结束编辑"), this);
		finish->setToolTip(QStringLiteral("退出病害绘制、删除、合并和校准工具，返回浏览模式。"));
		addPresentationAction(widgetMgrPanel, finish);
		connect(finish, &QAction::triggered, this, &hnRoadDataProcess::finishEditing);

	}
	{// 视图

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"), QIcon(QStringLiteral(":/icons/iconsNew/二维标准视图.png")));
		m_oShapeViewportAct = new QAction(projectIcon, QStringLiteral("&二维标准视图"), this);
		addPresentationAction(widgetMgrPanel, m_oShapeViewportAct);
	}

	{// 视图

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"), QIcon(QStringLiteral(":/icons/iconsNew/二三维标准视图.png")));
		m_o3ShapeViewportAct = new QAction(projectIcon, QStringLiteral("&三维标准视图"), this);
		addPresentationAction(widgetMgrPanel, m_o3ShapeViewportAct);
	}
	{// 视图

		QIcon projectIcon = QIcon::fromTheme(QStringLiteral("projectIcon"), QIcon(QStringLiteral(":/icons/iconsNew/二三维标准视图.png")));
		m_oDViewportAct = new QAction(projectIcon, QStringLiteral("&二三维标准视图"), this);
		addPresentationAction(widgetMgrPanel, m_oDViewportAct);
	}
	{
		QIcon imageAdjustIcon = QIcon::fromTheme(QStringLiteral("imageAdjustIcon"), QIcon(QStringLiteral(":/icons/iconsNew/软件设置.png")));
		m_imageAdjustAct = new QAction(imageAdjustIcon, QStringLiteral("图像调节"), this);
		m_imageAdjustAct->setEnabled(false);
		m_imageAdjustAct->setToolTip(QStringLiteral("调整二维、三维图像的亮度、对比度和锐化"));
		addPresentationAction(widgetMgrPanel, m_imageAdjustAct);
	}



	//三维视图浏览模式
	hnRibbonPannel* image3dModePannel = createPresentationPannel(page, QStringLiteral("三维视图浏览模式"));

	//灰度图模式Action
	QIcon grayModeIcon = QIcon::fromTheme(QStringLiteral("grayModeIcon"), QIcon(QStringLiteral(":/icons/iconsNew/灰度图模式.png")));
	this->m_3dGrayModeAct = new QAction(grayModeIcon, QStringLiteral("&灰度图模式"));
	addPresentationAction(image3dModePannel, m_3dGrayModeAct);

	//深度图模式Action
	QIcon rgbModeIcon = QIcon::fromTheme(QStringLiteral("rgbModeIcon"), QIcon(QStringLiteral(":/icons/iconsNew/深度图模式.png")));
	this->m_3dRgbModeAct = new QAction(rgbModeIcon, QStringLiteral("&深度图模式"));
	addPresentationAction(image3dModePannel, m_3dRgbModeAct);


}

// 系统
void hnRoadDataProcess::createSystemCategory(hnRibbonCategory* page)
{
	hnRibbonPannel* sysPannel = createPresentationPannel(page, QStringLiteral("系统"));
	hnRibbonPannel* projectRepairPannel = createPresentationPannel(page, QStringLiteral("项目修正"));
	QIcon reimportIcon = QIcon::fromTheme(QStringLiteral("projectRepairIcon"),
		QIcon(QStringLiteral(":/icons/iconsNew/软件设置.png")));
	m_reimportMileagePilesAndMarksAct = new QAction(reimportIcon,
		QStringLiteral("重新导入校桩打标"), this);
	m_reimportMileagePilesAndMarksAct->setToolTip(
		QStringLiteral("从外业文本重新生成相对里程校桩和打标，并刷新当前工程视图"));
	addPresentationAction(projectRepairPannel, m_reimportMileagePilesAndMarksAct);

	// 菜单项，用于管理面板显示隐藏;
	QIcon showPaneIcon = QIcon::fromTheme("projectIcon", QIcon(QStringLiteral(":/icons/iconsNew/二三维标准视图.png")));
	m_pShowPaneMenu = new QMenu(this);
	//m_pShowPaneMenu->setStyleSheet();
	m_pShowPaneMenu->setTitle(QStringLiteral("显隐面板"));
	m_pShowPaneMenu->setIcon(showPaneIcon);
	m_pShowPaneMenu->menuAction()->setStatusTip(QStringLiteral("显隐面板"));
	addPresentationAction(sysPannel, m_pShowPaneMenu->menuAction());

	// 系统设置
	QIcon configPaneIcon = QIcon::fromTheme("configIcon", QIcon(QStringLiteral(":/icons/iconsNew/软件设置.png")));
	m_config = new QAction(configPaneIcon, QStringLiteral("软件设置"));
	addPresentationAction(sysPannel, m_config);

	// 打开软件本地用户配置目录
	QIcon userDirectoryIcon = QIcon::fromTheme("folder-open", QIcon(QStringLiteral(":/icons/iconsNew/软件设置.png")));
	m_openUserDirectoryAct = new QAction(userDirectoryIcon, QStringLiteral("打开用户目录"), this);
	addPresentationAction(sysPannel, m_openUserDirectoryAct);

	// 系统设置
	QIcon HelperPaneIcon = QIcon::fromTheme("configIcon", QIcon(QStringLiteral(":/icons/iconsNew/软件设置.png")));
	m_HelperAct = new QAction(HelperPaneIcon, QStringLiteral("使用说明"));
	addPresentationAction(sysPannel, m_HelperAct);

	QIcon AuoutInfoPaneIcon = QIcon::fromTheme("configIcon", QIcon(QStringLiteral(":/icons/iconsNew/软件设置.png")));
	m_AboutInfoAct = new QAction(AuoutInfoPaneIcon, QStringLiteral("关于信息"));
	addPresentationAction(sysPannel, m_AboutInfoAct);


#if 0	//功能未实现，暂不启用
	addPresentationAction(sysPannel, m_config);
#endif
}

bool hnRoadDataProcess::loadConfigData()
{
	QString configDbPath = QApplication::applicationDirPath() + "/config";

	QDir baseDirs(configDbPath);
	if (!baseDirs.exists())
	{
		QMessageBox::warning(this, QStringLiteral("警告"), QStringLiteral("程序目录下缺少config文件夹！"),
			QStringLiteral("确定"));
		return false;
	}

	m_xrSetting = HnXRSettings::getInstance();

	QString baseConfigPath = QApplication::applicationDirPath() + "/config/XRSetting.ini";
	QString configPath = MyCommonMethods::GetUserPath() + "//XRSetting.ini";

	if (!QFile::exists(configPath))
	{
		//如果不存在复制过去

		if (QFile::copy(baseConfigPath, configPath))
		{
			m_xrSetting->SetConfigFilePath(configPath);
			m_xrSetting->Init();
			m_xrSetting->readData();
		}
		else
		{
			QMessageBox::warning(this, QStringLiteral("警告"), QStringLiteral("关键配置文件XRSetting.ini拷贝失败！"),
				QStringLiteral("确定"));
			return false;
		}
	}
	else
	{
		// 保留用户设置；新增项由读取逻辑提供默认值，不能按文件行数重置。
		m_xrSetting->SetConfigFilePath(configPath);
		m_xrSetting->Init();
		m_xrSetting->readData();

	}
	//记录用户路径
	return true;
}




void hnRoadDataProcess::slot_dClickTreeItem(QTreeWidgetItem* item, int column)
{
	QElapsedTimer totalTimer;
	totalTimer.start();

	QString selectedItemText = item->text(0);
	qInfo().noquote() << "[HN_PROJECT][TreeOpenStart]"
		<< "item=" << selectedItemText
		<< "column=" << column;
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][TreeProjectOpenStart]"
		<< "time=" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz")
		<< "item=" << selectedItemText
		<< "column=" << column;
#endif
	int grade = item->data(1, Qt::UserRole).value<int>();
	if (grade == 1)  //用户点击的是有效节点  二维工程名
	{
		qInfo().noquote() << "[HN_PROJECT][TreeOpenEnd]"
			<< "reason=grade1"
			<< "totalMs=" << totalTimer.elapsed();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][TreeProjectOpenEnd]"
			<< "reason=grade1"
			<< "item=" << selectedItemText
			<< "totalMs=" << totalTimer.elapsed();
#endif
		return;
	}

	QString projectName = selectedItemText;
	hnPro::hnProject* projectBeforeSelection =
		hnApp::hnDataManager::getDataManager()->getCurrentProject();
	const bool selectedProjectAlreadyLoaded = projectBeforeSelection
		&& (projectName == projectBeforeSelection->get2DProName()
			|| projectName == projectBeforeSelection->get3DProName());

	//检查工程 人工模式自动化模式类型冲突
	if (!this->checkProjectFrameTypeConflict(projectName))
	{
		qInfo().noquote() << "[HN_PROJECT][TreeOpenEnd]"
			<< "reason=frameTypeConflict"
			<< "totalMs=" << totalTimer.elapsed();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][TreeProjectOpenEnd]"
			<< "reason=frameTypeConflict"
			<< "item=" << selectedItemText
			<< "totalMs=" << totalTimer.elapsed();
#endif
		return;
	}
	// The import workflow already initialized the project, loaded every view,
	// rebuilt the tree, and refreshed the disease list. A user's immediate
	// double-click on that same real tree child should therefore be a no-op;
	// repeating the list rebuild and map signals can still block the UI for
	// seconds on a mechanical disk. The recent-project bootstrap uses a
	// synthetic top-level item (no parent) and intentionally continues below.
	if (selectedProjectAlreadyLoaded && item->parent())
	{
		updateLineCameraAreaActionState();
		qInfo().noquote() << "[HN_PROJECT][TreeOpenEnd]"
			<< "reason=alreadyLoaded"
			<< "totalMs=" << totalTimer.elapsed();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][TreeProjectOpenEnd]"
			<< "reason=alreadyLoaded"
			<< "item=" << selectedItemText
			<< "totalMs=" << totalTimer.elapsed();
#endif
		return;
	}
	auto curProject = hnApp::hnDataManager::getDataManager()->getCurrentProject();
	BusyLoadingGuard loading(this, QStringLiteral("打开加载具体工程"), QStringLiteral("正在打开工程，请稍后......"));
	if (curProject)
	{
		QElapsedTimer stepTimer;
		hnCommon::hnProjectSetInfo setting = curProject->getCurProSetInfo();
		if (!selectedProjectAlreadyLoaded)
		{
			// 清空所有视图图片
			stepTimer.start();
			this->clearAllWidgetPixs();
			qInfo().noquote() << "[HN_PROJECT][TreeOpenStep]"
				<< "name=clearAllWidgetPixs"
				<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
			qDebug().noquote() << "[HN_PERF][TreeProjectOpenStep]" << "step=clearAllWidgetPixs" << "elapsedMs=" << stepTimer.elapsed();
#endif
			loading.setMessage(QStringLiteral("所有窗口加载图片..."));
			//所有窗口加载图片
			stepTimer.restart();
			this->allWidgetLoadPictures();
			qInfo().noquote() << "[HN_PROJECT][TreeOpenStep]"
				<< "name=allWidgetLoadPictures"
				<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
			qDebug().noquote() << "[HN_PERF][TreeProjectOpenStep]" << "step=allWidgetLoadPictures" << "elapsedMs=" << stepTimer.elapsed();
#endif
		}
		loading.setMessage(QStringLiteral("更新病害列表..."));

		//更新病害列表
		stepTimer.restart();
		this->m_diseaseListWidget->updateAllDiseases();
		qInfo().noquote() << "[HN_PROJECT][TreeOpenStep]"
			<< "name=updateAllDiseases"
			<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][TreeProjectOpenStep]" << "step=updateAllDiseases" << "elapsedMs=" << stepTimer.elapsed();
#endif
		loading.setMessage(QStringLiteral("更新树状视图..."));
		//更新树状视图
		stepTimer.restart();
		this->updateTreeWidget();
		qInfo().noquote() << "[HN_PROJECT][TreeOpenStep]"
			<< "name=updateTreeWidget"
			<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][TreeProjectOpenStep]" << "step=updateTreeWidget" << "elapsedMs=" << stepTimer.elapsed();
#endif
		QVector<hnCommon::hnMarkInfo> marks;
		if (m_projects->getCurrentProject()->getProjectType() == PROJECT_JD_3D_TYPE)
		{

		}
		else if (m_projects->getCurrentProject()->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
		{

		}
		else
		{
			marks = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMarkVector();
		}
		QVector<hnCommon::hnMilePile> datas = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMilePileVector();
		if (2 == hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType)
		{

			slot_addLineDiseaseMode();
		}
		else
		{
			slot_changeToAddDiseaseMode();

		}

		emit signal_updateProject(setting, marks, datas);
		emit signal_loadBaiduMap();
		qInfo().noquote() << "[HN_PROJECT][TreeOpenStep]"
			<< "name=emitUpdateSignals"
			<< "totalMsSoFar=" << totalTimer.elapsed();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][TreeProjectOpenStep]" << "step=emitUpdateSignals" << "totalMsSoFar=" << totalTimer.elapsed();
#endif
		auto type = curProject->getProjectType();

		//获取二三维里程差值，如果是0，提示用户做差值处理


		if (PROJECT_23D_TYPE == type)
		{
			const double diff2d3d = curProject->get2d3dMileDiff();
			if (0 == diff2d3d)
			{
				QMessageBox::warning(this, QString::fromLocal8Bit("警告"),
					QString::fromLocal8Bit("二三维里程差值没有进行矫正，如果需要，请进行矫正"),
					QString::fromLocal8Bit("确定"));
			}
		}
	}
	updateLineCameraAreaActionState();
	qInfo().noquote() << "[HN_PROJECT][TreeOpenEnd]"
		<< "item=" << selectedItemText
		<< "hasProject=" << (curProject != nullptr)
		<< "totalMs=" << totalTimer.elapsed();
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][TreeProjectOpenEnd]"
		<< "item=" << selectedItemText
		<< "hasProject=" << (curProject != nullptr)
		<< "totalMs=" << totalTimer.elapsed();
#endif
}

void hnRoadDataProcess::slot_selectNodeChange()
{
	//QBrush brush(Qt::blue);
}

void hnRoadDataProcess::slot_showContextMenu(const QPoint pos)
{
	//获取鼠标点击位置处的item
	QTreeWidgetItem* item = nullptr;
	item = this->m_projectListTreeWidget->itemAt(pos);

	//没有item的话就返回  右键菜单m_treeWidgetRightButtonMenu
	if (!item)
	{
		return;
	}

}

void hnRoadDataProcess::slot_toStandard2View()
{
	setLayout(PROJECT_2D_TYPE);
}

void hnRoadDataProcess::slot_toStandard23View()
{
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project || project->getProjectType() == PROJECT_2D_TYPE)
	{
		return;
	}
	setLayout(PROJECT_23D_TYPE);
}

void hnRoadDataProcess::slot_toStandard3View()
{
	setLayout(PROJECT_JD_3D_TYPE);
}

void hnRoadDataProcess::slot_calculateIrm()
{
	if (!m_projects->isHasProject())
	{
		return;
	}
	//判断磁盘空间

	calculateIrmForm* form = new calculateIrmForm(this);
	connect(form, &calculateIrmForm::calculationFinished, m_IrmShowWidget, [this]()
    {
        // 重算结束即更新，避免继续显示旧结果。
        m_IrmShowWidget->resetData();
        m_IrmShowWidget->reloadProject();
    });
	form->exec();
	delete form;

	//添加
}
void hnRoadDataProcess::slot_compute()
{
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}
	if (m_geometryCalculationThread && m_geometryCalculationThread->isRunning())
	{
		QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("几何线型正在计算，请等待当前任务结束。"));
		return;
	}

	auto* curProject = hnDataManager::getDataManager()->getCurrentProject();
	PROJECT_TYPE type = curProject->getProjectType();
	if (type != PROJECT_TYPE::PROJECT_23D_TYPE &&
		type != PROJECT_TYPE::PROJECT_JD_3D_TYPE &&
		type != PROJECT_TYPE::PROJECT_XD_3D_TYPE)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("该功能仅支持二三维工程使用!"), QString::fromLocal8Bit("确定"));

		return;
	}

	QString basePath = curProject->get3DProPath();
	QDir dir(basePath);
	dir.cdUp();
	QString parentPath = dir.absolutePath();
	QString strPos = QDir(parentPath).filePath(QStringLiteral("POS/IE"));
	QDir posDir(strPos);
	posDir.setNameFilters(QStringList() << QStringLiteral("*.pos"));
	posDir.setFilter(QDir::Files | QDir::NoSymLinks);
	posDir.setSorting(QDir::Name);
	QFileInfoList fileLst = posDir.entryInfoList();
	if (fileLst.isEmpty())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), strPos + QString::fromLocal8Bit("\nPOS文件不存在，请检查!"), QString::fromLocal8Bit("确定"));
		return;
	}

	GeometryCalculationInput input;
	for (const QFileInfo& file : fileLst)
		input.posFiles.append(file.absoluteFilePath());
	input.projectLength = curProject->getCurProSetInfo().dEndEnclMile;
	input.options.sampleSpacing = 1.0;
	input.options.outputSpacing = 10.0;
	input.options.longitudinalWindow = 1.0;

	const QString project3DRoot = QDir(curProject->get3DProPath()).filePath(curProject->get3DProName());
	// 与三维初始化保持一致，按通道优先级读取相机数据。
	input.camPath = hnPro::hnPointCloudCamera().find(project3DRoot);
	if (input.camPath.isEmpty())
	{
		QMessageBox::critical(this, QStringLiteral("几何线型计算失败"), QStringLiteral("未找到可读取的三维相机文件：%1").arg(QDir(project3DRoot).filePath(QStringLiteral("PointCloud"))));
		return;
	}
	input.scanParameterPath = QDir(project3DRoot).filePath(QStringLiteral("Mms-Para.db"));
	const QString resultDirectory = type == PROJECT_23D_TYPE
		? curProject->get2DProPath() : curProject->get3DProPath();
	input.resultPath = QDir(resultDirectory).filePath(QStringLiteral("Geoalig_10m.txt"));

	if (input.projectLength <= 0.0 || !QFileInfo::exists(input.scanParameterPath))
	{
		QMessageBox::critical(this, QStringLiteral("几何线型计算失败"),
			QStringLiteral("工程长度、点云相机文件或Mms-Para.db无效，请检查三维工程数据。\n相机文件：%1\n参数文件：%2")
			.arg(input.camPath, input.scanParameterPath));
		return;
	}

	auto* progressDialog = new QProgressDialog(QStringLiteral("正在校验几何计算输入..."),
		QStringLiteral("取消"), 0, 100, this);
	progressDialog->setWindowTitle(QStringLiteral("计算路面几何状况"));
	progressDialog->setWindowModality(Qt::WindowModal);
	progressDialog->setMinimumDuration(0);
	progressDialog->setAutoClose(false);
	progressDialog->setAutoReset(false);

	m_geometryCalculationThread = new hnGeometryCalculationThread(input, this);
	m_ComputeGeoaligAction->setEnabled(false);
	if (m_projectWidget)
		m_projectWidget->setEnabled(false);

	auto* progressTimer = new QTimer(progressDialog);
	connect(progressTimer, &QTimer::timeout, this, [this, progressDialog]() {
		if (!m_geometryCalculationThread)
			return;
		progressDialog->setValue(m_geometryCalculationThread->progressValue());
		const QString text = m_geometryCalculationThread->progressText();
		if (!text.isEmpty())
			progressDialog->setLabelText(text);
		});
	connect(progressDialog, &QProgressDialog::canceled, this, [this, progressDialog]() {
		if (m_geometryCalculationThread)
			m_geometryCalculationThread->requestCancel();
		progressDialog->setLabelText(QStringLiteral("正在安全取消，请稍候..."));
		});
	connect(m_geometryCalculationThread, &QThread::finished, this,
		[this, progressDialog, progressTimer]() {
			progressTimer->stop();
			const GeometryCalculationResult result = m_geometryCalculationThread->result();
			m_geometryCalculationThread->deleteLater();
			m_geometryCalculationThread = nullptr;
			m_ComputeGeoaligAction->setEnabled(true);
			if (m_projectWidget)
				m_projectWidget->setEnabled(true);
			progressDialog->close();
			progressDialog->deleteLater();

			if (result.status == GeometryCalculationStatus::Success)
			{
				// 更新几何通道的有效性与区间。
                m_IrmShowWidget->resetData();
                m_IrmShowWidget->reloadProject();
                QString message = QStringLiteral("几何线型数据计算完毕，共生成%1个10米结果，可进行报表输出！")
					.arg(result.outputSamples.size());
				if (!result.warningMessage.isEmpty())
				{
					message += QStringLiteral("\n\n注意：") + result.warningMessage;
				}
				QMessageBox::information(this, QStringLiteral("提示窗口"), message);
			}
			else if (result.status != GeometryCalculationStatus::Cancelled)
			{
				QMessageBox::critical(this, QStringLiteral("几何线型计算失败"), result.errorMessage);
			}
		});

	progressTimer->start(100);
	progressDialog->show();
	m_geometryCalculationThread->start();
}
void hnRoadDataProcess::slot_clearIrm()
{
	if (!m_projects->isHasProject())
	{
		return;
	}
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto projects = manager->getAllBaseProject();
	for (auto project : projects)
	{
		//清空平整度 
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\IRI_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\IRI_20m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\IRI_100m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\IRI_1000m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\PavementBump.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\ReSample100.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\ReSample250.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ0\\Speed_10m.txt");

		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\IRI_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\IRI_20m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\IRI_100m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\IRI_1000m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\PavementBump.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\ReSample100.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\ReSample250.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\DAQ1\\Speed_10m.txt");
		//清空车辙
		//20240905发现内业车辙算法由于精度问题 无法与外业统一  先采用外业车辙结果
		MyCommonMethods::deleteDirectory(project->get2DProject()->getRutResultPath());

		//清空mtd
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\Laser0\\MTD_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\Laser1\\MTD_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\Laser2\\MTD_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\Laser0\\MPD_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\Laser1\\MPD_10m.txt");
		MyCommonMethods::deleteFile(project->get2DProject()->getIRIPath() + "\\Laser2\\MPD_10m.txt");

		//几何线性
		MyCommonMethods::deleteFile(project->get2DProject()->getBasePath() + "\\camera0\\imu.hon.csv");
		MyCommonMethods::deleteFile(project->get2DProject()->getBasePath() + "\\camera0\\imu.hon.CrossSlope");
		MyCommonMethods::deleteFile(project->get2DProject()->getBasePath() + "\\camera0\\imu.hon.Curvature");
		MyCommonMethods::deleteFile(project->get2DProject()->getBasePath() + "\\camera0\\imu.hon.HeightSlope");
	}

	// 清除已删除文件的趋势缓存。
    m_IrmShowWidget->resetData();
    m_IrmShowWidget->reloadProject();
    QMessageBox::information(this, QStringLiteral("提示窗口"), QStringLiteral("IRM数据清空完成,请进行下一步计算！"),
		QString::fromLocal8Bit("确定"));
}

void hnRoadDataProcess::slot_changeToAddDiseaseMode()
{

	if (nullptr == hnDataManager::getDataManager()->getCurrentProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("当前未打开工程"), QString::fromLocal8Bit("确定"));
		return;
	}

	if (2 == hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("当前模式为设计模式，请使用添加面状病害或者添加线状病害"), QString::fromLocal8Bit("确定"));
		return;
	}

	const bool continuousDrawingWasEnabled = m_2dPixScrollWidget->getPixWidget()->isContinuousDiseaseDrawing()
		|| m_3dPixScrollWidget->getPixWidget()->isContinuousDiseaseDrawing();
	if (continuousDrawingWasEnabled)
	{
		m_2dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
		m_3dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
		m_centerToast->showMessage(QStringLiteral("已退出连续绘制"), QStringLiteral("下一笔病害将重新选择类型"), 2500);
	}
	else
	{
		m_centerToast->showMessage(QStringLiteral("进入绘制病害模式"), QStringLiteral("左键绘制病害区域,右键退出当前绘制"), 2000);
	}

	//路面破损窗口设置为画病害模式
	this->m_2dPixScrollWidget->getPixWidget()->setAddDiseaseMode();

	//三维窗口设置为画病害模式
	this->m_3dPixScrollWidget->getPixWidget()->setAddDiseaseMode();

	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//景观窗口设置为添加病害模式
	this->m_pStreetViewWidget->m_pStreetView->setAddDiseaseMode();
	if (this->m_pStreetViewWidget->m_pStreetViewDouble)
	{
		this->m_pStreetViewWidget->m_pStreetViewDouble->setAddDiseaseMode();

	}

}

void hnRoadDataProcess::slot_changeToDeleteDiseaseMode()
{
	// 切换到其他病害工具时不保留连续绘制类型。
	this->m_3dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	this->m_2dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	m_centerToast->showMessage(QStringLiteral("进入删除病害模式"), QStringLiteral("左键点击病害删除"), 2000);

	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//路面破损窗口设置为删除病害模式
	this->m_2dPixScrollWidget->getPixWidget()->setDeleteDiseaseMode();

	//三维窗口设置为删除病害模式
	this->m_3dPixScrollWidget->getPixWidget()->setDeleteDiseaseMode();

	//景观删除病害模式
	this->m_pStreetViewWidget->m_pStreetView->setDeleteDiseaseMode();
	if (this->m_pStreetViewWidget->m_pStreetViewDouble)
	{
		this->m_pStreetViewWidget->m_pStreetViewDouble->setDeleteDiseaseMode();

	}
}

void hnRoadDataProcess::slot_changeToEditDiseaseMode()
{
	// 切换到其他病害工具时不保留连续绘制类型。
	this->m_3dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	this->m_2dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	m_centerToast->showMessage(
		QStringLiteral("进入编辑病害模式"),
		QStringLiteral("单击病害修改类型；拖动面状病害主体整体移动；拖动四角调整大小"),
		3500);
	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//路面破损窗口设置为编辑病害模式
	this->m_2dPixScrollWidget->getPixWidget()->setEditMode();

	//三维窗口设置为编辑病害模式
	this->m_3dPixScrollWidget->getPixWidget()->setEditMode();
}

void hnRoadDataProcess::slot_changeToMoveDiseaseMode()
{
	// 切换到其他病害工具时不保留连续绘制类型。
	this->m_3dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	this->m_2dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//路面破损窗口设置为移动病害模式
	this->m_2dPixScrollWidget->getPixWidget()->setMoveMode();

	//三维窗口设置为移动病害模式
	this->m_3dPixScrollWidget->getPixWidget()->setMoveMode();
}

void hnRoadDataProcess::slot_changeToMergeDiseaseMode()
{
	// 切换到其他病害工具时不保留连续绘制类型。
	this->m_3dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	this->m_2dPixScrollWidget->getPixWidget()->clearContinuousDiseaseDrawing();
	m_centerToast->showMessage(
		QStringLiteral("进入合并病害模式(F4)"),
		QStringLiteral("依次点击两个同绘制类型、同病害表的病害；设计线状病害不支持合并"),
		3500);
	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//路面破损窗口设置模式
	this->m_2dPixScrollWidget->getPixWidget()->setMode(hnWorkMode::MERGE);

	//三维窗口设置模式
	this->m_3dPixScrollWidget->getPixWidget()->setMode(hnWorkMode::MERGE);
}

void hnRoadDataProcess::slot_changeTo23dMileCorrectMode()
{
	if (!m_projects->isOpenProject())
	{
		return;
	}
	if (m_projects->getCurrentProject()->getProjectType() != PROJECT_23D_TYPE)
	{
		QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("二三维里程矫正仅支持二三维工程。"));
		return;
	}

	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->claerSelectPoint();
	this->m_3dPixScrollWidget->getPixWidget()->claerSelectPoint();
	this->m_2dPixScrollWidget->getPixWidget()->refreshSdkViewState();
	this->m_3dPixScrollWidget->getPixWidget()->refreshSdkViewState();

	//路面破损窗口设置模式
	this->m_2dPixScrollWidget->getPixWidget()->setMode(hnWorkMode::GET_MILE);

	//三维窗口设置模式
	this->m_3dPixScrollWidget->getPixWidget()->setMode(hnWorkMode::GET_MILE);

	QMessageBox::information(this, QStringLiteral("提示"),
		QStringLiteral("请依次点击二维视图、三维视图上相同的位置，然后键盘按Shift + C，进行矫正"),
		QString::fromLocal8Bit("确定"));
}

void hnRoadDataProcess::slot_changeAddCtrlPointMode()
{
	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//路面破损窗口设置模式
	this->m_2dPixScrollWidget->getPixWidget()->setMode(hnWorkMode::NO_MODE);

	//三维窗口设置模式
	this->m_3dPixScrollWidget->getPixWidget()->setMode(hnWorkMode::ADD_CTRL_POINT);

	//景观删除病害模式
	this->m_pStreetViewWidget->m_pStreetView->setMode(hnWorkMode::NO_MODE);

	if (this->m_pStreetViewWidget->m_pStreetViewDouble)
	{
		this->m_pStreetViewWidget->m_pStreetViewDouble->setMode(hnWorkMode::NO_MODE);

	}
}


void hnRoadDataProcess::slot_addFacetsDiseaseMode()
{
	if (nullptr == hnDataManager::getDataManager()->getCurrentProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("当前未打开工程"), QString::fromLocal8Bit("确定"));
		return;
	}
	if (2 != hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("当前模式不是设计模式，请使用添加病害"), QString::fromLocal8Bit("确定"));
		return;
	}
	// 路面破损窗口设置为面状病害模式
	this->m_2dPixScrollWidget->getPixWidget()->setAddDiseaseMode();
	this->m_2dPixScrollWidget->getPixWidget()->setDesignFacetsMode();

	//三维窗口设置为画病害模式
	this->m_3dPixScrollWidget->getPixWidget()->setAddDiseaseMode();
	this->m_3dPixScrollWidget->getPixWidget()->setDesignFacetsMode();

	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//景观窗口设置为添加病害模式
	this->m_pStreetViewWidget->m_pStreetView->setAddDiseaseMode();
	if (this->m_pStreetViewWidget->m_pStreetViewDouble)
		this->m_pStreetViewWidget->m_pStreetViewDouble->setAddDiseaseMode();
}

void hnRoadDataProcess::slot_addLineDiseaseMode()
{
	if (nullptr == hnDataManager::getDataManager()->getCurrentProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("当前未打开工程"), QString::fromLocal8Bit("确定"));
		return;
	}
	if (2 != hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("当前模式不是设计模式，请使用添加病害"), QString::fromLocal8Bit("确定"));
		return;
	}

	// 路面破损窗口设置为面状病害模式
	this->m_2dPixScrollWidget->getPixWidget()->setAddDiseaseMode();
	this->m_2dPixScrollWidget->getPixWidget()->setDesignLineMode();

	//三维窗口设置为画病害模式
	this->m_3dPixScrollWidget->getPixWidget()->setAddDiseaseMode();
	this->m_3dPixScrollWidget->getPixWidget()->setDesignLineMode();

	//取消画病害
	this->m_3dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();
	this->m_2dPixScrollWidget->getPixWidget()->slot_cancelDrawDiseases();

	//景观窗口设置为添加病害模式
	this->m_pStreetViewWidget->m_pStreetView->setAddDiseaseMode();
	if (this->m_pStreetViewWidget->m_pStreetViewDouble)
		this->m_pStreetViewWidget->m_pStreetViewDouble->setAddDiseaseMode();
}


// 同类报表合并不依赖当前工程，允许直接处理既有交付报表。
void hnRoadDataProcess::slot_mergeSimilarReports()
{
    hnReportMergeDlg dialog(this);
    dialog.exec();
}

void hnRoadDataProcess::slot_exportManualRoadDiseases()
{
    exportRoadDiseaseSamples(false);
}

void hnRoadDataProcess::slot_exportRoadDiseaseImages()
{
    hnApp::hnDataManager* data = hnApp::hnDataManager::getDataManager();
    if (!data->isOpenProject()) { QMessageBox::information(this, QStringLiteral("导出路面病害图像"), QStringLiteral("请先打开工程。")); return; }
    const QString outputRoot = QFileDialog::getExistingDirectory(this,
        QStringLiteral("选择路面病害图像输出目录"), m_xrSetting->OutPath);
    if (outputRoot.isEmpty()) return;
    const auto projects = data->getProjectManager()->getAllBaseProject();
    QProgressDialog progress(QStringLiteral("正在准备病害图像导出…"), QStringLiteral("取消"), 0, 100, this);
    progress.setWindowTitle(QStringLiteral("导出路面病害图像")); progress.setWindowModality(Qt::ApplicationModal); progress.setMinimumDuration(0); progress.setAutoClose(false); progress.show();
    hnRoadDiseaseImageExporter exporter;
    hnRoadDiseaseImageExporter::Result result = exporter.exportProjects(projects, outputRoot, [&progress](int current, int total, const QString& projectName) {
        progress.setValue(total > 0 ? qMin(100, current * 100 / total) : 0);
        progress.setLabelText(QStringLiteral("正在处理：%1\n已完成 %2 / %3 张影像").arg(projectName).arg(current).arg(total));
        QApplication::processEvents(); return !progress.wasCanceled();
    });
    progress.close();
    if (!result.success)
    {
        QMessageBox message(QMessageBox::Warning, QStringLiteral("导出路面病害图像"),
            result.error + QStringLiteral("\n已导出 %1 张，跳过 %2 条。")
                .arg(result.exported).arg(result.skipped), QMessageBox::Ok, this);
        if (!result.details.isEmpty()) message.setDetailedText(result.details.join(QStringLiteral("\n")));
        message.exec();
        return;
    }
    QMessageBox summary(QMessageBox::Information, QStringLiteral("导出路面病害图像"),
        QStringLiteral("导出完成。\n图像 %1 张，跳过 %2 条。\n输出目录：\n%3")
            .arg(result.exported).arg(result.skipped).arg(QDir::toNativeSeparators(result.outputPath)),
        QMessageBox::Ok, this);
    if (!result.details.isEmpty()) summary.setDetailedText(result.details.join(QStringLiteral("\n")));
    summary.exec();
}
void hnRoadDataProcess::slot_exportStreetDiseaseImages()
{
    hnApp::hnDataManager* data = hnApp::hnDataManager::getDataManager();
    if (!data->isOpenProject() || !data->getCurrentProject())
    {
        QMessageBox::information(this, QStringLiteral("导出景观病害图像"), QStringLiteral("请先打开工程。"));
        return;
    }
    const QString outputRoot = QFileDialog::getExistingDirectory(this,
        QStringLiteral("选择景观病害图像输出目录"), m_xrSetting->OutPath);
    if (outputRoot.isEmpty()) return;
    QProgressDialog progress(QStringLiteral("正在准备景观病害图像导出…"),
        QStringLiteral("取消"), 0, 100, this);
    progress.setWindowTitle(QStringLiteral("导出景观病害图像"));
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.show();
    hnStreetDiseaseImageExporter exporter;
    const hnStreetDiseaseImageExporter::Result result = exporter.exportProjects(
        data->getProjectManager()->getAllBaseProject(), outputRoot,
        [&progress](int current, int total, const QString& projectName) {
            progress.setValue(total > 0 ? qMin(100, current * 100 / total) : 0);
            progress.setLabelText(QStringLiteral("正在处理：%1\n%2 / %3 条病害")
                .arg(projectName).arg(current).arg(total));
            QApplication::processEvents();
            return !progress.wasCanceled();
        });
    progress.close();
    if (!result.success)
    {
        QMessageBox message(QMessageBox::Warning, QStringLiteral("导出景观病害图像"),
            result.error + QStringLiteral("\n已导出 %1 张，跳过 %2 条。")
                .arg(result.exported).arg(result.skipped), QMessageBox::Ok, this);
        if (!result.details.isEmpty()) message.setDetailedText(result.details.join(QStringLiteral("\n")));
        message.exec();
        return;
    }
    QString message = QStringLiteral("导出完成。图像 %1 张，跳过 %2 条。\n输出目录：\n%3")
        .arg(result.exported).arg(result.skipped).arg(QDir::toNativeSeparators(result.outputPath));
    QMessageBox summary(QMessageBox::Information, QStringLiteral("导出景观病害图像"),
        message, QMessageBox::Ok, this);
    if (!result.details.isEmpty()) summary.setDetailedText(result.details.join(QStringLiteral("\n")));
    summary.exec();
}
void hnRoadDataProcess::slot_exportRoadNegativeSamples()
{
    exportRoadDiseaseSamples(true);
}

void hnRoadDataProcess::exportRoadDiseaseSamples(bool deleted)
{
    // 当前工程的完整数据库副本，按数据定义筛选，不受界面病害过滤条件影响。
    hnApp::hnDataManager* data = hnApp::hnDataManager::getDataManager();
    hnPro::hnProject* project = data->getCurrentProject();
    QString title = QStringLiteral("导出路面人工病害");
    if (deleted) title = QStringLiteral("导出路面负样本");
    if (!data->isOpenProject() || !project)
    {
        QMessageBox::information(this, title, QStringLiteral("请先打开工程。"));
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    hnDiseaseSampleExporter exporter;
    QString output;
    QString error;
    qint64 count = 0;
    bool ok = exporter.exportDatabase(project->getDB(), project->getAbsulotelyPath(), deleted, output, count, error);
    QApplication::restoreOverrideCursor();
    if (!ok)
    {
        QMessageBox::warning(this, title, error);
        return;
    }
    QMessageBox::information(this, title, QStringLiteral("导出完成，共 %1 条路面病害。\n完整数据库已保存到：\n%2")
        .arg(count).arg(QDir::toNativeSeparators(output)));
}

// 批量执行期间关闭窗口等同于请求停止；事务结束后才允许关闭。
class hn2dImportProgressDialog : public QDialog
{
public:
    explicit hn2dImportProgressDialog(QWidget* parent)
        : QDialog(parent), m_stopped(false), m_finished(false),
          m_summary(new QLabel(this)), m_stage(new QLabel(this)),
          m_projects(new QProgressBar(this)), m_records(new QProgressBar(this)),
          m_details(new QPlainTextEdit(this)), m_button(new QPushButton(QStringLiteral("停止"), this))
    {
        setWindowTitle(QStringLiteral("批量导入二维病害"));
        setWindowModality(Qt::ApplicationModal);
        resize(850, 580);
        m_summary->setWordWrap(true);
        m_stage->setWordWrap(true);
        m_stage->setTextFormat(Qt::PlainText);
        m_details->setReadOnly(true);
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->addWidget(m_summary);
        layout->addWidget(m_projects);
        layout->addWidget(m_stage);
        layout->addWidget(m_records);
        layout->addWidget(m_details, 1);
        layout->addWidget(m_button);
        connect(m_button, &QPushButton::clicked, this, &hn2dImportProgressDialog::reject);
    }

    bool wasCanceled() const { return m_stopped; }
    void setSummary(int completed, int total, int successes, int failures, int stopped)
    {
        m_projects->setRange(0, total);
        m_projects->setValue(completed);
        m_projects->setFormat(QStringLiteral("已处理 %v / %m 个工程"));
        m_summary->setText(QStringLiteral("成功 %1 个 ｜ 失败 %2 个 ｜ 已停止 %3 个 ｜ 待处理 %4 个")
            .arg(successes).arg(failures).arg(stopped).arg(total - completed));
    }
    void setStage(int value, int total, const QString& text)
    {
        m_stage->setText(text);
        m_records->setRange(0, total);
        m_records->setValue(value);
    }
    void appendDetails(const QString& text) { m_details->appendPlainText(text); }
    void finish(const QString& text)
    {
        m_finished = true;
        setStage(1, 1, text);
        m_button->setEnabled(true);
        m_button->setText(QStringLiteral("关闭"));
    }
    void reject() override
    {
        if (m_finished)
        {
            QDialog::reject();
            return;
        }
        m_stopped = true;
        m_button->setEnabled(false);
        m_button->setText(QStringLiteral("正在停止，请等待当前工程回滚…"));
    }

private:
    bool m_stopped;
    bool m_finished;
    QLabel* m_summary;
    QLabel* m_stage;
    QProgressBar* m_projects;
    QProgressBar* m_records;
    QPlainTextEdit* m_details;
    QPushButton* m_button;
};

void hnRoadDataProcess::slot_import2dDiseases()
{
    hnApp::hnDataManager* data = hnApp::hnDataManager::getDataManager();
    if (!data->isOpenProject()) return;
    const auto projects = data->getProjectManager()->getAllBaseProject();
    QVector<hnPro::hnProject*> eligible;
    QStringList details;
    QSet<QString> databases;
    for (hnPro::hnProject* project : projects)
    {
        if (!project) continue;
        const int mode = project->getCurProSetInfo().nDrawType;
        if (!project->get2DProject() || (mode != 0 && mode != 1) || !project->getDB())
        {
            details << QStringLiteral("【跳过】%1：工程类型或绘制模式不支持二维病害导入。").arg(project->getProjectName());
            continue;
        }
        const QString key = QDir::cleanPath(QString::fromLocal8Bit(project->getDB()->getDBPath())).toLower();
        if (databases.contains(key))
        {
            details << QStringLiteral("【跳过】%1：成果库与其他工程重复，避免重复覆盖。数据库：%2").arg(project->getProjectName(), key);
            continue;
        }
        databases.insert(key);
        eligible.append(project);
    }
    if (eligible.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("导入二维软件病害"), QStringLiteral("没有可导入的工程。\n") + details.join(QStringLiteral("\n")));
        return;
    }
    if (QMessageBox::warning(this, QStringLiteral("批量覆盖二维病害"),
        QStringLiteral("将处理全部 %1 个可导入工程。\n\n将清空这些工程已有的路面和景观病害，包括在二三维软件内新增和修改的病害，再按二维源文件原样导入，不合并病害。\n\n每个工程覆盖前自动备份成果库；导入失败保留原病害。是否继续？").arg(eligible.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;

    hn2dImportProgressDialog progress(this);
    progress.setSummary(0, eligible.size(), 0, 0, 0);
    progress.setStage(0, 0, QStringLiteral("准备导入，请稍候…"));
    progress.appendDetails(details.join(QStringLiteral("\n")));
    progress.show();
    QApplication::processEvents();
    int successes = 0;
    int failures = 0;
    int skippedRecords = 0;
    int stopped = 0;
    int next = 0;
    for (; next < eligible.size(); ++next)
    {
        if (progress.wasCanceled()) break;
        hnPro::hnProject* project = eligible.at(next);
        const QString name = project->getProjectName();
        const int detailStart = details.size();
        progress.appendDetails(QStringLiteral("\n【开始】%1 / %2：%3\n二维源工程：%4\n目标成果库：%5")
            .arg(next + 1).arg(eligible.size()).arg(name, project->get2DProPath(), QString::fromLocal8Bit(project->getDB()->getDBPath())));
        hn2dDiseaseExchangeService service(project);
        hn2dDiseaseExchangeService::Result result;
        try
        {
            result = service.replaceDiseases([&progress]() {
                QApplication::processEvents();
                return progress.wasCanceled();
            }, [&progress, &name](int value, int total, const QString& stage) {
                progress.setStage(value, total, name + QStringLiteral("\n") + stage);
                QApplication::processEvents();
            });
        }
        catch (...)
        {
            result.error = QStringLiteral("导入发生异常，请核对成果库及备份。");
        }
        if (result.success)
        {
            ++successes;
            skippedRecords += result.skippedCount;
            details << QStringLiteral("【成功】%1：路面 %2 条，景观 %3 条，跳过 %4 条。\n备份：%5").arg(name).arg(result.roadCount).arg(result.streetCount).arg(result.skippedCount).arg(result.backupPath);

        }
        else
        {
            if (result.stopped) ++stopped;
            else ++failures;
            details << QStringLiteral("【%1】%2：%3").arg(result.stopped ? QStringLiteral("停止") : QStringLiteral("失败"), name,
                result.error.isEmpty() ? QStringLiteral("已停止，尚未覆盖原病害。") : result.error);
            if (!result.backupPath.isEmpty())
                details << QStringLiteral("备份路径（请确认文件存在）：%1").arg(result.backupPath);
        }
        if (!result.warnings.isEmpty()) details << result.warnings.join(QStringLiteral("\n"));
        for (int i = detailStart; i < details.size(); ++i) progress.appendDetails(details.at(i));
        progress.setSummary(next + 1, eligible.size(), successes, failures, stopped);
        if (result.stopped) { ++next; break; }
    }
    for (int i = next; i < eligible.size(); ++i)
        progress.appendDetails(QStringLiteral("【未处理】%1：用户停止。").arg(eligible.at(i)->getProjectName()));
    // 服务始终显式使用目标工程，批次期间无需切换当前工程。
    data->getDiseaseService()->setProject(data->getCurrentProject());
    data->getDiseaseService()->invalidateCache();
    updateAllWidget();
    const QString summary = QStringLiteral("导入结束：成功 %1 个，失败 %2 个，停止 %3 个，未处理 %4 个；成功工程跳过记录 %5 条。\n已完成工程已提交；停止或失败的工程请查看上述明细。")
        .arg(successes).arg(failures).arg(stopped).arg(eligible.size() - next).arg(skippedRecords);
    progress.appendDetails(summary);
    progress.finish(summary);
    progress.exec();
}

void hnRoadDataProcess::slot_output2dDiseases()
{
	//异常处理
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请打开工程"),
			QString::fromLocal8Bit("确定"));
		return;
	}


	hnPro::hnProject* curProjet = hnApp::hnDataManager::getDataManager()->getCurrentProject();
	QString standard = HnProjectEnums::roadTypeEnumToQString(curProjet->getBaseStandard());
	//获取框选类型
	int frameType = curProjet->getCurProSetInfo().nDrawType;
	PROJECT_TYPE projectType = curProjet->getProjectType();

	if (2 == frameType)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("该模式不支持病害导出"), QString::fromLocal8Bit("确定"));
		return;
	}

	if (projectType != PROJECT_TYPE::PROJECT_2D_TYPE && projectType != PROJECT_TYPE::PROJECT_23D_TYPE)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"),
			QString::fromLocal8Bit("当前工程没有可用的二维图片，无法导出二维软件病害。"),
			QString::fromLocal8Bit("确定"));
		return;
	}

	const QMessageBox::StandardButton answer = QMessageBox::question(this,
		QString::fromLocal8Bit("导出二维软件病害"),
		QString::fromLocal8Bit("导出会覆盖二维图片目录中现有的病害文本，是否继续？"),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
	if (answer != QMessageBox::Yes)
	{
		return;
	}

	hn2dDiseaseExchangeService exchangeService(curProjet);
	const hn2dDiseaseExchangeService::Result result = exchangeService.exportDiseases(frameType);
	if (!result.success)
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("导出失败"), result.error,
			QString::fromLocal8Bit("确定"));
		return;
	}

	QMessageBox message(this);
	message.setIcon(QMessageBox::Information);
	message.setWindowTitle(QString::fromLocal8Bit("导出完成"));
	message.setText(QString::fromLocal8Bit("已导出路面病害 %1 条、景观病害 %2 条，跳过 %3 条。")
		.arg(result.roadCount).arg(result.streetCount).arg(result.skippedCount));
	if (!result.warnings.isEmpty())
	{
		message.setDetailedText(result.warnings.join(QStringLiteral("\n")));
	}
	message.exec();
}

void hnRoadDataProcess::slot_importAidcDiseases()
{
    // 先展示可复核的导入设置与预估结果，避免每次打开重置阈值。
    auto data = hnDataManager::getDataManager();
    if (!data->isOpenProject())
    {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先打开工程。"));
        return;
    }
    auto project = data->getCurrentProject();
    const hnCommon::hnProjectSetInfo settings = project->getCurProSetInfo();
    int frameType = settings.nDrawType;
    if (frameType == 2)
    {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("设计模式不支持自动识别病害导入。"));
        return;
    }
    QString mode = QStringLiteral("自动化模式");
    if (frameType == 0) mode = QStringLiteral("人工模式");
    QString device = QStringLiteral("常规工程");
    if (project->isLineCameraProject()) device = QStringLiteral("线阵相机");
    QString summary = QStringLiteral("%1 · %2\n有效路宽 %3 m   ·   图像间隔 %4 m")
        .arg(device, mode).arg(settings.dRoadWidth, 0, 'f', 2).arg(settings.dRoadLength, 0, 'f', 2);
    m_mergeLittleFrameDlg->configure(frameType, settings.dRadioX, settings.dRadioY,
        project->get3DProject() != nullptr, project->isLineCameraProject(), summary);
    m_mergeLittleFrameDlg->setWindowTitle(QStringLiteral("导入%1病害").arg(mode));
    if (m_mergeLittleFrameDlg->exec() != QDialog::Accepted) return;
    if (frameType == 0)
    {
        if (QMessageBox::question(this, QStringLiteral("确认导入"), QStringLiteral("即将导入人工模式病害，请确认已备份成果库。"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    }
    data->vMergeLittleFrameThr = m_mergeLittleFrameDlg->vDisThreshold();
    data->hMergeLittleFrameThr = m_mergeLittleFrameDlg->hDisThreshold();
    hnImportAidcDiseases importer(frameType, m_mergeLittleFrameDlg->importMergeFlag(),
        m_mergeLittleFrameDlg->importMapFlag(), this);
    importer.setAutomaticMergeOptions(m_mergeLittleFrameDlg->hDisThreshold(), m_mergeLittleFrameDlg->vDisThreshold(),
        m_mergeLittleFrameDlg->mergeAllTypes(), m_mergeLittleFrameDlg->mergeSameImage());
    importer.import();
    updateAllWidget();
}

void hnRoadDataProcess::slot_previewAidcImport()
{
    // 预估仅调用只读的业务接口，参数不会写回全局设置或成果库。
    auto data = hnDataManager::getDataManager();
    if (!data->isOpenProject() || !data->getCurrentProject())
    {
        m_mergeLittleFrameDlg->setPreviewError(QStringLiteral("请先打开工程。"));
        return;
    }
    m_mergeLittleFrameDlg->setPreviewBusy(true);
    int sourceCount = 0, validCount = 0, mergedCount = 0;
    bool success = false;
    try
    {
        hnImportAidcDiseases importer(1, m_mergeLittleFrameDlg->importMergeFlag(), false, m_mergeLittleFrameDlg);
        importer.setAutomaticMergeOptions(m_mergeLittleFrameDlg->hDisThreshold(), m_mergeLittleFrameDlg->vDisThreshold(),
            m_mergeLittleFrameDlg->mergeAllTypes(), m_mergeLittleFrameDlg->mergeSameImage());
        success = importer.previewAutomaticImport(sourceCount, validCount, mergedCount);
    }
    catch (...)
    {
        success = false;
    }
    m_mergeLittleFrameDlg->setPreviewBusy(false);
    if (success) m_mergeLittleFrameDlg->setPreviewResult(sourceCount, validCount, mergedCount);
    else m_mergeLittleFrameDlg->setPreviewError(QStringLiteral("预估失败，请检查识别数据库、有效区域和工程参数。"));
}


void hnRoadDataProcess::slot_changeGray3dMode()
{
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project || project->getProjectType() == PROJECT_2D_TYPE)
	{
		return;
	}
	this->m_3dPixScrollWidget->getPixWidget()->setGrayMode();
	this->m_3dPixScrollWidget->laodPicRetainScrollBarValue();
	this->m_3dPixScrollWidget->getPixWidget()->update();
}

void hnRoadDataProcess::slot_changeRgb3dMode()
{
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project || project->getProjectType() == PROJECT_2D_TYPE)
	{
		return;
	}
	this->m_3dPixScrollWidget->getPixWidget()->setRgbMode();
	this->m_3dPixScrollWidget->laodPicRetainScrollBarValue();
	this->m_3dPixScrollWidget->getPixWidget()->update();
}

void hnRoadDataProcess::slot_cutImage()
{
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project)
	{
		return;
	}
	QProcess process;

	//获取裁切软件绝对路径
	QString cutImageSoftName = QApplication::applicationDirPath() + "/cutSoft/PreProcess.exe";
	QStringList arguments;

	//启动程序  非阻塞的方式
	process.startDetached(cutImageSoftName, arguments);
}



bool hnRoadDataProcess::UTCT2GPST(const DATE_TIME_INFO& stTime, int& nGpsWeek, double& dGpsSeconds, double dGPSSubUTC /*= 0*/)
{
	int dayofw(0), dayofy(0), yr(0), ttlday(0), m(0), weekno(0);
	const  int  dinmth[13] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	//  Convert day, month and year to day of year 
	if (stTime.month == 1)
	{
		dayofy = stTime.day;
	}
	else
	{
		dayofy = 0;
		for (m = 1; m <= (stTime.month - 1); m++)
		{
			dayofy += dinmth[m];
			if (m == 2)
			{
				if (stTime.year % 4 == 0 && stTime.year % 100 != 0 || stTime.year % 400 == 0)
				{
					dayofy += 1;
				}
			}
		}
		dayofy += stTime.day;
	}
	//  Convert day of year and year into week number and day of week 
	ttlday = 360;
	for (yr = 1981; yr <= (stTime.year - 1); yr++)
	{
		ttlday += 365;
		if (yr % 4 == 0 && yr % 100 != 0 || yr % 400 == 0)
		{
			ttlday += 1;
		}
	}
	ttlday += dayofy;
	weekno = ttlday / 7;
	dayofw = ttlday - 7 * weekno;

	nGpsWeek = weekno;
	dGpsSeconds = dayofw * 86400.0 + stTime.hour * 3600.0 + stTime.minute * 60.0 + stTime.second + stTime.milliseconds / 1000000.;

	dGpsSeconds += dGPSSubUTC;
	if (dGpsSeconds > 7 * 24 * 3600)
	{
		dGpsSeconds -= 7 * 24 * 3600;
		nGpsWeek += 1;
	}

	return true;
}

// 用户确认后从外业文本完整重建校桩和打标，成功提交后重新加载当前工程视图。
void hnRoadDataProcess::slot_reimportMileagePilesAndMarks()
{
	auto dataManager = hnDataManager::getDataManager();
	auto project = dataManager ? dataManager->getCurrentProject() : nullptr;
	if (!project)
	{
		QMessageBox::warning(this, QStringLiteral("重新导入校桩打标"),
			QStringLiteral("当前没有打开的工程。"));
		return;
	}
	if (project->getProjectType() == PROJECT_TYPE::PROJECT_JD_3D_TYPE ||
		project->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
	{
		QMessageBox::warning(this, QStringLiteral("重新导入校桩打标"),
			QStringLiteral("当前工程没有可用的二维外业校桩和打标文本。"));
		return;
	}

	const QString confirmText = QStringLiteral(
		"该操作会使用 MileStoneCaliInfo.txt 和 RoadStatuMarkInfo.txt 替换当前成果库中的校桩和打标。\n"
		"系统会先校验文本并备份成果库，校验失败时不会清空数据库。是否继续？");
	if (QMessageBox::question(this, QStringLiteral("确认重新导入"), confirmText,
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
	{
		return;
	}

	QString backupPath;
	QString errorMessage;
	int pileCount = 0;
	int markCount = 0;
	QApplication::setOverrideCursor(Qt::WaitCursor);
	const bool success = project->reimportMileagePilesAndMarks(
		&backupPath, &pileCount, &markCount, &errorMessage);
	QApplication::restoreOverrideCursor();
	if (!success)
	{
		QMessageBox::critical(this, QStringLiteral("重新导入失败"), errorMessage);
		return;
	}

	QVector<hnCommon::hnMarkInfo> marks = project->getCurrentMarkVector();
	QVector<hnCommon::hnMilePile> piles = project->getCurrentMilePileVector();
	emit signal_updateProject(project->getCurProSetInfo(), marks, piles);
	m_2dPixScrollWidget->loadRoadPicture();
	if (project->getProjectType() != PROJECT_2D_TYPE)
		m_3dPixScrollWidget->load3dImage();
	updateAllWidget();
	QMessageBox::information(this, QStringLiteral("重新导入完成"),
		QStringLiteral("已写入 %1 条校桩、%2 条打标。\n成果库备份：%3")
		.arg(pileCount).arg(markCount).arg(backupPath));
}
void hnRoadDataProcess::slot_viewResultData()
{
	if (!m_projects || !m_projects->isOpenProject() || !m_projects->isHasProject())
	{
		QMessageBox::information(this, QString::fromLocal8Bit("成果库数据"), QString::fromLocal8Bit("请先打开工程。"));
		return;
	}
	hnResultDataDialog dialog(m_projects->getCurrentProject(), this);
	dialog.exec();
}
void hnRoadDataProcess::slot_backupsDatabase()
{
	if (!hnApp::hnDataManager::getDataManager()->isOpenProject()) {
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开工程!"),
			QString::fromLocal8Bit("确定"));
		return;

	}
	hnDBManagerDlg dlg(this);
	dlg.exec();
}

void hnRoadDataProcess::slot_clearAllDiseases()
{
	if (!hnApp::hnDataManager::getDataManager()->isOpenProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开工程!"),
			QString::fromLocal8Bit("确定"));
		return;
	}

	int ret = QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("是否删除所有病害与控制点？删除后病害无法恢复！")
		, QString::fromLocal8Bit("是"), QString::fromLocal8Bit("否"));

	if (0 == ret)
	{
		hnApp::hnDataManager::getDataManager()->getDiseaseService()->deleteAllDiseases();
		hnApp::hnDataManager::getDataManager()->getCurrentProject()->getDB()->getCtrlPointTable()->deleteAllData();
		//更新所有视图
		//this->updateAllWidget();
	}
	else
	{
		return;
	}

}

void hnRoadDataProcess::slot_updateDatabase()
{
	if (!m_projects->isOpenProject())
	{
		return;
	}
	m_projects->getCurrentProject()->updataMarkDatabase();
	m_projects->getCurrentProject()->updataMilePileDatabase();
}

void hnRoadDataProcess::slot_updateDiseaseDatabase()
{

}

bool hnRoadDataProcess::canUseContinuousViewSync() const
{
	const auto dataManager = hnDataManager::getDataManager();
	if (!dataManager || !dataManager->isOpenProject())
	{
		return false;
	}

	auto project = dataManager->getCurrentProject();
	if (!project || !project->get2DProject() || !project->get3DProject())
	{
		return false;
	}

	return m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget()
		&& m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget();
}

void hnRoadDataProcess::syncStreetViewBy2dEncoderMile(double encoderMile)
{
	// 拖动进度条时不同步读取景观图片；松开后的最终联动仍按原流程加载。
	if ((m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget()->isSdkNavigationPreviewActive())
		|| (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget()->isSdkBrowseActive()
            && m_3dPixScrollWidget->getPixWidget()->isSdkNavigationPreviewActive())) return;
	ViewPerformanceScope streetScope(m_2dPixScrollWidget ? m_2dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder() : nullptr,
		QStringLiteral("street_sync"));
	if (!hnDataManager::getDataManager()->isOpenProject() || !m_pStreetViewWidget)
	{
		return;
	}

	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project || !project->get2DProject())
	{
		return;
	}

	// 景观控件现有接口收的是“行驶距离（米，保留小数）”，内部再按 StreetDis/StreetDis2 算图片序号。
	{
		QSignalBlocker blocker(m_pStreetViewWidget);
		m_pStreetViewWidget->updateViewImage(qMax(0.0, encoderMile));
	}

	const QString streetImagePath = m_pStreetViewWidget->currentStreetImagePath();
	m_2dPixScrollWidget->getPixWidget()->setCurrentStreetPictureNameForStatus(streetImagePath);
	if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
	{
		m_3dPixScrollWidget->getPixWidget()->setCurrentStreetPictureNameForStatus(streetImagePath);
	}
}

void hnRoadDataProcess::syncContinuousViews(ContinuousViewSyncSource source, double sourceEncoderMile)
{
    auto* recorder = m_2dPixScrollWidget ? m_2dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder() : nullptr;
    if (!recorder && m_3dPixScrollWidget) recorder = m_3dPixScrollWidget->getPixWidget()->sdkPerformanceRecorder();
    ViewPerformanceScope syncScope(recorder, QStringLiteral("view_link"), QString::number(static_cast<int>(source)));
	if (m_isProgrammaticViewSync)
	{
		return;
	}

	const auto dataManager = hnDataManager::getDataManager();
	if (!dataManager || !dataManager->isOpenProject())
	{
		return;
	}

	auto project = dataManager->getCurrentProject();
	if (!project)
	{
		return;
	}

	const bool has2dView = project->get2DProject()
		&& m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget();
	const bool has3dView = project->get3DProject()
		&& m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget()
        && m_3dPixScrollWidget->getPixWidget()->isSdkBrowseActive();
	const bool canSync23d = has2dView && has3dView;
	const double sourceMile = qMax(0.0, sourceEncoderMile);
	const double syncToleranceMeters = 0.01;
	auto scrollBottomIfNeeded = [syncToleranceMeters](hn2d3dPixBaseWidget* pixWidget, double targetMile)
		{
			if (!pixWidget)
			{
				return;
			}

			const double clampedTargetMile = qMax(0.0, targetMile);
			if (qAbs(pixWidget->currentBottomEncoderMile() - clampedTargetMile) >= syncToleranceMeters)
			{
				pixWidget->scrollBottomToEncoderMile(clampedTargetMile);
			}
			pixWidget->refreshSdkViewState();
		};

	QScopedValueRollback<bool> syncingGuard(m_isProgrammaticViewSync, true);

	if (source == ContinuousViewSyncSource::Road2D)
	{
		if (canSync23d)
		{
			const double diff2d3d = project->get2d3dMileDiff();
			const double target3dMile = qMax(0.0, sourceMile - diff2d3d);
            m_3dPixScrollWidget->getPixWidget()->setSdkLinkedNavigationPreview(
                m_2dPixScrollWidget->getPixWidget()->isSdkNavigationPreviewActive());
			scrollBottomIfNeeded(m_3dPixScrollWidget->getPixWidget(), target3dMile);
		}

		if (has2dView)
		{
			syncStreetViewBy2dEncoderMile(sourceMile);
			m_2dPixScrollWidget->getPixWidget()->refreshSdkViewState();
		}
		return;
	}

	if (source == ContinuousViewSyncSource::Road3D)
	{
		if (canSync23d)
		{
			const double diff2d3d = project->get2d3dMileDiff();
			const double target2dMile = qMax(0.0, sourceMile + diff2d3d);
            m_2dPixScrollWidget->getPixWidget()->setSdkLinkedNavigationPreview(
                m_3dPixScrollWidget->getPixWidget()->isSdkNavigationPreviewActive());
			scrollBottomIfNeeded(m_2dPixScrollWidget->getPixWidget(), target2dMile);
			syncStreetViewBy2dEncoderMile(target2dMile);
			m_3dPixScrollWidget->getPixWidget()->refreshSdkViewState();
		}
		else if (has3dView)
		{
			m_3dPixScrollWidget->getPixWidget()->refreshSdkViewState();
		}
		return;
	}

	if (source == ContinuousViewSyncSource::Street)
	{
		if (has2dView)
		{
			scrollBottomIfNeeded(m_2dPixScrollWidget->getPixWidget(), sourceMile);
		}

		if (canSync23d)
		{
			const double diff2d3d = project->get2d3dMileDiff();
			const double target3dMile = qMax(0.0, sourceMile - diff2d3d);
			scrollBottomIfNeeded(m_3dPixScrollWidget->getPixWidget(), target3dMile);
		}

		const QString streetImagePath = m_pStreetViewWidget ? m_pStreetViewWidget->currentStreetImagePath() : QString();
		if (has2dView)
		{
			m_2dPixScrollWidget->getPixWidget()->setCurrentStreetPictureNameForStatus(streetImagePath);
			m_2dPixScrollWidget->getPixWidget()->refreshSdkViewState();
		}
		if (has3dView)
		{
			m_3dPixScrollWidget->getPixWidget()->setCurrentStreetPictureNameForStatus(streetImagePath);
			m_3dPixScrollWidget->getPixWidget()->refreshSdkViewState();
		}
	}
}
void hnRoadDataProcess::slot_streetWidgetFrameIdxChanged(double streetFrameIdx)
{
	if (m_isProgrammaticViewSync)
	{
		return;
	}

	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}
	if (!hnDataManager::getDataManager()->getCurrentProject()->get2DProject())
	{
		return;
	}

	// 景观信号传出来的是行驶距离，不是纯图片下标，直接作为 2D 编码器里程使用。
	syncContinuousViews(ContinuousViewSyncSource::Street, qMax(0.0, streetFrameIdx));
}

void hnRoadDataProcess::slot_setDepthCaculate(bool isCaculate)
{
	this->m_3dPixScrollWidget->getPixWidget()->setOpenDepthCaculate(isCaculate);
	this->m_2dPixScrollWidget->getPixWidget()->setOpenDepthCaculate(isCaculate);
}

void hnRoadDataProcess::slot_widgetMirrored(bool isH2dMirrored, bool isV2dMirrored, bool isH3dMirrored, bool isV3dMirrored)
{
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}
	if (hnDataManager::getDataManager()->getCurrentProject()->get2DProject())
	{
		hnDataManager::getDataManager()->getCurrentProject()->get2DProject()->setIsHMirrored(isH2dMirrored);
		hnDataManager::getDataManager()->getCurrentProject()->get2DProject()->setIsVMirrored(isV2dMirrored);
		this->m_2dPixScrollWidget->getPixWidget()->setHMirrored(isH2dMirrored);
		this->m_2dPixScrollWidget->getPixWidget()->setVMirrored(isV2dMirrored);
		this->m_2dPixScrollWidget->loadRoadPicture();
		this->m_2dPixScrollWidget->getPixWidget()->update();
	}

	if (hnDataManager::getDataManager()->getCurrentProject()->get3DProject())
	{
		hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->setIsHMirrored(isH3dMirrored);
		hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->setIsVMirrored(isV3dMirrored);
		this->m_3dPixScrollWidget->getPixWidget()->setHMirrored(isH3dMirrored);
		this->m_3dPixScrollWidget->getPixWidget()->setVMirrored(isV3dMirrored);
		this->m_3dPixScrollWidget->load3dImage();
		this->m_3dPixScrollWidget->getPixWidget()->update();
	}
}

void hnRoadDataProcess::slot_exportDXf()
{
	m_dxfExportDialog->exec();
}

void hnRoadDataProcess::slot_exportDiseaseDXf()
{
	//获取所有病害
	if (!hnApp::hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}
	int type = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType;
	if (type != 0 &&
		type != 2
		)
	{
		QMessageBox::critical(this, QStringLiteral("警告"), QStringLiteral("仅支持导出人工模式病害与设计模式病害"));
		return;
	}
	if (hnApp::hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_TYPE::PROJECT_23D_TYPE)
	{
		QMessageBox::critical(this, QStringLiteral("警告"), QStringLiteral("仅支持二三维工程"));
		return;
	}

	QVector<hnRoadDiseaseInfo> allDiseaseInfos;

	//加载病害

	hnPro::hnProject* project = hnApp::hnDataManager::getDataManager()->getCurrentProject();
	QVector<hnMile> miles = project->getCurrentMileVector();
	auto setting = project->getCurProSetInfo();
	QString standard = HnProjectEnums::roadTypeEnumToQString(project->getBaseStandard());
	if (type == 2)
	{
		//设计模式病害
		allDiseaseInfos = hnApp::hnDataManager::getDataManager()->getDiseaseService()->getAllDesignDiseases();

	}
	else
	{
		allDiseaseInfos = hnApp::hnDataManager::getDataManager()->getDiseaseService()->getAllRoadDiseases();
	}


	//弹出用户选择窗口
	//弹出对话框 让用户设置输出位置
	QString projectPath = QFileDialog::getExistingDirectory(this, QStringLiteral("请选择输出路径"));
	if (projectPath.isEmpty())
	{
		return;
	}
	QString outName = hnApp::hnDataManager::getDataManager()->getCurrentProject()->get2DProName() + QStringLiteral("病害.dxf");
	QString outFilePath = projectPath + "/" + outName;

	std::vector<	hnCommon::hn3dDiseaseDef<hnCommon::hn3dPointD>*> disVector;
	std::vector<	hnCommon::hn3dDiseaseLineDef<hnCommon::hn3dPointD>*> disLineVector;
	//设计模式病害导出
	if (hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType == 2)
	{
		for (auto diseaseInfo : allDiseaseInfos)
		{

			//处理病害 获得病害深度 
			if (diseaseInfo.vec3dRect.size() > 0)
			{
				bool isLine = diseaseInfo.nDrawType == 3 ? true : false;

				if (diseaseInfo.vec3dRect.size() <= 0)
				{
					QMessageBox::warning(nullptr, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("该功能不支持纯三维工程！"));
					return;
				}
				auto rect3d = diseaseInfo.vec3dRect.at(0);
				hnCommon::hn3dPointD pt3d;

				if (false == hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p0, pt3d))
				{
					QMessageBox::warning(nullptr, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("该功能不支持纯三维工程！"));
					return;
				}

				QVector<hnCommon::hn3dPointD> points;
				if (isLine)
				{

					for (int i = 0; i < diseaseInfo.vec3dRect.size(); ++i)
					{
						hnCommon::hn3dPointD pt3dTemp;
						hnDataManager::getDataManager()->getDisease3DPoint(diseaseInfo.vec3dRect[i].p0, pt3dTemp);
						points.push_back(pt3dTemp);

					}
				}
				else
				{
					hnCommon::hn3dPointD pt3d01, pt3d02, pt3d03;
					hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p1, pt3d01);
					hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p2, pt3d02);
					hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p3, pt3d03);
					points.push_back(pt3d);
					points.push_back(pt3d01);
					points.push_back(pt3d02);
					points.push_back(pt3d03);
				}

				hnCommon::hn3dDiseaseLineDef<hnCommon::hn3dPointD>* hn3dLineDis = new hnCommon::hn3dDiseaseLineDef<hnCommon::hn3dPointD>
					(points.toStdVector(), diseaseInfo.strDisName, diseaseInfo.dMileage, isLine);
				disLineVector.push_back(hn3dLineDis);
			}

		}

		QByteArray temp = outFilePath.toLocal8Bit();
		if (OutputDiseaseLine3dDxf(temp.constData(), disLineVector, type))
		{
			QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("处理完成"));

		}
		else
		{
			QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("处理失败,请检查是否生成!"));

		}

	}
	else
	{
		for (auto diseaseInfo : allDiseaseInfos)
		{
			//处理病害 获得病害深度

			if (diseaseInfo.vec3dRect.size() > 0)
			{
				auto rect3d = diseaseInfo.vec3dRect.at(0);
				hnCommon::hn3dPointD pt3d00, pt3d01, pt3d02, pt3d03;

				if (false == hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p0, pt3d00))
				{
					QMessageBox::warning(nullptr, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("该功能不支持纯三维工程！"));
					return;
				}
				else
				{
					hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p1, pt3d01);
					hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p2, pt3d02);
					hnDataManager::getDataManager()->getDisease3DPoint(rect3d.p3, pt3d03);
				}
				hnCommon::hn3dDiseaseDef<hnCommon::hn3dPointD>* hn3dDis = new hnCommon::hn3dDiseaseDef<hnCommon::hn3dPointD>(pt3d00, pt3d01, pt3d02, pt3d03, diseaseInfo.strDisName, diseaseInfo.dMileage);
				disVector.push_back(hn3dDis);
			}
		}
		QByteArray temp1 = outFilePath.toLocal8Bit();
		if (OutputDisease3dDxf(temp1.constData(), disVector, type))
		{
			QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("处理完成"));

		}
		else
		{
			QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("处理失败,请检查是否生成!"));

		}
	}
	//析构 
	for (hnCommon::hn3dDiseaseDef<hnCommon::hn3dPointD>* dis : disVector)
	{
		delete dis;
	}
	for (hnCommon::hn3dDiseaseLineDef<hnCommon::hn3dPointD>* dis : disLineVector)
	{
		delete dis;
	}
}



void hnRoadDataProcess::slot_exportHighAccuracyDiseaseDXf()
{
	//获取所有病害
	if (!hnApp::hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}
	HighAccuracySettingForm form;
	auto rc = form.exec();

	if (rc == QDialog::Accepted)
	{
		POS_CONVERT_INFO config = form.getConfigInfo();
		int type = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType;
		if (type != 0
			)
		{
			QMessageBox::critical(this, QStringLiteral("警告"), QStringLiteral("仅支持导出人工模式病害"));
			return;
		}
		if (hnApp::hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_TYPE::PROJECT_23D_TYPE
			&& hnApp::hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_TYPE::PROJECT_2D_TYPE)
		{
			QMessageBox::critical(this, QStringLiteral("警告"), QStringLiteral("仅支持二三维及二维工程"));
			return;
		}

		QVector<hnRoadDiseaseInfo> allDiseaseInfos;
		//加载病害

		hnPro::hnProject* project = hnApp::hnDataManager::getDataManager()->getCurrentProject();


		QString  highGpsFilePath = project->get2DProject()->getBasePath() + "\\HighGps2Mile.txt";
		if (!QFile::exists(highGpsFilePath))
		{
			QMessageBox::critical(this, QStringLiteral("警告"), QStringLiteral("非高精度模块或未进行gps桩号匹配，无法导出高精度病害dxf!"));
			return;
		}
		else
		{
			project->get2DProject()->initGpsInfos();
		}
		QVector<hnMile> miles = project->getCurrentMileVector();
		auto setting = project->getCurProSetInfo();
		QString standard = HnProjectEnums::roadTypeEnumToQString(project->getBaseStandard());


		if (PROJECT_TYPE::PROJECT_23D_TYPE == hnApp::hnDataManager::getDataManager()->getCurrentProject()->getProjectType() ||
			PROJECT_TYPE::PROJECT_2D_TYPE == hnApp::hnDataManager::getDataManager()->getCurrentProject()->getProjectType())
		{

			allDiseaseInfos = hnApp::hnDataManager::getDataManager()->getDiseaseService()->getAllRoadDiseases();
		}
		else
		{
			QMessageBox::warning(nullptr, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("该功能不支持纯三维工程！"));
			return;
		}

		//弹出对话框 让用户设置输出位置
		QString projectPath = QFileDialog::getExistingDirectory(this, QStringLiteral("请选择输出路径"));
		if (projectPath.isEmpty())
		{
			return;
		}
		QString outName = hnApp::hnDataManager::getDataManager()->getCurrentProject()->get2DProName() + QStringLiteral("高精度病害.dxf");
		QString outFilePath = projectPath + "/" + outName;
		std::unique_ptr<HighAccuracyPositioning>m_highAccuracy =
			std::make_unique<  HighAccuracyPositioning>(hnApp::hnDataManager::getDataManager()->getCurrentProject());
		std::vector<	hnCommon::hn2dDiseaseDef<hnCommon::hn2dGpsPoint>*> disVector;
		hnHighAcc2Plane plane;
		plane.initialParam(&config);
		for (auto diseaseInfo : allDiseaseInfos)
		{
			//处理病害 获得病害深度

			if (diseaseInfo.vec2dRect.size() > 0)
			{
				auto rect2d = diseaseInfo.vec2dRect.at(0);
				hnCommon::hn2dGpsPoint pt2d00, pt2d01, pt2d02, pt2d03;
				hnCommon::hn2dGpsPoint ptResult0, ptResult1, ptResult2, ptResult3;


				m_highAccuracy->getHighAccPosition(true, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p0.m_dmi), rect2d.p0.x, rect2d.p0.y, pt2d00.x, pt2d00.y, pt2d00.z);
				m_highAccuracy->getHighAccPosition(true, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p1.m_dmi), rect2d.p1.x, rect2d.p1.y, pt2d01.x, pt2d01.y, pt2d01.z);
				m_highAccuracy->getHighAccPosition(true, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p2.m_dmi), rect2d.p2.x, rect2d.p2.y, pt2d02.x, pt2d02.y, pt2d02.z);
				m_highAccuracy->getHighAccPosition(true, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p3.m_dmi), rect2d.p3.x, rect2d.p3.y, pt2d03.x, pt2d03.y, pt2d03.z);


				plane.convertBLHToProjection(pt2d00.x, pt2d00.y, pt2d00.z, ptResult0.x, ptResult0.y, ptResult0.z);
				plane.convertBLHToProjection(pt2d01.x, pt2d01.y, pt2d01.z, ptResult1.x, ptResult1.y, ptResult1.z);
				plane.convertBLHToProjection(pt2d02.x, pt2d02.y, pt2d02.z, ptResult2.x, ptResult2.y, ptResult2.z);
				plane.convertBLHToProjection(pt2d03.x, pt2d03.y, pt2d03.z, ptResult3.x, ptResult3.y, ptResult3.z);




				hnCommon::hn2dDiseaseDef<hnCommon::hn2dGpsPoint>* hn2dDis =
					new hnCommon::hn2dDiseaseDef<hnCommon::hn2dGpsPoint>(ptResult0, ptResult1, ptResult2, ptResult3, diseaseInfo.strDisName, diseaseInfo.dMileage);




				/*	m_highAccuracy->getHighAccPosition(false, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p0.m_dmi), rect2d.p0.x, rect2d.p0.y, pt2d00.x, pt2d00.y, pt2d00.z);
					m_highAccuracy->getHighAccPosition(false, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p1.m_dmi), rect2d.p1.x, rect2d.p1.y, pt2d01.x, pt2d01.y, pt2d01.z);
					m_highAccuracy->getHighAccPosition(false, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p2.m_dmi), rect2d.p2.x, rect2d.p2.y, pt2d02.x, pt2d02.y, pt2d02.z);
					m_highAccuracy->getHighAccPosition(false, m_xrSetting->equipType, project->enclToTrueMile(rect2d.p3.m_dmi), rect2d.p3.x, rect2d.p3.y, pt2d03.x, pt2d03.y, pt2d03.z);



					hnCommon::hn2dDiseaseDef<hnCommon::hn2dGpsPoint>* hn2dDis =
						new hnCommon::hn2dDiseaseDef<hnCommon::hn2dGpsPoint>(pt2d00, pt2d01, pt2d02, pt2d03, diseaseInfo.strDisName, diseaseInfo.dMileage);
	*/

				disVector.push_back(hn2dDis);
			}


		}
		QByteArray temp1 = outFilePath.toLocal8Bit();
		if (OutputDisease2dGpsDxf(temp1.constData(), disVector, type))
		{
			QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("处理完成"));

		}
		else
		{
			QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("处理失败,请检查是否生成!"));

		}

		//析构 
		for (hnCommon::hn2dDiseaseDef<hnCommon::hn2dGpsPoint>* dis : disVector)
		{
			delete dis;
		}
	}
	else
	{
		return;
	}
}

void hnRoadDataProcess::slot_exportGjDatas()
{
	// 根据全部已导入工程选择并批量生成与二维软件一致的国检转换中间数据。
	if (!m_projects->isOpenProject())
	{
		return;
	}
	//弹出界面
	if (!m_projects->isHasProject())
	{
		QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("当前没有可用的工程"),
			QStringLiteral("确定"));
		return;
	}
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto allPorject = manager->getAllBaseProject();
	if (allPorject.empty())
	{
		return;
	}

	bool containsRuralRoad = false;
	bool containsDegreeRoad = false;
	for (hnPro::hnProject* project : allPorject)
	{
		if (!project)
		{
			continue;
		}
		if (project->getBaseStandard() == HnProjectEnums::CityRoad)
		{
			QMessageBox::information(this, QStringLiteral("国检转换不可用"),
				QStringLiteral("当前导入工程中包含城镇道路工程，仅提供标准规范报表导出，不支持国检转换。"));
			return;
		}
		containsDegreeRoad = containsDegreeRoad || project->getBaseStandard() == HnProjectEnums::DegreeRoad2018;
		containsRuralRoad = containsRuralRoad
			|| project->getBaseStandard() == HnProjectEnums::RuralRoadlowLevel;
	}

	hnGjExportModeDialog modeDialog(containsRuralRoad, this, containsDegreeRoad);
	if (modeDialog.exec() != QDialog::Accepted)
	{
		return;
	}
	const hnGjExportStandard exportStandard = modeDialog.selectedStandard();
	// 仅采集本次导出参数，不保存到工程数据库。
	hnGjBatchDialog batchDialog(this);
	for (int nIndex = 0; nIndex < static_cast<int>(allPorject.size()); ++nIndex)
	{
		hnPro::hnProject* pProject = allPorject[nIndex];
		hnCommon::hnProjectSetInfo info;
		if (!pProject || !pProject->get2DProject() || !hnReportProjectInfo::readDatabaseInfo(pProject, info))
			continue;
		batchDialog.addProject(nIndex, pProject->get2DProName(), hnGjConvertSourceService::readCountyCode(pProject),
			QString::fromLocal8Bit(info.strNumber).trimmed());
	}
	if (batchDialog.exec() != QDialog::Accepted)
		return;

	const QString batchCountyCode = batchDialog.countyCode();
	hnGjOutputSelection outputSelection = modeDialog.selectedOutputSelection();
	outputSelection.mapRouteCodes = batchDialog.routeCodes();
	if (QMessageBox::question(this, QStringLiteral("生成国检转换中间数据"),
		QStringLiteral("全部工程按【%1】使用区划代码 %2，忽略工程原区划代码。\n"
			"生成成功后将替换对应工程的 ConverSource，是否继续？")
			.arg(hnGjConvertSourceService::standardDisplayName(exportStandard), batchCountyCode),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	// 国检格式按桩号分段并保留校桩；临时覆盖设置会在函数退出时自动恢复。
	QScopedValueRollback<bool> restoreMileWithMark(m_xrSetting->outMileWithMark, true);
	QScopedValueRollback<bool> restoreFormatDmi(m_xrSetting->outExcelFormatDmi, false);
	QScopedValueRollback<bool> restoreRoadUnitMark(m_xrSetting->outRoadUnitMark, true);
	QScopedValueRollback<int> restoreDiseasePicture(m_xrSetting->diseaseExcelOutPicture, 0);

	QProgressDialog progress(QStringLiteral("正在预检全部工程..."), QStringLiteral("取消"), 0, 0, this);
	progress.hide();
	progress.setWindowTitle(QStringLiteral("生成国检转换中间数据"));
	progress.setWindowModality(Qt::WindowModal);
	progress.setMinimumDuration(0);
	progress.setAutoClose(false);
	progress.setAutoReset(false);
	progress.setFixedSize(QSize(660, 180));
	progress.ensurePolished();
	progress.move(window()->frameGeometry().center() - progress.frameGeometry().center());
	progress.setValue(0);
	progress.show();
	QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

	hnGjConvertSourceService service;
	const hnGjBatchResult batchResult = service.exportBatch(allPorject, batchCountyCode, exportStandard, outputSelection,
		[&progress](int current, int total, const QString& message)
		{
			progress.setMaximum(qMax(1, total));
			progress.setValue(current);
			progress.setLabelText(message);
			QApplication::processEvents();
			return !progress.wasCanceled();
		});
	progress.close();

	QStringList summary;
	if (!batchResult.preflightErrors.isEmpty())
	{
		summary << QStringLiteral("批量预检未通过，未修改任何工程的 ConverSource。") << QString();
		summary << batchResult.preflightErrors;
	}
	else
	{
		summary << QStringLiteral("完整成功：%1　部分成功：%2　失败：%3　跳过：%4%5")
			.arg(batchResult.completeSuccessCount()).arg(batchResult.partialSuccessCount())
			.arg(batchResult.failedCount()).arg(batchResult.skippedCount())
			.arg(batchResult.canceled ? QStringLiteral("　（用户已取消）") : QString());
		for (const hnGjProjectResult& result : batchResult.projects)
		{
			summary << QString();
			const QString state = result.success && !result.skippedOutputs.isEmpty() ? QStringLiteral("部分成功")
				: result.success ? QStringLiteral("完整成功")
				: result.skipped ? QStringLiteral("跳过") : QStringLiteral("失败");
			summary << QStringLiteral("【%1】%2").arg(state, result.projectName);
			if (!result.outputPath.isEmpty()) summary << QStringLiteral("输出：%1").arg(result.outputPath);
			if (!result.skippedOutputs.isEmpty())
			{
				summary << QStringLiteral("未生成：%1").arg(result.skippedOutputs.join(QStringLiteral("、")));
			}
			if (!result.errorMessage.isEmpty()) summary << QStringLiteral("原因：%1").arg(result.errorMessage);
			for (const QString& warning : result.warnings) summary << QStringLiteral("注意：%1").arg(warning);
		}
	}

	QDialog dialog(this);
	dialog.setWindowTitle(batchResult.preflightErrors.isEmpty()
		? QStringLiteral("国检转换中间数据批量结果") : QStringLiteral("国检转换中间数据预检失败"));
	dialog.resize(900, 600);
	QVBoxLayout* layout = new QVBoxLayout(&dialog);
	QTextEdit* details = new QTextEdit(&dialog);
	details->setReadOnly(true);
	details->setLineWrapMode(QTextEdit::NoWrap);
	details->setPlainText(summary.join(QStringLiteral("\n")));
	layout->addWidget(details);
	QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addWidget(buttons);
	dialog.exec();
}

void hnRoadDataProcess::slot_openGjSoftware()
{
	QProcess process;

	//获取影像生成软件绝对路径
	QString cutImageSoftName = QApplication::applicationDirPath() + "/HNRoadFormatConverter/HNRoadFormatConverter.exe";
	QStringList arguments;

	//启动程序  非阻塞的方式
	process.startDetached(cutImageSoftName, arguments);
}

void hnRoadDataProcess::slot_importCtrlPoints()
{
	if (false == hnDataManager::getDataManager()->isOpenProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开工程"));
		return;
	}

	if (nullptr == hnDataManager::getDataManager()->getCurrentProject()->get3DProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开工程"));
		return;
	}

	// 提示用户选择文件
	QString fileName = QFileDialog::getOpenFileName(this);
	if (true == fileName.isEmpty())
	{
		return;
	}
	QFile file(fileName);
	file.open(QIODevice::ReadOnly);
	while (false == file.atEnd())
	{
		hnKZDDataInfo ctrlPoint;
		QString line = file.readLine();
		QStringList list = line.split(',');
		if (7 != list.size())
		{
			continue;
		}
		const int id = hnDataManager::getDataManager()->getCurrentProject()->getDB()->getCtrlPointTable()->getMaxID();
		ctrlPoint.nID = id;
		QString name = QString::fromLocal8Bit("控制点_%1").arg(id);
		strcpy(ctrlPoint.strKzdName, name.toLocal8Bit().data());
		const double trueMile = list.at(1).toDouble();
		const double encoderMile = m_3dPixScrollWidget->getPixWidget()->trueMileToEncoderMile(trueMile);
		ctrlPoint.dMileage = encoderMile;
		ctrlPoint.dGpsTimer = list.at(2).toDouble();

		// 获取图像名称
		QString pixName = hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getImageByMile(encoderMile);
		strcpy(ctrlPoint.strImageName, pixName.toLocal8Bit().data());
		// 获取x坐标
		ctrlPoint.nLocX = list.at(6).toInt();
		// 获取y坐标
		const double roadHeight = hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getImageHeightScale() *
			hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getImagePixelHeight();

		double singlePixMile = fmod(encoderMile, roadHeight);
		singlePixMile = roadHeight - singlePixMile;
		const double yScale = hnDataManager::getDataManager()->getCurrentProject()->get3DProject()->getImageHeightScale();
		const int y = singlePixMile / yScale;
		ctrlPoint.nLocY = y;

		ctrlPoint.dX = list.at(3).toDouble();
		ctrlPoint.dY = list.at(4).toDouble();
		ctrlPoint.dZ = list.at(5).toDouble();
		hnDataManager::getDataManager()->getCurrentProject()->getDB()->getCtrlPointTable()->writeData(ctrlPoint);

	}

	QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("导入完成"));

}

void hnRoadDataProcess::slot_exportCtrlPoints()
{
	if (false == hnDataManager::getDataManager()->isOpenProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开工程"));
		return;
	}

	if (nullptr == hnDataManager::getDataManager()->getCurrentProject()->get3DProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开三维工程"));
		return;
	}

	//提示用户选择文件夹
	QString filePath = QFileDialog::getExistingDirectory(this);
	if (true == filePath.isEmpty())
	{
		return;
	}
	QString fileName = filePath + QString::fromLocal8Bit("/二三维自用控制点信息.txt");

	QFile file(fileName);

	if (false == file.open(QIODevice::WriteOnly))
	{
		return;
	}
	QTextStream stream(&file);

	// 获取所有控制点
	std::vector<hnKZDDataInfo> ctrlPoints;
	hnDataManager::getDataManager()->getCurrentProject()->getDB()->getCtrlPointTable()->readData(ctrlPoints);

	for (const hnKZDDataInfo ctrlPoint : qAsConst(ctrlPoints))
	{
		double trueMile = m_3dPixScrollWidget->getPixWidget()->encoderMileToTrueMile(ctrlPoint.dMileage);
		QString lineData = QString("%1,%2,%3,%4,%5,%6,%7")
			.arg(QString::fromLocal8Bit(ctrlPoint.strKzdName))
			.arg(trueMile, 0, 'f', 8)
			.arg(ctrlPoint.dGpsTimer, 0, 'f', 8)
			.arg(ctrlPoint.dX, 0, 'f', 8)
			.arg(ctrlPoint.dY, 0, 'f', 8)
			.arg(ctrlPoint.dZ, 0, 'f', 8)
			.arg(ctrlPoint.nLocX);
		stream << lineData << endl;
	}

	QString outFileName = filePath + QString::fromLocal8Bit("/控制点信息.txt");

	QFile outFile(outFileName);

	if (false == outFile.open(QIODevice::WriteOnly))
	{
		return;
	}
	QTextStream outStream(&outFile);
	for (const hnKZDDataInfo ctrlPoint : qAsConst(ctrlPoints))
	{
		double trueMile = m_3dPixScrollWidget->getPixWidget()->encoderMileToTrueMile(ctrlPoint.dMileage);
		QString lineData = QString("%1,%2,%3,%4,%5,%6")
			.arg(QString::fromLocal8Bit(ctrlPoint.strKzdName))
			.arg(trueMile, 0, 'f', 8)
			.arg(ctrlPoint.dGpsTimer, 0, 'f', 8)
			.arg(ctrlPoint.dX, 0, 'f', 8)
			.arg(ctrlPoint.dY, 0, 'f', 8)
			.arg(ctrlPoint.dZ, 0, 'f', 8);
		outStream << lineData << endl;
	}
	file.close();
	outFile.close();
	QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("导出完成"));
}

void hnRoadDataProcess::slot_mergeAutoDisease()
{
	//	//异常处理
	//	if (!hnDataManager::getDataManager()->isOpenProject())
	//	{
	//		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请打开工程"),
	//			QString::fromLocal8Bit("确定"));
	//		return;
	//	}
	//	//获取框选类型
	//	int frameType = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().nDrawType;
	//	if (2 == frameType)
	//	{
	//		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("设计模式不支持病害拼接"), QString::fromLocal8Bit("确定"));
	//		return;
	//	}
	//
	//	//提示用户是否继续
	//	QString frameTypeQString = frameType == 0 ? QString::fromLocal8Bit("人工模式") : QString::fromLocal8Bit("自动化模式");
	//	auto reply = QMessageBox::question(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("您即将进行%1病害的病害拼接，"
	//		"此过程不可逆，请做好备份工作，是否继续？").arg(frameTypeQString),
	//		QString::fromLocal8Bit("是"), QString::fromLocal8Bit("否"));
	//	if (1 == reply)
	//	{
	//		return;
	//	} 
	//	//定义导出对象
	//	hnImportAidcDiseases importDisease(frameType, this);
	//
	//
	//	//将自动识别的病害转换成本程序的病害类型
	//	QMap<QString, std::vector<hnCommon::hnRoadDiseaseInfo>> diseases; 
	//
	//	QVector<hnRoadDiseaseInfo> allDiseaseInfos;
	//	// 二三维病害
	//	hnPro::hnProject* project = hnApp::hnDataManager::getDataManager()->getCurrentProject();
	//	QVector<hnMile> miles = project->getCurrentMileVector();
	//	hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurDB()->getDiseaseTable()->readRoadDiseaseData(miles, allDiseaseInfos, project->getCurProSetInfo().nLineType, project->getRoadSpace());
	//
	//	for (auto dis: allDiseaseInfos)
	//	{
	//
	//		QString disName = QString::fromLocal8Bit( dis.strDiseaseTableName);
	//		if (diseases.keys().contains(disName))
	//		{
	//			diseases[disName].push_back(dis);
	//		}
	//		else
	//		{
	//			std::vector<hnCommon::hnRoadDiseaseInfo> singleTableResultDiseases;
	//			singleTableResultDiseases.push_back(dis);
	//			diseases.insert(disName, singleTableResultDiseases);
	//		}
	//
	//	} 
	//	if (diseases.isEmpty())
	//	{
	//		return;
	//	}
	//
	//#if 1
	//	//合并纵向裂缝、修补病害。
	//	const double roadWidth = hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().dRoadLength;
	//	const int pixHeight = hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo().picPixelY;
	//	bool isVMirror = hnDataManager::getDataManager()->getCurrentProject()->get2DProject()->getIsVMirrored();
	//	mergeAidcDiseases merge(roadWidth, pixHeight, isVMirror, this);
	//	diseases = merge.mergeDiseases(diseases);
	//#endif 
	//	//批量写入数据库
	//	importDisease.writeDb(diseases);
	//
	//	//提示用户完成
	//	QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("拼接病害完成"));
}

void hnRoadDataProcess::updateAllWidget()
{
	if (this->m_2dPixScrollWidget && this->m_2dPixScrollWidget->getPixWidget())
	{
		this->m_2dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
		this->m_2dPixScrollWidget->update();
	}
	if (this->m_3dPixScrollWidget && this->m_3dPixScrollWidget->getPixWidget())
	{
		this->m_3dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
		this->m_3dPixScrollWidget->update();
	}
	this->m_diseaseListWidget->updateAllDiseases();
	updateLineCameraAreaActionState();
}
void hnRoadDataProcess::updatePixWidget()
{
	this->m_2dPixScrollWidget->update();
	this->m_3dPixScrollWidget->update();
}

void hnRoadDataProcess::updateTreeWidget()
{
	//清空树状视图
	this->m_projectListTreeWidget->clear();


	hnPro::hnProjectManager* projects = m_projects->getProjectManager();

	//添加节点到树上
	QMap<QString, QVector<hnProjectDataInfo>> projectDatas;
	for each(hnProjectDataInfo data in m_projectDataInfos)
	{
		QString temp(QString::fromLocal8Bit(data.strProJectName));
		if (projectDatas.keys().contains(temp))
		{
			projectDatas[temp].append(data);
		}
		else
		{
			QVector<hnProjectDataInfo> vDatas;
			vDatas.push_back(data);
			projectDatas.insert(temp, vDatas);
		}
	}

	for (QMap<QString, QVector<hnProjectDataInfo>>::iterator
		it = projectDatas.begin(); it != projectDatas.end(); ++it)
	{
		QString key = it.key();
		QVector<hnProjectDataInfo> vec = it.value();
		QTreeWidgetItem* projectNameItem = new QTreeWidgetItem(m_projectListTreeWidget);
		projectNameItem->setText(0, key);
		projectNameItem->setData(1, Qt::UserRole, 1);

		//判断是不是当前工程，如果是当前工程  就加粗
		QString currentProjectName;
		if (hnApp::hnDataManager::getDataManager()->isOpenProject())
		{
			currentProjectName = hnDataManager::getDataManager()->getCurrentProject()->getProjectName();
			if (currentProjectName == key)
			{
				QFont font = projectNameItem->font(0);
				font.setBold(true);
				projectNameItem->setFont(0, font);
			}
		}
		QTreeWidgetItem* projectTitle2dItem = new QTreeWidgetItem(projectNameItem);
		projectTitle2dItem->setText(0, QStringLiteral("二维工程"));
		projectTitle2dItem->setData(1, Qt::UserRole, 1);

		QTreeWidgetItem* projectTitle3dItem = new QTreeWidgetItem(projectNameItem);
		projectTitle3dItem->setText(0, QStringLiteral("三维工程"));
		projectTitle3dItem->setData(1, Qt::UserRole, 1);

		for (int i = 0; i < vec.count(); ++i)
		{

			auto projectInfo = vec[i];

			if (projectInfo.proSetInfo.nWorkType == PROJECT_TYPE::PROJECT_2D_TYPE)
			{
				//添加二维工程
				QTreeWidgetItem* item2d = new QTreeWidgetItem(projectTitle2dItem);

				//如果是当前二维工程,就加粗处理
				QString projectName2d(QString::fromLocal8Bit(projectInfo.str2DProName));
				if (hnApp::hnDataManager::getDataManager()->isOpenProject())
				{
					if (projectName2d == hnDataManager::getDataManager()->getCurrentProject()->get2DProName())
					{
						QFont font = item2d->font(0);
						font.setBold(true);
						item2d->setFont(0, font);
					}
				}

				item2d->setText(0, projectName2d);
				item2d->setData(1, Qt::UserRole, 0);
			}
			else if (projectInfo.proSetInfo.nWorkType == PROJECT_TYPE::PROJECT_23D_TYPE)
			{
				//添加二维工程
				QTreeWidgetItem* item2d = new QTreeWidgetItem(projectTitle2dItem);

				//如果是当前二维工程,就加粗处理
				QString projectName2d(QString::fromLocal8Bit(projectInfo.str2DProName));
				if (hnApp::hnDataManager::getDataManager()->isOpenProject())
				{
					if (projectName2d == hnDataManager::getDataManager()->getCurrentProject()->get2DProName())
					{
						QFont font = item2d->font(0);
						font.setBold(true);
						item2d->setFont(0, font);
					}
				}

				item2d->setText(0, projectName2d);
				item2d->setData(1, Qt::UserRole, 0);

				//添加三维工程  
				QTreeWidgetItem* item3d = new QTreeWidgetItem(projectTitle3dItem);

				//如果是当前三维工程，就加粗处理
				QString projectName3d(QString::fromLocal8Bit(projectInfo.str3DProName));
				if (hnApp::hnDataManager::getDataManager()->isOpenProject())
				{
					if (projectName3d == hnDataManager::getDataManager()->getCurrentProject()->get3DProName())
					{
						QFont font = item3d->font(0);
						font.setBold(true);
						item3d->setFont(0, font);
					}
				}

				item3d->setText(0, projectName3d);
				item3d->setData(1, Qt::UserRole, 1);
				item3d->setFlags(item3d->flags() & ~Qt::ItemIsEnabled);
			}
			else
			{
				//单独三维工程
				//添加三维工程  
				QTreeWidgetItem* item3d = new QTreeWidgetItem(projectTitle3dItem);

				//如果是当前三维工程，就加粗处理
				QString projectName3d(QString::fromLocal8Bit(projectInfo.str3DProName));
				if (hnApp::hnDataManager::getDataManager()->isOpenProject())
				{
					if (projectName3d == hnDataManager::getDataManager()->getCurrentProject()->get3DProName())
					{
						QFont font = item3d->font(0);
						font.setBold(true);
						item3d->setFont(0, font);
					}
				}

				item3d->setText(0, projectName3d);
				item3d->setData(1, Qt::UserRole, 2);
				item3d->setFlags(item3d->flags() & ~Qt::ItemIsEnabled);
			}


		}
		//如果是当前工程，展开所有节点
		const int maxProjectSize = 5;
		if (currentProjectName == key || vec.size() < maxProjectSize)
		{
			projectNameItem->setExpanded(true);
			projectTitle2dItem->setExpanded(true);
			projectTitle3dItem->setExpanded(true);
		}
	}
}

void hnRoadDataProcess::allWidgetLoadPictures()
{
	QElapsedTimer totalTimer;
	QElapsedTimer stepTimer;
	totalTimer.start();
	qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStart]";
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][AllWidgetLoadStart]";
#endif
	// 加载当前工程数据
	hnPro::hnProject* curProject = hnApp::hnDataManager::getDataManager()->getCurrentProject();
	if (curProject)
	{
		updateProjectTypeActionVisibility(curProject->getProjectType());

		// Restore project-specific display settings before any image decode is queued.
		applyProjectImageAdjustments();
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][AllWidgetLoadProject]"
			<< "projectType=" << static_cast<int>(curProject->getProjectType())
			<< "projectName=" << curProject->getProjectName();
#endif
		if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_23D_TYPE)
		{
			// 加载当前工程路面影像
			stepTimer.start();
			this->m_2dPixScrollWidget->loadRoadPicture();
			qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStep]"
				<< "name=2dRoadPicture"
				<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
			qDebug().noquote() << "[HN_PERF][AllWidgetLoadStep]" << "step=2dRoadPicture" << "elapsedMs=" << stepTimer.elapsed();
#endif

			// 加载景观影像
			if (m_pStreetViewWidget)
			{
				stepTimer.restart();
				m_pStreetViewWidget->initView();
				qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStep]"
					<< "name=streetView"
					<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
				qDebug().noquote() << "[HN_PERF][AllWidgetLoadStep]" << "step=streetView" << "elapsedMs=" << stepTimer.elapsed();
#endif
			}
			// 加载三维影像
			if (hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_2D_TYPE)
			{
				stepTimer.restart();
				m_3dPixScrollWidget->load3dImage();
				qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStep]"
					<< "name=3dImage"
					<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
				qDebug().noquote() << "[HN_PERF][AllWidgetLoadStep]" << "step=3dImage" << "elapsedMs=" << stepTimer.elapsed();
#endif
			}
		}
		else if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_2D_TYPE)
		{
			// 加载当前工程路面影像
			stepTimer.start();
			this->m_2dPixScrollWidget->loadRoadPicture();
			qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStep]"
				<< "name=2dRoadPicture"
				<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
			qDebug().noquote() << "[HN_PERF][AllWidgetLoadStep]" << "step=2dRoadPicture" << "elapsedMs=" << stepTimer.elapsed();
#endif

			// 加载景观影像
			if (m_pStreetViewWidget)
			{
				stepTimer.restart();
				m_pStreetViewWidget->initView();
				qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStep]"
					<< "name=streetView"
					<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
				qDebug().noquote() << "[HN_PERF][AllWidgetLoadStep]" << "step=streetView" << "elapsedMs=" << stepTimer.elapsed();
#endif
			}
		}
		else
		{
			// 加载三维影像
			if (hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_2D_TYPE)
			{
				stepTimer.start();
				m_3dPixScrollWidget->load3dImage();
				qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadStep]"
					<< "name=3dImage"
					<< "elapsedMs=" << stepTimer.elapsed();
#ifdef _DEBUG
				qDebug().noquote() << "[HN_PERF][AllWidgetLoadStep]" << "step=3dImage" << "elapsedMs=" << stepTimer.elapsed();
#endif
			}
		}

	}
	qInfo().noquote() << "[HN_PROJECT][AllWidgetLoadEnd]"
		<< "totalMs=" << totalTimer.elapsed();
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][AllWidgetLoadEnd]" << "totalMs=" << totalTimer.elapsed();
#endif
}

void hnRoadDataProcess::updateProjectTypeActionVisibility(PROJECT_TYPE projectType)
{
	const bool isVisible = projectType != PROJECT_2D_TYPE;

	m_ComputeGeoaligAction->setVisible(isVisible);
	m_2d3dMileCorrentAct->setVisible(isVisible);
	m_createImageAct->setVisible(isVisible);
	m_cutImageAct->setVisible(true);
	m_oDViewportAct->setVisible(isVisible);
	m_3dGrayModeAct->setVisible(isVisible);
	m_3dRgbModeAct->setVisible(isVisible);

	if (m_exportGJDatasAction)
	{
		bool canExport = false;
		bool containsCityRoad = false;
		hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
		const std::vector<hnPro::hnProject*> projects = manager
			? manager->getAllBaseProject() : std::vector<hnPro::hnProject*>();
		if (!projects.empty())
		{
			canExport = true;
			for (hnPro::hnProject* project : projects)
			{
				if (!project || !project->get2DProject())
				{
					canExport = false;
					break;
				}
				const HnProjectEnums::StandardParmTypeEnum standard = project->getBaseStandard();
				if (standard == HnProjectEnums::CityRoad)
				{
					containsCityRoad = true;
					canExport = false;
					break;
				}
				if (standard != HnProjectEnums::DegreeRoad2018
					&& standard != HnProjectEnums::RuralRoadlowLevel)
				{
					canExport = false;
					break;
				}
			}
		}
		m_exportGJDatasAction->setEnabled(canExport);
		m_exportGJDatasAction->setToolTip(containsCityRoad
			? QStringLiteral("城镇道路工程仅提供标准规范报表导出，不支持国检转换")
			: QStringLiteral("按已导入工程类型选择并生成国检转换中间数据"));
	}
}

void hnRoadDataProcess::clearCurrentProjectUiState()
{
    ++m_diseaseNavigationTicket;
	if (m_IrmShowWidget) m_IrmShowWidget->resetData();
	// 无工程时恢复初始功能区状态，避免保留上一工程的隐藏状态。
	updateProjectTypeActionVisibility(PROJECT_23D_TYPE);
	if (m_exportGJDatasAction)
	{
		m_exportGJDatasAction->setEnabled(false);
	}

	if (m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
	{
		m_2dPixScrollWidget->getPixWidget()->clearPix();
		m_2dPixScrollWidget->getPixWidget()->clearSdkView();
	}
	if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
	{
		m_3dPixScrollWidget->getPixWidget()->clearPix();
		m_3dPixScrollWidget->getPixWidget()->clearSdkView();
	}
	if (m_pStreetViewWidget)
	{
		m_pStreetViewWidget->clearPix();
	}
	if (m_diseaseListWidget)
	{
		m_diseaseListWidget->clearDiseases();
	}
	if (m_projectWidget)
	{
		m_projectWidget->clearProjectInfo();
	}
	if (m_projectListTreeWidget)
	{
		m_projectListTreeWidget->clear();
	}
	if (m_mapWidget)
	{
		m_mapWidget->clearMapData();
	}
	if (m_statusBarWidget)
	{
		m_statusBarWidget->updateLabelTextSlot(QString());
	}
}
void hnRoadDataProcess::clearAllWidgetPixs()
{
	m_2dPixScrollWidget->getPixWidget()->clearPix();
	m_3dPixScrollWidget->getPixWidget()->clearPix();
	m_pStreetViewWidget->clearPix();
}

void hnRoadDataProcess::setLayout(PROJECT_TYPE projectType)
{
	QString strAppDirPath = QCoreApplication::applicationDirPath();
	QString strLayoutPath = "";
	switch (projectType)
	{
	case hnCommon::PROJECT_2D_TYPE:
		strLayoutPath = strAppDirPath + "/Layout2D.ini";
		break;
	case hnCommon::PROJECT_XD_3D_TYPE:
		strLayoutPath = strAppDirPath + "/Layout3D.ini";
		break;
	case hnCommon::PROJECT_JD_3D_TYPE:
		strLayoutPath = strAppDirPath + "/Layout3D.ini";
		break;
	case hnCommon::PROJECT_23D_TYPE:
		strLayoutPath = strAppDirPath + "/Layout23D.ini";
		break;
	default:
		break;
	}

	if (QFileInfo::exists(strLayoutPath) == false)
	{
		return;
	}

	// 读取数据;
	QFile file(strLayoutPath);
	if (file.open(QIODevice::ReadOnly))
	{
		QByteArray arry;
		QDataStream out(&file);
		out >> arry;
		file.close();

		m_DockManager->restoreState(arry);
	}


}

bool hnRoadDataProcess::checkProjectFrameTypeConflict(const QString& projectName)
{
	//设置当前工程
	hnApp::hnDataManager* dataManager = hnApp::hnDataManager::getDataManager();
	if (!dataManager || !dataManager->getProjectManager())
	{
		return false;
	}
	if (!dataManager->setCurrentProject(projectName))
	{
		return false;
	}

	if (!dataManager->isOpenProject())
	{
		return false;
	}

	auto projectInfo = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo();
	int drawType = projectInfo.nDrawType;
	QStringList standards = hnApp::hnDataManager::getDataManager()->getRoadStandardNames();
	QString standard = QString::fromLocal8Bit(projectInfo.strRoadStandard);
	for (int i = standards.size() - 1; i >= 0; --i)
	{
		if (standards[i] == standard)
		{
			standards.removeAt(i);
		}
	}
	QVector<int> types;
	types << 0 << 1 << 2 << 3;

	//设计模式下，工程的绘制类型和病害的绘制类型不同，工程只有2，病害有2 3
	if (2 == drawType)
	{
		types.removeAll(2);
		types.removeAll(3);
	}
	else
	{
		types.removeAll(drawType);
	}

	for (int drawType : qAsConst(types))
	{
		for (QString stand : standards)
		{
			if (true == hnApp::hnDataManager::getDataManager()->getCurrentProject()->getDB()->getDiseaseTable()->checkDiseaseExist(stand, drawType))
			{
				if (true == this->handleConflict(stand, drawType))
				{
					return true;
				}
				else
				{
					return false;
				}
			}

		}

	}

	return true;
}

bool hnRoadDataProcess::handleConflict(QString standard, int drawType)
{
	QString strDrawType;

	if (0 == drawType)
	{
		strDrawType = QString::fromLocal8Bit("人工模式");
	}
	else if (1 == drawType)
	{
		strDrawType = QString::fromLocal8Bit("自动化模式");
	}
	else if (2 == drawType || 3 == drawType)
	{
		strDrawType = QString::fromLocal8Bit("设计模式");
	}

	const int result = QMessageBox::question(this, QString::fromLocal8Bit("提示")
		, QString::fromLocal8Bit("您当前的绘制方式与数据库冲突,是否删除所有%1%2病害?").arg(standard).arg(strDrawType),
		QString::fromLocal8Bit("是"), QString::fromLocal8Bit("否"));

	if (0 == result)
	{


		hnApp::hnDataManager::getDataManager()->getDiseaseService()->deleteAllTargetTypeDisease(standard, drawType);
		return true;
	}
	else
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"),
			QString::fromLocal8Bit("病害绘制方式与数据库冲突，不允许打开工程，如需切换绘制方式，请重新打开工程"),
			QString::fromLocal8Bit("确定"));
		hnApp::hnDataManager::getDataManager()->closeCurrentProject();
		clearCurrentProjectUiState();
		return false;
	}
}





void hnRoadDataProcess::slot_jumpToMile(double mile)
{
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}

	double encoderMile = hnDataManager::getDataManager()->getCurrentProject()->trueMileToEncl(mile);
	encoderMile = qMax(0.0, encoderMile);

	auto projectType = hnDataManager::getDataManager()->getCurrentProject()->getProjectType();
	if (PROJECT_23D_TYPE == projectType || PROJECT_2D_TYPE == projectType)
	{
		m_2dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(encoderMile);
		syncContinuousViews(ContinuousViewSyncSource::Road2D, encoderMile);
	}
	else
	{
		m_3dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(encoderMile);
	}
}

void hnRoadDataProcess::slot_jumpToMark(int markId, double trueMile, double tableEncoderMile)
{
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}

	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project)
	{
		return;
	}

	// 表格第一列显示的是真实桩号；编码器里程必须和真实桩号能互相校验，避免旧库 EnclMile=0 时误跳到工程开头。
	auto encoderMatchesTrueMile = [project, trueMile](double encoderMile)
		{
			if (encoderMile < 0.0)
			{
				return false;
			}
			if (trueMile <= 0.0)
			{
				return true;
			}
			const double checkedTrueMile = project->enclToTrueMile(encoderMile);
			return qAbs(checkedTrueMile - trueMile) <= 5.0;
		};

	double encoderMile = -1.0;
	if (encoderMatchesTrueMile(tableEncoderMile))
	{
		encoderMile = tableEncoderMile;
	}

	const QVector<hnCommon::hnMarkInfo> marks = project->getCurrentMarkVector();
	for (const hnCommon::hnMarkInfo& mark : marks)
	{
		if (mark.nID != markId)
		{
			continue;
		}
		if (trueMile > 0.0 && qAbs(mark.dTrueMile - trueMile) > 0.01)
		{
			continue;
		}

		if (encoderMile < 0.0 && encoderMatchesTrueMile(mark.dEnclMile))
		{
			encoderMile = mark.dEnclMile;
		}
		if (encoderMile < 0.0 && mark.dTrueMile > 0.0)
		{
			encoderMile = project->trueMileToEncl(mark.dTrueMile);
		}
		break;
	}

	if (encoderMile < 0.0)
	{
		encoderMile = project->trueMileToEncl(trueMile);
	}
	encoderMile = qMax(0.0, encoderMile);

#ifdef _DEBUG
	qDebug().noquote() << "[HN_MARK_JUMP]"
		<< "markId=" << markId
		<< "trueMile=" << trueMile
		<< "tableEncoderMile=" << tableEncoderMile
		<< "targetEncoderMile=" << encoderMile;
#endif

	const auto projectType = project->getProjectType();
	QScopedValueRollback<bool> syncingGuard(m_isProgrammaticViewSync, true);
	if (PROJECT_23D_TYPE == projectType || PROJECT_2D_TYPE == projectType)
	{
		if (m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
		{
			m_2dPixScrollWidget->getPixWidget()->centerOnEncoderMile(encoderMile);
			m_2dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
		}

		if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget() && project->get3DProject())
		{
			const double diff2d3d = project->get2d3dMileDiff();
			m_3dPixScrollWidget->getPixWidget()->centerOnEncoderMile(qMax(0.0, encoderMile - diff2d3d));
			m_3dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
		}

		syncStreetViewBy2dEncoderMile(encoderMile);
	}
	else if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
	{
		m_3dPixScrollWidget->getPixWidget()->centerOnEncoderMile(encoderMile);
		m_3dPixScrollWidget->getPixWidget()->refreshSdkDiseaseLayer();
	}
}
void hnRoadDataProcess::repairImportedDiseaseSeams()
{
	m_diseaseSeamRepairIssues.clear();
	auto* manager = m_projects->getProjectManager();
	if (!manager) return;

	hnDiseaseSeamRepair repair;
	QVector<hnDiseaseSeamRepair::Plan> plans;
	QStringList names, details;
	QSet<QString> seen;
	int pending = 0, scanned = 0, failed = 0, review = 0;
	const auto ruleFor = [this](const QString& standard, const QString& table, int material, int level)
	{
		hnDiseaseSeamRepair::Rule rule;
		const auto rows = m_projects->getTableNamesDiseaseInfoMap(HnProjectEnums::roadTypeQStringToEnum(standard), 0);
		for (const auto& setting : rows.value(table))
		{
			if (setting.nLevel != level || setting.nRoadSurfaceType != material) continue;
			rule.formula = setting.nAreaFormula;
			rule.effectWidth = setting.fEffectWid;
			rule.minimumLength = setting.fValidLen;
			rule.minimumArea = setting.fValidArea;
			break;
		}
		return rule;
	};

	for (auto* project : manager->getAllBaseProject())
	{
		if (!project || !project->get2DProject() || (project->getProjectType() != PROJECT_2D_TYPE &&
			project->getProjectType() != PROJECT_23D_TYPE)) continue;
		const QFileInfo file(project->getDbResultFilePath());
		if (!file.isFile()) continue;
		const QString path = file.canonicalFilePath();
		if (seen.contains(path.toCaseFolded())) continue;
		seen.insert(path.toCaseFolded());
		++scanned;

		const QString name = project->getProjectName();
		const auto setting = project->getCurProSetInfo();
		hnDiseaseSeamRepair::Calibration cal;
		cal.widthPixels = setting.picPixelX;
		cal.heightPixels = setting.picPixelY;
		cal.frameMeters = project->get2DProject()->_RoadImgDis;
		cal.metersPerPixelX = setting.dRadioX;
		cal.metersPerPixelY = setting.dRadioY;
		// 单帧没有接缝证据；不把后来切换的显示镜像当成原始行方向。
		if (!project->get3DProject() && project->get2DProject()->getIsVMirrored())
		{
			QSettings direction(QDir(project->get2DProPath()).filePath(QStringLiteral("mirroredSetting.ini")), QSettings::IniFormat);
			cal.repairSingleFrame = direction.value(QStringLiteral("CONFIG/RoadYIncreasesWithMileage"), true).toBool();
		}
		const auto plan = repair.inspect(path, cal, ruleFor);
		if (!plan.error.isEmpty())
		{
			++failed;
			m_diseaseSeamRepairIssues << QStringLiteral("%1：检查失败，%2").arg(name, plan.error);
			continue;
		}
		if (!plan.review.isEmpty())
		{
			review += plan.review.size();
			m_diseaseSeamRepairIssues << QStringLiteral("%1：%2").arg(name, plan.review.join(QStringLiteral("；")));
		}
		if (plan.changes.isEmpty()) continue;
		pending += plan.changes.size();
		plans.append(plan);
		names.append(name);
	}

	int repaired = 0;
	if (!plans.isEmpty())
	{
		QProgressDialog progress(this);
		progress.setWindowTitle(QStringLiteral("修复病害计量"));
		progress.setWindowModality(Qt::ApplicationModal);
		progress.setCancelButton(nullptr);
		progress.setWindowFlags(progress.windowFlags() & ~Qt::WindowCloseButtonHint);
		progress.setMinimumDuration(0);
		progress.setAutoClose(false);
		progress.setAutoReset(false);
		progress.setRange(0, pending + plans.size());
		progress.setLabelText(QStringLiteral("准备修复病害计量…"));
		progress.setValue(0);
		progress.show();
		QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
		int processed = 0;
		for (int i = 0; i < plans.size(); ++i)
		{
			const auto& plan = plans.at(i);
			const QString label = QStringLiteral("工程 %1/%2：%3").arg(i + 1).arg(plans.size()).arg(names.at(i));
			progress.setLabelText(label + QStringLiteral("\n正在备份成果库"));
			progress.setValue(processed);
			QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
			QString backup, error;
			const bool ok = repair.apply(plan, backup, error, [&](int rows)
			{
				progress.setLabelText(label + QStringLiteral("\n正在修复病害 %1/%2").arg(rows).arg(plan.changes.size()));
				progress.setValue(processed + rows);
			});
			if (ok)
			{
				repaired += plan.changes.size();
				details << QStringLiteral("%1：修复 %2 条，备份：%3").arg(names.at(i)).arg(plan.changes.size()).arg(backup);
			}
			else
			{
				++failed;
				m_diseaseSeamRepairIssues << QStringLiteral("%1：修复失败，原记录未修改。%2").arg(names.at(i), error);
			}
			processed += plan.changes.size() + 1;
			progress.setValue(processed);
		}
		progress.close();
	}

	details.append(m_diseaseSeamRepairIssues);
	// 检查修复后的成果，避免把已经补算的零面积仍列为待核对。
	if (showImportedDiseaseAreaSummary(scanned, repaired, review, failed, details)) return;
	if (repaired == 0 && m_diseaseSeamRepairIssues.isEmpty()) return;
	QMessageBox message(failed || review ? QMessageBox::Warning : QMessageBox::Information,
		QStringLiteral("病害计量修复"), QStringLiteral("检查 %1 个工程，修复 %2 条，%3 条待核对，%4 个工程失败。")
			.arg(scanned).arg(repaired).arg(review).arg(failed), QMessageBox::Ok, this);
	message.setDetailedText(details.join(QLatin1Char('\n')));
	message.exec();
}

void hnRoadDataProcess::openProjectSlot()
{
	if (m_outExcelDialog != nullptr)
	{
		delete m_outExcelDialog;
		m_outExcelDialog = nullptr;
	}

	//获取用户选择的文件夹
	QString projectPath = QFileDialog::getExistingDirectory(this, QStringLiteral("请选择工程路径,二维,三维,二三维工程不支持混合导入处理!"), m_xrSetting->DefaultPath);
	if (projectPath.isEmpty())
	{
		return;
	}

	m_xrSetting->DefaultPath = projectPath;
	m_xrSetting->writeData();
	hnCommon::PROJECT_TYPE  nWorkType = PROJECT_2D_TYPE;
	//获取所有工程
	m_projectDataInfos.clear();
	if (!m_projects->getAllProject(projectPath, m_projectDataInfos, nWorkType))
	{
		QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("未解析任何到符合格式的项目数据，请检查"),
			QStringLiteral("确定"));
		return;
	}
	normalizePreferredDiseaseDrawMode(m_projectDataInfos);
	//progressDialog.reset();
	//打开工程对话框
	auto roadTypes = hnDataManager::getDataManager()->getRoadStandardNames();
	hnOpenProjectDlg openProjectDlg(nWorkType, roadTypes, m_projectDataInfos, this);
	const int rc = openProjectDlg.exec();

	if (rc == QDialog::Accepted)
	{
		m_projectDataInfos = openProjectDlg.getProjectSettingInfo();
	}
	else
	{
		return;
	}
	if (m_projectDataInfos.empty())
	{
		QMessageBox::information(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u8bf7\u81f3\u5c11\u9009\u62e9\u4e00\u4e2a\u5de5\u7a0b\u3002"));
		return;
	}
	if (!validateProjectsBeforeOpen(m_projectDataInfos, this))
	{
		return;
	}

	BusyLoadingGuard loading(this, QStringLiteral("打开工程"), QStringLiteral("正在打开工程，请稍后......"));

	clearCurrentProjectUiState();
	if (m_projects->isHasProject())
	{
		m_projects->closeProject();
	}

	//根据各个模块标准设置其病害表名称
	m_projects->setProjectDiseaseVector(m_projectDataInfos);
	//初始化工程
	loading.setMessage(QStringLiteral("正在初始化工程..."));
	bool initok = m_projects->initProject(m_projectDataInfos);
	if (!initok)
	{
		qWarning().noquote() << "[HN_PROJECT][ImportOpenFailed]" << "reason=initProjectFailed" << "path=" << projectPath;
		QMessageBox::critical(this, QStringLiteral("\u5bfc\u5165\u5de5\u7a0b\u5931\u8d25"), QStringLiteral("\u5de5\u7a0b\u521d\u59cb\u5316\u5931\u8d25\uff0c\u8bf7\u68c0\u67e5\u5de5\u7a0b\u6570\u636e\u548c\u65e5\u5fd7\u3002"));
		return;
	}
	if (initok)
	{
		repairImportedDiseaseSeams();
		// 初始化只负责把工程对象加入管理器，当前工程仍需显式选定。
		// 否则导入路径会跳过视图初始化，后续最近工程恢复也可能拿到空当前工程。
		QString initialProjectName;
		if (!m_projectDataInfos.empty())
		{
			const hnCommon::hnProjectDataInfo& firstProject = m_projectDataInfos.front();
			initialProjectName = QString::fromLocal8Bit(firstProject.str2DProName);
			if (initialProjectName.isEmpty())
			{
				initialProjectName = QString::fromLocal8Bit(firstProject.str3DProName);
			}
		}
		if (initialProjectName.isEmpty()
			|| !checkProjectFrameTypeConflict(initialProjectName)
			|| !m_projects->isOpenProject()
			|| !m_projects->getCurrentProject())
		{
			qWarning().noquote() << "[HN_PROJECT][ImportOpenFailed]"
				<< "reason=currentProjectNotSelected"
				<< "project=" << initialProjectName;
			QMessageBox::critical(this, QStringLiteral("\u5bfc\u5165\u5de5\u7a0b\u5931\u8d25"),
				QStringLiteral("\u5de5\u7a0b\u5df2\u521d\u59cb\u5316\uff0c\u4f46\u672a\u80fd\u9009\u4e2d\u9996\u4e2a\u5de5\u7a0b\uff1a%1\u3002\u8bf7\u68c0\u67e5\u5de5\u7a0b\u540d\u79f0\u548c\u65e5\u5fd7\u3002").arg(initialProjectName));
			return;
		}

		loading.setMessage(QStringLiteral("正在加载所有视图的图片数据..."));
		// 加载所有视图的图片数据
		this->allWidgetLoadPictures();

		loading.setMessage(QStringLiteral("正在更新树状视图..."));

		//更新树状视图
		this->updateTreeWidget();
		loading.setMessage(QStringLiteral("正在更新更新所有界面..."));

		// 导入及再次导入均从当前工程内存刷新表格，不能仅刷新影像和病害视图。
		hnPro::hnProject* currentProject = m_projects->getCurrentProject();
		emit signal_updateProject(currentProject->getCurProSetInfo(),
			currentProject->getCurrentMarkVector(), currentProject->getCurrentMilePileVector());
		// 导入流程清空过地图页面，选定工程后须重新加载；当前工程双击会提前返回。
		emit signal_loadBaiduMap();
		//更新所有界面
		this->updateAllWidget();
		locateImportedAreaIssue();

	}

}

bool hnRoadDataProcess::showImportedDiseaseAreaSummary(int nScanned, int nRepaired, int nReview, int nFailed,
	const QStringList& vecDetails)
{
	// 按成果库路径去重，用各工程自己的只读连接，不切换当前工程。
	m_pairAreaIssue.first.clear();
	auto* manager = m_projects->getProjectManager();
	if (!manager)
	{
		return false;
	}
	QDialog dialog(this);
	dialog.setWindowTitle(QStringLiteral("病害计量检查"));
	dialog.resize(700, 420);
	QVBoxLayout layout(&dialog);
	QLabel summary(&dialog);
	QTreeWidget tree(&dialog);
	tree.setHeaderLabels(QStringList() << QStringLiteral("工程 / 病害") << QStringLiteral("状态"));
	tree.setColumnWidth(0, 535);
	layout.addWidget(&summary);
	layout.addWidget(&tree);
	QDialogButtonBox buttons(QDialogButtonBox::Close, &dialog);
	QPushButton* locate = buttons.addButton(QStringLiteral("定位原标注"), QDialogButtonBox::ActionRole);
	locate->setEnabled(false);
	layout.addWidget(&buttons);

	hnLedgerReportPlan reader;
	hnDiseaseAreaReview reviewer;
	QSet<QString> setPaths;
	QVector<QPair<QString, hnCommon::hnRoadDiseaseInfo>> vecIssues;
	int nReadFailures = 0;
	for (auto* project : manager->getAllBaseProject())
	{
		if (!project || !project->get2DProject())
		{
			continue;
		}
		const QString qstrPath = QFileInfo(project->getDbResultFilePath()).canonicalFilePath().toCaseFolded();
		if (qstrPath.isEmpty() || setPaths.contains(qstrPath))
		{
			continue;
		}
		setPaths.insert(qstrPath);
		QVector<hnCommon::hnRoadDiseaseInfo> vecDiseases;
		QString qstrError;
		QTreeWidgetItem* group = nullptr;
		if (!reader.readDiseases(project, vecDiseases, qstrError))
		{
			nReadFailures++;
			auto* item = new QTreeWidgetItem(&tree, QStringList() << project->getProjectName() << QStringLiteral("未能检查"));
			item->setToolTip(0, qstrError);
			continue;
		}
		for (const auto& disease : vecDiseases)
		{
			const auto result = reviewer.inspect(project, disease);
			if (!result.blocksReport)
			{
				continue;
			}
			if (!group)
			{
				group = new QTreeWidgetItem(&tree, QStringList() << project->getProjectName());
			}
			const QString qstrDetail = reviewer.description(project, disease, result);
			auto* item = new QTreeWidgetItem(group, QStringList() << qstrDetail << result.label);
			item->setToolTip(0, qstrDetail);
			item->setData(0, Qt::UserRole, vecIssues.size());
			vecIssues.append(qMakePair(project->get2DProName(), disease));
		}
	}
	if (vecIssues.isEmpty() && nReadFailures == 0)
	{
		return false;
	}
	summary.setText(QStringLiteral("检查 %1 个工程，已修复 %2 条，%3 条面积待处理。")
		.arg(nScanned).arg(nRepaired).arg(vecIssues.size()));
	if (nReview || nFailed || nReadFailures || nRepaired)
	{
		auto* updates = new QTreeWidgetItem(&tree, QStringList() << QStringLiteral("修复记录"));
		for (const auto& detail : vecDetails)
		{
			auto* item = new QTreeWidgetItem(updates, QStringList() << detail);
			item->setToolTip(0, detail);
		}
	}
	// 双击问题或使用“定位原标注”；普通工程节点和修复记录不可定位。
	const auto pick = [&](QTreeWidgetItem* item)
	{
		if (!item || !item->data(0, Qt::UserRole).isValid())
		{
			return;
		}
		m_pairAreaIssue = vecIssues.at(item->data(0, Qt::UserRole).toInt());
		dialog.accept();
	};
	connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	connect(&tree, &QTreeWidget::itemSelectionChanged, &dialog, [&]()
	{
		auto* current = tree.currentItem();
		locate->setEnabled(current && current->data(0, Qt::UserRole).isValid());
	});
	connect(&tree, &QTreeWidget::itemDoubleClicked, &dialog, pick);
	connect(locate, &QPushButton::clicked, &dialog, [&]() { pick(tree.currentItem()); });
	if (tree.topLevelItemCount() > 0)
	{
		tree.topLevelItem(0)->setExpanded(true);
	}
	dialog.exec();
	return true;
}

bool hnRoadDataProcess::locateImportedAreaIssue()
{
	// 不在导入摘要打开时切换工程；复用工程树的正常打开流程并检查切换结果。
	if (m_pairAreaIssue.first.isEmpty())
	{
		return false;
	}
	const auto target = m_pairAreaIssue;
	m_pairAreaIssue.first.clear();
	auto* project = m_projects->getCurrentProject();
	if (!project || project->get2DProName() != target.first)
	{
		QTreeWidgetItem item;
		item.setText(0, target.first);
		item.setData(1, Qt::UserRole, 0);
		slot_dClickTreeItem(&item, 0);
		project = m_projects->getCurrentProject();
	}
	if (!project || project->get2DProName() != target.first || !m_diseaseListWidget)
	{
		QMessageBox::warning(this, QStringLiteral("无法定位病害"), QStringLiteral("目标工程未打开。"));
		return false;
	}
	// 同步链接视图前先移动二维主视图，避免只移动其他窗口而未显示原标注。
	auto* view = m_2dPixScrollWidget ? m_2dPixScrollWidget->getPixWidget() : nullptr;
	if (!view || !std::isfinite(target.second.dMileage))
	{
		QMessageBox::warning(this, QStringLiteral("无法定位病害"), QStringLiteral("该记录没有可定位的采集桩号。"));
		return false;
	}
	const double dMile = qMax(0.0, target.second.dMileage);
	m_diseaseListWidget->slot_selectDisease(target.second);
	view->setSdkLinkedNavigationPreview(false);
	view->scrollBottomToEncoderMile(dMile);
	view->setSelectedDisease(target.second);
	syncContinuousViews(ContinuousViewSyncSource::Road2D, dMile);
	return true;
}

void hnRoadDataProcess::openLastProjectSlot()
{
	QElapsedTimer totalTimer;
	QElapsedTimer stepTimer;
	totalTimer.start();
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStart]"
		<< "time=" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz")
		<< "defaultPath=" << m_xrSetting->DefaultPath
		<< "lastProject=" << m_xrSetting->lastProjectName
		<< "lastFrame=" << m_xrSetting->lastProjectFn;
#endif

	//获取用户选择的文件夹
	QString projectPath = m_xrSetting->DefaultPath;
	if (projectPath.isEmpty())
	{
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectEnd]" << "reason=emptyDefaultPath" << "totalMs=" << totalTimer.elapsed();
#endif
		QMessageBox::warning(this, QStringLiteral("警告"), QStringLiteral("未找到最近工程"),
			QStringLiteral("确定"));
		return;
	}
	m_projectListTreeWidget->clear();
	hnCommon::PROJECT_TYPE  nWorkType = PROJECT_2D_TYPE;


	//获取所有工程
	m_projectDataInfos.clear();
	stepTimer.start();
	if (!m_projects->getAllProject(projectPath, m_projectDataInfos, nWorkType))
	{
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectEnd]"
			<< "reason=getAllProjectFailed"
			<< "stepMs=" << stepTimer.elapsed()
			<< "totalMs=" << totalTimer.elapsed();
#endif
		QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("未找到最近工程"),
			QStringLiteral("确定"));
		return;
	}
	normalizePreferredDiseaseDrawMode(m_projectDataInfos);
	if (!validateProjectsBeforeOpen(m_projectDataInfos, this))
	{
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectEnd]" << "reason=projectValidationFailed";
#endif
		return;
	}
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]"
		<< "step=getAllProject"
		<< "elapsedMs=" << stepTimer.elapsed()
		<< "projectCount=" << m_projectDataInfos.size();
#endif
	if (!ensureLineCameraAreasForRecentProjects(m_projectDataInfos, this))
	{
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectEnd]" << "reason=lineCameraAreaNotConfigured";
#endif
		return;
	}

	BusyLoadingGuard loading(this, QStringLiteral("打开工程"), QStringLiteral("正在打开工程，请稍后......"));

	stepTimer.restart();
	clearCurrentProjectUiState();
	if (m_projects->isHasProject())
	{
		m_projects->closeProject();
	}
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=closeAndClear" << "elapsedMs=" << stepTimer.elapsed();
#endif


	//根据各个模块标准设置其病害表名称
	stepTimer.restart();
	m_projects->setProjectDiseaseVector(m_projectDataInfos);
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=setProjectDiseaseVector" << "elapsedMs=" << stepTimer.elapsed();
#endif

	loading.setMessage(QStringLiteral("正在初始化工程..."));
	//初始化工程
	stepTimer.restart();
	const bool initOk = m_projects->initProject(m_projectDataInfos);
	if (!initOk)
	{
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectEnd]"
			<< "reason=initProjectFailed"
			<< "stepMs=" << stepTimer.elapsed()
			<< "totalMs=" << totalTimer.elapsed();
#endif
		return;
	}
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=initProject" << "elapsedMs=" << stepTimer.elapsed();
#endif

	repairImportedDiseaseSeams();
	loading.setMessage(QStringLiteral("正在加载所有视图的图片数据..."));
	stepTimer.restart();
	this->allWidgetLoadPictures();
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=allWidgetLoadPictures" << "elapsedMs=" << stepTimer.elapsed();
#endif

	loading.setMessage(QStringLiteral("正在更新树状视图..."));

	//更新树状视图
	stepTimer.restart();
	this->updateTreeWidget();
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=updateTreeWidget" << "elapsedMs=" << stepTimer.elapsed();
#endif
	QTreeWidgetItem* item = new QTreeWidgetItem(m_projectListTreeWidget);
	item->setText(0, m_xrSetting->lastProjectName);
	item->setData(1, Qt::UserRole, 0);
	//选中最后工程
	stepTimer.restart();
	slot_dClickTreeItem(item, 0);
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=slot_dClickTreeItem" << "elapsedMs=" << stepTimer.elapsed();
#endif
	// slot_dClickTreeItem 是兼容历史接口的 void 槽函数，不能从返回值判断选择是否成功。
	// 最近工程名过期、工程改名或冲突取消时，必须在恢复上次帧号前终止流程。
	hnPro::hnProject* currentProject = hnDataManager::getDataManager()->getCurrentProject();
	if (!currentProject || !m_projects->isOpenProject())
	{
		qWarning().noquote() << "[HN_PROJECT][RecentProjectEnd]"
			<< "reason=currentProjectNotSelected"
			<< "lastProject=" << m_xrSetting->lastProjectName;
		QMessageBox::warning(this, QStringLiteral("最近工程打开失败"),
			QStringLiteral("最近工程记录已失效或工程选择未完成，请使用“导入工程”重新选择工程。"),
			QStringLiteral("确定"));
		return;
	}

	// 手工选择的问题定位优先于最近一次打开的帧号。
	if (locateImportedAreaIssue()) return;

	// Jump to the frame remembered by the last-project setting.
	int frameNum2d = m_xrSetting->lastProjectFn;

	stepTimer.restart();
	if (currentProject->get2DProject()
		&& m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
	{
		const double roadImageDistance = currentProject->get2DProject()->_RoadImgDis;
		const double targetEncoderMile = qMax(0, frameNum2d - 1) * roadImageDistance;
		m_2dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(targetEncoderMile);
		syncContinuousViews(ContinuousViewSyncSource::Road2D, targetEncoderMile);

#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=scrollSdkToLastFrame" << "elapsedMs=" << stepTimer.elapsed();
		qDebug().noquote() << "[HN_PERF][RecentProjectEnd]"
			<< "totalMs=" << totalTimer.elapsed()
			<< "targetFrame=" << frameNum2d;
#endif
		return;
	}

	if (currentProject->get3DProject()
		&& m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
	{
		const double targetEncoderMile = qMax(0, frameNum2d - 1) * 2.0;
		m_3dPixScrollWidget->getPixWidget()->scrollBottomToEncoderMile(targetEncoderMile);
#ifdef _DEBUG
		qDebug().noquote() << "[HN_PERF][RecentProjectStep]" << "step=scrollSdkToLastFrame3D" << "elapsedMs=" << stepTimer.elapsed();
#endif
	}
#ifdef _DEBUG
	qDebug().noquote() << "[HN_PERF][RecentProjectEnd]"
		<< "totalMs=" << totalTimer.elapsed()
		<< "targetFrame=" << frameNum2d;
#endif

}

void hnRoadDataProcess::slot_openCurrentProjectDir()
{
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先打开工程"),
			QString::fromLocal8Bit("确定"));
		return;
	}

	QString projectAbsulotelyPath = hnDataManager::getDataManager()->getCurrentProject()->getAbsulotelyPath();

	if (projectAbsulotelyPath == "")
	{
		return;
	}

	// 打开文件夹
	QString url = "file:///" + projectAbsulotelyPath;

	QDesktopServices::openUrl(QUrl::fromLocalFile(url));
}

void hnRoadDataProcess::slot_exportRoutePhotos()
{
	QVector<hnRoutePhotoProject> projects;
	const auto imported = hnDataManager::getDataManager()->getProjectManager()->getAllBaseProject();
	for (hnPro::hnProject* project : imported)
	{
		hnRoutePhotoProject item;
		if (project)
		{
			item.name = project->getProjectName();
			item.path = project->get2DProPath();
			hnPro::hn2DProject* data = project->get2DProject();
			if (data)
			{
				item.roadCode = data->_RoadCode.trimmed();
				item.date = QDate::fromString(data->_DataDate.trimmed(), QStringLiteral("yyyyMMdd"));
				item.startMile = data->_StartMile;
				item.endMile = data->_EndMile;
			}
		}
		projects.append(item);
	}
	hnRoutePhotoExportDialog dialog(projects, this);
	dialog.exec();
}

void hnRoadDataProcess::slot_outSimpleProject()
{
    const QString title = QStringLiteral("导出简易工程");
    if (!m_projects->isOpenProject())
    {
        QMessageBox::warning(this, title, QStringLiteral("请先打开需要导出的工程。"));
        return;
    }
    hnPro::hnProject* currentProject = hnDataManager::getDataManager()->getCurrentProject();
    if (currentProject == nullptr)
    {
        QMessageBox::warning(this, title, QStringLiteral("当前工程不可用，请重新打开工程。"));
        return;
    }

    hnProjectDiagnosticService diagnosticService;
    QString outputDirectory;
    while (true)
    {
        QFileDialog directoryDialog(this, title + QStringLiteral(" — 选择输出目录"));
        directoryDialog.setOption(QFileDialog::DontUseNativeDialog);
        directoryDialog.setMinimumWidth(760);
        directoryDialog.setFileMode(QFileDialog::Directory);
        directoryDialog.setOption(QFileDialog::ShowDirsOnly);
        directoryDialog.setLabelText(QFileDialog::Accept, QStringLiteral("选择输出目录"));
        directoryDialog.setLabelText(QFileDialog::Reject, QStringLiteral("取消"));
        directoryDialog.setLabelText(QFileDialog::FileName,
            QStringLiteral("输出目录（路面图最多五张；请勿选择源工程的上级或内部目录）："));
        if (directoryDialog.exec() != QDialog::Accepted || directoryDialog.selectedFiles().isEmpty())
        {
            return;
        }
        outputDirectory = directoryDialog.selectedFiles().first();
        QString error;
        if (diagnosticService.validateExportDirectory(currentProject, outputDirectory, error))
        {
            break;
        }
        QMessageBox::warning(this, QStringLiteral("输出目录不可用"), error);
    }

    bool includeRawRutData = false;
    QString rawRutCameraDirectory;
    if (diagnosticService.hasRawRutData(currentProject, rawRutCameraDirectory))
    {
        QMessageBox question(QMessageBox::Question, title,
            QStringLiteral("是否一并导出车辙原始数据？"),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, this);
        question.setInformativeText(QStringLiteral("选择“是”将复制整个 camera0 目录，文件可能较大。\n"
            "选择“否”继续导出简易工程，选择“取消”退出。\n\n%1")
            .arg(QDir::toNativeSeparators(rawRutCameraDirectory)));
        question.setButtonText(QMessageBox::Yes, QStringLiteral("包含原始数据"));
        question.setButtonText(QMessageBox::No, QStringLiteral("仅简易工程"));
        question.setButtonText(QMessageBox::Cancel, QStringLiteral("取消导出"));
        question.setDefaultButton(QMessageBox::No);
        const int answer = question.exec();
        if (answer != QMessageBox::Yes && answer != QMessageBox::No)
        {
            return;
        }
        includeRawRutData = answer == QMessageBox::Yes;
    }

    QProgressDialog progress(QStringLiteral("正在导出：%1\n输出目录：%2\n请等待导出完成。")
        .arg(currentProject->getProjectName(), QDir::toNativeSeparators(outputDirectory)), QString(), 0, 0, this);
    progress.setWindowTitle(title);
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setCancelButton(nullptr);
    progress.setMinimumDuration(0);
    progress.show();
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    m_outSimpleProjectAction->setEnabled(false);
    ProjectDiagnosticResult result;
    QString packagePath;
    bool isSuccessful = false;
    QString exceptionMessage;
    try
    {
        isSuccessful = diagnosticService.exportDiagnosticPackage(currentProject, outputDirectory,
            result, packagePath, includeRawRutData);
    }
    catch (const std::exception& error)
    {
        exceptionMessage = QString::fromLocal8Bit(error.what());
    }
    catch (...)
    {
        exceptionMessage = QStringLiteral("发生未知错误，请检查输出目录权限和磁盘空间。");
    }
    m_outSimpleProjectAction->setEnabled(true);
    progress.close();

    QStringList details;
    if (!exceptionMessage.isEmpty())
    {
        details << exceptionMessage;
    }
    for (int index = 0; index < result.issues.size(); ++index)
    {
        const ProjectDiagnosticIssue& issue = result.issues.at(index);
        if (issue.severity != ProjectDiagnosticInfo)
        {
            details << issue.message + QStringLiteral("\n") + QDir::toNativeSeparators(issue.path);
        }
    }
    const bool hasIssues = !details.isEmpty();
    QMessageBox message(this);
    message.setWindowTitle(title);
    message.setIcon(!isSuccessful ? QMessageBox::Critical : (hasIssues ? QMessageBox::Warning : QMessageBox::Information));
    message.setText(!isSuccessful ? QStringLiteral("简易工程导出失败。") :
        (hasIssues ? QStringLiteral("简易工程已导出，请查看检查提示。") : QStringLiteral("简易工程导出完成。")));
    message.setInformativeText(isSuccessful ? QStringLiteral("工程：%1\n保存位置：%2")
        .arg(currentProject->getProjectName(), QDir::toNativeSeparators(packagePath)) :
        QStringLiteral("工程：%1\n输出目录：%2\n未完成的 .building 目录可能保留，请勿当作完整工程使用。\n请查看详细信息后重试。")
        .arg(currentProject->getProjectName(), QDir::toNativeSeparators(outputDirectory)));
    if (hasIssues)
    {
        message.setDetailedText(details.join(QStringLiteral("\n\n")));
    }
    QPushButton* openButton = nullptr;
    if (isSuccessful)
    {
        openButton = message.addButton(QStringLiteral("打开输出目录"), QMessageBox::ActionRole);
    }
    message.addButton(QStringLiteral("确定"), QMessageBox::AcceptRole);
    message.exec();
    if (openButton != nullptr && message.clickedButton() == openButton)
    {
        QDesktopServices::openUrl(QUrl::fromLocalFile(packagePath));
    }
}

#if 0
//选择输出目录
//获取用户选择的文件夹
QString outProjectPath = QFileDialog::getExistingDirectory(this, QStringLiteral("请选择工程路径"));
if (outProjectPath.isEmpty())
{
	return;
}

QList<QString> out2dFilePath
{
	R"(\RUT\camera0\orirut.txt)",
	R"(\RUT\camera1\orirut.txt)",
	R"(\IRIMTD\DAQ0\IRI_10m.txt)",
	R"(\IRIMTD\DAQ0\resample.txt)",
	R"(\IRIMTD\DAQ0\Setting.ini)",
	R"(\IRIMTD\DAQ0\Coeff.dat)",
	R"(\IRIMTD\DAQ0\ReSample250.txt)",
	R"(\IRIMTD\DAQ0\Speed_10m.txt)",
	R"(\IRIMTD\DAQ1\IRI_10m.txt)",
	R"(\IRIMTD\DAQ1\resample.txt)",
	R"(\IRIMTD\DAQ1\Setting.ini)",
	R"(\IRIMTD\DAQ1\Coeff.dat)",
	R"(\IRIMTD\DAQ1\ReSample250.txt)",
	R"(\IRIMTD\DAQ1\Speed_10m.txt)",
	R"(\IRIMTD\Laser0\MTD_10m.txt)",
	R"(\IRIMTD\Laser0\Setting.ini)",
	R"(\IRIMTD\Laser1\MTD_10m.txt)",
	R"(\IRIMTD\Laser1\Setting.ini)",
	R"(\IRIMTD\Laser2\MTD_10m.txt)",
	R"(\IRIMTD\Laser2\Setting.ini)",
	R"(\IRIMTD\Laser0\MPD_10m.txt)",
	R"(\IRIMTD\Laser1\MPD_10m.txt)",
	R"(\IRIMTD\Laser2\MPD_10m.txt)",

	R"(\RoadImg\Camera0\Road2Mile.txt)",
	R"(\RoadImg\SYN\gps.txt)",
	R"(\RoadImg\SYN\trigger.txt)",
	R"(\StreetImg\Camera0\Street2Mile.txt)",
	R"(\StreetImg\SYN\gps.txt)",
	R"(\StreetImg\SYN\trigger.txt)",
	R"(\StreetImg\Camera1\Street2Mile.txt)",

	R"(\DegreeInfo.txt)",
	R"(\Dmi2Mile.txt)",
	R"(\GPS2Mile.txt)",
	R"(\GPSInfo.txt)",
	R"(\GPSTime2Dmi.txt)",
	R"(\ProjectInfo.txt)",
	R"(\RoadTypeInfo.txt)",
	R"(\Setting.ini)",
	R"(\2d3dDiffSetting.ini)",

	R"(\MileStoneCaliInfo.txt)"
};

QList<QString> out3dFilePath
{
	R"(\PointCloud\1\Mms-Cam-1.cam)",
	R"(\Image\pavement-cam-1.idx)",
	R"(\3dProjectConfig.ini)",
	R"(\mirroredSetting.ini)",
	R"(\Mms-Para.config)",
	R"(\Mms-Para.db)",

};

hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
auto allPorject = manager->getAllBaseProject();
for (auto project : allPorject)
{
	auto type = project->getProjectType();
	QString outPath = outProjectPath + "\\" + project->getProjectName();
	QDir outBaseDir(outPath);
	QString project2dBasePath;
	QString outBaseProjectDir;
	if (!outBaseDir.exists())
	{
		if (type == hnCommon::PROJECT_2D_TYPE)
		{
			project2dBasePath = outPath;
			outBaseProjectDir = outPath;
		}
		else
		{
			outBaseDir.mkdir(outPath);
			QString timeDirName = project->getAbsulotelyPath().split("/").last();
			outBaseProjectDir = outPath + "\\" + timeDirName;
			if (!outBaseDir.exists(outBaseProjectDir))
			{
				outBaseDir.mkdir(outBaseProjectDir);
			}

#pragma region 复制工程信息

			QString settingInfoFilePath = outBaseProjectDir + "\\ProjectInfo.xml";
			QFile toolFile;
			toolFile.copy(project->getAbsulotelyPath() + "\\ProjectInfo.xml", settingInfoFilePath);
			project2dBasePath = outBaseProjectDir + "\\" + project->get2DProName();
#pragma endregion
		}
	}





#pragma region 复制必要的二维数据

	project->getCurDB()->m_mileInfoTable.writeData_Simple(project->getCurrentMileVector());

	if (!outBaseDir.exists(project2dBasePath))
	{
		outBaseDir.mkdir(project2dBasePath);
	}
	for (QString& file2dPath : out2dFilePath)
	{

		QString realOriOut2dPath = project->get2DProPath() + file2dPath;
		QString realOut2dPath = project2dBasePath + file2dPath;
		QFile tempFile(realOriOut2dPath);
		QFileInfo tempFileInfo(realOut2dPath);
		QString tempFolderPath = tempFileInfo.absolutePath();
		QDir tempDir(tempFolderPath);
		if (!tempDir.exists())
		{
			bool mkResult = tempDir.mkpath(tempFolderPath);
		}
		if (tempFile.exists())
		{
			tempFile.copy(realOut2dPath);
		}
	}
	//复制5张图像
	QStringList roadPicturePaths = project->get2DProject()->getRoadPicturePath();
	for (int picIdx = 0; picIdx <= 5; picIdx++)
	{
		if (picIdx >= roadPicturePaths.size())
		{
			continue;
		}
		QString curFilePath = roadPicturePaths[picIdx];
		QFile curFile(curFilePath);
		//构建输出路径
		QString basePicPath = project2dBasePath + R"(\RoadImg\Camera0\Image_0000\)";

		QDir tempDir(basePicPath);
		if (!tempDir.exists())
		{
			bool mkResult = tempDir.mkpath(basePicPath);
		}

		if (curFile.exists())
		{
			QFileInfo curFileInfo(curFile);
			QString outPicPath = basePicPath + curFileInfo.fileName();
			curFile.copy(outPicPath);
		}
	}
#pragma endregion

#pragma region 复制成果数据
	QString resultDbPath = project->getAbsulotelyPath() + QStringLiteral("\\成果数据\\");
	QString outResultDbPath = outBaseProjectDir + QStringLiteral("\\成果数据\\");
	QDir resultDir(resultDbPath);
	if (resultDir.exists())
	{
		if (!resultDir.exists(outResultDbPath))
		{
			resultDir.mkpath(outResultDbPath);
		}

		QFileInfoList entries = resultDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
		for (const QFileInfo& entity : entries)
		{
			QString sourceEntryPath = entity.absoluteFilePath();
			if (entity.isDir())
			{
				QString outEntryDirPath = outResultDbPath + entity.fileName();
				if (!resultDir.exists(outEntryDirPath))
				{
					resultDir.mkdir(outEntryDirPath);
				}
				QDir oriEntryDirPathDir(outEntryDirPath);
				QDir orientryDirPathDir(sourceEntryPath);
				QFileInfoList outEntrys = orientryDirPathDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
				for (const QFileInfo& outEntity : outEntrys)
				{
					QString outFilePath = outEntryDirPath + "\\" + outEntity.fileName();
					QFile outEntityFile(outEntity.absoluteFilePath());
					outEntityFile.copy(outFilePath);
				}

			}


		}
	}
#pragma endregion

	switch (type)
	{
	case hnCommon::PROJECT_2D_TYPE:
		break;
	case hnCommon::PROJECT_XD_3D_TYPE:
	case hnCommon::PROJECT_JD_3D_TYPE:
	case hnCommon::PROJECT_23D_TYPE:
	{
#pragma region 复制必要的三维数据
		QString outPosBaseDir = outPath + "\\POS";
		if (!outBaseDir.exists(outPosBaseDir))
		{
			outBaseDir.mkdir(outPosBaseDir);
		}
		QString project3dBasePath = outBaseProjectDir + "\\" + project->get3DProName();
		for (QString& file3dPath : out3dFilePath)
		{

			QString realOriOut3dPath = project->get3DProPath() + "\\" + project->get3DProName() + file3dPath;
			QString realOut3dPath = project3dBasePath + file3dPath;
			QFile tempFile(realOriOut3dPath);
			QFileInfo tempFileInfo(realOut3dPath);
			QString tempFolderPath = tempFileInfo.absolutePath();
			QDir tempDir(tempFolderPath);
			if (!tempDir.exists())
			{
				tempDir.mkpath(tempFolderPath);
			}
			if (tempFile.exists())
			{
				tempFile.copy(realOut3dPath);
			}
		}


#pragma endregion



#pragma region 复制必要的三维数据

#pragma endregion

		break;
	}
	default:
		break;
	}
}


QMessageBox::about(this, QStringLiteral("提示"), QStringLiteral("输出完毕!"));
}

#endif

void hnRoadDataProcess::slot_gpsMatching()
{
	if (!m_projects->isHasProject()) return;
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	QVector<hnPro::hnProject*> projects;
	for (auto project : manager->getAllBaseProject())
	{
		if (project && project->get2DProject() &&
			(project->getProjectType() == hnCommon::PROJECT_2D_TYPE || project->getProjectType() == hnCommon::PROJECT_23D_TYPE))
			projects.append(project);
	}
	if (projects.isEmpty())
	{
		QMessageBox::information(this, QStringLiteral("GPS 桩号匹配"), QStringLiteral("当前没有可匹配的二维或二三维工程。"));
		return;
	}
	hnGpsMatchingDialog dialog(projects, m_xrSetting->equipType,
		[this](hnPro::hnProject* project, int equipment, hnGpsMatchContext* context)
		{
			m_xrSetting->equipType = equipment;
			m_xrSetting->writeData();
			const hnGpsMatchResult result = MappingGPS2Mile(project, project->get2DProPath(), context);
			if (result.success && m_mapWidget && project == hnDataManager::getDataManager()->getCurrentProject())
				m_mapWidget->refreshMatchedTrack();
			return result;
		}, this);
	dialog.exec();
}

hnGpsMatchResult hnRoadDataProcess::MappingGPS2Mile(hnPro::hnProject* project, QString baseProjectPath, hnGpsMatchContext* context)
{
	hnGpsMatchResult result;
	result.projectRoot = baseProjectPath;
	hnGpsMatchBackup backup;
    hnGpsEmergencyRecoveryTool emergencyTool;
    // 只有明确批准的候选可以进入第二阶段；输入或原成果变化时不再使用旧授权。
    if (context->emergencyApproved)
    {
        if (!context->approvedPlan) { result.error = QStringLiteral("缺少已确认的应急候选。"); return result; }
        for (auto it = context->approvedPlan->sourceHashes.constBegin(); it != context->approvedPlan->sourceHashes.constEnd(); ++it)
        {
            QByteArray hash;
            if (!emergencyTool.hashFile(it.key(), hash) || hash != it.value())
            { result.error = QStringLiteral("输入数据已变化，请重新检测并确认。"); return result; }
        }
        for (auto it = context->approvedPlan->outputExisted.constBegin(); it != context->approvedPlan->outputExisted.constEnd(); ++it)
        {
            QByteArray hash;
            if (QFile::exists(it.key()) != it.value() || (it.value() && (!emergencyTool.hashFile(it.key(), hash) || hash != context->approvedPlan->outputHashes.value(it.key()))))
            { result.error = QStringLiteral("原匹配结果已变化，请重新检测并确认。"); return result; }
        }
    }
	if (!context->report(0, QStringLiteral("备份已有 GPS 匹配结果")))
	{
		result.cancelled = true;
		return result;
	}
	if (!backup.prepare(baseProjectPath, result.error)) return result;
	result.backupPath = backup.path();
	QTemporaryDir staging;
	if (!staging.isValid())
	{
		result.error = QStringLiteral("无法创建 GPS 匹配临时目录。");
		return result;
	}
	context->outputRoot = staging.path();
	bool publishing = false;
	try
	{
		do
		{
			bool matched = false;
			QString lengthNote;
			const QStringList modules = QStringList() << QStringLiteral("Road") << QStringLiteral("Street");
			const QStringList paths = QStringList() << QStringLiteral("GPSModel/gps.txt") << QStringLiteral("gps.dat")
				<< QStringLiteral("RoadImg/SYN/gps.txt") << QStringLiteral("RoadImg/SYN_ERROR/gps.txt")
				<< QStringLiteral("StreetImg/SYN/gps.txt") << QStringLiteral("StreetImg/SYN_ERROR/gps.txt")
				<< QStringLiteral("IRIMTD/SYN0/gps.txt") << QStringLiteral("IRIMTD/SYN1/gps.txt")
				<< QStringLiteral("camera0/gps.txt") << QStringLiteral("camera1/gps.txt");
			const QStringList names = QStringList() << QStringLiteral("高精度定位模块") << QStringLiteral("工程 GPS")
				<< QStringLiteral("路面相机") << QStringLiteral("路面相机") << QStringLiteral("景观相机") << QStringLiteral("景观相机")
				<< QStringLiteral("平整度 / 构造深度 SYN0")
				<< QStringLiteral("平整度 / 构造深度 SYN1") << QStringLiteral("Camera0") << QStringLiteral("Camera1");
			const QDir projectDir(baseProjectPath);
			const QDir stageDir(staging.path());
			const QStringList syncFolders = QStringList() << QStringLiteral("SYN") << QStringLiteral("SYN_ERROR");
			QString approvedTrigger;
			if (context->emergencyApproved)
			{
				for (const QString& path : context->approvedPlan->sourceHashes.keys())
					if (QFileInfo(path).fileName() == QStringLiteral("trigger.txt")) approvedTrigger = path;
			}
			for (const QString& module : modules)
			{
				const QString moduleName = module == QStringLiteral("Road") ? QStringLiteral("路面相机") : QStringLiteral("景观相机");
				for (const QString& folder : syncFolders)
				{
					const QString trigger = projectDir.filePath(module + QStringLiteral("Img/") + folder + QStringLiteral("/trigger.txt"));
					if (context->emergencyApproved && trigger != approvedTrigger) continue;
					if (!QFile::exists(trigger)) continue;
					if (!context->report(5, QStringLiteral("检查 %1 同步记录").arg(moduleName))) break;
					hnGpsMatchRound round;
					round.source = moduleName;
					round.triggerPath = trigger;
					result.rounds.append(round);
					hnGpsMatchRound& currentRound = result.rounds.last();
					context->triggerPath = trigger;
					context->error.clear();
					context->warnings.clear();
					if (!GetRoadGPSTime2Dmi(project, module, context))
					{
						currentRound.syncError = context->error.isEmpty() ?
							QStringLiteral("有效同步记录不足或格式异常。") : context->error;
						continue;
					}
					for (int i = 0; i < paths.size(); ++i)
					{
						const QString gps = projectDir.filePath(paths.at(i));
						if (!QFile::exists(gps) ||
							(context->emergencyApproved && !context->approvedPlan->sourceHashes.contains(gps))) continue;
						if (!context->report(25, QStringLiteral("匹配 %1 GPS").arg(names.at(i)))) break;
						hnGpsMatchAttempt attempt;
						attempt.gpsPath = gps;
						currentRound.attempts.append(attempt);
						hnGpsMatchAttempt& currentAttempt = currentRound.attempts.last();
						context->error.clear();
						context->emergencyPlan.clear();
						context->emergencyUsed = false;
						if (GetGPSMileMapping(project, gps, context))
						{
							// 成果先满足格式和工程里程校验；原始 GPS 长度不再参与通过判定。
							hnGpsMatchResult candidate;
							candidate.warnings = context->warnings;
							QString qstrLengthCheck = QStringLiteral("匹配轨迹格式无效。");
							if (candidate.inspectOutputs(staging.path()) && emergencyTool.checkProjectTrack(
								stageDir.filePath(QStringLiteral("GPS2Mile.txt")), project->getCurProSetInfo().dEndEnclMile, qstrLengthCheck))
							{
								result.triggerModule = moduleName;
								result.triggerPath = trigger;
								result.gpsModule = names.at(i);
								result.gpsPath = gps;
								result.validGpsRows = candidate.validGpsRows;
								result.matchedRows = candidate.matchedRows;
								result.firstPile = candidate.firstPile;
								result.lastPile = candidate.lastPile;
								result.warnings = candidate.warnings;
								result.lengthCheck = qstrLengthCheck;
								lengthNote = qstrLengthCheck;
								result.emergencyPlan.clear();
								matched = true;
								break;
							}
							context->error = qstrLengthCheck;
							if (!context->emergencyUsed && qstrLengthCheck.startsWith(QStringLiteral("工程里程校验未通过：")))
							{
								result.offerExceptionTrack(MyCommonMethods::ReadAllLines(stageDir.filePath(QStringLiteral("GPS2Mile.txt"))),
									project->getCurProSetInfo().dEndEnclMile, false, qstrLengthCheck, moduleName, projectDir.relativeFilePath(gps));
							}
						}
						else if (!context->partialTrack.isEmpty())
						{
							// 匹配失败时只暂存候选；不会将缺失首尾的结果提交到工程目录。
							result.offerExceptionTrack(context->partialTrack, project->getCurProSetInfo().dEndEnclMile,
								true, QStringLiteral("工程首尾缺少 GPS 定位，未覆盖区间没有外推。"), moduleName, projectDir.relativeFilePath(gps));
						}
						currentAttempt.note = context->error.isEmpty() ?
							QStringLiteral("无法完成时间与里程匹配。") : context->error;
						currentAttempt.hasEmergencyCandidate = !context->emergencyPlan.isNull();
						if (context->emergencyApproved)
						{
							result.error = QStringLiteral("应急恢复未完成：%1").arg(currentAttempt.note);
							break;
						}
						if (context->emergencyPlan && !result.emergencyPlan)
						{
							QByteArray hash;
							if (emergencyTool.hashFile(trigger, hash))
							{
								result.emergencyPlan = context->emergencyPlan;
								result.emergencyPlan->sourceHashes.insert(trigger, hash);
								result.triggerModule = moduleName;
								result.triggerPath = trigger;
								result.gpsModule = names.at(i);
								result.gpsPath = gps;
							}
						}
					}
					if (matched || (context->cancelled && context->cancelled())) break;
				}
				if (matched || (context->cancelled && context->cancelled())) break;
			}
			if (!matched)
            {
                if (result.emergencyPlan)
                    result.error = QStringLiteral("常规匹配未通过。");
                // 保留具体错误；只有存在部分轨迹时才提示定位覆盖不足。
                else if (result.error.isEmpty() && result.exceptionPartial)
                {
                    result.error = QStringLiteral("有效 GPS 定位仅覆盖部分工程里程。");
                }
                else if (result.error.isEmpty())
                    result.error = result.rounds.isEmpty() ? QStringLiteral("缺少可用的同步记录。") :
                        QStringLiteral("没有可用的同步与 GPS 组合。");
                break;
            }
			if (!context->report(90, QStringLiteral("保存 GPS 桩号匹配结果"))) break;
			const QStringList outputNames = QStringList() << QStringLiteral("GPSTime2Dmi.txt")
				<< QStringLiteral("GPSInfo.txt") << QStringLiteral("GPS2Mile.txt");
			publishing = true;
			for (const QString& name : outputNames)
			{
				QFile input(stageDir.filePath(name));
				QSaveFile output(projectDir.filePath(name));
				if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly))
				{
					result.error = QStringLiteral("无法保存匹配成果：%1").arg(name);
					break;
				}
				const QByteArray bytes = input.readAll();
				if (input.error() != QFile::NoError || output.write(bytes) != bytes.size() || !output.commit())
				{
					result.error = QStringLiteral("匹配成果写入失败：%1").arg(name);
					break;
				}
				result.outputs << output.fileName();
			}
			if (!result.error.isEmpty()) break;
            if (context->emergencyUsed)
            {
                // 应急成果写出后同样用工程里程复核，失败仍走事务回退。
                QString qstrLengthCheck;
                if (!emergencyTool.checkProjectTrack(projectDir.filePath(QStringLiteral("GPS2Mile.txt")),
                    project->getCurProSetInfo().dEndEnclMile, qstrLengthCheck))
                {
                    result.error = qstrLengthCheck;
                    break;
                }
                QString high = QDir(baseProjectPath).filePath(QStringLiteral("HighGps2Mile.txt"));
                if (QFile::exists(high) && !QFile::remove(high)) { result.error = QStringLiteral("无法移除旧高精度结果，应急恢复取消。"); break; }
                QString note = QStringLiteral("应急估算恢复（用户已确认）。时间偏移 %1 秒，拟合 RMS %2 米、最大误差 %3 米（不是定位精度）。%4 请核对图像与轨迹，并联系售后检查设备授时模块。原结果备份：%5")
                    .arg(context->approvedPlan->offsetSeconds, 0, 'f', 3).arg(context->approvedPlan->rmsMeters, 0, 'f', 2)
                    .arg(context->approvedPlan->maxMeters, 0, 'f', 2).arg(qstrLengthCheck).arg(result.backupPath);
                QSaveFile audit(QDir(baseProjectPath).filePath(QStringLiteral("GenerateGPSMessage.txt")));
                if (!audit.open(QIODevice::WriteOnly | QIODevice::Text)) { result.error = QStringLiteral("无法保存应急恢复说明。"); break; }
                QByteArray bytes = note.toUtf8();
                if (audit.write(bytes) != bytes.size() || !audit.commit()) { result.error = QStringLiteral("应急恢复说明保存失败。"); break; }
                result.warnings << note; result.emergencyUsed = true;
            }
			else
			{
				QSaveFile audit(projectDir.filePath(QStringLiteral("GenerateGPSMessage.txt")));
				const QByteArray bytes = lengthNote.toUtf8();
				if (!audit.open(QIODevice::WriteOnly | QIODevice::Text) || audit.write(bytes) != bytes.size() || !audit.commit())
				{
					result.error = QStringLiteral("无法保存 GPS 匹配说明。");
					break;
				}
				result.outputs << audit.fileName();
			}
			if (!context->emergencyUsed && QFile::exists(QDir(baseProjectPath).filePath(QStringLiteral("GPSModel/gps.txt"))))
			{
				if (!context->report(95, QStringLiteral("生成高精度影像定位结果"))) break;
				HighAccuracyPositioning position(project);
				if (result.matchedRows >= 2 && position.writeHighAccPicture())
					result.outputs << QDir(baseProjectPath).filePath(QStringLiteral("HighGps2Mile.txt"));
				else result.warnings << QStringLiteral("基本匹配已完成，高精度影像定位结果未生成。");
			}
			if (!context->report(100, QStringLiteral("匹配完成，刷新工程定位数据"))) break;
			project->get2DProject()->initGpsInfos();
			result.success = true;
		} while (false);
	}
	catch (const std::exception& exception)
	{
		result.error = QStringLiteral("GPS 匹配异常：%1").arg(QString::fromLocal8Bit(exception.what()));
	}
	catch (...)
	{
		result.error = QStringLiteral("GPS 匹配发生未知异常。");
	}
	context->triggerPath.clear();
	context->outputRoot.clear();
	if (!result.success)
	{
		result.cancelled = context->cancelled && context->cancelled();
		QString restoreError;
		if (publishing && !backup.restore(restoreError)) { result.error += QStringLiteral("\n") + restoreError; result.emergencyPlan.clear(); }
		result.outputs.clear();
		if (result.cancelled && restoreError.isEmpty()) result.error = QStringLiteral("用户取消，本工程原有结果已恢复。");
	}
    // 第一次匹配已恢复原成果后，才固定确认阶段要校验的文件状态。
    if (result.emergencyPlan)
    {
        const QStringList files = QStringList() << QStringLiteral("GPSTime2Dmi.txt") << QStringLiteral("GPSInfo.txt")
            << QStringLiteral("GPS2Mile.txt") << QStringLiteral("HighGps2Mile.txt") << QStringLiteral("GenerateGPSMessage.txt");
        for (const QString& name : files)
        {
            QString path = QDir(baseProjectPath).filePath(name); bool exists = QFile::exists(path); QByteArray hash;
            result.emergencyPlan->outputExisted.insert(path, exists);
            if (exists && !emergencyTool.hashFile(path, hash)) { result.emergencyPlan.clear(); result.error = QStringLiteral("原成果状态无法读取，不能应急恢复。"); break; }
            result.emergencyPlan->outputHashes.insert(path, hash);
        }
    }
	return result;
}

bool hnRoadDataProcess::GetRoadGPSTime2Dmi(hnPro::hnProject* project, QString ImgSource, hnGpsMatchContext* context)
{
	QString gpsModelFile = project->get2DProPath() + "/GPSModel/gps.txt";
	bool needSub1s = false;

	if (QFile::exists(gpsModelFile)) {
		needSub1s = true;
		if (m_xrSetting->equipType == 1) {
			needSub1s = false;
		}
	}
	else {
		needSub1s = false;
	}

	hnGpsEmergencyRecoveryTool emergencyTool;
	QString fpath = context && !context->triggerPath.isEmpty() ? context->triggerPath :
		QDir(emergencyTool.syncFolder(project->get2DProPath(), ImgSource)).filePath(QStringLiteral("trigger.txt"));
	const QDir output(context && !context->outputRoot.isEmpty() ? context->outputRoot : project->get2DProPath());
	if (!QFile::exists(fpath)) { if (context) context->error = QStringLiteral("同步文件不存在"); return false; }

	QFile file(fpath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

	QList<QString> syntrigstrs;
	QTextStream in(&file);
	while (!in.atEnd()) {
		QString line = in.readLine();
		syntrigstrs.append(line);
		if (context && syntrigstrs.size() % 1000 == 0 && !context->report(10, QStringLiteral("读取 trigger 同步记录"))) return false;
	}
	file.close();
	if (syntrigstrs.isEmpty()) { if (context) context->error = QStringLiteral("同步文件为空"); return false; }

	// 按文件内容识别十进制 UTC 触发格式，不依赖工程类型标记。
	hnDecimalTriggerParser decimalParser;
	QVector<hnDecimalTriggerRecord> decimalRecords;
	bool decimalRecognized = false;
	QString decimalError;
	if (!decimalParser.parse(QStringList(syntrigstrs), decimalRecords, decimalRecognized, decimalError))
	{
		if (context) context->error = decimalError;
		return false;
	}
	if (decimalRecognized)
	{
		if (context && !context->report(20, QStringLiteral("生成 GPS 时间里程映射"))) return false;
		const bool written = decimalParser.writeMapping(
			output.filePath(QStringLiteral("GPSTime2Dmi.txt")), decimalRecords,
			project->getCurProSetInfo().dEndEnclMile, decimalError);
		if (!written && context) context->error = decimalError;
		return written;
	}

	QList<QString> tempStrs;
	QList<QString> filteredList;
	bool onlyCda = true;
	bool onlyXrc = true;
	for (const QString& item : syntrigstrs)
	{
		const bool cda = item.startsWith(QStringLiteral("%CDA,"));
		if ((cda || item.startsWith(QStringLiteral("%BDA,")) || item.startsWith(QStringLiteral("%XRC,"))) &&
			item.count(',') >= 3)
		{
			onlyCda = onlyCda && cda;
			onlyXrc = onlyXrc && item.startsWith(QStringLiteral("%XRC,"));
			filteredList.push_back(item);
		}
	}
	syntrigstrs = filteredList;
	if (syntrigstrs.isEmpty()) return false;

	QString number, preNumber;
	qint64 timeLong = 0, preTime = 0;
	int errorRow = 0;

	for (int i = 0; i < syntrigstrs.size() - 1; ++i) {
		try {
			errorRow++;
			QString nowStr = syntrigstrs[i];
			number = nowStr.split(',')[1];
			QString resultStr = syntrigstrs[i + 1];
			preNumber = resultStr.split(',')[1];
			qint64 lTemp0 = nowStr.split(',')[2].toLongLong();
			qint64 lTemp1 = resultStr.split(',')[2].toLongLong();
			if (number == preNumber) {
				continue;
			}
			else {
				tempStrs.append(nowStr);
			}
		}
		catch (...) {
			continue;
		}
	}
	tempStrs.append(syntrigstrs.last());

	QList<QString> tempStrs1;
	if (tempStrs.size() >= 3) {
		tempStrs1.append(tempStrs[0]);
		for (int i = 1; i < tempStrs.size() - 1; ++i) {
			QString pre = tempStrs[i - 1];
			QString now = tempStrs[i];
			QString last = tempStrs[i + 1];
			tempStrs1.append(now);
		}
		tempStrs1.append(tempStrs.last());
	}
	errorRow = 0;
	syntrigstrs = tempStrs1;
	if (syntrigstrs.size() < 1) return false;
	QString gPath = QDir(QFileInfo(fpath).absolutePath()).filePath(QStringLiteral("gps.txt"));

#pragma region 20250709 修复同步版60未进位导致的bug
	int addTime = 0;
	QFile tempGpsFile(gPath);
	if (tempGpsFile.exists())
	{
		QStringList gStrs = MyCommonMethods::ReadAllLines(gPath);
		if (gStrs.size() >= 2)
		{
			QString ansLines = gStrs[gStrs.size() - 2];
			if (ansLines.contains("%ANS"))
			{
				QStringList oneDatas = ansLines.split(',');
				if (oneDatas.size() >= 10)
				{
					int findIndex = oneDatas.indexOf("S");
					QString timeStr = "";
					if (findIndex == 8)
					{
						timeStr = oneDatas[6];
					}
					else if (findIndex == 10)
					{
						timeStr = oneDatas[9];
					}

					if (timeStr.length() == 6)
					{
						bool ok;
						//解析小时部分
						int hour = timeStr.mid(0, 2).toInt(&ok);
						if (!ok)
						{
							hour = 0;
						}
						//解析分钟部分
						int min = timeStr.mid(2, 2).toInt(&ok);
						if (!ok)
						{
							min = 0;
						}
						int mm = timeStr.mid(4, 2).toInt(&ok);
						if (!ok)
						{
							mm = 0;
						}
						if (min == 60)
						{
							addTime = 60 * 61;
						}

						if (mm == 60)
						{
							addTime = 61;
						}
					}
				}
			}
		}
	}
#pragma endregion


	TempGpsStrs tempGpsStrs;
	QString ymd;
	if (QFile::exists(gPath)) {
		QFile gFile(gPath);
		if (!gFile.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

		QList<QString> gStrs;
		QTextStream gIn(&gFile);
		while (!gIn.atEnd()) {
			QString line = gIn.readLine();
			gStrs.append(line);
		}
		gFile.close();
		QString oTimeStr;
		//QString oTimeStr = gStrs.filter([](const QString& t) { return t.contains("%ANS"); }).value(0);

		for (const QString& timeStr : gStrs)
		{
			if (timeStr.contains("%ANS"))
			{
				oTimeStr = timeStr;
				break;
			}
		}

		QDateTime oTime;
		if (!oTimeStr.isEmpty() && needSub1s) {
			QStringList splitOtime = oTimeStr.split(',');
			QString oTimeS;
			if (splitOtime.size() < 26) {
				oTimeS = splitOtime[5] + splitOtime[6];
			}
			else {
				oTimeS = splitOtime[8] + splitOtime[9];
			}
			qint64 longTime = oTimeS.toLongLong();
			oTime = QDateTime::fromString(oTimeS, "yyyyMMddHHmmss");
			ymd = oTime.toString("yyyyMMdd");
			tempGpsStrs = TempGpsStrs(gStrs, oTime, ymd);
		}
	}
	else {
		return false;
	}

	bool IsFirst = true;
	int tidx;
	int dmival = 0;
	int linecnt = 0;
	float startdmi0 = 0;
	float dmival0 = 0;
	QString curtime = "000000000";
	QString curIndex = "000000000";
	QString ttstr;
	QStringList strs;
	QList<SynTrigInfo> syntriglist;
	SynTrigInfo lastinfo;
	double firstDmi = 0;

	for (const QString& linestr : syntrigstrs) {
		errorRow++;
		++linecnt;
		if (context && linecnt % 500 == 0 && !context->report(15, QStringLiteral("解析 trigger 触发里程"))) return false;
		if (linestr.startsWith("%CDA") || linestr.startsWith("%BDA")) {
			try {
				tidx = linestr.lastIndexOf('%');
				tidx = tidx > 0 ? tidx : 0;
				ttstr = linestr.mid(tidx);
				ttstr = ttstr.replace(':', '9');
				ttstr = ttstr.replace('o', '9');
				strs = ttstr.split(',');
			}
			catch (...) {
				continue;
			}
			if (strs.size() == 7) {
				try {
					SynTrigInfo tinfo(strs[1], strs[2], strs[3], strs[5]);
					if (IsFirst && tinfo._trigdmi > 0)
					{
						syntriglist.append(tinfo);
						IsFirst = false;
					}
					else if (tinfo._trigdmi != lastinfo._trigdmi)
					{
						syntriglist.append(tinfo);
					}
					lastinfo = tinfo;

				}
				catch (...) {
					continue;
				}
			}
		}
		else if (linestr.startsWith("%XRC")) {
			if (linestr.length() < 33) continue;
			strs = linestr.split(',');
			if (strs.size() < 4) continue;
			if (strs[2].length() == 9 && QTime::fromString(strs[2], QStringLiteral("HHmmsszzz")).isValid()) {
				curtime = strs[2];
				curIndex = strs[1];
				QString nowStr = curtime;

				if (addTime != 0)
				{
					QDate currentDate = QDate::currentDate();
					QTime timePart = QTime::fromString(nowStr, "HHmmsszzz");
					QDateTime nowDataTime(currentDate, timePart);
					if (nowDataTime.isValid())
					{
						QDateTime realNowDateTime = nowDataTime.addSecs(addTime);
						if (realNowDateTime.isValid())
						{
							curtime = realNowDateTime.toString("HHmmsszzz");
						}
						else
						{
							curtime = nowStr;
						}
					}
				}
				else
				{

				}


				if (tempGpsStrs.gpsStrs.size() > 0) {
					for (const QDateTime& time : tempGpsStrs.NeedSub1sList) {
						nowStr = ymd + curtime;
						QDateTime now = QDateTime::fromString(nowStr, "yyyyMMddHHmmssfff");
						if (now.time().second() == time.time().second()) {
							qint64 lNow = curtime.toLongLong();
							qint64 realNow = lNow - 1000;
							curtime = QString::number(realNow).rightJustified(9, '0');
						}
					}
				}
			}
			else {
				continue;
			}
			if (strs[3].length() == 8) {
				try {
					dmival = strs[3].toInt(nullptr, 16);
					dmival0 = static_cast<float>(dmival * 0.001);
				}
				catch (...) {
					continue;
				}
			}
			else {
				continue;
			}
			if (strs[1].length() == 8) {
				try {
					if (strs[1].toInt(nullptr, 16) == 0 && linecnt == 1) {
						startdmi0 = dmival0;
					}
				}
				catch (const QException& ex) {
					qDebug() << "gps桩号匹配功能错误:文件" << fpath << "解析时在第" << errorRow << "行出现错误，请提交专业人员检查";
					continue;
				}
			}
			else {
				continue;
			}
			dmival0 = dmival0 - startdmi0;
			dmival0 = onlyXrc ? std::trunc(dmival0) : std::round(dmival0);
			try {
				if (syntriglist.size() > 0) {
					// if (qAbs(syntriglist.last()._trigdmi.toDouble() - dmival0) > 2000) {
					//     continue;
					// }
				}
			}
			catch (const QException& ex) {
				qDebug() << "gps桩号匹配功能错误:文件" << fpath << "解析时在第*" << errorRow << "*行出现错误，请提交专业人员检查";
				continue;
			}
			SynTrigInfo tinfo(curIndex, project->get2DProject()->_DataDate, curtime, QString::number(dmival0));
			syntriglist.append(tinfo);
		}
	}

	int triglen = syntriglist.size();
	if (triglen < 3) return false;

	for (int i = triglen - 2; i >= 0; --i) {
		if (syntriglist[i]._trigdmi == syntriglist[i + 1]._trigdmi) {
			syntriglist.removeAt(i + 1);
		}
	}
	triglen = syntriglist.size();
	if (triglen < 3) return false;

	// 累计编码器覆盖工程时，保留实际里程，帧号归零和触发稀疏都不会缩短里程。
	const double endDmi = project->getCurProSetInfo().dEndEnclMile;
	QList<SynTrigInfo> anchors;
	bool useCumulativeDmi = onlyCda && endDmi > 0 && syntriglist.first()._trigdmi >= 0 &&
		syntriglist.first()._trigdmi <= 2 && syntriglist.last()._trigdmi >= endDmi &&
		syntriglist.last()._trigdmi - endDmi <= qMax(20.0, endDmi * 0.001);
	if (useCumulativeDmi)
	{
		anchors.append(syntriglist.first());
		const QString format = QStringLiteral("yyyyMMddHHmmsszzz");
		QDateTime previousUtc = QDateTime::fromString(anchors.last()._trigdate + anchors.last()._trigtime, format);
		useCumulativeDmi = previousUtc.isValid();
		bool skippedPrevious = false;
		for (int i = 1; useCumulativeDmi && i < triglen; ++i)
		{
			const SynTrigInfo& current = syntriglist.at(i);
			const QDateTime utc = QDateTime::fromString(current._trigdate + current._trigtime, format);
			if (!utc.isValid() || current._trigdmi <= anchors.last()._trigdmi)
			{
				useCumulativeDmi = false;
				break;
			}
			if (utc <= previousUtc)
			{
				// 只补前后记录都有效的孤立毫秒回退。
				if (skippedPrevious || i + 1 >= triglen)
				{
					useCumulativeDmi = false;
					break;
				}
				const SynTrigInfo& next = syntriglist.at(i + 1);
				const QDateTime nextUtc = QDateTime::fromString(next._trigdate + next._trigtime, format);
				useCumulativeDmi = nextUtc.isValid() && next._trigdmi > current._trigdmi &&
					next._trigdmi - anchors.last()._trigdmi <= 10 && previousUtc.msecsTo(utc) >= -1000 &&
					nextUtc > previousUtc && previousUtc.msecsTo(nextUtc) <= 2000;
				skippedPrevious = true;
				continue;
			}
			anchors.append(current);
			previousUtc = utc;
			skippedPrevious = false;
		}
	}

	try {
		SynTrigInfo tempTrigInfo;
		QList<QString> gpstrigstrs;
		if (useCumulativeDmi)
		{
			int right = 1;
			for (double dmi = 0; ; dmi = qMin(dmi + 2, endDmi))
			{
				while (anchors.at(right)._trigdmi < dmi) ++right;
				gpstrigstrs.append(SynTrigInfo(anchors.at(right - 1), anchors.at(right), dmi).toString());
				if (dmi == endDmi) break;
			}
			if (context && anchors.size() != triglen)
				context->warnings << QStringLiteral("已用相邻记录补齐 %1 条触发时间异常的同步点。").arg(triglen - anchors.size());
		}
		if (onlyXrc)
		{
			// XRC 按二维规则保留正常丢帧的累计里程，只压缩停采段。
			double skippedDistance = 0.0;
			for (int i = 1; i < triglen; ++i)
			{
				SynTrigInfo& current = syntriglist[i];
				current._trigdmi -= skippedDistance;
				const double excess = current._trigdmi - syntriglist.at(i - 1)._trigdmi - 2.0;
				if (excess >= 50.0)
				{
					skippedDistance += excess;
					current._trigdmi -= excess;
				}
			}
			for (int i = 0; i < syntriglist.first()._trigdmi; i += 2)
				gpstrigstrs.append(SynTrigInfo(syntriglist.at(0), syntriglist.at(1), i).toString());
			for (int i = 1; i < triglen; ++i)
			{
				const SynTrigInfo& left = syntriglist.at(i - 1);
				const SynTrigInfo& right = syntriglist.at(i);
				gpstrigstrs.append(left.toString());
				for (double dmi = left._trigdmi + 2; dmi < right._trigdmi; dmi += 2)
					gpstrigstrs.append(SynTrigInfo(left, right, dmi).toString());
			}
			gpstrigstrs.append(syntriglist.last().toString());
			for (double dmi = syntriglist.last()._trigdmi + 2; dmi <= endDmi; dmi += 2)
				gpstrigstrs.append(SynTrigInfo(syntriglist.at(triglen - 2), syntriglist.last(), dmi).toString());
		}
		for (int i = 0; !onlyXrc && !useCumulativeDmi && i < syntriglist[0]._trigdmi; i += 2) {
			tempTrigInfo = SynTrigInfo(syntriglist[0], syntriglist[1], i);
			gpstrigstrs.append(tempTrigInfo.toString());
		}
		if (!onlyXrc && !useCumulativeDmi && project->isLineCameraProject())
		{
			for (const SynTrigInfo& trigger : syntriglist) gpstrigstrs.append(trigger.toString());
		}
		else if (!onlyXrc && !useCumulativeDmi)
		{
			double otherDmi = 0;
			int times = 0;
			for (int i = 1; i < triglen; ++i)
			{
				QString synValueString = syntriglist[i - 1].toString();
				gpstrigstrs.append(syntriglist[i - 1].toString());
				for (double j = syntriglist[i - 1]._trigdmi + 2; j < syntriglist[i]._trigdmi; j += 2)
				{

					int indexSub = qAbs(syntriglist[i - 1]._FrameIndex - syntriglist[i]._FrameIndex) * 2;
					bool needAdd = indexSub == (syntriglist[i]._trigdmi - syntriglist[i - 1]._trigdmi);
					if (needAdd) {
						times++;
						tempTrigInfo = SynTrigInfo(syntriglist[i - 1], syntriglist[i], j);
						synValueString = tempTrigInfo.toString();
						gpstrigstrs.append(tempTrigInfo.toString());
					}

				}
			}
			double sumStopLength = 0;
			for (int i = 1; i < gpstrigstrs.size(); ++i) {
				double preDmi = gpstrigstrs[i - 1].split(' ')[1].toDouble();
				double nowDmi = gpstrigstrs[i].split(' ')[1].toDouble();
				otherDmi = (nowDmi - preDmi - 2);
				if (otherDmi != 0) {
					sumStopLength += otherDmi;
					for (int d = i; d < gpstrigstrs.size(); d++) {
						double newDmi = gpstrigstrs[d].split(' ')[1].toDouble() - otherDmi;
						QString newStr = gpstrigstrs[d].split(' ')[0] + " " + QString::number(newDmi);
						gpstrigstrs[d] = newStr;
					}
				}
			}
			triglen--;
			QString lastMsg = syntriglist[triglen]._trigtime + " " + QString::number(syntriglist[triglen]._trigdmi - sumStopLength);
			gpstrigstrs.append(lastMsg);
			double endEnclMile = project->getCurProSetInfo().dEndEnclMile;
			for (double i = syntriglist[triglen]._trigdmi + 2; i <= endEnclMile; i += 2) {
				try {
					tempTrigInfo = SynTrigInfo(syntriglist[triglen - 1], syntriglist[triglen], i);
					gpstrigstrs.append(tempTrigInfo.toString());
				}
				catch (...) {
					throw;
				}
			}

		}

		if (QFile::exists(gPath)) {
			QFile gFile(gPath);
			if (!gFile.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

			QList<QString> gStrs;
			QTextStream gIn(&gFile);
			while (!gIn.atEnd()) {
				QString line = gIn.readLine();
				gStrs.append(line);
			}
			gFile.close();

			GPSInfo tgpsinfoFirst;
			bool hasLocalFix = false;
			for (const QString& line : gStrs)
			{
				GPSInfo tgpsinfo(line);
				if (tgpsinfo._IsOK)
				{
					tgpsinfoFirst = tgpsinfo;
					hasLocalFix = true;
					break;
				}
			}
			if (gpstrigstrs.isEmpty() || (!hasLocalFix && (!onlyXrc || gStrs.isEmpty()))) return false;
			// 同目录 GPS 没有定位时仍保留 XRC 同步，后续按最终选用的 GPS 校验。
			if (hasLocalFix && onlyXrc)
			{
				const QTime firstTrigger = QTime::fromString(gpstrigstrs.first().section(' ', 0, 0), QStringLiteral("HHmmsszzz"));
				if (!firstTrigger.isValid() || tgpsinfoFirst._utctime.time().msecsTo(firstTrigger) > 600000)
					return false;
			}
		}

		if (context && !context->report(20, QStringLiteral("生成 GPS 时间与里程映射"))) return false;
		QSaveFile outFile(output.filePath(QStringLiteral("GPSTime2Dmi.txt")));
		if (!outFile.open(QIODevice::WriteOnly | QIODevice::Text)) return false;

		QTextStream out(&outFile);
		for (const QString& line : gpstrigstrs) {
			out << line << "\n";
		}
		out.flush();
		if (out.status() != QTextStream::Ok || !outFile.commit()) return false;

	}
	catch (...) {
		return false;
	}

	return true;
}

bool hnRoadDataProcess::GetGPSMileMapping(hnPro::hnProject* project, QString gps_fname, hnGpsMatchContext* context)
{
	if (context)
	{
		context->partialTrack.clear();
		context->synchronizedGpsLength = 0.0;
		context->outsideGpsRows = 0;
	}
	const QDir output(context && !context->outputRoot.isEmpty() ? context->outputRoot : project->get2DProPath());
	int i = 0, j = 0;
	int hour = 0;
	int minute = 0;
	int second = 0;
	int msSecond = 0;
	QDate validDate = QDate::currentDate();
	QList<GPSInfo> GPSInfoList;
	QList<QString> GPSInfoStrs;
	QFile gpsFile(gps_fname);
	if (!gpsFile.open(QIODevice::ReadOnly | QIODevice::Text)) { if (context) context->error = QStringLiteral("GPS 文件无法读取：%1").arg(gpsFile.errorString()); return false; }
	double elevation = 0;
	QTextStream gpsIn(&gpsFile);
	int tempIdx = 0;
	while (!gpsIn.atEnd())
	{
		tempIdx++;
		if (context && tempIdx % 500 == 0 && !context->report(30, QStringLiteral("解析 GPS 原始定位记录"))) return false;

		QString line = gpsIn.readLine();
		GPSInfo tgpsinfo(line);
        if (tgpsinfo._IsOK && tgpsinfo._utctime.time().isValid()) tgpsinfo._utctime = QDateTime(QDate(2000, 1, 1), tgpsinfo._utctime.time(), Qt::UTC);
		if (tgpsinfo._IsOK)
		{
			if (tgpsinfo._elevation != 0)
			{
				elevation = tgpsinfo._elevation;
			}

			if (!GPSInfoList.isEmpty())
			{
				if (tgpsinfo._utctime != GPSInfoList.last()._utctime)
				{
					GPSInfoList.append(tgpsinfo);
					GPSInfoStrs.append(tgpsinfo);
				}
				if (tgpsinfo._utctime == GPSInfoList.last()._utctime)
				{
					if (GPSInfoList.last()._elevation == 0)
					{
						GPSInfoList.last()._elevation = elevation;
					}

				}

			}
			else
			{
				GPSInfoList.append(tgpsinfo);
				GPSInfoStrs.append(tgpsinfo);
			}
		}

	}
	gpsFile.close();

	int gps_len = GPSInfoList.size();
	if (gps_len < 5) {
		if (context) context->error = QStringLiteral("有效 GPS 仅 %1 条，至少需要 5 条。").arg(gps_len);
		return false;
	}
	else {
		if (context && !context->report(40, QStringLiteral("保存原始有效 GPS 定位记录"))) return false;
		QSaveFile gpsInfoFile(output.filePath(QStringLiteral("GPSInfo.txt")));
		if (!gpsInfoFile.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
		QTextStream gpsInfoOut(&gpsInfoFile);
		for (const QString& line : GPSInfoStrs) {
			gpsInfoOut << line << "\n";
		}
		gpsInfoOut.flush();
		if (gpsInfoOut.status() != QTextStream::Ok || !gpsInfoFile.commit()) return false;
	}

	for (i = 1; i < gps_len; ++i) {

		QDateTime nowValid(validDate, GPSInfoList[i]._utctime.time());
		QDateTime nextValid(validDate, GPSInfoList[i - 1]._utctime.time());

		qint64 t2 = nextValid.secsTo(nowValid);

		if (t2 < -72000) {
			break;
		}
	}
	for (; i < gps_len; ++i) {
		GPSInfoList[i]._utctime = GPSInfoList[i]._utctime.addDays(1);
	}

	QList<QString> GPSMileStrList;
	QList<MapGPSMile> GPSMileList;
	QVector<int> syncMicroseconds;
	QString utc_dmi_fname = output.filePath(QStringLiteral("GPSTime2Dmi.txt"));
	QFile utc_dmi_file(utc_dmi_fname);
	if (!utc_dmi_file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

	QTextStream utc_dmi_in(&utc_dmi_file);
	while (!utc_dmi_in.atEnd()) {
		QString line = utc_dmi_in.readLine();
		QStringList strs = line.split(' ', QString::SkipEmptyParts);
		if (strs.size() < 2) { if (context) context->error = QStringLiteral("时间与里程映射记录格式异常"); return false; }
		MapGPSMile tmap;
		tmap._gpsinfo = GPSInfo();
		tmap._gpsinfo._utctime = QDateTime();

		try {
			hour = strs[0].mid(0, 2).toInt();
			minute = strs[0].mid(2, 2).toInt();
			second = strs[0].mid(4, 2).toInt();
			msSecond = strs[0].mid(6, 3).toInt();
		}
		catch (...) {
			continue;
		}

		QTime time(hour, minute, second, msSecond);
		QString temp1 = time.toString("HHmmsszzz");
		tmap._gpsinfo._utctime = QDateTime(QDate(2000, 1, 1), time, Qt::UTC);
		tmap._dmi = strs[1].toFloat();
		tmap._mile = MyCommonMethods::csharpRoundToInt(project->enclToTrueMile(tmap._dmi));
		tmap.time = tmap._gpsinfo;
		GPSMileList.append(tmap);
		syncMicroseconds.append(strs[0].size() == 12 ? strs[0].mid(9, 3).toInt() : 0);
	}
	utc_dmi_file.close();
	int utc_dmi_len = GPSMileList.size();
	if (utc_dmi_len < 2)
	{
		if (context) context->error = QStringLiteral("有效同步记录不足，无法计算轨迹。");
		return false;
	}


	// 跨天的时候，日期要加1
	for (i = 1; i < utc_dmi_len; ++i)
	{

		QDateTime nowValid(validDate, GPSMileList[i]._gpsinfo._utctime.time());
		QDateTime nextValid(validDate, GPSMileList[i - 1]._gpsinfo._utctime.time());
		qint64 t3 = 0;
		if (nowValid.isValid())
		{
			t3 = nextValid.msecsTo(nowValid);

		}


		// 时间校正沿用现有规则，不逐条输出调试日志。

		if (t3 < -72000000)
		{
			break;
		}
		else if (t3 < 0)
		{
			if (t3 > -1000)
			{
				GPSMileList[i]._gpsinfo._utctime = GPSMileList[i]._gpsinfo._utctime.addSecs(1);
			}
			else if (t3 > -10000 && t3 < -9000)
			{
				GPSMileList[i]._gpsinfo._utctime = GPSMileList[i]._gpsinfo._utctime.addSecs(10);
			}
		}
	}
	for (; i < utc_dmi_len; ++i)
	{
		GPSMileList[i]._gpsinfo._utctime = GPSMileList[i]._gpsinfo._utctime.addDays(1);
	}

    // 完全错位只生成候选，绝不在客户确认前替换时间。
    hnGpsEmergencyRecoveryTool emergencyTool;
    QVector<hnGpsEmergencyPoint> gpsPoints, syncPoints;
    QDateTime base(QDate(2000, 1, 1), QTime(0, 0), Qt::UTC);
    for (const auto& gps : GPSInfoList)
        gpsPoints.append({base.msecsTo(gps._utctime) / 1000.0, gps._longitude, gps._latitude, 0});
    for (int k = 0; k < GPSMileList.size(); ++k)
    {
        const MapGPSMile& record = GPSMileList.at(k);
        syncPoints.append({base.msecsTo(record._gpsinfo._utctime) / 1000.0 + syncMicroseconds.at(k) / 1000000.0,
            0, 0, record._dmi});
    }
    if (emergencyTool.isTimeMismatch(gpsPoints, syncPoints))
    {
        QString reason;
        auto candidate = emergencyTool.fit(gpsPoints, syncPoints, reason);
        if (!candidate) { if (context) context->error = QStringLiteral("同步时间与 GPS 不重合：%1").arg(reason); return false; }
        QByteArray hash;
        if (!emergencyTool.hashFile(gps_fname, hash)) return false;
        candidate->sourceHashes.insert(gps_fname, hash);
        if (!context || !context->emergencyApproved || !context->approvedPlan)
        {
            if (context) { context->emergencyPlan = candidate; context->error = QStringLiteral("同步时间与 GPS 时间不重合。应急估算偏移 %1 秒，路程拟合均方根误差 %2 米，最大误差 %3 米。")
                .arg(candidate->offsetSeconds, 0, 'f', 3).arg(candidate->rmsMeters, 0, 'f', 2).arg(candidate->maxMeters, 0, 'f', 2); }
            return false;
        }
        if (context->approvedPlan->sourceHashes.value(gps_fname) != hash || qAbs(context->approvedPlan->offsetSeconds - candidate->offsetSeconds) > 0.05)
        { context->error = QStringLiteral("候选已变化，请重新检测和确认。"); return false; }
        for (auto& record : GPSMileList) record._gpsinfo._utctime = record._gpsinfo._utctime.addMSecs(qRound64(candidate->offsetSeconds * 1000));
        context->emergencyUsed = true;
        // 仅更新派生的时间映射文件，原始 trigger 保留，失败由外层事务恢复。
        QSaveFile corrected(utc_dmi_fname);
        if (!corrected.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
        QTextStream stream(&corrected);
        for (const auto& record : GPSMileList) stream << record._gpsinfo._utctime.time().toString(QStringLiteral("HHmmsszzz")) << " " << record._dmi << "\n";
        stream.flush();
        if (stream.status() != QTextStream::Ok || !corrected.commit()) return false;
    }
	if (context && !context->emergencyUsed)
	{
		const double begin = syncPoints.first().seconds;
		const double end = syncPoints.last().seconds;
		context->synchronizedGpsLength = emergencyTool.lengthInWindow(gpsPoints, begin, end);
		for (const auto& point : gpsPoints)
		{
			if (point.seconds < begin || point.seconds > end) ++context->outsideGpsRows;
		}
	}
	// 标记缺失首尾；若有效点中间不连续，则连异常成果也不输出。
	QString qstrCoverageIssue;
	bool bPastCoverage = false;
	int emergencySegment = 1;
	int gpsSegment = 1;
	bool orderedGps = true;
	for (int k = 1; k < gps_len; ++k)
	{
		if (GPSInfoList.at(k)._utctime < GPSInfoList.at(k - 1)._utctime)
		{
			orderedGps = false;
			break;
		}
	}
	for (i = 0; i < utc_dmi_len; ++i)
	{
		if (context && i % 32 == 0 && !context->report(45 + i * 40 / qMax(1, utc_dmi_len), QStringLiteral("匹配 GPS 时间、里程与桩号"))) return false;
        if (context && context->emergencyUsed)
        {
            // 应急结果用完整日期的毫秒差插值，跨午夜不能退回只比较时分秒。
            QDateTime time = GPSMileList[i]._gpsinfo._utctime;
            while (emergencySegment < gps_len - 1 && GPSInfoList[emergencySegment]._utctime < time) emergencySegment++;
            const GPSInfo& start = GPSInfoList[emergencySegment - 1];
            const GPSInfo& end = GPSInfoList[emergencySegment];
            qint64 duration = start._utctime.msecsTo(end._utctime);
            if (duration <= 0 || time < GPSInfoList.first()._utctime || time > GPSInfoList.last()._utctime) return false;
            double fraction = start._utctime.msecsTo(time) / double(duration);
            GPSInfo point;
            point._utctime = time; point._IsOK = true;
            point._latitude = start._latitude + fraction * (end._latitude - start._latitude);
            point._longitude = start._longitude + fraction * (end._longitude - start._longitude);
            point._elevation = start._elevation + fraction * (end._elevation - start._elevation);
            GPSMileList[i]._gpsinfo = point; GPSMileStrList.append(GPSMileList[i]);
            continue;
        }
		const QDateTime time = GPSMileList.at(i)._gpsinfo._utctime;
		// Qt 5 的 QDateTime 只保存毫秒，线阵同步的微秒余数单独参与轨迹插值。
		const int microseconds = syncMicroseconds.at(i);
		const auto interpolate = [&time, microseconds](const GPSInfo& left, const GPSInfo& right)
		{
			const double fraction = (left._utctime.msecsTo(time) + microseconds / 1000.0) /
				left._utctime.msecsTo(right._utctime);
			GPSInfo point;
			point._utctime = time;
			point._IsOK = true;
			point._longitude = left._longitude + fraction * (right._longitude - left._longitude);
			point._latitude = left._latitude + fraction * (right._latitude - left._latitude);
			point._elevation = left._elevation + fraction * (right._elevation - left._elevation);
			return point;
		};
		if (orderedGps)
		{
			// 顺序记录沿上一次匹配继续查找，时间短暂回退时收回到对应区间。
			while (gpsSegment > 1 && GPSInfoList.at(gpsSegment - 1)._utctime > time) --gpsSegment;
			while (gpsSegment < gps_len - 1 && GPSInfoList.at(gpsSegment)._utctime <= time) ++gpsSegment;
		}
		// 只在相邻有效定位之间插值，最后一个实测时刻可以精确取值。
		// 毫秒相同时仍需检查微秒余数，避免线阵时间已越过右边界却被当成相等。
		bool bFound = false;
		const int endSegment = orderedGps ? gpsSegment + 1 : gps_len;
		for (j = gpsSegment; j < endSegment; j++)
		{
			const GPSInfo& left = GPSInfoList.at(j - 1);
			const GPSInfo& right = GPSInfoList.at(j);
			if (left._utctime < right._utctime && left._utctime <= time &&
				(time < right._utctime || (time == right._utctime && microseconds == 0)))
			{
				GPSMileList[i]._gpsinfo = interpolate(left, right);
				GPSMileStrList.append(GPSMileList[i]);
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			if (qstrCoverageIssue.isEmpty())
			{
				// 同时列出有效定位首尾，便于对照首次无法插值的同步点。
				QString qstrClock = QStringLiteral("HH:mm:ss.zzz");
				qstrCoverageIssue = QStringLiteral("GPS 定位未覆盖同步时刻 %1 UTC（累计里程 %2 米），不能插值。有效定位：%3 至 %4 UTC。")
					.arg(time.time().toString(qstrClock)).arg(GPSMileList[i]._dmi, 0, 'f', 2)
					.arg(GPSInfoList.first()._utctime.time().toString(qstrClock), GPSInfoList.last()._utctime.time().toString(qstrClock));
			}
			if (context)
			{
				context->error = qstrCoverageIssue;
			}
			bool bOutside = time < GPSInfoList.first()._utctime || time > GPSInfoList.last()._utctime ||
				(time == GPSInfoList.last()._utctime && microseconds != 0);
			if (!bOutside)
			{
				return false;
			}
			bPastCoverage |= !GPSMileStrList.isEmpty();
		}
		else if (bPastCoverage)
		{
			return false;
		}
	}

	if (!qstrCoverageIssue.isEmpty())
	{
		if (context && GPSMileStrList.size() >= 2)
		{
			context->partialTrack = QStringList(GPSMileStrList);
		}
		return false;
	}

	if (GPSMileStrList.size() == GPSMileList.size())
	{
		if (context && !context->report(88, QStringLiteral("保存 GPS 桩号匹配结果"))) return false;
		QSaveFile gps2MileFile(output.filePath(QStringLiteral("GPS2Mile.txt")));
		if (!gps2MileFile.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
		QTextStream gps2MileOut(&gps2MileFile);
		for (const QString& line : GPSMileStrList)
		{
			gps2MileOut << line << "\n";
		}
		gps2MileOut.flush();
		if (gps2MileOut.status() != QTextStream::Ok || !gps2MileFile.commit()) return false;
	}
	else {

		return false;
	}
	return true;
}

void hnRoadDataProcess::writeStreetDiseaseMsgToExcel(int disType, hnProject* project, Document& xlsx)
{
	QVector<hnCommon::hnRoadDiseaseInfo> diss =
		hnApp::hnDataManager::getDataManager()->getDiseaseService()->getAllStreetDiseases();
	QVector<hnDiseaseSetInfo> diseaseSetInfos = hnApp::hnDataManager::getDataManager()->
		getCurrentProjectStreetDiseases(project->getBaseStandard(), disType);

	// 历史景观病害可能保存了错误的 DiseaseType，出表时以当前道路标准配置为准。
	QMap<QString, hnDiseaseSetInfo> diseaseSetInfoMap;
	for (const auto& setInfo : diseaseSetInfos)
	{
		QString disName = QString::fromLocal8Bit(setInfo.strDiseaseTypeName);
		diseaseSetInfoMap.insert(disName, setInfo);
	}

	int rowCount = 2;
	for (const auto& dis : diss)
	{
		if (dis.ndiseaseType == 3) continue;
		QString disName = QString::fromLocal8Bit(dis.strDisName);
		if (!diseaseSetInfoMap.contains(disName))
		{
			continue;
		}
		const hnDiseaseSetInfo setInfo = diseaseSetInfoMap.value(disName);
		int  startTrueMile = qRound(project->enclToTrueMile(dis.dDmi));
		//开始桩号	
		int endTrueMile = qRound(project->enclToTrueMile(dis.dDmi));

		xlsx.write(QString("A%1").arg(rowCount), startTrueMile);
		xlsx.write(QString("B%1").arg(rowCount), endTrueMile);
		xlsx.write(QString("C%1").arg(rowCount), disName);
		QString level = dis.nLevel == 0 ? QStringLiteral("无") : dis.nLevel == 1 ? QStringLiteral("轻") : dis.nLevel == 2 ? QStringLiteral("中") : dis.nLevel == 3 ? QStringLiteral("重") : "";
		xlsx.write(QString("D%1").arg(rowCount), level);
		xlsx.write(QString("E%1").arg(rowCount), setInfo.dEffectMeasure);
		xlsx.write(QString("F%1").arg(rowCount), setInfo.nDWKF); //扣分值
		QString judgeType = setInfo.dEffectMeasure == 0 ? QStringLiteral("长度") : setInfo.dEffectMeasure == 1 ? QStringLiteral("个数") : "";
		xlsx.write(QString("G%1").arg(rowCount), judgeType); //病害单位
		xlsx.write(QString("H%1").arg(rowCount), dis.diseaseWeight);
		xlsx.write(QString("I%1").arg(rowCount), dis.dArea);
		++rowCount;
	}
}

// 检查数据
void hnRoadDataProcess::checkProSlot()
{
	hnPro::hnProjectManager* projectManager = hnDataManager::getDataManager()->getProjectManager();
	if (projectManager == nullptr)
	{
		QMessageBox::warning(this, QStringLiteral("工程检查失败"), QStringLiteral("工程管理器不可用。"));
		return;
	}
	const std::vector<hnPro::hnProject*> projects = projectManager->getAllBaseProject();
	if (projects.empty())
	{
		QMessageBox::warning(this, QStringLiteral("工程检查失败"), QStringLiteral("没有可检查的已打开工程。"));
		return;
	}

	hnProjectDiagnosticService diagnosticService;
	ProjectDiagnosticResult result;
	result.errorCount = 0;
	result.warningCount = 0;
	result.infoCount = 0;
	QStringList reportPaths;
	int reportWriteFailureCount = 0;
	int checkedProjectCount = 0;
	int nullProjectCount = 0;
	int invalidRootProjectCount = 0;
	for (size_t projectIndex = 0; projectIndex < projects.size(); ++projectIndex)
	{
		hnPro::hnProject* project = projects.at(projectIndex);
		if (project == nullptr)
		{
			++nullProjectCount;
			++result.errorCount;
			continue;
		}
		const QString projectRoot = project->getAbsulotelyPath();
		if (projectRoot.isEmpty() || !QDir::isAbsolutePath(projectRoot))
		{
			++invalidRootProjectCount;
			++result.errorCount;
			ProjectDiagnosticIssue rootIssue;
			rootIssue.severity = ProjectDiagnosticError;
			rootIssue.code = QStringLiteral("PROJECT_ROOT_INVALID");
			rootIssue.projectName = project->getProjectName().isEmpty()
				? QStringLiteral("未命名工程_%1").arg(static_cast<qulonglong>(projectIndex + 1))
				: project->getProjectName();
			rootIssue.message = QStringLiteral("工程根目录为空或不是绝对路径，已跳过该工程。");
			rootIssue.path = projectRoot;
			result.issues.append(rootIssue);
			continue;
		}

		const QString projectName = project->getProjectName().isEmpty()
			? QStringLiteral("未命名工程_%1").arg(static_cast<qulonglong>(projectIndex + 1))
			: project->getProjectName();
		QString safeProjectName = projectName;
		safeProjectName.replace(QChar('/'), QChar('_'));
		safeProjectName.replace(QChar('\\'), QChar('_'));
		safeProjectName.replace(QChar(':'), QChar('_'));
		safeProjectName.replace(QChar('*'), QChar('_'));
		safeProjectName.replace(QChar('?'), QChar('_'));
		safeProjectName.replace(QChar('"'), QChar('_'));
		safeProjectName.replace(QChar('<'), QChar('_'));
		safeProjectName.replace(QChar('>'), QChar('_'));
		safeProjectName.replace(QChar('|'), QChar('_'));
		const QString reportFolderName = QStringLiteral("%1_%2")
			.arg(static_cast<qulonglong>(projectIndex + 1))
			.arg(safeProjectName);
		const QString reportDirectory = QDir(projectRoot)
			.filePath(QStringLiteral("诊断输出/%1").arg(reportFolderName));
		const ProjectDiagnosticResult projectResult = diagnosticService.checkProject(project);
		QString projectReportPath;
		if (diagnosticService.writeReport(projectResult, reportDirectory, projectReportPath))
		{
			reportPaths.append(projectReportPath);
		}
		else
		{
			++reportWriteFailureCount;
			++result.errorCount;
			ProjectDiagnosticIssue reportIssue;
			reportIssue.severity = ProjectDiagnosticError;
			reportIssue.code = QStringLiteral("REPORT_WRITE_FAILED");
			reportIssue.projectName = projectName;
			reportIssue.message = QStringLiteral("检查报告写入失败。");
			reportIssue.path = reportDirectory;
			result.issues.append(reportIssue);
		}

		++checkedProjectCount;
		result.errorCount += projectResult.errorCount;
		result.warningCount += projectResult.warningCount;
		result.infoCount += projectResult.infoCount;
		for (int issueIndex = 0; issueIndex < projectResult.issues.size(); ++issueIndex)
		{
			ProjectDiagnosticIssue issue = projectResult.issues.at(issueIndex);
			issue.projectName = projectName;
			result.issues.append(issue);
		}
	}

	const int skippedProjectCount = nullProjectCount + invalidRootProjectCount;
	if (nullProjectCount > 0)
	{
		ProjectDiagnosticIssue skippedIssue;
		skippedIssue.severity = ProjectDiagnosticError;
		skippedIssue.code = QStringLiteral("PROJECT_NULL");
		skippedIssue.message = QStringLiteral("跳过 %1 个无效工程指针。").arg(nullProjectCount);
		result.issues.append(skippedIssue);
	}

	QString summaryText = QStringLiteral("已检查 %1/%2 个工程：错误 %3 项，警告 %4 项，通过 / 信息 %5 项。")
		.arg(checkedProjectCount).arg(projects.size()).arg(result.errorCount).arg(result.warningCount).arg(result.infoCount)
		;
	if (skippedProjectCount > 0)
	{
		summaryText += QStringLiteral("跳过 %1 个无效工程。").arg(skippedProjectCount);
	}
	if (reportWriteFailureCount > 0)
	{
		summaryText += QStringLiteral("有 %1 个工程的检查报告写入失败。").arg(reportWriteFailureCount);
	}
	else
	{
		summaryText += QStringLiteral("已为所有有效工程写入检查报告。");
	}
	hnDiagnosticResultDialog dialog(result, summaryText, reportPaths, this);
	dialog.exec();
	return;
}

#if 0


//弹出界面
if (!m_projects->isOpenProject())
{
	QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QStringLiteral("请确保至少打开一个工程!"),
		QString::fromLocal8Bit("确定"));
	return;
}

hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
std::vector<hnPro::hnProject*> allPorject = manager->getAllBaseProject();
if (allPorject.size() > 0)
{
	//创建数据检查结果文件txt
	hnPro::hnProject* firstPro = allPorject.at(0);
	QString fPath;
	if (firstPro->getProjectType() == PROJECT_TYPE::PROJECT_JD_3D_TYPE || firstPro->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
	{
		fPath = firstPro->get3DProPath() + QStringLiteral("/检查结果.txt");;
	}
	else
	{
		fPath = firstPro->get2DProPath() + QStringLiteral("/检查结果.txt");
	}
	QFile fFile(fPath);

	if (fFile.exists())
	{
		fFile.remove();
	}
	if (!fFile.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		qDebug() << QStringLiteral("无法打开文件");
		return;
	}
	QTextStream out(&fFile);
	for (hnPro::hnProject* curProject : allPorject)
	{

		//区分二三维项目类型 分别处理
		if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_JD_3D_TYPE || curProject->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
		{
			//纯三维项目数据检查 
		}
		else
		{
			QString curProjectName = curProject->get2DProName();
			//二三维项目数据检查
			//检查桩号是否合法 工程数据的完整性
			hnCommon::hnProjectSetInfo setInfo = curProject->getCurProSetInfo();
			if (setInfo.nLineType == 1)
			{
				if (setInfo.dBegMile >= setInfo.dEndMile)
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%6道路名称:%5道路编号:%4,起点桩号:%1,终点桩号:%2,行车方向:%3").arg(QString::number(setInfo.dBegMile, 'f', 2)).
						arg(QString::number(setInfo.dEndMile, 'f', 2)).arg(setInfo.nLineType == 1 ? QStringLiteral("上行") : QStringLiteral("下行")).arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
				}
			}
			else
			{
				if (setInfo.dBegMile <= setInfo.dEndMile)
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%6道路名称:%5道路编号:%4,起点桩号:%1,终点桩号:%2,行车方向:%3").arg(QString::number(setInfo.dBegMile, 'f', 2)).
						arg(QString::number(setInfo.dEndMile, 'f', 2)).arg(setInfo.nLineType == 1 ? QStringLiteral("上行") : QStringLiteral("下行")).arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
				}
			}
			QString settingFile = curProject->get2DProPath() + QStringLiteral("/Setting.ini");
			if (!QFile::exists(settingFile))
			{
				QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少工程配置文件Setting.ini,请从其他同配置工程拷贝同名文件到路径下!")
					.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
				out << msg;
				QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
					QString::fromLocal8Bit("确定"));
			}
			//检查路面数据的完整性
			if (curProject->get2DProject()->_IsRoad)
			{
				QString roadPath = curProject->get2DProject()->getBasePath() + QStringLiteral("\\RoadImg");
				QDir roadDir(roadPath);
				if (!roadDir.exists())
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少路面文件夹!")
						.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
					return;
				}
				auto roadPicData = curProject->get2DProject()->getRoadPicturePath();
				if (roadPicData.size() <= 0)
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少路面图像!")
						.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
					return;
				}
				else
				{
					double dmi = 0;
					if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_2D_TYPE)
					{
						dmi = setInfo.dLength;
					}
					else
					{
						dmi = setInfo.dEndEnclMile;
					}

					int imgnum = roadPicData.size() * setInfo.dRoadLength;
					if (imgnum < dmi - setInfo.dRoadLength * 5)
					{
						int temp = dmi / setInfo.dRoadLength - imgnum / setInfo.dRoadLength;
						QString msg = QStringLiteral("工程名称:%5道路名称:%1道路编号:%2,路面图像缺少图像%3张,设置拍照距离%4!")
							.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(QString::number(temp)).arg(QString::number(setInfo.dRoadLength)).arg(curProjectName);
						out << msg;
						QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
							QString::fromLocal8Bit("确定"));
					}
					else if (imgnum > dmi + setInfo.dRoadLength * 5)
					{
						int temp = imgnum / setInfo.dRoadLength - dmi / setInfo.dRoadLength;
						QString msg = QStringLiteral("工程名称:%5道路名称:%1道路编号:%2,路面图像多采图像%3张,设置拍照距离%4!")
							.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(QString::number(temp)).arg(QString::number(setInfo.dRoadLength)).arg(curProjectName);
						out << msg;
						QMessageBox::information(this, QString::fromLocal8Bit("信息"), msg,
							QString::fromLocal8Bit("确定"));
					}
				}
			}
			//TODO 检查数据 CWB 处理中
			//检查道路标准与道路等级的匹配情况等等
			//检查车辙数据的完整性  




			//检查路面数据的完整性
			if (curProject->get2DProject()->_IsStreet)
			{
				QString roadPath = curProject->get2DProject()->getBasePath() + QStringLiteral("\\StreetImg");
				QDir roadDir(roadPath);
				if (!roadDir.exists())
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少景观文件夹!")
						.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
					return;
				}

				auto roadPciData = curProject->get2DProject()->getLeftStreetPicturePath();
				if (roadPciData.size() <= 0)
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少左侧景观图像!")
						.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));

				}
				else
				{
					double dmi = 0;
					if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_2D_TYPE)
					{
						dmi = setInfo.dLength;
					}
					else
					{
						dmi = setInfo.dEndEnclMile;
					}

					int roadLength = curProject->get2DProject()->_StreetImgDis;
					int imgnum = roadPciData.size() * roadLength;
					if (imgnum < dmi - roadLength * 5)
					{
						int temp = dmi / roadLength - imgnum / roadLength;
						QString msg = QStringLiteral("工程名称:%5道路名称:%1道路编号:%2,左侧景观图像缺少图像%3张,设置拍照距离%4!")
							.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(QString::number(temp)).arg(QString::number(roadLength)).arg(curProjectName);
						out << msg;
						QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
							QString::fromLocal8Bit("确定"));
					}
					else if (imgnum > dmi + roadLength * 5)
					{
						int temp = imgnum / roadLength - dmi / roadLength;
						QString msg = QStringLiteral("工程名称:%5道路名称:%1道路编号:%2,左侧景观图像多采图像%3张,设置拍照距离%4!")
							.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(QString::number(temp)).arg(QString::number(roadLength)).arg(curProjectName);
						out << msg;
						QMessageBox::information(this, QString::fromLocal8Bit("提示"), msg,
							QString::fromLocal8Bit("确定"));
					}
				}
			}
			if (curProject->get2DProject()->_IsDStreet)
			{
				QString roadPath = curProject->get2DProject()->getBasePath() + QStringLiteral("\\StreetImg");
				QDir roadDir(roadPath);
				if (!roadDir.exists())
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少景观文件夹!")
						.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
					return;
				}

				auto roadPciData = curProject->get2DProject()->getRightStreetPicturePath();
				if (roadPciData.size() <= 0)
				{
					QString msg = QStringLiteral("不合法数据,请检查!\n工程名称:%3道路名称:%1道路编号:%2,缺少右侧景观图像!")
						.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(curProjectName);
					out << msg;
					QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
						QString::fromLocal8Bit("确定"));
				}
				else
				{
					double dmi = 0;
					if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_2D_TYPE)
					{
						dmi = setInfo.dLength;
					}
					else
					{
						dmi = setInfo.dEndEnclMile;
					}


					int roadLength = curProject->get2DProject()->_StreetImgDis;
					int imgnum = roadPciData.size() * roadLength;
					if (imgnum < dmi - roadLength * 5)
					{
						int temp = dmi / roadLength - imgnum / roadLength;
						QString msg = QStringLiteral("工程名称:%5道路名称:%1道路编号:%2,右侧景观图像缺少图像%3张,设置拍照距离%4!")
							.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(QString::number(temp)).arg(QString::number(roadLength)).arg(curProjectName);
						out << msg;
						QMessageBox::critical(this, QString::fromLocal8Bit("错误"), msg,
							QString::fromLocal8Bit("确定"));
					}
					else if (imgnum > dmi + roadLength * 5)
					{
						int temp = imgnum / roadLength - dmi / roadLength;
						QString msg = QStringLiteral("工程名称:%5道路名称:%1道路编号:%2,右侧景观图像多采图像%3张,设置拍照距离%4!")
							.arg(QString::fromLocal8Bit(setInfo.strNumber)).arg(QString::fromLocal8Bit(setInfo.strRoadName)).arg(QString::number(temp)).arg(QString::number(roadLength)).arg(curProjectName);
						out << msg;
						QMessageBox::information(this, QString::fromLocal8Bit("警告"), msg,
							QString::fromLocal8Bit("确定"));
					}
				}
			}

		}
	}
	fFile.close();
	QMessageBox::information(this, QString::fromLocal8Bit("提示"), QString::fromLocal8Bit("数据检查结束"));

}
}

// 影像生成
#endif

void hnRoadDataProcess::slot_stitchImages()
{
	// 预处理窗口可在未导入工程时使用；加载中的工程交给宿主保护检查。
	hnImageStitchingDialog dialog(this);
	connect(&dialog, &hnImageStitchingDialog::closeLoadedProjectsRequested, this, [this, &dialog]() {
		slot_clearProjectSlot();
		dialog.setLoadedProjectDirectories(QStringList());
	});
	QStringList loadedDirectories;
	hnPro::hnProjectManager* manager = m_projects->getProjectManager();
	if (manager)
	{
		const std::vector<hnPro::hnProject*> projects = manager->getAllBaseProject();
		for (size_t i = 0; i < projects.size(); i++)
		{
			if (projects[i] && !projects[i]->get2DProPath().isEmpty())
			{
				loadedDirectories.append(projects[i]->get2DProPath());
			}
		}
	}
	dialog.setLoadedProjectDirectories(loadedDirectories);
	if (m_projects->getCurrentProject() && m_projects->getCurrentProject()->get2DProject())
	{
		dialog.setInputDirectory(m_projects->getCurrentProject()->get2DProPath());
	}
	else
	{
		dialog.setInputDirectory(m_xrSetting->DefaultPath);
	}
	dialog.exec();
}

void hnRoadDataProcess::createImageSlot()
{
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project || project->getProjectType() == PROJECT_2D_TYPE)
	{
		return;
	}
	QProcess process;

	//获取影像生成软件绝对路径
	QString cutImageSoftName = QApplication::applicationDirPath() + "/createImageTool/hnCreate2DImage.exe";
	QStringList arguments;

	//启动程序  非阻塞的方式
	process.startDetached(cutImageSoftName, arguments);
}

// 里程校准
void hnRoadDataProcess::slot_mileCorrectSlot()
{
	//弹出界面
	if (!m_projects->isOpenProject())
	{
		return;
	}
	QVector<hnCommon::hnMilePile> datas = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMilePileVector();
	hnMileAdjustDlg* dlg = new  hnMileAdjustDlg(datas, this);
	auto result = dlg->exec();
	if (result == QDialog::Accepted)
	{
		QVector<hnCommon::hnMilePile> nowPileInfos = dlg->getAllMileVec();
		QString errorMessage;
		if (!m_projects->getCurrentProject()->changeMilePile(nowPileInfos, &errorMessage))
		{
			QMessageBox::warning(this, QStringLiteral("校桩保存失败"),
				errorMessage.isEmpty() ? QStringLiteral("校桩未写入成果数据库。") : errorMessage);
			delete dlg;
			return;
		}
		nowPileInfos = m_projects->getCurrentProject()->getCurrentMilePileVector();
		//更新视图
		// 加载当前工程数据
		if (hnApp::hnDataManager::getDataManager()->getCurrentProject())
		{
			// 加载当前工程路面影像
			this->m_2dPixScrollWidget->loadRoadPicture();

			// 加载当前工程景观影像
			//const QString streetImagePath =
			//	hnApp::hnDataManager::getDataManager()->getCurrentProject()->get2DProPath() + "/StreetImg/Camera0/Image_0000";
			//this->m_streetContinousBrowsePixWidget->loadPix(streetImagePath);
			QVector<hnCommon::hnMarkInfo> marks = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMarkVector();
			emit signal_updateProject(hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo(), marks, nowPileInfos);

			// 加载三维影像
			if (hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_2D_TYPE)
			{
				m_3dPixScrollWidget->load3dImage();
			}
			this->m_diseaseListWidget->updateAllDiseases();
		}
		//重新计算 qvector<hnMile>
	}
	else if (result == QDialog::Rejected)
	{
		//
	}
	delete dlg;
}

// 采集打标
void hnRoadDataProcess::slot_markInfoSlot()
{
	//弹出界面
	if (!m_projects->isOpenProject())
	{
		return;
	}
	if (m_projects->getCurrentProject()->getProjectType() == PROJECT_JD_3D_TYPE)
	{
		return;
	}
	else if (m_projects->getCurrentProject()->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
	{
		return;
	}
	QVector<hnCommon::hnMarkInfo> marks = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMarkVector();
	hnMarkInfoDlg* dlg = new hnMarkInfoDlg(marks, this);
	auto result = dlg->exec();
	if (result == QDialog::Accepted)
	{
		QVector<hnCommon::hnMarkInfo> nowMarkInfos = dlg->getNewMarkVec();
		QVector<int> nowDeleteMarkInfoIndexs = dlg->getDeleteMarkVec();
		//更新marks ，xml里面  mark.txt 里面 数据库 里面
		bool needUpdate = false;
		QString errorMessage;
		if (!m_projects->getCurrentProject()->changeMark(nowMarkInfos,
			nowDeleteMarkInfoIndexs, &needUpdate, &errorMessage))
		{
			QMessageBox::warning(this, QStringLiteral("打标保存失败"),
				errorMessage.isEmpty() ? QStringLiteral("打标未写入成果数据库。") : errorMessage);
			delete dlg;
			return;
		}

		//更新视图
		// 加载当前工程数据
		if (hnApp::hnDataManager::getDataManager()->getCurrentProject())
		{
			QVector<hnCommon::hnMilePile> datas = hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMilePileVector();

			emit signal_updateProject(hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurProSetInfo(),
				hnApp::hnDataManager::getDataManager()->getCurrentProject()->getCurrentMarkVector(), datas);
			if (needUpdate)
			{
				//// 加载当前工程路面影像
				this->m_2dPixScrollWidget->loadRoadPicture();


				// 加载三维影像
				if (hnDataManager::getDataManager()->getCurrentProject()->getProjectType() != PROJECT_2D_TYPE)
				{
					m_3dPixScrollWidget->load3dImage();
				}
				this->m_diseaseListWidget->updateAllDiseases();
			}
		}

		this->updateAllWidget();
	}
	else if (result == QDialog::Rejected)
	{
		//
	}
}

// 清除工程
void hnRoadDataProcess::slot_clearProjectSlot()
{
	clearCurrentProjectUiState();
	m_projectDataInfos.clear();
	if (m_projects && m_projects->isHasProject())
	{
		m_projects->closeProject();
	}
}
void hnRoadDataProcess::slot_regionJump()
{
	if (!hnDataManager::getDataManager()->isOpenProject())
	{
		return;
	}

	//弹出对话框
	m_regionJumpDlg->show();

}
//软件设置
void hnRoadDataProcess::applyProjectImageAdjustments()
{
	auto dataManager = hnDataManager::getDataManager();
	auto project = dataManager ? dataManager->getCurrentProject() : nullptr;
	if (!project) return;

	const ImageDisplayAdjustments twoD = readImageDisplayAdjustments(project->get2DProPath());
	if (m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget())
		m_2dPixScrollWidget->getPixWidget()->setSdkImageAdjustments(twoD);
	if (m_adjustImageWidget)
		m_adjustImageWidget->setAdjustments(true, twoD.brightness, twoD.contrast, twoD.sharpen);

	const ImageDisplayAdjustments threeD = readImageDisplayAdjustments(project->get3DProPath());
	if (m_3dPixScrollWidget && m_3dPixScrollWidget->getPixWidget())
		m_3dPixScrollWidget->getPixWidget()->setSdkImageAdjustments(threeD);
	if (m_adjustImageWidget)
		m_adjustImageWidget->setAdjustments(false, threeD.brightness, threeD.contrast, threeD.sharpen);
	if (m_imageAdjustAct)
		m_imageAdjustAct->setEnabled(!project->get2DProPath().isEmpty() || !project->get3DProPath().isEmpty());
}

void hnRoadDataProcess::saveProjectImageAdjustments(bool is2d, int brightness, int contrast, int sharpen)
{
	auto dataManager = hnDataManager::getDataManager();
	auto project = dataManager ? dataManager->getCurrentProject() : nullptr;
	if (!project) return;
	ImageDisplayAdjustments adjustments;
	adjustments.brightness = brightness;
	adjustments.contrast = contrast;
	adjustments.sharpen = sharpen;
	writeImageDisplayAdjustments(is2d ? project->get2DProPath() : project->get3DProPath(), adjustments);
}

void hnRoadDataProcess::slot_openImageAdjustments()
{
	if (!m_adjustImageWidget || !hnDataManager::getDataManager()->isOpenProject()) return;
	m_adjustImageWidget->show();
	m_adjustImageWidget->raise();
	m_adjustImageWidget->activateWindow();
}

void hnRoadDataProcess::slot_openConfigWidget()
{
	m_projectConfgDialog->exec();
}

void hnRoadDataProcess::slot_openUserDirectory()
{
	const QString userDirectory = MyCommonMethods::GetUserPath();
	if (!QDir(userDirectory).exists())
	{
		QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("无法创建软件本地用户配置目录。"));
		return;
	}

	if (!QDesktopServices::openUrl(QUrl::fromLocalFile(userDirectory)))
	{
		QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("无法打开软件本地用户配置目录。"));
	}
}

void hnRoadDataProcess::slot_oepnCourseDocument()
{
	QProcess process;
	//获取影像生成软件绝对路径
	QString cutImageSoftName = QApplication::applicationDirPath() + QStringLiteral("\\二三维一体化内业处理平台使用手册.docx");
	QStringList arguments;
	QUrl url = QUrl::fromLocalFile(cutImageSoftName);
	QDesktopServices::openUrl(url);
	//启动程序  非阻塞的方式
//	process.startDetached(cutImageSoftName, arguments);
}

void hnRoadDataProcess::slot_aboutInfosWidget()
{
	hnAboutInfoWidgets* aboutWidget = new hnAboutInfoWidgets(this);
	aboutWidget->exec();
}

void hnRoadDataProcess::slot_outMergeExcel()
{
	QProcess process;


	QString cutImageSoftName = QApplication::applicationDirPath() + "/MergeExcelSoftWare/MergeExcel.exe";
	QStringList arguments;

	//启动程序  非阻塞的方式
	process.startDetached(cutImageSoftName, arguments);


}

void hnRoadDataProcess::slot_outputExcel()
{
	//弹出界面
	if (!m_projects->isOpenProject())
	{
		return;
	}
	//弹出界面
	if (!m_projects->isHasProject())
	{
		QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("当前没有可用的工程"),
			QStringLiteral("确定"));
		return;
	}
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto allPorject = manager->getAllBaseProject();
	// 零面积问题按报表实际范围检查，不能在报表选择前阻断整批工程。
	QString compatibilityError;
	if (!hnOutputExcelDialog::validateProjectCompatibility(allPorject, compatibilityError))
	{
		QMessageBox::warning(this, QStringLiteral("无法进行多工程出表"), compatibilityError,
			QStringLiteral("确定"));
		return;
	}
	const int drawType = allPorject.front()->getCurProSetInfo().nDrawType;
	const QString configName = drawType == 2 ? QStringLiteral("OutDataDesignSetting.json")
		: (drawType == 1 ? QStringLiteral("OutDataSmallSetting.json") : QStringLiteral("OutDataSetting.json"));
	const QString configPath = QCoreApplication::applicationDirPath() + QStringLiteral("/config/") + configName;
	QFile configFile(configPath);
	if (!configFile.open(QIODevice::ReadOnly))
	{
		QMessageBox::warning(this, QStringLiteral("无法打开出表设置"),
			QStringLiteral("无法读取报表配置文件：\n%1").arg(configPath));
		return;
	}
	QJsonParseError parseError;
	const QJsonDocument configDocument = QJsonDocument::fromJson(configFile.readAll(), &parseError);
	if (parseError.error != QJsonParseError::NoError || !configDocument.isObject())
	{
		QMessageBox::warning(this, QStringLiteral("无法打开出表设置"),
			QStringLiteral("报表配置文件格式错误：\n%1\n%2（字节位置 %3）")
			.arg(configPath).arg(parseError.errorString()).arg(parseError.offset));
		return;
	}
	const AppConfig reportConfig = AppConfig::loadFromFile(configPath, static_cast<hnCommon::ROAD_WORK_TYPE>(drawType));
	const HnProjectEnums::StandardParmTypeEnum standard = HnProjectEnums::roadTypeQStringToEnum(
		allPorject.front()->getCurProSetInfo().strRoadStandard);
	const auto category = reportConfig.categories.constFind(standard);
	bool hasReports = false;
	if (category != reportConfig.categories.constEnd())
	{
		for (auto group = category.value().reportGroups.constBegin(); group != category.value().reportGroups.constEnd(); ++group)
		{
			if (!group.value().isEmpty()) { hasReports = true; break; }
		}
	}
	if (!hasReports)
	{
		QMessageBox::warning(this, QStringLiteral("无法打开出表设置"),
			QStringLiteral("报表配置中没有当前工程标准可用的报表：\n%1\n%2")
			.arg(allPorject.front()->getCurProSetInfo().strRoadStandard).arg(configPath));
		return;
	}
	m_xrSetting->outExcel = false;
	if (m_outExcelDialog == nullptr)
	{
		m_outExcelDialog = new hnOutputExcelDialog(this);
	}
	auto resultForm = m_outExcelDialog->exec();

	if (m_xrSetting->outExcel)
	{
		if (!m_xrSetting->outMileWithMark)
		{
			for (auto project : allPorject)
			{
				if (project->getProjectType() == PROJECT_TYPE::PROJECT_23D_TYPE ||
					project->getProjectType() == PROJECT_TYPE::PROJECT_2D_TYPE)
				{

					QDir outDir(m_xrSetting->OutPath);
					if (outDir.exists())
					{
						QFileInfoList files = outDir.entryInfoList(QDir::AllDirs | QDir::NoDotAndDotDot);
						for (auto curFile : files)
						{
							if (curFile.isDir() && curFile.fileName().contains(project->get2DProName()))
							{
								QString temp1 = curFile.fileName();
								QString temp2 = project->get2DProName();

								QString markFilePath = project->get2DProject()->getMarkFilePath();
								QFile markFile(markFilePath);
								if (markFile.exists())
								{
									QString temp3 = curFile.filePath();
									QString newFilePath = curFile.filePath() + "\\markInfo.txt";
									markFile.copy(newFilePath);
									continue;
								}

							}
						}

					}

				}

			}
		}
	}
	//如果用户选择了不根据打标分段 则输出每个工程的达标文件  
#if 0
	//需要的参数是
	int  splitValue = 10; //分割区间大小  10 100 1000  n 

	double sMile = 0; //起始桩号 
	double  eMile = 1000; //终点桩号 

	//根据用户输入进行区间分段
	//注意条件  遇到路面标准切换需要生成新表
	hnRoadTypeSetInfo roadSetting;
	auto projects = m_projects->getPorjectManager()->getAllBaseProject();
	for (int i = 0; i < projects.size(); ++i)
	{
		hnPro::hnProject* project = projects[i];
		auto standard = project->getBaseStandard();
		auto level = QString::fromLocal8Bit(project->getCurProSetInfo().strRoadLevel);
		auto surface = project->getBaseSurface();
		bool getOk = m_projects->getRoadTypeSetInfo(
			project->getCurProSetInfo(),
			roadSetting);
		if (getOk)
		{

		}

	}
	hnRoadDiseaseTable roadDisease;
	//vector<hnRoadDiseaseInfo>& vecData, char* strQuery/* = NULL*/)
	vector<hnRoadDiseaseInfo> vecData;
	roadDisease.readAllData(vecData);
	hnExcelIO* excel = new hnExcelIO("D:\\TFS\\24-hnRoadDataProcess\\hnRoadDataProcess\\bin\\Debug-X64\\报表模板\\CPMS路面病害调查表.xlsx",
		"D:\\TFS\\24-hnRoadDataProcess\\hnRoadDataProcess\\bin\\Debug-X64\\输出报表\\CPMS路面病害调查表Copy.xlsx");
	if (excel->OpenExcel())
	{
		excel->SaveAndClose();
		qDebug() << "复制成功" << endl;
	}
#endif
}

void hnRoadDataProcess::slot_adjustLineCameraArea()
{
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	if (!project || !project->isLineCameraProject())
	{
		QMessageBox::information(this, QStringLiteral("线阵有效区域"), QStringLiteral("当前工程不是线阵相机工程。"));
		return;
	}
	if (!m_2dPixScrollWidget || !m_2dPixScrollWidget->getPixWidget() ||
		!m_2dPixScrollWidget->getPixWidget()->startLineCameraAreaAdjustment())
	{
		QMessageBox::warning(this, QStringLiteral("线阵有效区域"), QStringLiteral("二维视图尚未准备完成，无法调整有效区域。"));
	}
}

void hnRoadDataProcess::updateLineCameraAreaActionState()
{
	if (!m_adjustLineCameraAreaAct)
	{
		return;
	}
	auto project = hnDataManager::getDataManager()->getCurrentProject();
	const bool adjusting = m_2dPixScrollWidget && m_2dPixScrollWidget->getPixWidget() &&
		m_2dPixScrollWidget->getPixWidget()->isLineCameraAreaAdjusting();
	m_adjustLineCameraAreaAct->setEnabled(project && project->isLineCameraProject() && !adjusting);
}

void hnRoadDataProcess::slot_outAllResultDatas()
{
	//弹出界面
	if (!m_projects->isOpenProject())
	{
		return;
	}
	//弹出界面
	if (!m_projects->isHasProject())
	{
		QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("当前没有可用的工程"),
			QStringLiteral("确定"));
		return;
	}

	auto reply = QMessageBox::question(this, QStringLiteral("提示"), QStringLiteral("出总表时间较长,是否继续"), QMessageBox::Yes | QMessageBox::No);

	if (reply == QMessageBox::Yes)
	{

	}
	else
	{
		return;
	}
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto allPorject = manager->getAllBaseProject();
	if (allPorject.size() < 1)
	{
		return;
	}
	auto defaultStarndar = HnProjectEnums::roadTypeQStringToEnum(allPorject.at(0)->getCurProSetInfo().strRoadStandard);
	auto defaultDrawType = allPorject.at(0)->getCurProSetInfo().nDrawType;
	QString modelStandard = "";
	QString modelDrawType = "";
	switch (defaultStarndar)
	{
	case HnProjectEnums::None:
		modelStandard = QStringLiteral("等级公路2018");
		break;
	case HnProjectEnums::DegreeRoad2018:
		modelStandard = QStringLiteral("等级公路2018");
		break;
	case HnProjectEnums::CityRoad:
		modelStandard = QStringLiteral("城镇道路2024");
		break;
	case HnProjectEnums::RuralRoadlowLevel:
		modelStandard = QStringLiteral("低等级农村公路2024");
		break;
	default:
		break;
	}
	switch (defaultDrawType)
	{
	case  0:
		break;
		modelDrawType = QStringLiteral("人工模式");
	case  1:
		modelDrawType = QStringLiteral("自动化模式");
		break;
	case 2:
		modelDrawType = QStringLiteral("设计模式");
		break;
	default:
		break;
	}

	for each(auto project in allPorject)
	{
		auto starndar = HnProjectEnums::roadTypeQStringToEnum(project->getCurProSetInfo().strRoadStandard);
		auto drawType = project->getCurProSetInfo().nDrawType;
		if (starndar != defaultStarndar || drawType != defaultDrawType)
		{
			QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("多模式出表需要保证所有工程的[道路标准及绘制方式]一致,请检查数据或尝试单独导入工程出表！"),
				QStringLiteral("确定"));
			return;
		}

	}

	double sMile = 0, eMile = 0;
	m_xrSetting->outMileWithMark = true;
	QApplication::setOverrideCursor(Qt::WaitCursor);
	QApplication::processEvents();
	bool outSucceed = true;
	QVector<int> splitValueVec = { 10,100,1000 };

	//计算总任务数量
	int totalTasks = allPorject.size() * splitValueVec.size();
	int currentTask = 0;
	//创建进度对话框
	QProgressDialog progress(QStringLiteral("处理工程数据..."), QStringLiteral("取消"), 0, totalTasks);
	progress.setWindowModality(Qt::WindowModal);  //模态
	progress.setMinimumDuration(0);   //立即显示
	for each(auto project in allPorject)
	{
		/*QElapsedTimer timer;
		timer.start();
		qint64 elapsed = 0;*/
		sMile = project->getCurProSetInfo().dBegMile;
		eMile = project->getCurProSetInfo().dEndMile;
		for (int splitValue : splitValueVec)
		{
			//跟新进度
			currentTask++;
			progress.setValue(currentTask);
			progress.setLabelText(QStringLiteral("处理	%1	(%2m)...").arg(project->get2DProName()).arg(splitValue));

			if (progress.wasCanceled())
			{
				return;
			}
			QString xlsxAllDataTemplatePath = QApplication::applicationDirPath() + QStringLiteral("\\报表模板\\定制出表模板\\") + modelStandard + "\\" + modelDrawType + "\\";

			QString xlsxAllDataTemplateFilePath = xlsxAllDataTemplatePath + "allInfo.xlsx";
			QString xlsxAllDiseaseTemplateFilePath = xlsxAllDataTemplatePath + QStringLiteral("AllDisease.xlsx");
			QFile file(xlsxAllDataTemplateFilePath);
			if (!file.exists())
			{
				QApplication::restoreOverrideCursor();

				QMessageBox::about(this, QStringLiteral("提示"), QStringLiteral("找不到模板文件!"));


				return;
			}
			//加载表格模板
			Document xlsx(xlsxAllDataTemplateFilePath);

			MyQtCommon::MyEquipment setEquip;
			setEquip.ROAD = true;
			setEquip.STREET = true;
			setEquip.RUT = true;
			setEquip.IRI = true;
			setEquip.JUMP = true;
			setEquip.MPD = true;
			setEquip.JHXX = true;
			setEquip.SMTD = true;
			if (m_xrSetting->outSpeedAndMarkExcel)
				setEquip.SPEED = true;
			setEquip.GPS = true;
			m_outExcelManage = QSharedPointer<hnOutExcelMileManage>
				(new hnOutExcelMileManage(defaultStarndar, project, sMile, eMile, splitValue, setEquip));
			if (!m_outExcelManage->getDataComplete())
			{
				QApplication::restoreOverrideCursor();
				QMessageBox::about(this, QStringLiteral("错误"), project->get2DProName() + QStringLiteral("_存在指标未进行计算，请根据提示进行IRM计算!"));
				return;
			}
#pragma region 写入指标数据
			if (!xlsx.selectSheet("score"))
			{
				return;
			}
			QVector<hnOutExcelMile> allMiles = m_outExcelManage->getRoadMessageVec();
			QVector<hnOutExcelMile> allMiles_10M = m_outExcelManage->getRoadMessage_10m_Vec();
			for (int i = 0; i < allMiles.size(); ++i)
			{
				int colCnt = 1;
				auto curMile = allMiles.at(i);
				xlsx.write(i + 2, colCnt++, curMile.getStartMile());
				xlsx.write(i + 2, colCnt++, curMile.getEndMile());
				xlsx.write(i + 2, colCnt++, curMile.RoadDegreestr);
				xlsx.write(i + 2, colCnt++, curMile.RoadSurfaceStr);
				xlsx.write(i + 2, colCnt++, curMile.getMqiValue(i + 2, "O", "F", "M", "N"));
				xlsx.write(i + 2, colCnt++, curMile.getPqiValue(i + 2, "G", "H", "I", "J", "L"));//pqi
				xlsx.write(i + 2, colCnt++, curMile.getPCIExcelStr());
				xlsx.write(i + 2, colCnt++, curMile.getIriExcelStr());
				xlsx.write(i + 2, colCnt++, curMile.getRutExcelStr());
				xlsx.write(i + 2, colCnt++, curMile.getPBIScore());
				xlsx.write(i + 2, colCnt++, curMile.getCenterMtdValue()); //mtd  
				xlsx.write(i + 2, colCnt++, curMile.getPwiValueStr()); //磨耗

				xlsx.write(i + 2, colCnt++, 100); //bci 桥隧
				xlsx.write(i + 2, colCnt++, curMile.getTciValue()); //tci
				xlsx.write(i + 2, colCnt++, curMile.getSciValue());
				xlsx.write(i + 2, colCnt++, 100);//sri
				xlsx.write(i + 2, colCnt++, 100);//pssi 
				xlsx.write(i + 2, colCnt++, curMile.getDRExcelScore()); //tci
				xlsx.write(i + 2, colCnt++, curMile.getLeftIriValue());
				xlsx.write(i + 2, colCnt++, curMile.getRightIriValue());
				xlsx.write(i + 2, colCnt++, curMile.getJudgeIirValue());

				xlsx.write(i + 2, colCnt++, curMile.getLeftRutValue());
				xlsx.write(i + 2, colCnt++, curMile.getRightRutValue());
				xlsx.write(i + 2, colCnt++, curMile.getjudgeRutValue());

				// 高差和跳车程度只属于同一区间的十米明细，汇总行只写后面的分级次数。
				if (splitValue == 10 && i < allMiles_10M.size() &&
					curMile.getStartDmi() == allMiles_10M.at(i).getStartDmi() &&
					curMile.getEndDmi() == allMiles_10M.at(i).getEndDmi())
				{
					auto curMile_10M = allMiles_10M.at(i);
					xlsx.write(i + 2, colCnt++, curMile_10M.getLeftPbValue(10));
					xlsx.write(i + 2, colCnt++, curMile_10M.getRightPbValue(10));
					xlsx.write(i + 2, colCnt++, curMile_10M.getjudgePbValue(10));
					xlsx.write(i + 2, colCnt++, curMile_10M.getPbEvaluateStr());
				}
				else
				{
					colCnt += 4;
				}

				xlsx.write(i + 2, colCnt++, curMile.getPbiNumber(1));//跳车
				xlsx.write(i + 2, colCnt++, curMile.getPbiNumber(2));
				xlsx.write(i + 2, colCnt++, curMile.getPbiNumber(3));

				xlsx.write(i + 2, colCnt++, curMile.getLeftMtdValue());//smtd
				xlsx.write(i + 2, colCnt++, curMile.getRightMtdValue());
				xlsx.write(i + 2, colCnt++, curMile.getRepresentSMtdValue()); //代表smtd

				xlsx.write(i + 2, colCnt++, curMile.getLeftMpdValue()); //mpd 磨耗
				xlsx.write(i + 2, colCnt++, curMile.getRightMpdValue());
				xlsx.write(i + 2, colCnt++, curMile.getCenterMpdValue());
				xlsx.write(i + 2, colCnt++, curMile.getMpdWrValue());
				xlsx.write(i + 2, colCnt++, curMile.getMpdValueStr("AL", i + 2));



				xlsx.write(i + 2, colCnt++, curMile.getLeftMtdValue());//mtd 磨耗
				xlsx.write(i + 2, colCnt++, curMile.getRightMtdValue());
				xlsx.write(i + 2, colCnt++, curMile.getCenterMtdValue());
				xlsx.write(i + 2, colCnt++, curMile.getMtdWrValue());
				xlsx.write(i + 2, colCnt++, curMile.getPwiValueStr()); //磨耗

				xlsx.write(i + 2, colCnt++, curMile.getPqiEvaluateStr(i + 2, "F"));
				xlsx.write(i + 2, colCnt++, curMile.getPciEvaluateStr("G", i + 2));
				xlsx.write(i + 2, colCnt++, curMile.getIriEvaluateStr("H", i + 2));
				xlsx.write(i + 2, colCnt++, curMile.getRutEvaluateStr("I", i + 2));
				xlsx.write(i + 2, colCnt++, curMile.getPbiEvaluateStr("J", i + 2));
				xlsx.write(i + 2, colCnt++, curMile.getMtdEvaluateStr("K", i + 2)); //城镇道路mt
				xlsx.write(i + 2, colCnt++, curMile.getMtdEvaluateStr("L", i + 2));
				xlsx.write(i + 2, colCnt++, curMile.getMpdEvaluateStr("AM", i + 2));
				xlsx.write(i + 2, colCnt++, QStringLiteral("优"));//BCI评价
				xlsx.write(i + 2, colCnt++, curMile.getTciEvaluate());
				xlsx.write(i + 2, colCnt++, curMile.getSciEvaluate());
				_EXCELGPS_ sGps = curMile.getStartGpsStr();
				_EXCELGPS_ eGps = curMile.getEndGpsStr();

				xlsx.write(i + 2, colCnt++, sGps._longitude);//经度
				xlsx.write(i + 2, colCnt++, sGps._latitude);
				xlsx.write(i + 2, colCnt++, sGps._elevation);
				xlsx.write(i + 2, colCnt++, eGps._longitude);//经度
				xlsx.write(i + 2, colCnt++, eGps._latitude);
				xlsx.write(i + 2, colCnt++, eGps._elevation);

				xlsx.write(i + 2, colCnt++, curMile.getSpeed());//速度
				xlsx.write(i + 2, colCnt++, curMile.getUnitStr());//速度 
			}
#pragma endregion

#pragma region 写入工程数据
			if (!xlsx.selectSheet("project_info"))
			{
				return;
			}

			int rowIndex = 2;
			int colIndex = 1;

			//获取工程信息
			auto projectInfo = project->getCurProSetInfo();;
			//省
			QString province = QString::fromLocal8Bit(projectInfo.strProvince);
			xlsx.write(rowIndex, colIndex++, province);
			//市
			QString city = QString::fromLocal8Bit(projectInfo.strCity);

			xlsx.write(rowIndex, colIndex++, city);
			//县
			QString county = QString::fromLocal8Bit(projectInfo.strCounty);

			xlsx.write(rowIndex, colIndex++, county);
			//道路编号
			QString roadNum = QString::fromLocal8Bit(projectInfo.strNumber);

			xlsx.write(rowIndex, colIndex++, roadNum);
			//道路名称
			QString roadName = QString::fromLocal8Bit(projectInfo.strRoadName);

			xlsx.write(rowIndex, colIndex++, roadName);
			//起点桩号 
			xlsx.write(rowIndex, colIndex++, m_outExcelManage->getStartMile());
			//行车方向
			QString direction = projectInfo.nLineType == 1 ? QString::fromLocal8Bit("上行") : QString::fromLocal8Bit("下行");

			xlsx.write(rowIndex, colIndex++, direction);
			//公路等级
			QString roadLevel = QString::fromLocal8Bit(projectInfo.strRoadLevel);
			xlsx.write(rowIndex, colIndex++, roadLevel);
			//车道
			QString lane = QString::fromLocal8Bit(projectInfo.strRoadNO);
			xlsx.write(rowIndex, colIndex++, lane);
			//采集日期  
			xlsx.write(rowIndex, colIndex++, projectInfo.strDate);
			//工程开始时刻 
			xlsx.write(rowIndex, colIndex++, projectInfo.strTimer);
			//检测员
			QString detectPeople = QString::fromLocal8Bit(projectInfo.strSurveyor);
			xlsx.write(rowIndex, colIndex++, detectPeople);
			//检测天气
			QString wheather = QString::fromLocal8Bit(projectInfo.strWeather);

			xlsx.write(rowIndex, colIndex++, wheather);
			//路面材质
			QString roadType = QString::fromLocal8Bit(projectInfo.getRSurfaceType().data());

			xlsx.write(rowIndex, colIndex++, roadType);
			//终点桩号

			xlsx.write(rowIndex, colIndex++, m_outExcelManage->getEndMile());
			//检测里程（km）

			xlsx.write(rowIndex, colIndex++, qAbs(m_outExcelManage->getStartMile() - m_outExcelManage->getEndMile()) * 0.001);
			QString standard = HnProjectEnums::roadTypeEnumToQString(project->getBaseStandard());

			xlsx.write(rowIndex, colIndex++, standard);

			xlsx.write(rowIndex, colIndex++, projectInfo.nDrawType);
			xlsx.write(rowIndex, colIndex++, project->getProjectType());
			xlsx.write(rowIndex, colIndex++, project->effectiveRoadWidth());
#pragma endregion

#pragma region 写入路面病害数据
			if (!xlsx.selectSheet("road_Dis"))
			{
				return;
			}
			//获取病害
			QVector<hnCommon::hnRoadDiseaseInfo> diss;

			diss = hnApp::hnDataManager::getDataManager()->getDiseaseService()->getAllRoadDiseases();
			int rowCount = 2;
			QVector<hnMile> curMiles = project->getCurrentMileVector();
			if (projectInfo.nDrawType == 0)
			{
				for (int i = 0; i < diss.size(); ++i, ++rowCount)
				{
					auto dis = diss.at(i);
					int  startTrueMile = qRound(project->enclToTrueMile(dis.dMileage));
					//开始桩号	
					xlsx.write(QString("A%1").arg(rowCount), startTrueMile);
					//车道	 
					QString RoadNum = QString::fromLocal8Bit(projectInfo.strRoadNO);
					xlsx.write(QString("B%1").arg(rowCount), RoadNum);
					//病害类型
					QString disName = QString::fromLocal8Bit(dis.strDisName);
					QStringList disSplit = disName.split('.');
					if (disSplit.size() > 1)
					{
						xlsx.write(QString("C%1").arg(rowCount), disSplit.at(0));
						//病害程度 
						xlsx.write(QString("D%1").arg(rowCount), disSplit.at(1));
					}
					else
					{
						xlsx.write(QString("C%1").arg(rowCount), disSplit.at(0));
						//病害程度 
						xlsx.write(QString("D%1").arg(rowCount), QStringLiteral("无"));
					}
					//病害框长度（m）
					xlsx.write(QString("E%1").arg(rowCount), dis.dLength);
					//病害框宽度（m）
					xlsx.write(QString("F%1").arg(rowCount), dis.dWidth);
					//病害中心位置（距路面图像右边距离）（m）
					//单位是米
					double distance = 0.0;
					if (dis.vec2dRect.size() != 0)
					{
						auto hn2drect = dis.vec2dRect.at(0);
						const double centerPixel = (hn2drect.p0.x + hn2drect.p1.x) / 2.0;
						distance = projectDistanceFromRightEdge(project, centerPixel);
					}

					xlsx.write(QString("G%1").arg(rowCount), distance);
					//病害面积(m2)
					xlsx.write(QString("H%1").arg(rowCount), dis.dArea);
					//病害计算长度（m）
					xlsx.write(QString("I%1").arg(rowCount), dis.dRealLen);
					//病害计算宽度（m）
					xlsx.write(QString("J%1").arg(rowCount), dis.dReaWidth);
					//病害深度 （mm）
					xlsx.write(QString("K%1").arg(rowCount), dis.dDepth * 1000);
					hnMile curMile;
					double disCurMile = project->enclToTrueMile(dis.dMileage);
					double mileLenght = 100000;
					//根据桩号找到匹配图片
					for (int i = 0; i < curMiles.size(); ++i)
					{

						double dCurMile = curMiles.at(i).dTrueMile;
						double curLength = qAbs(disCurMile - dCurMile);
						if (curLength < mileLenght)
						{
							mileLenght = curLength;
							curMile = curMiles.at(i);
						}
					}
					int findIndex = curMile.picturePath.lastIndexOf("/");
					QString subName = curMile.picturePath.mid(findIndex + 1);

					//路面图像名称
					xlsx.write(QString("L%1").arg(rowCount), subName);

					findIndex = curMile.picturePath.indexOf("RoadImg");
					subName = "/" + curMile.picturePath.mid(findIndex);
					//路面图像相对路径
					xlsx.write(QString("M%1").arg(rowCount), subName);
					//路面材质
					QString roadType = dis.nRSurfaceType == 0 ? QStringLiteral("沥青") :
						dis.nRSurfaceType == 1 ? QStringLiteral("水泥") : QString("");
					xlsx.write(QString("N%1").arg(rowCount), roadType);
					double lat = 0.0;
					double lon = 0.0;
					double height = 0.0;
					if (project->getProjectType() == PROJECT_23D_TYPE || project->getProjectType() == PROJECT_TYPE::PROJECT_JD_3D_TYPE
						|| project->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
					{
						double centerX = 0;
						double centerY = 0;
						double centerZ = 0;
						double mile = 0;
						if (dis.vec3dRect.size() > 0)
						{
							if (dis.nDrawType == 3)
							{
								centerX = dis.vec3dRect[0].p0.x;
								centerY = dis.vec3dRect[0].p0.y;
								centerZ = dis.vec3dRect[0].p0.z;
								mile = dis.vec3dRect[0].p0.bottomEncoderMile;
							}
							else
							{
								centerX = (dis.vec3dRect[0].p0.x + dis.vec3dRect[0].p1.x + dis.vec3dRect[0].p2.x + dis.vec3dRect[0].p3.x) / 4;
								centerY = (dis.vec3dRect[0].p0.y + dis.vec3dRect[0].p1.y + dis.vec3dRect[0].p2.y + dis.vec3dRect[0].p3.y) / 4;
								centerZ = (dis.vec3dRect[0].p0.z + dis.vec3dRect[0].p1.z + dis.vec3dRect[0].p2.z + dis.vec3dRect[0].p3.z) / 4;
								mile = (dis.vec3dRect[0].p0.bottomEncoderMile + dis.vec3dRect[0].p1.bottomEncoderMile + dis.vec3dRect[0].p2.bottomEncoderMile + dis.vec3dRect[0].p3.bottomEncoderMile) / 4;
							}
							hnCommon::hn3dPointWithMileI pt(centerX, centerY, centerZ, mile);
							hnDataManager::getDataManager()->getDiseaseLoction(pt, lat, lon, height);
						}
					}
					xlsx.write(QString("O%1").arg(rowCount), lon);
					xlsx.write(QString("P%1").arg(rowCount), lat);
					xlsx.write(QString("Q%1").arg(rowCount), height);
					//备注 
					QString mark = dis.strRemark;
					xlsx.write(QString("R%1").arg(rowCount), mark);
				}
			}
			else if (projectInfo.nDrawType == 1)
			{
				for (int i = 0; i < diss.size(); ++i, ++rowCount)
				{
					auto dis = diss.at(i);
					int  startTrueMile = qRound(project->enclToTrueMile(dis.dMileage));

					//开始桩号	

					xlsx.write(QString("A%1").arg(rowCount), startTrueMile);
					//车道	 
					QString RoadNum = QString::fromLocal8Bit(projectInfo.strRoadNO);
					xlsx.write(QString("B%1").arg(rowCount), RoadNum);
					//病害类型  
					QString disName = QString::fromLocal8Bit(dis.strDisName);
					QStringList disSplit = disName.split('.');
					if (disSplit.size() > 1)
					{
						xlsx.write(QString("C%1").arg(rowCount), disSplit.at(0));
						//病害程度  
						xlsx.write(QString("D%1").arg(rowCount), disSplit.at(1));
					}
					else
					{
						xlsx.write(QString("C%1").arg(rowCount), disSplit.at(0));
						//病害程度  
						xlsx.write(QString("D%1").arg(rowCount), QStringLiteral("无"));
					}

					//病害面积(m2) 
					xlsx.write(QString("H%1").arg(rowCount), dis.dArea);

					//具体位置_距右侧标线位置(m) 
					//算出自动化模式小方格横向的中点，然后再用道路宽度减去中点
					double distance = 0.0;
					if (dis.vec2dRect.size() != 0)
					{
						QMap<double, double> centerMap;
						for (auto hn2drect : qAsConst(dis.vec2dRect))
						{
							double rectCenter = (hn2drect.p0.x + hn2drect.p1.x) / 2.0;
							centerMap.insert(rectCenter, rectCenter);
						}
						distance = projectDistanceFromRightEdge(project, (centerMap.first() + centerMap.last()) / 2.0);
					}

					xlsx.write(QString("G%1").arg(rowCount), distance);



					hnMile curMile;
					double disCurMile = project->enclToTrueMile(dis.dMileage);
					double mileLenght = 100000;
					//根据桩号找到匹配图片
					for (int i = 0; i < curMiles.size(); ++i)
					{
						double dCurMile = curMiles.at(i).dTrueMile;
						double curLength = qAbs(disCurMile - dCurMile);
						if (curLength < mileLenght)
						{
							mileLenght = curLength;
							curMile = curMiles.at(i);
						}
					}
					//路面图像名称 
					int findIndex = curMile.picturePath.lastIndexOf("/");
					QString subName = curMile.picturePath.mid(findIndex + 1);

					//路面图像名称
					xlsx.write(QString("L%1").arg(rowCount), subName);

					findIndex = curMile.picturePath.indexOf("RoadImg");
					subName = "/" + curMile.picturePath.mid(findIndex);
					//路面图像相对路径
					xlsx.write(QString("M%1").arg(rowCount), subName);

					//路面材质 
					QString roadType = dis.nRSurfaceType == 0 ? QStringLiteral("沥青") :
						dis.nRSurfaceType == 1 ? QStringLiteral("水泥") : QString("");
					xlsx.write(QString("N%1").arg(rowCount), roadType);
					double lat = 0.0;
					double lon = 0.0;
					double height = 0.0;
					if (project->getProjectType() == PROJECT_23D_TYPE || project->getProjectType() == PROJECT_TYPE::PROJECT_JD_3D_TYPE
						|| project->getProjectType() == PROJECT_TYPE::PROJECT_XD_3D_TYPE)
					{
						if (dis.vec3dRect.size() > 0)
						{

							double centerX = (dis.vec3dRect[0].p0.x + dis.vec3dRect[0].p1.x + dis.vec3dRect[0].p2.x + dis.vec3dRect[0].p3.x) / 4;
							double centerY = (dis.vec3dRect[0].p0.y + dis.vec3dRect[0].p1.y + dis.vec3dRect[0].p2.y + dis.vec3dRect[0].p3.y) / 4;
							double centerZ = (dis.vec3dRect[0].p0.z + dis.vec3dRect[0].p1.z + dis.vec3dRect[0].p2.z + dis.vec3dRect[0].p3.z) / 4;
							double mile = (dis.vec3dRect[0].p0.bottomEncoderMile + dis.vec3dRect[0].p1.bottomEncoderMile + dis.vec3dRect[0].p2.bottomEncoderMile + dis.vec3dRect[0].p3.bottomEncoderMile) / 4;
							hnCommon::hn3dPointWithMileI pt(centerX, centerY, centerZ, mile);
							hnDataManager::getDataManager()->getDiseaseLoction(pt, lat, lon, height, project);
						}
					}
					xlsx.write(QString("O%1").arg(rowCount), lon);
					xlsx.write(QString("P%1").arg(rowCount), lat);
					xlsx.write(QString("Q%1").arg(rowCount), height);
				}
			}
#pragma endregion 
#pragma region 写入景观病害数据

			if (!xlsx.selectSheet("street_YXDis"))
			{
				return;
			}
			writeStreetDiseaseMsgToExcel(1, project, xlsx);
			if (!xlsx.selectSheet("street_LJDis"))
			{
				return;
			}
			writeStreetDiseaseMsgToExcel(2, project, xlsx);
#pragma endregion   

			QString saveExcelName = project->getAbsulotelyPath() + QStringLiteral("\\成果数据\\") + project->get2DProName() + QStringLiteral("\\%1_hnResult_23dDatas_%2m.xlsx").arg(project->get2DProName()).arg(splitValue);


			if (!xlsx.saveAs(saveExcelName))
			{
				outSucceed = false;
				QApplication::restoreOverrideCursor();
				QMessageBox::about(this, QStringLiteral("错误"), saveExcelName + "\n" + QStringLiteral("存储路径文件被打开,无法写入!"));
				return;
			}
		}
	}


	QApplication::restoreOverrideCursor();
	if (outSucceed)
	{
		QMessageBox::about(this, QStringLiteral("提示"), QStringLiteral("输出完毕!"));
	}
	//打开出表软件

}

void hnRoadDataProcess::setupWorkspaceFeedback()
{
	m_projectStatus = new QLabel(this);
	m_projectStatus->setTextFormat(Qt::PlainText);
	m_projectStatus->setMaximumWidth(460);
	m_projectStatus->setStyleSheet(QStringLiteral("padding: 4px 10px; color: #303E4B; font-family: 'Microsoft YaHei';"));
	statusBar()->addPermanentWidget(m_projectStatus);
	m_openProjectHint = new QPushButton(QStringLiteral("打开工程"), this);
	statusBar()->addPermanentWidget(m_openProjectHint);
	connect(m_openProjectHint, &QPushButton::clicked, m_openProjectAct, &QAction::trigger);
	m_road2dHint = new hnViewModeHint(m_2dPixScrollWidget);
	QLabel* performanceStatus = new QLabel(this);
	performanceStatus->setTextFormat(Qt::PlainText);
	performanceStatus->setFixedWidth(430);
	performanceStatus->setText(QStringLiteral("2D -- FPS | 3D -- FPS"));
	statusBar()->addPermanentWidget(performanceStatus);
	QTimer* performanceTimer = new QTimer(performanceStatus);
	performanceTimer->setInterval(1000);
	connect(performanceTimer, &QTimer::timeout, this, [this, performanceStatus]()
	{
		QString detail2d, detail3d;
		const QString status2d = m_2dPixScrollWidget->getPixWidget()->takeSdkPerformanceStatus(&detail2d);
		const QString status3d = m_3dPixScrollWidget->getPixWidget()->takeSdkPerformanceStatus(&detail3d);
		const QString text = QStringLiteral("2D %1 | 3D %2").arg(status2d, status3d);
		performanceStatus->setText(performanceStatus->fontMetrics().elidedText(text, Qt::ElideRight, 426));
		performanceStatus->setToolTip(QStringLiteral("二维：%1\n三维：%2\nFPS 为最近采样区间的实际重绘次数，静止时为 0。高清耗时包含排队、读取、解码及回到界面线程，不等于显示器端到端延迟；缓存命中不更新最近高清耗时。").arg(detail2d, detail3d));
	});
	performanceTimer->start();
	QTimer* timer = new QTimer(this);
	timer->setInterval(500);
	connect(timer, &QTimer::timeout, this, &hnRoadDataProcess::refreshWorkspaceFeedback);
	timer->start();
	connect(m_IrmShowWidget, &IrmActualTimeShow::requestCalculation, this, &hnRoadDataProcess::slot_calculateIrm);
	refreshWorkspaceFeedback();
}

void hnRoadDataProcess::refreshWorkspaceFeedback()
{
	const bool opened = m_projects && m_projects->isOpenProject();
	hnPro::hnProject* project = opened ? m_projects->getCurrentProject() : nullptr;
	m_openProjectHint->setVisible(!project);
	QString imageHint;
	if (project && !project->get2DProject()) imageHint = QStringLiteral("当前工程不含二维影像。");
	else if (project && project->getCurrentMileVector().isEmpty()) imageHint = QStringLiteral("暂无二维影像里程记录，请使用“检查数据”核查采集文件与映射。");
	m_road2dHint->updateMode(project != nullptr, m_2dPixScrollWidget->getPixWidget()->getMode(), imageHint);
	QString text = QStringLiteral("未打开工程 · 请先打开工程");
	if (project)
	{
		const auto settings = project->getCurProSetInfo();
		const QString direction = settings.nLineType == 1 ? QStringLiteral("上行") :
			settings.nLineType == -1 ? QStringLiteral("下行") : QStringLiteral("方向未设置");
		const bool use2d = project->getProjectType() == hnCommon::PROJECT_2D_TYPE || project->getProjectType() == hnCommon::PROJECT_23D_TYPE;
		const double dmi = use2d ? m_2dPixScrollWidget->getPixWidget()->currentBottomEncoderMile() : m_3dPixScrollWidget->getPixWidget()->currentBottomEncoderMile();
		text = QStringLiteral("工程：%1 | %2 | 视图底部 %3 | DMI %4 m").arg(project->getProjectName(), direction,
			MyCommonMethods::convertMileToString(project->enclToTrueMile(dmi)), QString::number(dmi, 'f', 1));
	}
	m_projectStatus->setToolTip(text);
	m_projectStatus->setText(m_projectStatus->fontMetrics().elidedText(text, Qt::ElideMiddle, 440));
}

void hnRoadDataProcess::finishEditing()
{
	for (auto view : { static_cast<hn2d3dPixBaseWidget*>(m_2dPixScrollWidget->getPixWidget()),
		static_cast<hn2d3dPixBaseWidget*>(m_3dPixScrollWidget->getPixWidget()) })
	{
		view->clearContinuousDiseaseDrawing();
		view->slot_cancelDrawDiseases();
		view->setMode(hnWorkMode::NO_MODE);
	}
	m_pStreetViewWidget->m_pStreetView->setMode(hnWorkMode::NO_MODE);
	if (m_pStreetViewWidget->m_pStreetViewDouble) m_pStreetViewWidget->m_pStreetViewDouble->setMode(hnWorkMode::NO_MODE);
	refreshWorkspaceFeedback();
}

void hnRoadDataProcess::restoreDefaultWorkspace()
{
	QString name = QStringLiteral("Layout.ini");
	if (m_projects && m_projects->isOpenProject())
	{
		const auto type = m_projects->getCurrentProject()->getProjectType();
		name = type == hnCommon::PROJECT_2D_TYPE ? QStringLiteral("Layout2D.ini") :
			type == hnCommon::PROJECT_23D_TYPE ? QStringLiteral("Layout23D.ini") : QStringLiteral("Layout3D.ini");
	}
	QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/") + name);
	QByteArray layout;
	if (file.open(QIODevice::ReadOnly))
	{
		QDataStream stream(&file);
		stream >> layout;
	}
	if (layout.isEmpty() || !m_DockManager->restoreState(layout))
	{
		if (m_factoryDockLayout.isEmpty() || !m_DockManager->restoreState(m_factoryDockLayout))
		{
			QMessageBox::warning(this, QStringLiteral("恢复布局失败"), QStringLiteral("标准布局无法读取或恢复，请检查软件目录中的布局文件。"));
			return;
		}
	}
	saveLayout();
	statusBar()->showMessage(QStringLiteral("已恢复默认布局"), 4000);
}

void hnRoadDataProcess::slot_exportProjectLedger()
{
    const auto projects = hnApp::hnDataManager::getDataManager()->getProjectManager()->getAllBaseProject();
    if (projects.empty())
    {
        QMessageBox::information(this, QStringLiteral("生成工程台账"), QStringLiteral("工程列表为空，请先加载工程。"));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存工程台账"), QStringLiteral("多车道统计.xlsx"), QStringLiteral("Excel 工作簿 (*.xlsx)"));
    if (path.isEmpty()) return;
    hnProjectLedgerWriter writer;
    QString error;
    if (!writer.write(projects, path, error))
    {
        QMessageBox::warning(this, QStringLiteral("生成工程台账失败"), error);
        return;
    }
    QMessageBox::information(this, QStringLiteral("生成工程台账"), QStringLiteral("已生成 %1 个工程的台账：\n%2").arg(projects.size()).arg(QDir::toNativeSeparators(path)));
}

// 自定义景观从数据库读取，输出位置由用户选择，不改动外业原文件。
void hnRoadDataProcess::slot_outputCustomStreetDiseases()
{
    auto project = m_projects ? m_projects->getCurrentProject() : nullptr;
    if (!project || !project->get2DProject()) return;
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("输出自定义景观明细"),
        m_xrSetting->OutPath + QStringLiteral("/自定义景观病害.xlsx"), QStringLiteral("Excel 工作簿 (*.xlsx)"));
    if (path.isEmpty()) return;
    hn2dDiseaseExchangeService service(project);
    const auto result = service.exportCustomStreetReport(path);
    if (!result.success)
    {
        QMessageBox::warning(this, QStringLiteral("输出失败"), result.error); return;
    }
    QMessageBox::information(this, QStringLiteral("输出完成"),
        QStringLiteral("已输出 %1 条自定义景观记录。\n%2\n%3").arg(result.streetCount).arg(path).arg(result.warnings.join(QStringLiteral("\n"))));
}
