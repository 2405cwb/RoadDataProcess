#include <QVector>
#include "../../hnDataTable/hnRoadDiseaseTable.h"
#include "../../hnCommon/hnLittleFrameMileRange.h"
#include <QCoreApplication>
#include <iostream>
#include <cmath>

// 使用正式病害结构和数据库接口验证首帧零里程恢复。
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    hnCommon::hnLittleFrameMileRange calculator;
    hnRoadDiseaseInfo disease;
    disease.nDrawType = 1;
    hn2dRectI rect;
    rect.p0 = hn2dPointWithMileI(100, 100, 0, 0);
    rect.p1 = hn2dPointWithMileI(200, 100, 0, 0);
    rect.p2 = hn2dPointWithMileI(200, 200, 0, 0);
    rect.p3 = hn2dPointWithMileI(100, 200, 0, 0);
    disease.vec2dRect.push_back(rect);
    if (!calculator.update(disease, 2000, 0.001)) return 1;
    if (std::abs(disease.dDmiStart - 1.8) > 1e-9 || std::abs(disease.dDmiEnd - 1.9) > 1e-9) return 2;
    // 跨帧小框必须覆盖全部几何，而非只采用第一帧或第一个角点。
    rect.p0.m_dmi = rect.p1.m_dmi = rect.p2.m_dmi = rect.p3.m_dmi = 2;
    disease.vec2dRect.push_back(rect);
    if (!calculator.update(disease, 2000, 0.001) || std::abs(disease.dDmiEnd - 3.9) > 1e-9) return 3;
    double savedBegin = disease.dDmiStart;
    if (calculator.update(disease, 0, 0.001) || disease.dDmiStart != savedBegin) return 4;
    if (calculator.update(disease, 2000, 0.0)) return 5;
    disease.vec2dRect[0].p0.m_dmi = -1;
    if (calculator.update(disease, 2000, 0.001) || disease.dDmiStart != savedBegin) return 6;
    disease.vec2dRect.clear();
    if (calculator.update(disease, 2000, 0.001)) return 7;
    disease.vec2dRect.push_back(rect);
    disease.nDrawType = 0;
    if (calculator.update(disease, 2000, 0.001)) return 8;
    disease.nDrawType = 1;
    disease.vec2dRect[0].p0.y = 2001;
    if (calculator.update(disease, 2000, 0.001)) return 9;
    // 可选的真实项目副本，只读取副本，不打开原工程数据库。
    if (argc > 1)
    {
        hnSQLite db;
        if (!db.Open(argv[1])) return 10;
        hnProjectSetInfo setting;
        setting.nDrawType = 1;
        setting.nRSurfaceType = 0;
        setting.dRoadWidth = 3.2;
        setting.picPixelY = 2000;
        setting.dRadioY = 0.001;
        hnSQLiteDataReader reader = db.ExcuteQuery("SELECT RoadStandard FROM DisKZLF WHERE ID=2");
        if (!reader.Read()) return 11;
        strcpy(setting.strRoadStandard, reader.GetStringValue("RoadStandard"));
        reader.Close();
        hnRoadDiseaseTable table;
        table.setDB(db);
        vector<string> tables;
        tables.push_back("DisJL");
        tables.push_back("DisKZLF");
        table.setDiseaseTableName(tables);
        QVector<hnMile> miles;
        hnMile first, last;
        first.dEnclMile = 0;
        last.dEnclMile = 9029;
        miles.append(first);
        miles.append(last);
        QVector<hnRoadDiseaseInfo> result;
        QVector<hnMarkInfo> marks;
        for (int filter = 0; filter < 2; filter++)
        {
            if (!table.readRoadDiseaseData_Service(setting, miles, result, marks, 2.0, filter != 0)) return 12;
            if (result.size() != 1 || result.first().nID != 2
                || strcmp(result.first().strDiseaseTableName, "DisKZLF") != 0) return 13;
            if (std::abs(result.first().dDmiStart - 0.001) > 1e-9
                || std::abs(result.first().dDmiEnd - 4.0) > 1e-9) return 14;
        }
        // 三维查询的标准和删除状态必须约束全部里程重叠分支。
        vector<hnRoadDiseaseInfo> threeResult;
        if (!table.read3dRoadDiseaseData_Service(QStringLiteral("NON_MATCHING"), 0.0, 20.0, threeResult)
            || !threeResult.empty()) return 16;
        if (!table.read3dRoadDiseaseData_Service(QString::fromLocal8Bit(setting.strRoadStandard), 0.0, 20.0, threeResult)
            || threeResult.size() != 1 || threeResult.front().nID != 2) return 17;
        hnSQLiteDataReader checkReader = db.ExcuteQuery("SELECT DmiDown,DmiUp FROM DisKZLF WHERE ID=2");
        if (!checkReader.Read() || checkReader.GetFloatValue("DmiDown") != 0.0 || checkReader.GetFloatValue("DmiUp") != 0.0) return 15;
        checkReader.Close();
        std::cout << "PASS: actual project copy restored one active disease; deleted diseases excluded; database unchanged\n";
    }
    std::cout << "PASS: first frame, cross frame, invalid scale, empty geometry, negative DMI, wrong draw mode and pixel bounds\n";
    return 0;
}
