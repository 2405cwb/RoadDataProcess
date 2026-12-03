#ifndef _HN_ROAD_DISEASE_TABLE_H_
#define _HN_ROAD_DISEASE_TABLE_H_
#include "hnDBTable.h"
#include <QPair>
#include "..\hnCommon\hnRoadStruct.h"
#include "hndatatable_global.h"
#include "hnMile.h"
using namespace hnCommon;


class HNDATATABLE_EXPORT hnRoadDiseaseTable : public hnDBTable
{
public:
	hnRoadDiseaseTable();
	virtual ~hnRoadDiseaseTable();
	void debugIsDBOpen();
	void * debugDbPtr();
public:
	// 设置病害表名称列表
	void setDiseaseTableName(vector<string>& vecDiseaseTableName);
	//删除病害
	bool deleteDiseases_Service(vector<hnRoadDiseaseInfo> &vecData);
	bool deleteDisease_Service( hnRoadDiseaseInfo &vecData);

	//清空所有病害
	bool deleteAllDisease_Service();
	bool deleteAllDisease_Service(vector<string> allDiseaseTables);

	// 读取所有病害数据信息
	//bool readAllData(QVector<hnRoadDiseaseInfo>& vecData, char* strQuery = NULL);
public:
	//获取工程中所有符合打标,及工程属性的病害（包括景观病害）
	bool readAllDiseases_Service(const hnProjectSetInfo& setInfo, QVector<hnRoadDiseaseInfo>&vecData, const QVector<hnMarkInfo>& markinfo);

	//供单独三维工程调用  
	bool read3dRoadDiseaseData_Service(const QString& standard, double dmiStart,double dmiEnd ,  vector<hnRoadDiseaseInfo>&vecData);

	// 获得路面病害   miels::桩号表  vecData 返回病害表 line 上下行  roadYDistance：纵向距离  注意获得的病害面积并没有乘以权重
	bool readRoadDiseaseData_Service(const hnProjectSetInfo& setInfo, const QVector<hnMile>& miles, QVector<hnRoadDiseaseInfo>&vecData, const QVector<hnMarkInfo>& markinfo, double roadYDistance);
	bool readRoadDiseaseData_Service(const hnProjectSetInfo& setInfo, const QVector<hnMile>& miles, QVector<hnRoadDiseaseInfo>&vecData, const QVector<hnMarkInfo>& markinfo, double roadYDistance, bool filterProjectSurface);
	bool readRoadDiseaseData_Service(const hnProjectSetInfo& setInfo, double dmiStart, double dmiEnd, QVector<hnRoadDiseaseInfo>&vecData, const QVector<hnMarkInfo>& markinfo, double roadYDistance);

	//获得区间内景观病害
	bool readStreetData_Service(const QString& standard, const QVector<hnMile>& miles, QVector<hnRoadDiseaseInfo>&vecData, int line, double roadYDistance);

	// 读取设计模式病害
	void readDesignDiseases_Service(const QString& standard, double beginEncoderMile, double endEncoderMile, QVector<hnRoadDiseaseInfo>&data);
	
		
	// 读取指定表的病害数据
	//未对道路标准与道路类型进行过滤处理
	/*bool readDataFromTableName(const QString& standard, const char* strTableName, vector<hnRoadDiseaseInfo>& vecData, char* strQuery = NULL);
*/
	// 获取某类型病害最大id
	virtual int getMaxID();

	// 获取某类型病害最大id 自增1
	int getMaxID(const string& strTableName);

	// 批量写入病害数据信息
	bool writeDatas_Service(const hnProjectSetInfo& projectConfig, vector<hnRoadDiseaseInfo>& vecData);

	// 批量病害数据信息
	bool writeDataAffairs_Service(const char* strTableName, bool bWrite, vector<hnRoadDiseaseInfo>& vecData, bool(*pProgress)(float fVal, const char* qstrName, bool bCancle) = NULL);

	// 写入病害数据信息
	bool writeSingleDatas_Service(const hnProjectSetInfo& projectConfig, hnRoadDiseaseInfo& inData);

	//更新病害
	bool updaetSingleDataInfo_Service(hnRoadDiseaseInfo& inData);
	// 每对为原记录与新尺寸，仅更新设计折线的计算长、计算宽和面积；整批失败则回滚。
	bool updateDesignLineMeasurements(const QVector<QPair<hnRoadDiseaseInfo, hnRoadDiseaseInfo>>& changes);
	bool saveMissing3dGeometry(const hnRoadDiseaseInfo& source, const hnRoadDiseaseInfo& mapped);
	vector<string> geometryTableNames() const { return m_vecDiseaseTableName; }
	static QVector<int> saveMissing3dGeometryBatch(const QString& path,
		const vector<string>& tables, const QVector<QPair<hnRoadDiseaseInfo, hnRoadDiseaseInfo>>& batch);
	static bool saveMissing3dGeometryOnConnection(sqlite3* db, const vector<string>& tables,
		const hnRoadDiseaseInfo& source, const hnRoadDiseaseInfo& mapped);

	//合并病害   将新病害添加到旧病害库，过滤掉相同病害
	bool mergeDatas_Service(const hnProjectSetInfo& projectConfig, QVector<hnRoadDiseaseInfo>& newDiseases, QVector<hnRoadDiseaseInfo>& oldDiseases, int* added = NULL, int* skipped = NULL, QString* error = NULL);

	//删除表数据
	bool deleteFormData_Service(const char* strTableName);

	//检查数据库是否有传入的数据类型
	//0 人工模式
	//1 自动化模式
	//2 设计模式
	bool checkDiseaseExist(QString standard ,  int diseaseType);

	//删除所有 相应绘制类型的病害
	bool deleteAllTargetDrawTypeDisease_Service(QString standard,int drawType);

public: 
	vector<string> GetAllDiseaseTableNames() { return m_vecDiseaseTableName; }

private:
	//裂纹病害号
	int m_nMaxId;

	// 病害表名
	vector<string> m_vecDiseaseTableName;
	//void handelMiles(const QVector<hnMile>& miles,  vector<hnRoadDiseaseInfo>& allDatas,QVector<hnRoadDiseaseInfo>&vecData, double  roadYDistance,int i,bool isStreet= false);

	//根据打标类型等对返回病害进行过滤
	// isLine  是否是线性病害
	void FilterOutDisrase(const vector<hnRoadDiseaseInfo>& allDisease, QVector<hnRoadDiseaseInfo>&returnDisease, const QVector<hnMarkInfo>& markinfo, const hnProjectSetInfo& setInfo,bool isLine);

	//设置删除病害  软删除
	void setDeleteDisease(hnRoadDiseaseInfo& dis);

	//设置新增病害
	void setAddDisease(hnRoadDiseaseInfo & dis);
};


#endif // _HN_RING_TABLE_H_
