#include "../hnQtCommon/hnWindowUiState.h"
#include "../hnQtCommon/hnProgressStyle.h"
#include "hnOutputExcelDialog.h"
#include "hnStreetDiseaseImageExporter.h"
#include "hnReportExportResultDlg.h"
#include "../hnProject/hnProjectManager.h"
#include <QButtonGroup>
#include <QMessageBox>
#include "..\hnConfigService\HnXRSettings.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QAbstractButton>
#include <QComboBox>
#include <QSignalBlocker>
#include "hnXlsxInterface.h"
#include <QStandardPaths>
#include <QDir>
#include <QFileDialog>
#include <QProgressDialog>
#include <QProgressBar>
#include <QLabel>
#include <climits>
#include <QTimer>
#include <QScrollArea>
#include <QTabBar>
#include <QLineEdit>
#include <QEventLoop>
#include <QDesktopServices>
#include "../hnQtCommon/MyCommonMethods.h" 
#include "../ActiveQt/QAxObject"
#include <QFontMetrics>
#include <QPainter>
#include <QDoubleValidator>
#include <QHeaderView>
#include <QTableWidget>
#include <QtGlobal>
#include "hnReportProjectInfo.h"
#include <QPlainTextEdit>
#include <QDialogButtonBox>
#include <QClipboard>
#include <stdexcept>

namespace
{
	void setReportComboText(QComboBox* comboBox, const QString& text)
	{
		if (!comboBox || text.trimmed().isEmpty())
		{
			return;
		}
		int index = comboBox->findText(text);
		if (index < 0)
		{
			comboBox->addItem(text);
			index = comboBox->findText(text);
		}
		comboBox->setCurrentIndex(index);
	}

	void reportCommonProjectInfoFromUi(const Ui::hnOutputExcelDialog& ui, hnReportProjectInfo::Data& data)
	{
		data.maintenanceUnit = ui.lineEdit_4->text().trimmed();
		data.laneType = ui.lineEdit_6->text().trimmed();
		data.taskYear = ui.comboBox_5->currentText().trimmed();
		data.inspectionCount = ui.comboBox_6->currentText().trimmed();
		data.regionCode = ui.lineEdit_8->text().trimmed();
	}

	QString projectDisplayName(hnPro::hnProject* project)
	{
		if (!project)
		{
			return QStringLiteral("<空工程>");
		}
		QString name = project->get2DProName();
		if (name.isEmpty())
		{
			name = project->get3DProName();
		}
		return name.isEmpty() ? QStringLiteral("<未命名工程>") : name;
	}

	QString drawTypeText(int drawType)
	{
		switch (drawType)
		{
		case 0:
			return QStringLiteral("人工模式");
		case 1:
			return QStringLiteral("自动化模式");
		case 2:
			return QStringLiteral("设计模式");
		default:
			return QStringLiteral("未知模式(%1)").arg(drawType);
		}
	}

	QString projectTypeText(PROJECT_TYPE projectType)
	{
		switch (projectType)
		{
		case PROJECT_TYPE::PROJECT_2D_TYPE:
			return QStringLiteral("二维工程");
		case PROJECT_TYPE::PROJECT_23D_TYPE:
			return QStringLiteral("二三维工程");
		case PROJECT_TYPE::PROJECT_XD_3D_TYPE:
			return QStringLiteral("三维工程");
		default:
			return QStringLiteral("未知工程类型(%1)").arg(static_cast<int>(projectType));
		}
	}
}

bool hnOutputExcelDialog::validateProjectCompatibility(const std::vector<hnPro::hnProject*>& projects, QString& errorMessage)
{
	errorMessage.clear();
	if (projects.empty() || !projects.front())
	{
		errorMessage = QStringLiteral("当前没有可用于出表的工程。");
		return false;
	}

	hnPro::hnProject* baseProject = projects.front();
	const auto baseInfo = baseProject->getCurProSetInfo();
	const PROJECT_TYPE baseProjectType = baseProject->getProjectType();
	const QString baseStandard = QString::fromLocal8Bit(baseInfo.strRoadStandard);
	const int baseDrawType = baseInfo.nDrawType;
	QStringList differences;

	for (hnPro::hnProject* project : projects)
	{
		if (!project)
		{
			differences.append(QStringLiteral("存在空工程对象"));
			continue;
		}
		const auto info = project->getCurProSetInfo();
		const QString name = projectDisplayName(project);
		const QString standard = QString::fromLocal8Bit(info.strRoadStandard);
		if (project->getProjectType() != baseProjectType)
		{
			differences.append(QStringLiteral("工程【%1】工程类型为%2，期望%3")
				.arg(name, projectTypeText(project->getProjectType()), projectTypeText(baseProjectType)));
		}
		if (standard != baseStandard)
		{
			differences.append(QStringLiteral("工程【%1】道路标准为【%2】，期望【%3】")
				.arg(name, standard, baseStandard));
		}
		if (info.nDrawType != baseDrawType)
		{
			differences.append(QStringLiteral("工程【%1】绘制方式为%2，期望%3")
				.arg(name, drawTypeText(info.nDrawType), drawTypeText(baseDrawType)));
		}
	}

	if (!differences.isEmpty())
	{
		errorMessage = QStringLiteral("同一次多工程出表要求工程类型、道路标准和绘制方式一致。\n\n%1")
			.arg(differences.join(QStringLiteral("\n")));
		return false;
	}
	return true;
}


hnOutputExcelDialog::hnOutputExcelDialog(QWidget *parent)
	: QDialog(parent), m_ledgerPlan(), m_ledgerMode(nullptr), m_ledgerPath(nullptr), m_ledgerStatus(nullptr), m_ledgerControls(nullptr), m_ledgerValid(false), m_dEMile(0), m_dSMile(0), isSingleProject(false), p_modelGroup(nullptr), p_excelLayout(nullptr)
	, m_nowDrawType( ROAD_WORK_TYPE::ROAD_WORK_LARGE_RECT)
	, m_nowStandard(HnProjectEnums::StandardParmTypeEnum::DegreeRoad2018),
	m_progressDialog(nullptr)
{
	ui.setupUi(this);

	m_xrSetting = HnXRSettings::getInstance();
	//读取配置文件
	readSetting();
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();

	auto allPorject = manager->getAllBaseProject();
	//多工程必须保证多个工程的道路类型一致
	auto defaultStarndar = HnProjectEnums::roadTypeQStringToEnum(allPorject.at(0)->getCurProSetInfo().strRoadStandard);
	QString title = QStringLiteral("出表界面_");
	QString strStandard = HnProjectEnums::roadTypeEnumToQString(defaultStarndar);
	m_nowDrawType =  (ROAD_WORK_TYPE)allPorject.at(0)->getCurProSetInfo().nDrawType;
	QString defaultDrawType = m_nowDrawType ==  ROAD_WORK_TYPE::ROAD_WORK_LARGE_RECT ? QStringLiteral("人工模式") : QStringLiteral("自动化模式");
	//设计模式出表使用人工模式出表
	if (m_nowDrawType ==2)
	{
		defaultDrawType = QStringLiteral("设计模式"); 
	}
	m_nowStandard = defaultStarndar;

	preStandard = defaultStarndar;
	m_nowProjectType = allPorject.at(0)->getProjectType();
	preNowProjectType = m_nowProjectType;
	if (m_nowProjectType == PROJECT_TYPE::PROJECT_2D_TYPE || m_nowProjectType == PROJECT_TYPE::PROJECT_23D_TYPE)
	{
		//这个地方在打开工程的时候已经运行过了 
		//保险起见 在进行一次桩号的计算
		hnApp::hnDataManager::getDataManager()->getProjectManager()->initAllProjectMileVector();
	}
	else
	{
		//TODO 单三维的桩号处理

	}
	setWindowTitle(title + strStandard + "_" + defaultDrawType);
	int projectCount = allPorject.size();
	if (projectCount == 1)
	{
		//单工程出表设置界面
		setSingleProjectFrom();
		isSingleProject = true;

	}
	else
	{
		isSingleProject = false;
		ui.tabWidget->removeTab(1);

	}

	readExcelConfigData();
	setModelChooseForm();
	setSettingFrom();
	ui.tabWidget->setCurrentIndex(0);
	//信号槽连接
	this->connectMethods();
	setupExportWorkflow();
	ui.cityLengthSpinBox->setKeyboardTracking(false);
	connect(ui.cityDistanceRadio, &QRadioButton::toggled, this, &hnOutputExcelDialog::saveCityReportOptions);
	connect(ui.cityLengthSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &hnOutputExcelDialog::saveCityReportOptions);
	connect(ui.cityCrossingCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &hnOutputExcelDialog::saveCityReportOptions);
}


void hnOutputExcelDialog::setSettingFrom()
{
	ui.groupBox_12->setVisible(true);
	ui.groupBox_12->setEnabled(true);
	ui.lineEdit_7->setValidator(new QDoubleValidator(0.01, 1000.0, 3, ui.lineEdit_7));

	hnPro::hnProjectManager* projectManager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	if (!projectManager)
	{
		return;
	}
	const auto projects = projectManager->getAllBaseProject();
	if (projects.empty())
	{
		return;
	}
	if (projects.size() > 1)
	{
		ui.groupBox_12->setTitle(QStringLiteral("工程信息（公共信息应用到当前全部工程）"));
	}

	const hnReportProjectInfo::Data data = hnReportProjectInfo::load(projects.at(0));
	if (projects.size() == 1)
	{
		ui.lineEdit_7->setText(QString::number(data.roadWidth, 'g', 12));
		const bool lineCamera = projects.at(0)->isLineCameraProject();
		ui.lineEdit_7->setReadOnly(lineCamera);
		ui.lineEdit_7->setToolTip(lineCamera
			? QStringLiteral("线阵工程道路宽度由有效区域自动计算，不允许手工修改。")
			: QString());
	}
	else
	{
		setupMultiProjectWidthTable(projects);
	}
	ui.lineEdit_4->setText(data.maintenanceUnit);
	ui.lineEdit_6->setText(data.laneType);
	setReportComboText(ui.comboBox_5, data.taskYear);
	setReportComboText(ui.comboBox_6, data.inspectionCount);
	ui.lineEdit_8->setText(data.regionCode);
}

void hnOutputExcelDialog::setupMultiProjectWidthTable(const std::vector<hnPro::hnProject*>& projects)
{
	m_reportProjects = projects;
	ui.label_3->setVisible(false);
	ui.lineEdit_7->setVisible(false);

	if (!m_projectWidthTable)
	{
		m_projectWidthTable = new QTableWidget(ui.groupBox_12);
		m_projectWidthTable->setColumnCount(5);
		m_projectWidthTable->setHorizontalHeaderLabels(QStringList()
			<< QStringLiteral("工程名称")
			<< QStringLiteral("道路标准")
			<< QStringLiteral("绘制方式")
			<< QStringLiteral("检测路面宽度(m)")
			<< QStringLiteral("宽度来源"));
		m_projectWidthTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
		m_projectWidthTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
		m_projectWidthTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
		m_projectWidthTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
		m_projectWidthTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
		m_projectWidthTable->verticalHeader()->setVisible(false);
		m_projectWidthTable->setAlternatingRowColors(true);
		m_projectWidthTable->setSelectionBehavior(QAbstractItemView::SelectRows);
		m_projectWidthTable->setMinimumHeight(150);
		m_projectWidthTable->setMaximumHeight(260);
		ui.gridLayout_3->addWidget(m_projectWidthTable, 7, 0, 1, 2);
	}

	m_projectWidthTable->setRowCount(static_cast<int>(projects.size()));
	for (int row = 0; row < static_cast<int>(projects.size()); ++row)
	{
		hnPro::hnProject* project = projects.at(row);
		const auto info = project->getCurProSetInfo();
		const hnReportProjectInfo::Data reportInfo = hnReportProjectInfo::load(project);
		QTableWidgetItem* nameItem = new QTableWidgetItem(projectDisplayName(project));
		QTableWidgetItem* standardItem = new QTableWidgetItem(QString::fromLocal8Bit(info.strRoadStandard));
		QTableWidgetItem* drawTypeItem = new QTableWidgetItem(drawTypeText(info.nDrawType));
		QTableWidgetItem* widthItem = new QTableWidgetItem(QString::number(reportInfo.roadWidth, 'g', 12));
		const bool lineCamera = project->isLineCameraProject();
		QTableWidgetItem* sourceItem = new QTableWidgetItem(lineCamera
			? QStringLiteral("线阵有效区域") : QStringLiteral("成果数据库"));
		nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
		standardItem->setFlags(standardItem->flags() & ~Qt::ItemIsEditable);
		drawTypeItem->setFlags(drawTypeItem->flags() & ~Qt::ItemIsEditable);
		sourceItem->setFlags(sourceItem->flags() & ~Qt::ItemIsEditable);
		if (lineCamera)
		{
			widthItem->setFlags(widthItem->flags() & ~Qt::ItemIsEditable);
			widthItem->setToolTip(QStringLiteral("线阵工程道路宽度由有效区域自动计算。"));
		}
		m_projectWidthTable->setItem(row, 0, nameItem);
		m_projectWidthTable->setItem(row, 1, standardItem);
		m_projectWidthTable->setItem(row, 2, drawTypeItem);
		m_projectWidthTable->setItem(row, 3, widthItem);
		m_projectWidthTable->setItem(row, 4, sourceItem);
	}
}

bool hnOutputExcelDialog::projectRoadWidthsFromUi(QMap<hnPro::hnProject*, double>& widths, int& invalidRow) const
{
	widths.clear();
	invalidRow = -1;
	if (!m_projectWidthTable || m_projectWidthTable->rowCount() != static_cast<int>(m_reportProjects.size()))
	{
		return false;
	}
	for (int row = 0; row < m_projectWidthTable->rowCount(); ++row)
	{
		QTableWidgetItem* widthItem = m_projectWidthTable->item(row, 3);
		bool widthOk = false;
		const double width = widthItem ? widthItem->text().trimmed().toDouble(&widthOk) : 0.0;
		if (!widthOk || !qIsFinite(width) || width <= 0.0)
		{
			invalidRow = row;
			return false;
		}
		widths.insert(m_reportProjects.at(row), width);
	}
	return true;
}



void hnOutputExcelDialog::setSingleProjectFrom()
{
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto allPorject = manager->getAllBaseProject();
	auto project = allPorject.at(0);
	QVector<hnMile> miles;
	miles = project->getCurrentMileVector();


	if (allPorject.size() > 0)
	{
		m_currentPorject = allPorject[0];
	}
	m_dSMile = m_currentPorject->getCurProSetInfo().dBegMile;
	m_dEMile = m_currentPorject->getCurProSetInfo().dEndMile;

	
	if (m_currentPorject->getCurProSetInfo().dUserBegMile >= 0 && m_currentPorject->getCurProSetInfo().dUserEndMile >= 0)
	{
		m_dSMile = m_currentPorject->getCurProSetInfo().dUserBegMile;
		m_dEMile = m_currentPorject->getCurProSetInfo().dUserEndMile;
		if  (m_currentPorject->getCurProSetInfo().nLineType==-1)
		{
			double temp = 0;
			if (m_dSMile< m_dEMile)
			{
				temp = m_dSMile;
				m_dSMile = m_dEMile;
				m_dEMile = temp;

			}
		} 
	}
	ui.lineEdit_3->setText(QString::number(m_dSMile, 'f', 2));
	ui.lineEdit_5->setText(QString::number(m_dEMile, 'f', 2));

	//添加打标区间表格 
	QStringList lis;
	lis << QStringLiteral("起点桩号") << QStringLiteral("终点桩号") << QStringLiteral("道路标准");
	ui.tableWidget->setColumnCount(3);
	ui.tableWidget->setRowCount(0);
	ui.tableWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	ui.tableWidget->setHorizontalHeaderLabels(lis);
	ui.tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

	//获得标准切换 
	QVector<hnMile> datas;
	if (m_nowProjectType == PROJECT_TYPE::PROJECT_2D_TYPE || m_nowProjectType == PROJECT_TYPE::PROJECT_23D_TYPE)
	{
		datas = m_currentPorject->getCurrentMileVector();
	}
	QVector<QString> result;
	hnMile oriType;
	if (datas.size() > 1)
		oriType = datas[0];
	for (int i = 1; i < datas.size() - 1; ++i)
	{
		if (datas[i].roadStandard != oriType.roadStandard)
		{
			//道路标准切换了 
			QString standStr = HnProjectEnums::roadTypeEnumToQString(oriType.roadStandard);
			QString sMile = QString::number(oriType.dTrueMile);
			QString eMile = QString::number(datas[i - 1].dTrueMile);
			oriType = datas[i];
			QString temp = sMile + "," + eMile + "," + standStr;
			result.push_back(temp);
		}
		if (i == datas.size() - 2)
		{
			//到了最后一个 
			QString standStr = HnProjectEnums::roadTypeEnumToQString(oriType.roadStandard);
			QString sMile = QString::number(oriType.dTrueMile, 'f', 2);
			QString eMile = QString::number(m_currentPorject->getCurProSetInfo().dEndMile, 'f', 2);
			QString temp = sMile + "," + eMile + "," + standStr;
			result.push_back(temp);
		}
	}

	for (int i = 0; i < result.size(); ++i)
	{
		QStringList row;
		QStringList msgs = result.at(i).split(",");

		row << msgs[0];
		row << msgs[1];
		row << msgs[2];
		int rowIndex = ui.tableWidget->rowCount();
		ui.tableWidget->insertRow(rowIndex);
		ui.tableWidget->setItem(rowIndex, 0, new QTableWidgetItem(row[0]));
		ui.tableWidget->setItem(rowIndex, 1, new  QTableWidgetItem(row[1]));
		ui.tableWidget->setItem(rowIndex, 2, new  QTableWidgetItem(row[2]));
	}
	connect(ui.tableWidget, &QTableWidget::cellDoubleClicked, this, [&](int row, int coloum) {
		//获取用户的数据
		QTableWidgetItem * item1 = ui.tableWidget->item(row, 0);
		QTableWidgetItem * item2 = ui.tableWidget->item(row, 1);
		QTableWidgetItem * item3 = ui.tableWidget->item(row, 2);
		double sMile = item1->text().toDouble();
		double eMile = item2->text().toDouble();
		QString standard = item3->text();
		changeSingleMileAndStandard(sMile, eMile, HnProjectEnums::roadTypeQStringToEnum(standard));
		QString title = QStringLiteral("出表界面_");
		QString defaultDrawType = m_nowDrawType == 0 ? QStringLiteral("人工模式") : QStringLiteral("自动化模式");

		setWindowTitle(title + standard + "_" + defaultDrawType);
	}
	);
}

void hnOutputExcelDialog::setModelChooseForm()
{
	int radioIndex = 0;
	QWidget * widget = new QWidget(ui.scrollArea);

	p_modelGroup = new QButtonGroup(widget);
	p_modelGroup->setExclusive(false);
	ui.scrollArea->setWidget(widget);
	QGridLayout * layout = new QGridLayout(widget);
	layout->setSpacing(5);
	widget->setLayout(layout);
	 

	//配置模表选择框
	for (auto it = m_ExcelSelectConfig.categories.begin() ; it!= m_ExcelSelectConfig.categories.end(); ++it)
	{
		HnProjectEnums::StandardParmTypeEnum  typeF = it.key();
		RoadCategory innerMap = it.value();
		if (typeF == m_nowStandard)
		{
			for (auto iit = innerMap.reportGroups.begin(); iit != innerMap.reportGroups.end(); ++iit)
			{
				if (iit.value().isEmpty()) continue;
				QString modelKey = iit.key();
				addRadioButtonToModelGroup(radioIndex, modelKey, widget, p_modelGroup, layout);
				for (ReportItem excelName : iit.value())
				{

				}
			}
		}
	} 
	if (!p_modelGroup->buttons().isEmpty())
	{
		QRadioButton* btn1 = qobject_cast<QRadioButton*>(p_modelGroup->buttons().first());
		btn1->setChecked(true);
		onModelClicked(btn1);
	}
	else
	{
		// 配置缺失时保留窗口，但禁止空报表列表继续导出。
		ui.okButton->setEnabled(false);
	}
	const bool cpmsStreetAvailable = m_nowStandard == HnProjectEnums::DegreeRoad2018
		|| m_nowStandard == HnProjectEnums::RuralRoadlowLevel;
	ui.checkBox_4->setEnabled(cpmsStreetAvailable);
	ui.checkBox_6->setEnabled(cpmsStreetAvailable);
	if (!cpmsStreetAvailable)
	{
		ui.checkBox_4->setChecked(false);
		ui.checkBox_6->setChecked(false);
	}
	// 逐条明细使用成果库，不依赖当前规范的景观分段模板。
	ui.checkBox_3->setVisible(cpmsStreetAvailable);
	ui.checkBox_4->setVisible(cpmsStreetAvailable);
	ui.checkBox_5->setVisible(cpmsStreetAvailable);
	ui.checkBox_6->setVisible(cpmsStreetAvailable);
	for (int i = 0; i < hnStreetDiseaseImageExporter::DetailReportKey; i++)
	{
		QLayoutItem* item = ui.street_gridLayout->itemAtPosition(i, 1);
		if (item && item->widget())
		{
			item->widget()->setVisible(cpmsStreetAvailable);
		}
	}
	// connect(btnGroup, SIGNAL(buttonClicked(int)), this, SLOT(onModelClicked(int)));
	connect(p_modelGroup, SIGNAL(buttonClicked(QAbstractButton *)), this, SLOT(onModelClicked(QAbstractButton *)));
	p_modelGroup->setExclusive(true);
	ui.scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	ui.scrollArea->setWidgetResizable(true);
	ui.scrollArea->setWidget(widget);
}

void hnOutputExcelDialog::addRadioButtonToModelGroup(int& index, const QString& text, QWidget* widget, QButtonGroup*btnGroup, QGridLayout*layout)
{
	QRadioButton * radioButton = new  QRadioButton(text, widget);

	btnGroup->addButton(radioButton, index);
	radioButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	layout->addWidget(radioButton, index / 3, index % 3);
	index++;
}

void hnOutputExcelDialog::getUserSelectExcelName(QGridLayout* grid, QMap<int, QVector<double>>& selectMessage)
{
	selectMessage.clear();
	//遍历gridLayout获得用户选中的表格 和 分段
	for (int i = 0; i < grid->rowCount(); ++i)
	{
		//获取第一列单选框
		QLayoutItem* item = grid->itemAtPosition(i, 0);
		if (!item)
		{
			continue;
		}
		QCheckBox* cheBt = qobject_cast<QCheckBox*>(item->widget());
		if (cheBt && cheBt->isChecked() && cheBt->isEnabled() && !cheBt->isHidden())
		{

			//如果被选中 获取第二列中的Combox内容
			// 明细不需要间距，计为一项；其余报表仍读取原分段参数。
			if (cheBt == ui.streetDiseaseDetail)
			{
				selectMessage.insert(hnStreetDiseaseImageExporter::DetailReportKey, QVector<double>(1, 0.0));
				continue;
			}
			QLayoutItem* interval = grid->itemAtPosition(i, 1);
			QComboBox* comBt = nullptr;
			if (interval)
			{
				comBt = qobject_cast<QComboBox*>(interval->widget());
			}
			if (comBt)
			{
				QString currentText = comBt->currentText();
				QStringList split = currentText.split(QStringLiteral(","));
				QVector<double> splits;
				for each (QString str in split)
				{
					splits.push_back(str.toDouble());
				}
				selectMessage.insert(i, splits);
			}
		}
	}
}
void hnOutputExcelDialog::onTableChange(int index)
{
	if (ui.tabWidget->widget(index) == ui.tab_3 && m_nowStandard != preStandard)
	{
		setModelChooseForm();
	}
}

void hnOutputExcelDialog::onModelClicked(QAbstractButton * radBtn)
{
	if (!radBtn) return;
	m_ItemWidgetMap.clear();
	QRadioButton* btn = qobject_cast<QRadioButton*> (radBtn);
	if (!btn) return;
	QString text = btn->text();
	QList<ReportItem>& items = m_ExcelSelectConfig.categories[m_nowStandard].reportGroups[text];
	m_ItemWidgetMap.clear();
	
	QWidget* widget = new QWidget(this);
	ui.scrollArea_2->setWidget(widget);
	p_excelLayout = new QGridLayout(widget);
	p_excelLayout->setSpacing(5);
	widget->setLayout(p_excelLayout);
	int rowIndex = 0;
	for (ReportItem& item : items)
	{
		QCheckBox* checkBtn = new QCheckBox(item.displayName, widget);
		if (!item.isShow)
		{
			item.isChecked = false;
			checkBtn->setEnabled(false);
		}
		checkBtn->setChecked(item.isChecked);
	
		p_excelLayout->addWidget(checkBtn, rowIndex, 0);

		QComboBox* comBox = new QComboBox(widget);
		for (QString segment : item.segments)
		{
			comBox->addItem(segment);
		}
		comBox->setCurrentIndex(item.selectSegmentIndex);
		p_excelLayout->addWidget(comBox, rowIndex, 1);

		m_ItemWidgetMap[&item] = qMakePair(checkBtn, comBox);
		
		rowIndex++;
	}
 
	ui.scrollArea_2->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	ui.scrollArea_2->setWidgetResizable(true);
	ui.scrollArea_2->setWidget(widget);
	refreshCityReportOptions();
	refreshLedgerOptions();

}

void hnOutputExcelDialog::refreshCityReportOptions()
{
	const bool city = m_nowStandard == HnProjectEnums::CityRoad;
	const bool distance = city && m_xrSetting->PartType == 1;
	const int length = m_xrSetting->PartType_Dmi_Len > 0 ? m_xrSetting->PartType_Dmi_Len : 200;
	// 初始化及保存失败回退时不触发再次写入。
	const QSignalBlocker modeBlock(ui.cityDistanceRadio);
	const QSignalBlocker lengthBlock(ui.cityLengthSpinBox);
	const QSignalBlocker crossingBlock(ui.cityCrossingCombo);
	ui.cityReportGroup->setVisible(city);
	ui.cityDistanceRadio->setChecked(m_xrSetting->PartType == 1);
	ui.cityStakeRadio->setChecked(m_xrSetting->PartType != 1);
	ui.cityLengthSpinBox->setValue(length);
	ui.cityLengthSpinBox->setEnabled(distance);
	ui.cityLengthLabel->setEnabled(distance);
	ui.cityCrossingCombo->setEnabled(distance);
	ui.cityCrossingLabel->setEnabled(distance);
	ui.cityCrossingCombo->setCurrentIndex(m_xrSetting->roadCrossingShow ? 0 : 1);
	for (auto it = m_ItemWidgetMap.begin(); it != m_ItemWidgetMap.end(); ++it)
	{
		ReportItem* item = it.key();
		QComboBox* combo = it.value().second;
		if (combo->isEnabled() && combo->currentIndex() >= 0)
		{
			item->selectSegmentIndex = combo->currentIndex();
		}
		combo->clear();
		if (distance)
		{
			combo->addItem(QString::number(length));
			combo->setToolTip(QStringLiteral("分段长度来自本出表窗口的高级设置；路口、材质及末段规则可能产生短段。"));
		}
		else
		{
			for (const QString& segment : item->segments)
			{
				combo->addItem(segment);
			}
			combo->setCurrentIndex(item->selectSegmentIndex);
			combo->setToolTip(QString());
		}
		combo->setEnabled(!distance);
	}
}

void hnOutputExcelDialog::saveCityReportOptions()
{
	if (m_nowStandard != HnProjectEnums::CityRoad)
	{
		return;
	}
	const bool saved = m_xrSetting->saveCityReportSettings(
		ui.cityDistanceRadio->isChecked() ? 1 : 0,
		ui.cityLengthSpinBox->value(), ui.cityCrossingCombo->currentIndex() == 0);
	refreshCityReportOptions();
	if (!saved)
	{
		QMessageBox::warning(this, QStringLiteral("保存失败"),
			QStringLiteral("城镇道路分段设置未保存，已恢复原设置。请检查配置文件的写入权限和磁盘空间。"));
	}
}

void hnOutputExcelDialog::onOkButton()
{
    // 先完成台账、工程匹配及所选报表预检，再进入原有保存和导出流程。
    if (m_ledgerMode && m_ledgerMode->isChecked()) setSetting();
    if (m_ledgerMode && m_ledgerMode->isChecked() && !validateLedger(true))
    {
        showLedgerPreview();
        return;
    }
	m_xrSetting->ExcelErrorMessageList.clear();
	setSetting();
	// 单独导出景观明细不依赖路面宽度和标准模板，不写入工程报表参数。
	QMap<int, QVector<double>> StreetSelectMsg;
	getUserSelectExcelName(ui.street_gridLayout, StreetSelectMsg);
	bool bDetailOnly = StreetSelectMsg.size() == 1 && StreetSelectMsg.contains(hnStreetDiseaseImageExporter::DetailReportKey);
	for (auto it = m_ItemWidgetMap.constBegin(); bDetailOnly && it != m_ItemWidgetMap.constEnd(); it++)
	{
		if (it.key()->isShow && it.value().first->isChecked())
		{
			bDetailOnly = false;
		}
	}
	hnReportProjectInfo::Data commonReportProjectInfo;
	reportCommonProjectInfoFromUi(ui, commonReportProjectInfo);
	QMap<hnPro::hnProject*, double> projectWidths;
	int invalidWidthRow = -1;
	if (!bDetailOnly && isSingleProject)
	{
		bool widthOk = false;
		const double width = ui.lineEdit_7->text().trimmed().toDouble(&widthOk);
		if (!widthOk || !qIsFinite(width) || width <= 0.0)
		{
			QMessageBox::critical(this, QStringLiteral("参数错误"), QStringLiteral("检测路面宽度必须是大于 0 的有效数字。"));
			ui.lineEdit_7->setFocus();
			ui.lineEdit_7->selectAll();
			return;
		}
		projectWidths.insert(m_currentPorject, width);
	}
	else if (!bDetailOnly && !projectRoadWidthsFromUi(projectWidths, invalidWidthRow))
	{
		QMessageBox::critical(this, QStringLiteral("参数错误"),
			invalidWidthRow >= 0
			? QStringLiteral("工程【%1】的检测路面宽度必须是大于 0 的有效数字。")
				.arg(m_projectWidthTable->item(invalidWidthRow, 0)->text())
			: QStringLiteral("无法读取多工程检测路面宽度。"));
		if (invalidWidthRow >= 0)
		{
			m_projectWidthTable->setCurrentCell(invalidWidthRow, 3);
			m_projectWidthTable->scrollToItem(m_projectWidthTable->item(invalidWidthRow, 3));
			m_projectWidthTable->editItem(m_projectWidthTable->item(invalidWidthRow, 3));
		}
		return;
	}
	//弹出对话框 让用户设置输出位置
	QString projectPath = m_outputDirectory->text().trimmed();
	if (projectPath.isEmpty() || !QDir::isAbsolutePath(projectPath) || !QDir(projectPath).exists())
	{
		QMessageBox::warning(this, QStringLiteral("输出目录无效"), QStringLiteral("请选择已存在的绝对路径作为输出目录。"));
		m_outputDirectory->setFocus();
		return;
	}
	m_xrSetting->OutPath = projectPath;
	m_xrSetting->writeData();
	//出表
	//获得用户选中的节点
	QString selectModelTxt = "";
	saveConfig();
	for (auto btn : p_modelGroup->buttons())
	{
		QRadioButton* raBt = qobject_cast<QRadioButton*>(btn);
		if (raBt->isChecked())
		{
			selectModelTxt = raBt->text();
		}
	}
	if ((!bDetailOnly && selectModelTxt.isEmpty()) || m_UserSelectCount <= 0)
	{
		QMessageBox::warning(this, QStringLiteral("请选择报表"), QStringLiteral("请先选择报表模板，并至少勾选一项报表。"));
		ui.tabWidget->setCurrentWidget(ui.tab_3);
		return;
	}   
	 
	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto allProject = manager->getAllBaseProject(); 
	for (auto project : allProject)
	{
		if (bDetailOnly)
		{
			break;
		}
		hnReportProjectInfo::Data projectReportInfo = commonReportProjectInfo;
		projectReportInfo.roadWidth = project->isLineCameraProject()
			? project->effectiveRoadWidth()
			: projectWidths.value(project, 0.0);
		QString saveError;
		if (!hnReportProjectInfo::save(project, projectReportInfo, &saveError))
		{
			QMessageBox::critical(this, QStringLiteral("保存失败"),
				QStringLiteral("无法把工程信息写入成果数据库：\n%1\n\n原因：%2")
				.arg(QDir::toNativeSeparators(project->getDbResultFilePath()),
					saveError.isEmpty() ? QStringLiteral("未知错误") : saveError));
			return;
		}
	}
	 
	int count = allProject.size();
#pragma region 设置进度条
	
	if (!m_progressDialog)
	{
		m_progressDialog = new QProgressDialog(this);
		QLabel* taskLabel = new QLabel(m_progressDialog);
		taskLabel->setTextFormat(Qt::PlainText);
		taskLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
		taskLabel->setWordWrap(true);
		taskLabel->setFixedHeight(80);
		taskLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		m_progressDialog->setLabel(taskLabel);
	}
	// 先在隐藏状态完成初始化，避免 setValue 触发提前显示和中途换肤。
	m_progressDialog->hide();
	m_progressDialog->setMinimumDuration(INT_MAX);
	m_progressDialog->reset();
	m_progressDialog->setWindowTitle(QStringLiteral("导出报表"));
	m_progressDialog->setWindowModality(Qt::ApplicationModal);
	m_progressDialog->setFixedSize(QSize(660, 180));
	m_progressDialog->setAutoClose(false);
	m_progressDialog->setAutoReset(false);
	m_progressDialog->setCancelButton(nullptr);
	m_progressValue = 0;
	const int totalTaskCount = m_UserSelectCount * count;
	m_progressDialog->setRange(0, totalTaskCount);
	m_progressDialog->setLabelText(QStringLiteral("正在准备导出任务...\n正在整理工程和报表清单，请稍候。"));
	if (QProgressBar* progressBar = m_progressDialog->findChild<QProgressBar*>())
	{
		progressBar->setFormat(QStringLiteral("总体进度  %p%    %v / %m 项"));
		progressBar->setTextVisible(true);
	}
	m_progressDialog->ensurePolished();
	m_progressDialog->setValue(0);
	m_progressDialog->show();
	QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

	for (int i = 0; i < count; ++i)
	{
		m_currentPorject = allProject.at(i);
		//进度条设置
	//	m_progressDialog->reset();
		QString projectName ="";
		if (m_nowProjectType == PROJECT_TYPE::PROJECT_23D_TYPE || m_nowProjectType == PROJECT_TYPE::PROJECT_2D_TYPE)
		{
			projectName = m_currentPorject->get2DProName();
		}
		else
		{
			projectName = m_currentPorject->get3DProName();
		} 
		 
		const QString projectProgressText = QStringLiteral("工程 %1 / %2：%3")
			.arg(i + 1).arg(count).arg(projectName);
		m_progressDialog->setProperty("projectProgressText", projectProgressText);
		m_progressDialog->setLabelText(projectProgressText + QStringLiteral("\n正在准备报表..."));
		QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
		
#pragma endregion

#pragma region 设置出表桩号，创建出表文件夹

		if (isSingleProject)
		{

			m_startMile = m_dSMile;
			m_endMile = m_dEMile;
			m_standard = m_nowStandard;
		}
		else
		{
			m_startMile = m_currentPorject->getCurProSetInfo().dBegMile;
			m_endMile = m_currentPorject->getCurProSetInfo().dEndMile;
			m_standard = m_nowStandard;
			if (m_currentPorject->getCurProSetInfo().dUserBegMile >= 0 &&
				m_currentPorject->getCurProSetInfo().dUserEndMile >= 0)
			{
				m_startMile = m_currentPorject->getCurProSetInfo().dUserBegMile;
				m_endMile = m_currentPorject->getCurProSetInfo().dUserEndMile;
			}
		}
		QString saveExcelDir;
		if (m_ledgerMode && m_ledgerMode->isChecked())
			m_ledgerPlan.directedBounds(m_currentPorject, m_startMile, m_endMile);
		if (saveExcelDir.isEmpty())
		{
			if (m_nowProjectType == PROJECT_TYPE::PROJECT_23D_TYPE || m_nowProjectType == PROJECT_TYPE::PROJECT_2D_TYPE)
			{
				saveExcelDir = m_xrSetting->OutPath + "//" + m_currentPorject->get2DProName() +
					"(" + MyCommonMethods::convertMileToString(m_startMile) + "~" + MyCommonMethods::convertMileToString(m_endMile) + ")" + "//";
			}
			else
			{
				saveExcelDir = m_xrSetting->OutPath + "//" + m_currentPorject->get3DProName() + "//";
			}
			QDir dir(saveExcelDir);
			if (!dir.exists())
			{
				dir.mkdir(saveExcelDir);
			}
		}
#pragma endregion 

        try
        {
            if (!bDetailOnly)
            {
                startOutExcelManager(saveExcelDir, selectModelTxt, m_currentPorject, m_progressValue, m_progressDialog);
            }
            // 景观报表复用同一项目范围、进度和异常结果。
            startOutExcelManager_Street(saveExcelDir, selectModelTxt, allProject, StreetSelectMsg, m_progressValue, m_progressDialog);
        }
        catch (const std::exception& error)
        {
            m_progressDialog->hide();
            // 导出中断也直接显示完整异常，保留复制和打开目录操作。
            QStringList qstrDetails = QStringList() << QString::fromLocal8Bit(error.what());
            hnReportExportResultDlg result(m_xrSetting->OutPath, qstrDetails, true, this);
            result.exec();
            return;
        }






		if (!bDetailOnly && !m_ledgerMode->isChecked() && m_xrSetting->outMarkInfoFile)
		{
		  auto marks = 	m_currentPorject->getCurrentMarkVector();
			QString markFilePath = m_currentPorject->get2DProject()->getFullRoadTypeMarkFilePath();
			QFile markFile(markFilePath);
			if (markFile.exists())
			{ 
				QString newFilePath = saveExcelDir + "\\RoadTypeInfo.txt";
				QFile fileTemp1(newFilePath);
				if (!fileTemp1.exists())
				{
					markFile.copy(newFilePath);
				}
			}
		}
	
		saveExcelDir = QString();

	}
	if(m_progressDialog)
	{
		m_progressDialog->setValue(m_progressDialog->maximum());
		m_progressDialog->setLabelText(QStringLiteral("所有工程已处理完成\n正在整理导出结果..."));
		QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
		m_progressDialog->hide();
	}

	m_xrSetting->outExcel = true;
	const QStringList exportErrors = m_xrSetting->ExcelErrorMessageList;
	// 有数据提示时默认展开明细；完全成功仍使用简短确认。
	if (!exportErrors.isEmpty())
	{
		hnReportExportResultDlg result(m_xrSetting->OutPath, exportErrors, false, this);
		result.exec();
		return;
	}
	QMessageBox resultBox(this);
	resultBox.setWindowTitle(QStringLiteral("报表导出完成"));
	resultBox.setIcon(QMessageBox::Information);
	resultBox.setText(QStringLiteral("所有报表任务已处理完成。"));
	resultBox.setInformativeText(QStringLiteral("输出目录：%1").arg(QDir::toNativeSeparators(m_xrSetting->OutPath)));
	QPushButton* openFolderButton = resultBox.addButton(QStringLiteral("打开输出目录"), QMessageBox::ActionRole);
	resultBox.addButton(QStringLiteral("关闭"), QMessageBox::AcceptRole);
	resultBox.exec();
	if (resultBox.clickedButton() == openFolderButton)
	{
		QDesktopServices::openUrl(QUrl::fromLocalFile(m_xrSetting->OutPath));
	}

}

void hnOutputExcelDialog::saveConfig()
{
	//遍历所有保存的映射关系
	m_UserSelectCount = 0;
	QMap<ReportItem*, QPair<QCheckBox*, QComboBox*>>::iterator it;
	for (it = m_ItemWidgetMap.begin(); it!= m_ItemWidgetMap.end();++it)
	{
		ReportItem * item = it.key();
		QCheckBox* checkBox = it.value().first;
		QComboBox* comBox = it.value().second;

		//更新选中情况
		item->isChecked = checkBox->isChecked();
	
		//获取选中的Segment值
		if (!(m_nowStandard == HnProjectEnums::CityRoad && m_xrSetting->PartType == 1))
		{
			item->selectSegmentIndex = comBox->currentIndex();
		}
		if (item->isChecked&& item->isShow)
		{ 
		
			QStringList splits = item->segments.at(item->selectSegmentIndex).split(','); 
			m_UserSelectCount += (m_ledgerMode->isChecked() || (m_nowStandard == HnProjectEnums::CityRoad && m_xrSetting->PartType == 1)) ? 1 : splits.size();
		}
	}
	QMap<int, QVector<double>>StreetSelectMsg;
	getUserSelectExcelName(ui.street_gridLayout, StreetSelectMsg);
 
	// 台账保留明细，旧分段景观报表仍不参与台账出表。
	for (auto item : StreetSelectMsg)
	{
		m_UserSelectCount += item.size();
	}
	 
	if (m_ExcelSelectConfig.saveToFile(m_configPath))
	{

	}
}

void hnOutputExcelDialog::readSetting()
{
	if (m_xrSetting->czDisOutSelectExcel == 0)
	{
		ui.radioButton->setChecked(true);
	}
	else if (m_xrSetting->czDisOutSelectExcel == 1)
	{
		ui.radioButton_2->setChecked(true);
	}
	else if (m_xrSetting->czDisOutSelectExcel == 2)
	{
		ui.radioButton_3->setChecked(true);
	}

	if (m_xrSetting->roadDisDegreeExcel == 0)
	{
		ui.radioButton_4->setChecked(true);
	}
	else
	{
		ui.radioButton_5->setChecked(true);
	}

	if (m_xrSetting->roadSnKcShowExcel == 0)
	{
		ui.radioButton_6->setChecked(true);
	}
	else
	{
		ui.radioButton_7->setChecked(true);
	}

	if (m_xrSetting->RQIJudgeType == 0 )
	{
		ui.average_iri_check_btn->setChecked(true);
	}
	else if (m_xrSetting->RQIJudgeType == 1)
	{
		ui.max_iri_check_btn->setChecked(true);
	}
	else
	{
		
	}
	if (m_xrSetting->outExcelNeedSort)
	{
		ui.radioButton_sort_true->setChecked(true);
	}
	else
	{
		ui.radioButton_sort_false->setChecked(true);

	}

	if (m_xrSetting->outMarkInfoFile)
	{
		ui.radioButton_sort_true_2->setChecked(true);
	}
	else
	{
		ui.radioButton_sort_false_2->setChecked(true);
	}

	 
	if (m_xrSetting->outSpeedAndMarkExcel)
	{
		ui.checkBox_2->setChecked(true);
	}
	else
	{
		ui.checkBox_2->setChecked(false);
	}

	if (m_xrSetting->roadSnKcShowExcel == 0)
	{
		ui.radioButton_6->setChecked(true);
	}
	else
	{
		ui.radioButton_7->setChecked(true);
	}

	if (m_xrSetting->outMileWithMark == true)
	{
		ui.radioButton_outMileWithMark->setChecked(true);
	}
	else
	{
		ui.radioButton_outMileRemoveMark->setChecked(true);
	}

	if (m_xrSetting->rutOutMode==0)
	{
		ui.radioButton_rutMode0->setChecked(true);
	}
	else if (m_xrSetting->rutOutMode ==1)
	{
		ui.radioButton_rutMode1->setChecked(true);
	}
	else if (m_xrSetting->rutOutMode == 2)
	{
		ui.radioButton_rutMode2->setChecked(true);
	}

	if (m_xrSetting->outRoadUnitMark == true)
	{
		ui.radioButton_13->setChecked(true);
	}
	else
	{
		ui.radioButton_14->setChecked(true);
	}
	if (m_xrSetting->outExcelFormatDmi )
	{
		ui.radioButton_15->setChecked(true);
	}

	else
	{
		ui.radioButton_16->setChecked(true);
	}

	if (m_xrSetting->diseaseExcelOutPicture)
	{
		ui.radioButton_17->setChecked(true);

	}
	else
	{
		ui.radioButton_18->setChecked(true);

	}
	if (m_xrSetting->diseaseExcelOutLocation)
	{
		ui.radioButton_19->setChecked(true);
	}
	else
	{
		ui.radioButton_20->setChecked(true);
	}


	ui.lineEdit_15->setText(QString::number(m_xrSetting->sheetRoundingOffNum));
	ui.lineEdit_16->setText(QString::number(m_xrSetting->sheetRoundingOffNum_Dr));
}

void hnOutputExcelDialog::setSetting()
{
	if (ui.radioButton_rutMode0->isChecked())
	{
		m_xrSetting->rutOutMode = 0; 
	}
	else if(ui.radioButton_rutMode1->isChecked())
	{
		m_xrSetting->rutOutMode = 1;
	}
	else
	{
		m_xrSetting->rutOutMode = 2;
	}

	if (ui.radioButton->isChecked())
	{
		m_xrSetting->czDisOutSelectExcel = 0;
	}
	else if (ui.radioButton_2->isChecked())
	{
		m_xrSetting->czDisOutSelectExcel = 1;
	}
	else if (ui.radioButton_3->isChecked())
	{
		m_xrSetting->czDisOutSelectExcel = 2;
	}
	if (ui.radioButton_4->isChecked())
	{
		m_xrSetting->roadDisDegreeExcel = 0;

	}
	else if (ui.radioButton_5->isChecked())
	{
		m_xrSetting->roadDisDegreeExcel = 1;
	}
	if (ui.radioButton_6->isChecked())
	{
		m_xrSetting->roadSnKcShowExcel = 0;
	}
	else
	{
		m_xrSetting->roadSnKcShowExcel = 1;
	}

	if (ui.checkBox_2->isChecked())
	{
		m_xrSetting->outSpeedAndMarkExcel = true;
	}
	else
	{
		m_xrSetting->outSpeedAndMarkExcel = false;
	}
	// 原禁用选项固定按框面积计算，移除控件后保持此行为。
	m_xrSetting->BrokenPlatetype = 0;
	if (ui.radioButton_outMileWithMark->isChecked())
	{
		m_xrSetting->outMileWithMark = true;
	}
	else
	{
		m_xrSetting->outMileWithMark = false;
	}
	if (ui.radioButton_13->isChecked())
	{
		m_xrSetting->outRoadUnitMark = true;
	}
	else
	{
		m_xrSetting->outRoadUnitMark = false;
	}

	
	if (ui.radioButton_17->isChecked())
	{
		m_xrSetting->diseaseExcelOutPicture = true;
	}
	else
	{
		m_xrSetting->diseaseExcelOutPicture = false;

	}
	if (ui.radioButton_19->isChecked())
	{
		m_xrSetting->diseaseExcelOutLocation = true;
	}
	else
	{
		m_xrSetting->diseaseExcelOutLocation = false;

	}

	if (ui.radioButton_15->isChecked())
	{
		m_xrSetting->outExcelFormatDmi = true;
	}
	else
	{
		m_xrSetting->outExcelFormatDmi = false;
	}

	if (ui.average_iri_check_btn->isChecked())
	{
		m_xrSetting->RQIJudgeType= 0;
	}
	else if (ui.max_iri_check_btn->isChecked())
	{
		m_xrSetting->RQIJudgeType = 1;

	}
	else
	{
		m_xrSetting->RQIJudgeType = 1;
	}
	if (ui.radioButton_sort_true->isChecked())
	{
		m_xrSetting->outExcelNeedSort = true;
	}
	else
	{
		m_xrSetting->outExcelNeedSort = false;

	}

	if (ui.radioButton_sort_true_2->isChecked())
	{
		m_xrSetting->outMarkInfoFile = true;
	}
	else
	{
		m_xrSetting->outMarkInfoFile = false;
	}
	m_xrSetting->sheetRoundingOffNum = ui.lineEdit_15->text().toInt();
	m_xrSetting->sheetRoundingOffNum_Dr = ui.lineEdit_16->text().toInt();


	m_xrSetting->writeData();
}

void hnOutputExcelDialog::onCannelButton()
{
	hide();
}

void hnOutputExcelDialog::onSelectAllExcel(bool value)
{
	if (value == true)
	{
		for (int row = 0; row < p_excelLayout->rowCount(); ++row)
		{
			for (int col = 0; col < p_excelLayout->columnCount(); ++col)
			{
				QWidget *  nowWidget = p_excelLayout->itemAtPosition(row, col)->widget();
				QCheckBox *box = qobject_cast<QCheckBox*>(nowWidget);
				if (box)
				{
					box->setChecked(true);
				}
			}
		}
	}
	else
	{
		for (int row = 0; row < p_excelLayout->rowCount(); ++row)
		{
			for (int col = 0; col < p_excelLayout->columnCount(); ++col)
			{
				QWidget *  nowWidget = p_excelLayout->itemAtPosition(row, col)->widget();
				QCheckBox *box = qobject_cast<QCheckBox*>(nowWidget);
				if (box)
				{
					box->setChecked(false);
				}
			}
		}

	}
}

void hnOutputExcelDialog::onReturnMile()
{

	hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	auto allPorject = manager->getAllBaseProject();
	auto project = allPorject.at(0);
	QVector<hnMile> miles = project->getCurrentMileVector();
	if (miles.size() > 1)
	{
		//m_dSMile = miles.at(0).dTrueMile;
		//m_dEMile = miles.last().dTrueMile;
		hnPro::hnProjectManager* manager = hnApp::hnDataManager::getDataManager()->getProjectManager();
		auto allProject = manager->getAllBaseProject();
		if (allProject.size() > 0)
		{
			m_currentPorject = allProject[0];
		}
		double sTempMile = 0;
		double eTempMile = 0;
		sTempMile = m_currentPorject->getCurProSetInfo().dBegMile;
		eTempMile = m_currentPorject->getCurProSetInfo().dEndMile;
		if (m_currentPorject->getCurProSetInfo().dUserBegMile >= 0 && m_currentPorject->getCurProSetInfo().dUserEndMile >= 0)
		{
			sTempMile = m_currentPorject->getCurProSetInfo().dUserBegMile;
			eTempMile = m_currentPorject->getCurProSetInfo().dUserEndMile;
		}
		changeSingleMileAndStandard(sTempMile, eTempMile, m_nowStandard);

	}
}

void hnOutputExcelDialog::onReturnMileOk()
{
	double sMile = m_currentPorject->getCurProSetInfo().dBegMile;
	double eMile = m_currentPorject->getCurProSetInfo().dEndMile;

	double userSmile = ui.lineEdit->text().toDouble();
	double uesrEmile = ui.lineEdit_2->text().toDouble();
	if (m_currentPorject->getCurProSetInfo().nLineType == 1)
	{
		if (userSmile >= sMile &&  uesrEmile <= eMile)
		{
			double temp = 0;
			if (userSmile > uesrEmile)
			{
				temp = userSmile;
				userSmile = uesrEmile;
				uesrEmile = temp;
			}
			ui.lineEdit_3->setText(ui.lineEdit->text());
			ui.lineEdit_5->setText(ui.lineEdit_2->text());
			m_dSMile = ui.lineEdit_3->text().toDouble();
			m_dEMile = ui.lineEdit_5->text().toDouble(); 

		}
		else
		{
			QMessageBox::critical(this, QStringLiteral("错误"), QStringLiteral("所设置的桩号超出范围!"), QMessageBox::StandardButton::Ok);
			onReturnMile();
		}
	}
	else
	{
		if (userSmile <= sMile &&  uesrEmile >= eMile)
		{
			double temp = 0;
			if (userSmile < uesrEmile)
			{
				temp = userSmile;
				userSmile = uesrEmile;
				uesrEmile = temp;
			}
			ui.lineEdit_3->setText(ui.lineEdit->text());
			ui.lineEdit_5->setText(ui.lineEdit_2->text());
			m_dSMile = ui.lineEdit_3->text().toDouble();
			m_dEMile = ui.lineEdit_5->text().toDouble();
	 
		}
		else
		{
			QMessageBox::critical(this, QStringLiteral("错误"), QStringLiteral("所设置的桩号超出范围!"), QMessageBox::StandardButton::Ok);
			onReturnMile();
		}
	}


}

void hnOutputExcelDialog::connectMethods()
{

	connect(ui.tabWidget, &QTabWidget::currentChanged, this, &hnOutputExcelDialog::onTableChange);
	connect(ui.okButton, &QPushButton::clicked, this, &hnOutputExcelDialog::onOkButton);
	connect(ui.cannelBtn, &QPushButton::clicked, this, &hnOutputExcelDialog::onCannelButton);
	connect(ui.radioButton_8, &QRadioButton::clicked, this, &hnOutputExcelDialog::onSelectAllExcel);
	connect(ui.pushButton, &QRadioButton::clicked, this, &hnOutputExcelDialog::onReturnMile);
	connect(ui.pushButton_2, &QRadioButton::clicked, this, &hnOutputExcelDialog::onReturnMileOk);

}

bool hnOutputExcelDialog::changeSingleMileAndStandard(double sMile, double eMile, HnProjectEnums::StandardParmTypeEnum type)
{
	ui.lineEdit->setText(QString::number(sMile, 'f', 2));
	ui.lineEdit_2->setText(QString::number(eMile, 'f', 2));
	ui.lineEdit_3->setText(ui.lineEdit->text());
	ui.lineEdit_5->setText(ui.lineEdit_2->text());
	m_dSMile = sMile;
	m_dEMile = eMile;
	m_nowStandard = type;
	return true;
}

void hnOutputExcelDialog::readExcelConfigData()
{

	QMap<QString, QMap<QString, QStringList>> allDatas;

	/*m_configPath = QCoreApplication::applicationDirPath() + "\\config\\OutDataSmallSetting.json";

	if (m_nowDrawType == 1 || m_nowDrawType == 0)
	{
		m_configPath = QCoreApplication::applicationDirPath() + "\\config\\OutDataSmallSetting.json";

	}*/

	  if (m_nowDrawType == 0)
	{

		m_configPath = QCoreApplication::applicationDirPath() + "\\config\\OutDataSetting.json";
	}
	else if (m_nowDrawType==1)
	{
		m_configPath = QCoreApplication::applicationDirPath() + "\\config\\OutDataSmallSetting.json";

	} 
	else if (m_nowDrawType == 2)
	{
		m_configPath = QCoreApplication::applicationDirPath() + "\\config\\OutDataDesignSetting.json";
	}
	m_ExcelSelectConfig = AppConfig::loadFromFile(m_configPath,m_nowDrawType);
	if ((m_nowDrawType == hnCommon::ROAD_WORK_LARGE_RECT
		|| m_nowDrawType == hnCommon::ROAD_WORK_SMALL_RECT || m_nowDrawType == hnCommon::DESIGN)
		&& m_ExcelSelectConfig.categories.contains(HnProjectEnums::RuralRoadlowLevel))
	{
		QList<ReportItem>& items = m_ExcelSelectConfig.categories[HnProjectEnums::RuralRoadlowLevel]
			.reportGroups[QStringLiteral("单项指标出表")];
		const QStringList names = QStringList()
			<< QStringLiteral("（5211）路面破损评定汇总表")
			<< QStringLiteral("（5211）路面平整度评定汇总表")
			<< QStringLiteral("（5211）路面病害面积统计表")
			<< QStringLiteral("（5211）技术状况评定汇总表")
			<< QStringLiteral("（5211）技术状况评定明细表");
		for (const QString& name : names)
		{
			if (m_nowDrawType == hnCommon::ROAD_WORK_SMALL_RECT
				&& name != QStringLiteral("（5211）路面病害面积统计表")) continue;
			bool exists = false;
			for (const ReportItem& current : items)
				if (current.displayName == name) exists = true;
			if (exists) continue;
			ReportItem item;
			item.index = items.size();
			item.displayName = name;
			item.roadModelName = name;
			item.modelName = name + QStringLiteral(".xlsx");
			item.modelPath = QString();
			item.isShow = true;
			item.isChecked = false;
			item.segments = name.contains(QStringLiteral("汇总"))
				? (QList<QString>() << QStringLiteral("1000"))
				: (QList<QString>() << QStringLiteral("10") << QStringLiteral("100") << QStringLiteral("1000"));
			item.selectSegmentIndex = name.contains(QStringLiteral("汇总")) ? 0 : 1;
			items.append(item);
		}
	}
    // 内置 CPMS 模板随资源发布，升级后开放旧配置中禁用的对应报表。
    for (auto category = m_ExcelSelectConfig.categories.begin(); category != m_ExcelSelectConfig.categories.end(); ++category)
    {
        if (category.key() != HnProjectEnums::DegreeRoad2018 && category.key() != HnProjectEnums::RuralRoadlowLevel) continue;
        for (auto group = category.value().reportGroups.begin(); group != category.value().reportGroups.end(); ++group)
        {
            for (ReportItem& item : group.value())
            {
                if (!item.displayName.startsWith(QStringLiteral("CPMS"))) continue;
                item.isShow = true;
                if (!item.displayName.contains(QStringLiteral("路面")))
                {
                    item.segments = QList<QString>() << QStringLiteral("100");
                    item.selectSegmentIndex = 0;
                }
            }
        }
    }

}

void hnOutputExcelDialog::startOutExcelManager(const QString& excelDir, const QString&selectModelTxt, hnPro::hnProject*curProject,
	int & progressValue,
	QProgressDialog* process)
{
    hnOutExcelManage exportManager(m_ledgerMode->isChecked() ? &m_ledgerPlan : nullptr);
		QMap<ReportItem*, QPair<QCheckBox*, QComboBox*>>::iterator it;
		for (it = m_ItemWidgetMap.begin(); it != m_ItemWidgetMap.end(); ++it)
		{
			ReportItem* reportItem = it.key();  
		 
			exportManager.OutExcelManager
			(
				excelDir,
				selectModelTxt,
				m_nowStandard,
				m_nowDrawType,
				reportItem,
				curProject , 
				m_startMile, m_endMile, 
				progressValue, process);
		}
	
}

void hnOutputExcelDialog::startOutExcelManager_Street(const QString& excelDir,
	const QString&selectModelTxt, 
	std::vector<hnPro::hnProject*>& allProject,
	const QMap<int, QVector<double>>&streetSelect,
	int & progressValue,
	QProgressDialog* process)
{
	// 旧分段报表在台账模式下已禁用，明细按台账各段的并集导出。
    const hnLedgerReportPlan* ledger = nullptr;
    if (m_ledgerMode->isChecked())
    {
        ledger = &m_ledgerPlan;
    }
    hnOutExcelManage exportManager(ledger);
	for (auto it = streetSelect.begin(); it != streetSelect.end(); ++it)
	{
		int key = it.key();
		QVector<double> value = it.value();
		exportManager.OutExcelManager_Street(
			excelDir,key,
			value,
			m_nowStandard,
			m_nowDrawType,
			m_currentPorject,
			m_startMile,
			m_endMile
			,progressValue, process
		
		);
	}
}

// 保留原有字段绑定，以报表选择为入口，输出位置与任务摘要始终可见。
void hnOutputExcelDialog::setupExportWorkflow()
{
	setStyleSheet(hnProgressStyle::taskDialogStyleSheet());
	setMinimumSize(760, 540);
	resize(940, 740);
	// 参数按三列排列，较小窗口主要纵向滚动，避免四列挤压文字。
	ui.gridLayout_2->removeWidget(ui.cityReportGroup);
	QList<QLayoutItem*> options;
	while (ui.gridLayout_2->count()) options.append(ui.gridLayout_2->takeAt(0));
	QWidget* advancedPage = new QWidget(this);
	QVBoxLayout* advancedLayout = new QVBoxLayout(advancedPage);
	advancedLayout->addWidget(ui.cityReportGroup);
	ui.cityReportGroup->setVisible(m_nowStandard == HnProjectEnums::CityRoad);
	QGridLayout* advancedGrid = new QGridLayout;
	advancedLayout->addLayout(advancedGrid);
	advancedLayout->addStretch();
	const QList<QWidget*> advancedOptions = {ui.groupBox_17, ui.groupBox_18, ui.groupBox_19, ui.groupBox_20, ui.groupBox_21, ui.groupBox_22};
	int basicIndex = 0;
	int advancedIndex = 0;
	for (auto item : options)
	{
		if (advancedOptions.contains(item->widget()))
		{
			item->widget()->setParent(advancedPage);
			advancedGrid->addItem(item, advancedIndex / 2, advancedIndex % 2);
			++advancedIndex;
		}
		else
		{
			ui.gridLayout_2->addItem(item, basicIndex / 3, basicIndex % 3);
			++basicIndex;
		}
	}
	QScrollArea* advancedScroll = new QScrollArea(ui.tabWidget);
	advancedScroll->setWidgetResizable(true);
	advancedScroll->setWidget(advancedPage);
	ui.tabWidget->addTab(advancedScroll, QStringLiteral("高级设置"));
	ui.tabWidget->setTabText(ui.tabWidget->indexOf(ui.tab_3), QStringLiteral("报表选择"));
	ui.okButton->setText(QStringLiteral("开始导出"));
	ui.cannelBtn->setText(QStringLiteral("关闭"));
	ui.okButton->setDefault(true);
	ui.tabWidget->removeTab(ui.tabWidget->indexOf(ui.tab));
	ui.tabWidget->setTabText(ui.tabWidget->indexOf(ui.tab_1), QStringLiteral("参数与工程信息"));
	if (isSingleProject) ui.tabWidget->setTabText(ui.tabWidget->indexOf(ui.tab_2), QStringLiteral("范围与标准"));
	ui.tabWidget->tabBar()->moveTab(ui.tabWidget->indexOf(ui.tab_3), 0);
	const int settingsIndex = ui.tabWidget->indexOf(ui.tab_1);
	ui.tabWidget->removeTab(settingsIndex);
	QScrollArea* settings = new QScrollArea(ui.tabWidget);
	settings->setWidgetResizable(true);
	settings->setFrameShape(QFrame::NoFrame);
	settings->setWidget(ui.tab_1);
	ui.tabWidget->insertTab(settingsIndex, settings, QStringLiteral("参数与工程信息"));
	ui.tabWidget->setCurrentWidget(ui.tab_3);

	QWidget* footer = new QWidget(this);
	QVBoxLayout* layout = new QVBoxLayout(footer);
	layout->setContentsMargins(0, 8, 0, 8);
	setupLedgerControls(layout);
	m_exportSummary = new QLabel(footer);
	m_exportSummary->setWordWrap(true);
	m_exportSummary->setTextFormat(Qt::PlainText);
	layout->addWidget(m_exportSummary);
	QHBoxLayout* pathLayout = new QHBoxLayout;
	pathLayout->addWidget(new QLabel(QStringLiteral("输出目录"), footer));
	m_outputDirectory = new QLineEdit(m_xrSetting->OutPath, footer);
	m_outputDirectory->setPlaceholderText(QStringLiteral("请选择报表输出文件夹"));
	pathLayout->addWidget(m_outputDirectory, 1);
	QPushButton* browse = new QPushButton(QStringLiteral("浏览…"), footer);
	pathLayout->addWidget(browse);
	layout->addLayout(pathLayout);
	ui.gridLayout_4->removeItem(ui.horizontalLayout);
	ui.gridLayout_4->addWidget(footer, 1, 0);
	ui.gridLayout_4->addLayout(ui.horizontalLayout, 2, 0);
	ui.gridLayout_4->setRowStretch(0, 1);
	connect(browse, &QPushButton::clicked, this, &hnOutputExcelDialog::chooseOutputDirectory);
	QTimer* summaryTimer = new QTimer(this);
	summaryTimer->setInterval(500);
	connect(summaryTimer, &QTimer::timeout, this, &hnOutputExcelDialog::updateExportSummary);
	summaryTimer->start();
	new hnWindowUiState(this, QStringLiteral("ReportExport"));
	updateExportSummary();
}

void hnOutputExcelDialog::chooseOutputDirectory()
{
	const QString path = QFileDialog::getExistingDirectory(this, QStringLiteral("选择报表输出目录"), m_outputDirectory->text());
	if (!path.isEmpty()) m_outputDirectory->setText(QDir::toNativeSeparators(path));
}

void hnOutputExcelDialog::updateExportSummary()
{
	if (!m_exportSummary) return;
	refreshLedgerOptions();
	int selected = 0;
	for (auto it = m_ItemWidgetMap.constBegin(); it != m_ItemWidgetMap.constEnd(); ++it)
	{
		if (it.key()->isShow && it.value().first->isChecked()) ++selected;
	}
	QMap<int, QVector<double>> street;
	getUserSelectExcelName(ui.street_gridLayout, street);
	selected += street.size();
	// 关闭工程后管理器可能已释放，摘要刷新按无工程处理。
	const auto projectManager = hnApp::hnDataManager::getDataManager()->getProjectManager();
	const int projects = projectManager ? static_cast<int>(projectManager->getAllBaseProject().size()) : 0;
	ui.okButton->setEnabled(selected > 0 && projects > 0);
	m_exportSummary->setText(QStringLiteral("导出范围：%1 个工程  |  已选报表：%2 类  |  %3")
		.arg(projects).arg(selected).arg(windowTitle()));
}


void hnOutputExcelDialog::setupLedgerControls(QVBoxLayout* layout)
{
    // 主窗口仅保留入口和摘要，详细台账及问题在预览窗口展示。
    m_ledgerMode = new QCheckBox(QStringLiteral("按台账分段（每行一个统计段）"), this);
    layout->addWidget(m_ledgerMode);
    m_ledgerControls = new QWidget(this);
    QVBoxLayout* ledgerLayout = new QVBoxLayout(m_ledgerControls);
    ledgerLayout->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout* fileLayout = new QHBoxLayout;
    m_ledgerPath = new QLineEdit(m_ledgerControls);
    m_ledgerPath->setReadOnly(true);
    m_ledgerPath->setPlaceholderText(QStringLiteral("选择标准 .xlsx 台账，软件直接读取，无需转换数据库"));
    fileLayout->addWidget(m_ledgerPath, 1);
    QPushButton* choose = new QPushButton(QStringLiteral("选择台账"), m_ledgerControls);
    QPushButton* reload = new QPushButton(QStringLiteral("重新读取"), m_ledgerControls);
    QPushButton* sample = new QPushButton(QStringLiteral("下载模板"), m_ledgerControls);
    fileLayout->addWidget(choose);
    fileLayout->addWidget(reload);
    fileLayout->addWidget(sample);
    ledgerLayout->addLayout(fileLayout);
    QHBoxLayout* statusLayout = new QHBoxLayout;
    m_ledgerStatus = new QLabel(QStringLiteral("请先选择台账文件。"), m_ledgerControls);
    m_ledgerStatus->setTextFormat(Qt::PlainText);
    m_ledgerStatus->setWordWrap(true);
    statusLayout->addWidget(m_ledgerStatus, 1);
    QPushButton* preview = new QPushButton(QStringLiteral("查看分段及问题"), m_ledgerControls);
    statusLayout->addWidget(preview);
    ledgerLayout->addLayout(statusLayout);
    layout->addWidget(m_ledgerControls);
    connect(m_ledgerMode, &QCheckBox::toggled, this, &hnOutputExcelDialog::changeLedgerMode);
    connect(choose, &QPushButton::clicked, this, &hnOutputExcelDialog::chooseLedger);
    connect(reload, &QPushButton::clicked, this, &hnOutputExcelDialog::reloadLedger);
    connect(sample, &QPushButton::clicked, this, &hnOutputExcelDialog::saveLedgerTemplate);
    connect(preview, &QPushButton::clicked, this, &hnOutputExcelDialog::showLedgerPreview);
    changeLedgerMode();
}

void hnOutputExcelDialog::changeLedgerMode()
{
    m_ledgerControls->setVisible(m_ledgerMode->isChecked());
    refreshCityReportOptions();
    refreshLedgerOptions();
}

void hnOutputExcelDialog::refreshLedgerOptions()
{
    if (!m_ledgerMode) return;
    bool ledger = m_ledgerMode->isChecked();
    hnOutExcelManage capability;
    QString group;
    if (p_modelGroup && p_modelGroup->checkedButton()) group = p_modelGroup->checkedButton()->text();
    for (auto item = m_ItemWidgetMap.begin(); item != m_ItemWidgetMap.end(); item++)
    {
		const bool projectTypeSupported = capability.supportsProjectType(
			*item.key(), m_nowStandard, group, m_nowProjectType);
		bool supported = (!ledger && !(m_nowDrawType == hnCommon::ROAD_WORK_SMALL_RECT
			&& item.key()->displayName.startsWith(QStringLiteral("（5211）"))))
			|| (ledger && capability.supportsLedger(*item.key(), m_nowStandard, group));
		supported = supported && projectTypeSupported;
        item.value().first->setEnabled(item.key()->isShow && supported);
        item.value().first->setToolTip(!projectTypeSupported
			? QStringLiteral("路面几何状况检测数据统计表仅允许二三维工程导出。")
			: supported ? QString() : capability.ledgerUnsupportedReason());
        if (!supported) item.value().first->setChecked(false);
        bool cityDistance = m_nowStandard == HnProjectEnums::CityRoad && m_xrSetting->PartType == 1;
        item.value().second->setEnabled(projectTypeSupported && !ledger && !cityDistance);
        item.value().second->setToolTip(ledger ? QStringLiteral("分段由台账起终点决定，固定间距不生效。") : QString());
    }
    // 台账保留景观逐条明细，不混用原景观分段报表或用户截取范围。
    for (int i = 0; i < ui.street_gridLayout->count(); i++)
    {
        QWidget* widget = ui.street_gridLayout->itemAt(i)->widget();
        if (widget)
        {
            widget->setEnabled(!ledger);
        }
    }
    // 单三维工程没有二维景观影像；标准范围和台账范围均可导出明细。
    bool bHas2d = m_nowProjectType == PROJECT_TYPE::PROJECT_23D_TYPE || m_nowProjectType == PROJECT_TYPE::PROJECT_2D_TYPE;
    ui.streetDiseaseDetail->setEnabled(bHas2d);
    ui.groupBox_11->setVisible(bHas2d);
    ui.cityReportGroup->setEnabled(!ledger);
    ui.tab_2->setEnabled(!ledger);
    ui.okButton->setEnabled(!ledger || m_ledgerValid);
}

void hnOutputExcelDialog::chooseLedger()
{
    QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择报表分段台账"), m_ledgerPath->text(), QStringLiteral("Excel 台账 (*.xlsx)"));
    if (path.isEmpty()) return;
    m_ledgerPath->setText(QDir::toNativeSeparators(path));
    reloadLedger();
}

void hnOutputExcelDialog::reloadLedger()
{
    if (m_ledgerPath->text().isEmpty()) return;
    m_ledgerPlan.read(m_ledgerPath->text());
    validateLedger(false);
    showLedgerPreview();
}

bool hnOutputExcelDialog::validateLedger(bool preflight)
{
    std::vector<hnPro::hnProject*> projects = hnApp::hnDataManager::getDataManager()->getProjectManager()->getAllBaseProject();
    m_ledgerValid = m_ledgerPlan.validate(projects);
    if (m_ledgerValid && preflight)
    {
        // 所选报表先运行计算及填表检查，saveExcel 的预检模式不会写文件。
        QString group;
        if (p_modelGroup->checkedButton()) group = p_modelGroup->checkedButton()->text();
        hnOutExcelManage preflightManager(&m_ledgerPlan, true);
        m_xrSetting->ExcelErrorMessageList.clear();
        try
        {
            for (hnPro::hnProject* project : projects)
            {
                for (auto item = m_ItemWidgetMap.begin(); item != m_ItemWidgetMap.end(); item++)
                {
                    if (!item.value().first->isChecked() || !item.value().first->isEnabled()) continue;
                    ReportItem report = *item.key();
                    report.isChecked = true;
                    preflightManager.OutExcelManager(QString(), group, m_nowStandard, m_nowDrawType, &report, project);
                }
            }
        }
        catch (const std::exception& error)
        {
            m_ledgerValid = false;
            m_ledgerStatus->setText(QStringLiteral("所选报表预检失败：%1").arg(QString::fromLocal8Bit(error.what())));
            // 数据修复或改选报表后，允许重新点击导出触发预检。
            ui.okButton->setEnabled(true);
            QMessageBox::warning(this, QStringLiteral("台账报表预检未通过"), m_ledgerStatus->text());
            m_ledgerValid = true;
            return false;
        }
    }
    if (m_ledgerValid)
        m_ledgerStatus->setText(QStringLiteral("检查通过：%1 个工程、%2 个台账段。宽度仅展示；最终导出前检查所选指标数据。").arg(projects.size()).arg(m_ledgerPlan.rows().size()));
    else
        m_ledgerStatus->setText(QStringLiteral("检查未通过：%1 项问题，禁止导出。%2").arg(m_ledgerPlan.errors().size()).arg(m_ledgerPlan.errors().value(0)));
    refreshLedgerOptions();
    return m_ledgerValid;
}

void hnOutputExcelDialog::saveLedgerTemplate()
{
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存台账模板"), QStringLiteral("报表分段台账.xlsx"), QStringLiteral("Excel 文件 (*.xlsx)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QStringLiteral(".xlsx"), Qt::CaseInsensitive)) path += QStringLiteral(".xlsx");
    if (!hnLedgerTable().writeTemplate(path)) QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法保存模板，请检查文件是否被占用及目录是否可写。"));
}

void hnOutputExcelDialog::showLedgerPreview()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("台账分段预览与问题"));
    dialog.resize(1150, 650);
    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    QLabel* summary = new QLabel(m_ledgerStatus->text(), &dialog);
    summary->setTextFormat(Qt::PlainText);
    summary->setWordWrap(true);
    layout->addWidget(summary);
    QTableWidget* table = new QTableWidget(m_ledgerPlan.rows().size(), 10, &dialog);
    table->setHorizontalHeaderLabels(QStringList() << QStringLiteral("Excel 行") << QStringLiteral("道路编号")
        << QStringLiteral("上下行") << QStringLiteral("起点（米）") << QStringLiteral("终点（米）")
        << QStringLiteral("材质") << QStringLiteral("等级") << QStringLiteral("展示宽度") << QStringLiteral("单元/备注") << QStringLiteral("检查结果"));
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    QStringList surfaces = QStringList() << QStringLiteral("沥青") << QStringLiteral("水泥") << QStringLiteral("砂石");
    for (int i = 0; i < m_ledgerPlan.rows().size(); i++)
    {
        const hnLedgerRow& row = m_ledgerPlan.rows()[i];
        QStringList values = QStringList() << QString::number(row.sourceRow) << row.roadCode
            << (row.direction == 1 ? QStringLiteral("上行") : QStringLiteral("下行"))
            << QString::number(row.start, 'g', 12) << QString::number(row.end, 'g', 12) << surfaces[row.surface]
            << row.grade << row.displayWidth << row.unit + QStringLiteral(" ") + row.remark << m_ledgerPlan.statusFor(row.sourceRow);
        for (int col = 0; col < values.size(); col++) table->setItem(i, col, new QTableWidgetItem(values[col]));
    }
    table->resizeColumnsToContents();
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table, 1);
    QPlainTextEdit* problems = new QPlainTextEdit(&dialog);
    problems->setReadOnly(true);
    problems->setPlainText(m_ledgerPlan.errors().join(QStringLiteral("\n")));
    problems->setVisible(!m_ledgerPlan.errors().isEmpty());
    problems->setMaximumHeight(160);
    layout->addWidget(problems);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}
