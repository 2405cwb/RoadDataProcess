#pragma once
#include <QString>
#include "hnLedgerReportPlan.h"
#include <QVector>
#include "..\hnProject\hnProject.h"
#include "..\hnProject\hn2DProject.h"
#include "..\ReportConfig.h"
#include <QProgressDialog>
#include "xlsxdocument.h" 
#include "hnOutExcelMileManage.h"
#include "..\hnConfigService\HnXRSettings.h"
#include<QSharedPointer>

#include "..\hnQtCommon\EquipmentList.h" 
QXLSX_USE_NAMESPACE
//报表管理类
using namespace hnPro;
class HnXRSettings;
class hnOutExcelManage {

public:

	hnOutExcelManage(const hnLedgerReportPlan* ledger = nullptr, bool validateOnly = false);
    bool supportsProjectType(const ReportItem& item, HnProjectEnums::StandardParmTypeEnum standard,
        const QString& group, PROJECT_TYPE projectType) const;
    bool supportsLedger(const ReportItem& item, HnProjectEnums::StandardParmTypeEnum standard, const QString& group) const;
    QString ledgerUnsupportedReason() const;
	void OutExcelManager(const QString&excelDir, const QString&selectModelTxt,
		HnProjectEnums::StandardParmTypeEnum standard,
		hnCommon::ROAD_WORK_TYPE DrawType,
		ReportItem*reportItem,
		hnPro::hnProject*curProject,
		double sMile = 0,
		double eMile = 0,
		int& progressValue = progressDefault,
		QProgressDialog* process = nullptr
	);



	void OutExcelManager_Street(
		const QString& excelDir,
		int key,
		const QVector<double>& splits,
		HnProjectEnums::StandardParmTypeEnum standard,
		hnCommon::ROAD_WORK_TYPE DrawType,
		hnPro::hnProject*curProject,
		double sMile = 0,
		double eMile = 0
		, int& progressValue = progressDefault,
		QProgressDialog* process = nullptr
	);

public:


	//等级公路2018出表 人工模式
	void outBigRectExcel2018(const QString& saveExcelDir, const QString&selectModelTxt, int key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

	//等级公路2018出表 自动化模式
	void outExcelSmallRectDegreeRoad2018(const QString& saveExcelDir, const QString&selectModelTxt, int   key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);


	//等级公路2018出表 设计模式
	void outDesignExcel2018(const QString& saveExcelDir, const QString&selectModelTxt, int  key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

	//城镇道路出表 人工模式
	void outExcelCityRoad(const QString& saveExcelDir, const QString&selectModelTxt, int key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

	//城镇道路出表 自动化模式
	void outExcelSmallRectCityRoad(const QString& saveExcelDir, const QString& selectModelTxt, int key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);


	//城镇道路出表 设计模式 
	void outExcelDesignCityRoad(const QString& saveExcelDir, const QString&selectModelTxt, int  key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

	//  低等级农村公路出表 人工模式
	void outBigRectExcelRuralRoadlowLevelRoad(const QString& saveExcelDir, const QString&selectModelTxt, int  key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

	//低等级农村公路出表 自动化模式
	void ouSmallRectlRuralRoadlowLevelRoad(const QString& saveExcelDir, const QString&selectModelTxt, int  key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

private:
	// 按农村路单项表编号写表，分段长度和起止桩号单位为米；绘制模式决定模板目录。
	void outRuralRoadSingleReport(const QString& saveExcelDir, const QString& selectModelTxt, int key, double xlslen,
		hnPro::hnProject* curProject, double sMile, double eMile, hnCommon::ROAD_WORK_TYPE drawType);
	bool exportCPMSStreet(const QString& directory, int category, hnPro::hnProject* project);
	bool exportRural5211(const QString& directory, int kind, double interval, hnPro::hnProject* project);
	//初始化分段区间
	bool initSegmentInterval(hnPro::hnProject * project,
		const double lenth, const MyQtCommon::MyEquipment& equip, double sMile = 0, double eMile = 0);

	//输出工程信息到表格中  sheet页的名字必须叫 ：工程信息 模板中也要有工程信息的模板，否则写入失败
	bool exportProjectInfoSheet(Document &xlsx, hnPro::hnProject*curProject);

	//路面平整度评价等级记录表  贵州乾通
	bool exportIRIexcel_GZQT(const QString& saveExcelDir,const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//路面综合评价等级记录表
	bool exportLMZHexcel(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);
	bool exportLMZHexcel_GZQT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//车辙深度评价登记记录表  RUT
	bool exportCZSDPJDJJLB(const QString& saveExcelDir,  const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);
	bool exportCZSDPJDJJLB_GZQT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//路面磨耗评价等级记录表   
	// 按起止桩号和分段长度（米）读取 MTD 并输出路面磨耗 PWI 表。
	void outPwiReport(const QString& saveExcelDir, const QString& modelBasePath, double xlslen,
		hnPro::hnProject* curProject, double sMile, double eMile);
	bool exportLMMHPJDJB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//路面平整度评价等级记录表 
	bool exportIRIexcel(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);


	//  pci 路面破损评价等级记录表
	bool exportLMPSexcel(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);
	//  pci 路面破损评价等级记录表
	bool exportLMPSexcel_City(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);


	//路面磨耗评价等级记录表   
	bool exportLMMHPJDJB_GZQT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//人工模式路面病害面积统计表
	QVector<hnCommon::hnRoadDiseaseInfo> areaReportDiseases(hnPro::hnProject* project);
	bool exportLMBHMJTJB_RECT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//输出3d人工模式路面病害面积统计表
	bool export3DLMBHMJTJB_RECT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject, double sMile, double eMile);

	//自动化模式路面病害面积统计表
	bool exportLMBHMJTJB_Smart(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//输出病害列表sheet页面
	void  exportDiseaseAreaSheet(Document& xlsx, const QVector<hnCommon::hnRoadDiseaseInfo> diss, hnPro::hnProject*curProject);

	//输出gps数据
	bool exportGPSExcel(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//贵州乾通定制
	bool exportLMBHMJTJB_Smart_GZQT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//输出3d自动化模式路面病害面积统计表
	bool export3DLMBHMJTJB_Smart(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject, double sMile, double eMile);


	//路面跳车评价等级记录表  PWI
	bool exportLMTCPJDJJLB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, const MyQtCommon::MyEquipment& equip, hnPro::hnProject*curProject);

	bool exportLMTCPJDJJLB_GZQT(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, const MyQtCommon::MyEquipment& equip, hnPro::hnProject*curProject);

	//CPMS路面病害调查表
	bool exportCPMS_LMBHDCB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	////路面构造深度评价等级记录表  
	bool exportLMGZSDPJDJJLB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);
	bool exportLMGZSDPJDJJLB_City(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//路面构造深度MPD评价等级记录表
	bool exportGZSD_MPD_PJDJJLB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//路面几何状况检测数据统计表
	bool exportLMJHZKJCSJTJB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//技术状况评定明细表
	bool exportJSZKPDMXB(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);


	//沿线设置损坏汇总表
	bool exportStreetSumExcel(const QString& saveExcelDir, const QString& modelBasePath, int type, double xlslen, hnPro::hnProject*curProject);



	//设计模式 水泥路面段落统计表
	bool exporDesignSnDiseaseSum(const QString& saveExcelDir, const QString& modelBasePath, double xlslen, hnPro::hnProject*curProject);

	//跳车：路面跳车统计表
	bool exportTC_LMTCTJB(Document &xlsx, hnPro::hnProject*curProject);

	//跳车：路面跳车纵断面高差统计表  10m表格
	bool exportTC_LMTCZDMGCTJB(Document &xlsx, hnPro::hnProject*curProject);

	// 贵州乾通 输出工程信息到表格中 
	bool exportProjectInfoSheet_GZQT(Document &xlsx, hnPro::hnProject*curProject);

	bool  WritePrj2CPMSXls(Document&xlsx, QString sheetName, hnPro::hnProject*curProject);

	// 填写《xx病害统计表》sheet页，sheet页的名字必须是《xx病害统计表》,传入的Document也必须有相应的模板，否则写入失败。
	bool writeDiseasesStatisticsSheet(Document &xlsx, int roadType, const QVector<hnCommon::hnRoadDiseaseInfo>& diss, HnProjectEnums::StandardParmTypeEnum type, hnPro::hnProject*curProject);

	// 填写《xx病害汇总表》sheet
	bool writeDiseasesSumSheet(Document &xlsx, int roadType, QVector<hnOutExcelMile> & excelMiles, HnProjectEnums::StandardParmTypeEnum type, hnPro::hnProject*curProject);


	// 填写《沥青病害统计表》sheet页，sheet页的名字必须是《沥青病害统计表》,传入的Document也必须有相应的模板，否则写入失败。 
	bool writeAsphaltDiseasesStatisticsSheet_Smart_QTDZ(Document &xlsx, const  QVector<hnCommon::hnRoadDiseaseInfo>& diss, hnPro::hnProject*curProject);

	// 填写《沥青病害汇总表》sheet页，sheet页的名字必须是《沥青病害汇总表》,传入的Document也必须有相应的模板，否则写入失败。 
	bool writeAsphaltDiseasesSumSheet_Smart_QTDZ(Document &xlsx, QVector<hnOutExcelMile> & excelMiles, hnPro::hnProject*curProject);

	// 填写《水泥病害统计表》sheet页，sheet页的名字必须是《水泥病害统计表》,传入的Document也必须有相应的模板，否则写入失败。 
	bool writeCementDiseasesStatisticsSheet_Smart_QTDZ(Document &xlsx, QVector<hnOutExcelMile> & excelMiles, hnPro::hnProject*curProject);

	// 填写《水泥病害汇总表》sheet页，sheet页的名字必须是《水泥病害统计表》,传入的Document也必须有相应的模板，否则写入失败。 
	bool writeCementDiseasesSumSheet_Smart_QTDZ(Document &xlsx, QVector<hnOutExcelMile> & excelMiles, hnPro::hnProject*curProject);



	//等级公路2018景观病害输出
	void outExcelStreetDegreeRoad2018(const QString& saveExcelDir, int  key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);

	//低等级农村公路景观病害输出
	void outExcelStreetRuralRoadlowLevelRoad(const QString& saveExcelDir, int  key, double xlslen, hnPro::hnProject*curProject, double sMile = 0, double eMile = 0);
private://帮助
		//给表名加米 比如 123.xlsx  加完10米后是这样的：123_10m.xlsx
	QString addMetersToTable(const double meter, const QString &tableName);

	double getCloseMile(const double& value, hnPro::hnProject*curProject);

	//保存表格
	bool saveExcel(const QString& saveDir, const QString& ExcelName, Document &xlsx);
private:

	const hnLedgerReportPlan* m_ledger;
    bool m_validateOnly;
    int m_savedCount;
    QSharedPointer<hnOutExcelMileManage>  m_outExcelMileManage;

	//单例  全局设置
	HnXRSettings* m_xrSetting;
	static int progressDefault;
	//QString saveExcelDir;
};