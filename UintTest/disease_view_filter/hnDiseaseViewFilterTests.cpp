#include "hnDiseaseService.h"
#include <QCoreApplication>
#include <QSet>
#include <iostream>

// 通过正式范围查询接口验证路面与景观隔离，不连接或改写工程数据库。
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    hnDiseaseService service;
    QVector<hnCommon::hnRoadDiseaseInfo>& cache = service.getAllDiseases();
    for (int type = 0; type <= 3; type++)
    {
        for (int mode = 0; mode <= 3; mode++)
        {
            hnCommon::hnRoadDiseaseInfo disease;
            disease.nID = type * 10 + mode;
            disease.ndiseaseType = type;
            disease.nDrawType = mode;
            disease.dMileage = 220.0;
            disease.dDmiStart = 210.0;
            disease.dDmiEnd = 230.0;
            cache.append(disease);
        }
    }
    // 复现客户自定义景观病害的类别、绘制模式及零里程记录。
    for (int i = 0; i < 3; i++)
    {
        hnCommon::hnRoadDiseaseInfo disease;
        disease.nID = 100 + i;
        disease.ndiseaseType = 3;
        disease.nDrawType = 10;
        disease.dMileage = i == 0 ? 0.0 : 220.0;
        disease.dDmiStart = 0.0;
        disease.dDmiEnd = 0.0;
        cache.append(disease);
    }
    hnCommon::hnRoadDiseaseInfo edge;
    edge.nID = 200;
    edge.ndiseaseType = 0;
    edge.dMileage = 240.0;
    edge.dDmiStart = 240.0;
    edge.dDmiEnd = 240.0;
    cache.append(edge);
    edge.nID = 201;
    edge.dMileage = 240.01;
    edge.dDmiStart = 240.01;
    edge.dDmiEnd = 240.01;
    cache.append(edge);

    QVector<hnCommon::hnRoadDiseaseInfo> road;
    service.getRoadDiseasesInRange(210.0, 230.0, road);
    if (road.size() != 5) return 1;
    QSet<int> roadIds;
    for (const auto& disease : road)
    {
        if (disease.ndiseaseType != 0) return 2;
        roadIds.insert(disease.nID);
    }
    if (!roadIds.contains(200) || roadIds.contains(201)) return 3;
    QVector<hnCommon::hnRoadDiseaseInfo> reverse;
    service.getRoadDiseasesInRange(230.0, 210.0, reverse);
    if (reverse.size() != road.size()) return 4;
    for (const auto& disease : reverse)
    {
        if (!roadIds.contains(disease.nID)) return 5;
    }
    QVector<hnCommon::hnRoadDiseaseInfo> street;
    service.getStreetDiseaseInRange(210.0, 230.0, street);
    if (street.size() != 14) return 6;
    for (const auto& disease : street)
    {
        if (disease.ndiseaseType == 0) return 7;
    }
    service.getStreetDiseaseInRange(0.0, 0.0, street);
    if (street.size() != 1 || street.first().nID != 100) return 8;
    service.getRoadDiseasesInRange(0.0, 0.0, road);
    if (!road.isEmpty()) return 9;
    service.getRoadDiseasesInRange(1000.0, 1100.0, road);
    if (!road.isEmpty()) return 10;
    if (service.getAllStreetDiseases().size() != 15 || service.getAllRoadDiseases().size() != 6) return 11;
    std::cout << "PASS: pavement/street separation, custom DrawType=10, manual/auto/design pavement, reverse range, margin, zero mileage\n";
    return 0;
}
