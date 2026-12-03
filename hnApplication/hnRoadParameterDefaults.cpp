#include "hnRoadParameterDefaults.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <cstring>

using namespace hnCommon;
using namespace std;

namespace
{
    // 避免直接用单精度比较 SQLite 存入的浮点默认值。
    class hnDefaultValue
    {
    public:
        template<typename T>
        bool applyNumber(T& value, const QJsonValue& before, const QJsonValue& after) const
        {
            // 精确结构匹配后再核对旧值；保留主动设置的其他数值。
            if (!before.isDouble() || !after.isDouble() ||
                !std::isfinite(before.toDouble()) || !std::isfinite(after.toDouble()))
            {
                return false;
            }
            const double dExpected = before.toDouble();
            const double dTolerance = qMax(1e-7, std::abs(dExpected) * 1e-6);
            if (std::abs(static_cast<double>(value) - dExpected) <= dTolerance)
            {
                value = static_cast<T>(after.toDouble());
            }
            return true;
        }

        template<size_t N>
        bool applyText(char (&szValue)[N], const QJsonValue& before, const QJsonValue& after) const
        {
            // 原字段是本地编码的定长文本，禁止截断曲线或等级区间。
            if (!before.isString() || !after.isString())
            {
                return false;
            }
            const QByteArray qbaNew = after.toString().toLocal8Bit();
            if (static_cast<size_t>(qbaNew.size()) >= N)
            {
                return false;
            }
            if (QString::fromLocal8Bit(szValue) == before.toString())
            {
                std::memcpy(szValue, qbaNew.constData(), static_cast<size_t>(qbaNew.size()) + 1);
            }
            return true;
        }
    };
}

hnRoadParameterDefaults::hnRoadParameterDefaults() : m_vecPatches()
{
    // 使用 DLL 内置资源，避免正式安装与诊断版目录的旁路 JSON 不一致。
    QFile file(QStringLiteral(":/road-parameter-defaults/road_parameter_parity_data.json"));
    if (file.open(QIODevice::ReadOnly))
    {
        m_vecPatches = QJsonDocument::fromJson(file.readAll()).array();
    }
}

bool hnRoadParameterDefaults::isReady() const
{
    // 缺少发布资源时禁止把未修订的参数作为完整默认值继续加载。
    return !m_vecPatches.isEmpty();
}

bool hnRoadParameterDefaults::apply(const QString& qstrStandard, vector<hnDiseaseSetInfo>& vecDiseases,
    vector<hnRoadTypeSetInfo>& vecRoadTypes) const
{
    // 逐项按规范、用法、材质和名称命中；不依赖库中可能变化的 ID。
    for (const auto& item : m_vecPatches)
    {
        const QJsonArray vecPatch = item.toArray();
        if (vecPatch.size() != 6 || !vecPatch.at(2).isObject())
        {
            return false;
        }
        if (vecPatch.at(0).toString() != qstrStandard)
        {
            continue;
        }
        const QString qstrTable = vecPatch.at(1).toString();
        if (qstrTable == QStringLiteral("DISEASE_SETTING_INFO"))
        {
            if (!applyDisease(vecPatch, vecDiseases))
            {
                return false;
            }
        }
        else if (qstrTable == QStringLiteral("ROAD_TYPE_SETTING_INFO"))
        {
            if (!applyRoadType(vecPatch, vecRoadTypes))
            {
                return false;
            }
        }
        else
        {
            return false;
        }
    }
    return true;
}

bool hnRoadParameterDefaults::applyDisease(const QJsonArray& vecPatch, vector<hnDiseaseSetInfo>& vecDiseases) const
{
    // 多条配置符合条件时不猜测；重复项或缺项不覆盖已有参数。
    const auto stKey = vecPatch.at(2).toObject();
    hnDiseaseSetInfo* pMatch = nullptr;
    for (auto& row : vecDiseases)
    {
        if (row.nDrawType != stKey.value(QStringLiteral("DrawType")).toInt(-1) ||
            row.nDiseaseType != stKey.value(QStringLiteral("DiseaseType")).toInt(-1) ||
            row.nRoadSurfaceType != stKey.value(QStringLiteral("RoadSurfaceType")).toInt(-1) ||
            QString::fromLocal8Bit(row.strDiseaseTypeName) != stKey.value(QStringLiteral("DiseaseTypeName")).toString())
        {
            continue;
        }
        if (pMatch)
        {
            return true;
        }
        pMatch = &row;
    }
    if (!pMatch)
    {
        return true;
    }

    const QString qstrField = vecPatch.at(3).toString();
    const auto before = vecPatch.at(4);
    const auto after = vecPatch.at(5);
    hnDefaultValue patch;
    // 线裂宽度只针对旧版同一面积公式和病害表，避免修改同名扩展项目类型。
    if (qstrField == QStringLiteral("EffectWid") && vecPatch.at(0).toString() == QStringLiteral("城镇道路"))
    {
        if (pMatch->nAreaFormula != 1 || std::strcmp(pMatch->strDBTableName, "DisXLL") != 0)
        {
            return true;
        }
    }
    if (qstrField == QStringLiteral("EffectWid"))
    {
        return patch.applyNumber(pMatch->fEffectWid, before, after);
    }
    if (qstrField == QStringLiteral("EffectType"))
    {
        return patch.applyNumber(pMatch->fEffectType, before, after);
    }
    if (qstrField == QStringLiteral("ValidArea"))
    {
        return patch.applyNumber(pMatch->fValidArea, before, after);
    }
    if (qstrField == QStringLiteral("AreaFormula"))
    {
        return patch.applyNumber(pMatch->nAreaFormula, before, after);
    }
    if (qstrField == QStringLiteral("ShowState"))
    {
        return patch.applyNumber(pMatch->nShowState, before, after);
    }
    if (qstrField == QStringLiteral("DXKF"))
    {
        return patch.applyText(pMatch->strDXKF, before, after);
    }
    return false;
}

bool hnRoadParameterDefaults::applyRoadType(const QJsonArray& vecPatch, vector<hnRoadTypeSetInfo>& vecRoadTypes) const
{
    // 自动与人工配置独立处理，防止把未命中的其他模式或材质改成同一套阈值。
    const auto stKey = vecPatch.at(2).toObject();
    hnRoadTypeSetInfo* pMatch = nullptr;
    for (auto& row : vecRoadTypes)
    {
        if (row.nDrawType != stKey.value(QStringLiteral("DrawType")).toInt(-1) ||
            row.nRSurfaceType != stKey.value(QStringLiteral("RSurfaceType")).toInt(-1) ||
            QString::fromLocal8Bit(row.nRoadLevel) != stKey.value(QStringLiteral("RoadLevel")).toString())
        {
            continue;
        }
        if (pMatch)
        {
            return true;
        }
        pMatch = &row;
    }
    if (!pMatch)
    {
        return true;
    }

    const QString qstrField = vecPatch.at(3).toString();
    const auto before = vecPatch.at(4);
    const auto after = vecPatch.at(5);
    hnDefaultValue patch;
    if (qstrField == QStringLiteral("RutThreslodUp"))
    {
        return patch.applyNumber(pMatch->dRutThreslodUp, before, after);
    }
    if (qstrField == QStringLiteral("RDI_b"))
    {
        return patch.applyNumber(pMatch->dRDI_b, before, after);
    }
    if (qstrField == QStringLiteral("PCILevel"))
    {
        return patch.applyText(pMatch->strPCILevel, before, after);
    }
    if (qstrField == QStringLiteral("RQILevel"))
    {
        return patch.applyText(pMatch->strRQILevel, before, after);
    }
    if (qstrField == QStringLiteral("RQI_a0"))
    {
        return patch.applyNumber(pMatch->dRQI_a0, before, after);
    }
    if (qstrField == QStringLiteral("RQI_a1"))
    {
        return patch.applyNumber(pMatch->dRQI_a1, before, after);
    }
    if (qstrField == QStringLiteral("RQI_w1"))
    {
        return patch.applyNumber(pMatch->dRQI_w1, before, after);
    }
    if (qstrField == QStringLiteral("RQI_w2"))
    {
        return patch.applyNumber(pMatch->dRQI_w2, before, after);
    }
    if (qstrField == QStringLiteral("PQI_WPCI"))
    {
        return patch.applyNumber(pMatch->dPQI_WPCI, before, after);
    }
    if (qstrField == QStringLiteral("PQI_WRQI"))
    {
        return patch.applyNumber(pMatch->dPQI_WRQI, before, after);
    }
    if (qstrField == QStringLiteral("PQI_WRDI"))
    {
        return patch.applyNumber(pMatch->dPQI_WRDI, before, after);
    }
    if (qstrField == QStringLiteral("PQI_WPBI"))
    {
        return patch.applyNumber(pMatch->dPQI_WPBI, before, after);
    }
    if (qstrField == QStringLiteral("PQI_WPWI"))
    {
        return patch.applyNumber(pMatch->dPQI_WPWI, before, after);
    }
    return false;
}

// 启动自检确认实际加载的 DLL 包含配套的默认参数，防止只替换 EXE 后继续使用旧值。
extern "C" __declspec(dllexport) bool hnRoadParameterDefaultsV1()
{
    // 函数不打开客户参数库，只验证 DLL 内置资源可读。
    return hnRoadParameterDefaults().isReady();
}
