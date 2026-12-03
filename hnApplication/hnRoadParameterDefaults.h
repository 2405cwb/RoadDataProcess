#pragma once

#include "../hnCommon/hnRoadStruct.h"
#include <QJsonArray>
#include <QString>
#include <vector>

// 加载随应用发布的参数对齐表，仅替换仍为已知旧默认值的字段。
class hnRoadParameterDefaults
{
public:
    hnRoadParameterDefaults();
    bool isReady() const;
    bool apply(const QString& qstrStandard, std::vector<hnCommon::hnDiseaseSetInfo>& vecDiseases,
        std::vector<hnCommon::hnRoadTypeSetInfo>& vecRoadTypes) const;

private:
    bool applyDisease(const QJsonArray& vecPatch, std::vector<hnCommon::hnDiseaseSetInfo>& vecDiseases) const;
    bool applyRoadType(const QJsonArray& vecPatch, std::vector<hnCommon::hnRoadTypeSetInfo>& vecRoadTypes) const;

    QJsonArray m_vecPatches;
};
