#pragma once

#include "../hnApplication/hnDataManager.h"
#include "../hnCommon/hnDiseaseAreaRule.h"
#include "../hnApplication/hnProjectDesignLineMeasure.h"
#include <QString>

// 病害列表、导入汇总和报表前检查共用同一套原因；只读原记录，不用当前参数覆盖历史结果。
class hnDiseaseAreaReview
{
public:
    struct Result
    {
        QString label;
        QString detail;
        bool blocksReport;
    };

    // 评估已保存的面积及计量证据。无法确认原口径时标记待核对。
    Result inspect(hnPro::hnProject* project, const hnCommon::hnRoadDiseaseInfo& disease) const
    {
        if (disease.ndiseaseType != 0)
        {
            return { QString(), QString(), false };
        }

        const auto mode = project->getBaseDrawType();
        if (mode == hnCommon::DESIGN && disease.nDrawType == 3)
        {
            // 旧成果可能有非零面积；必须确认与当前计量一致，不能用旧面积继续评分。
            const auto rules = hnApp::hnDataManager::getDataManager()->getTableNamesDiseaseInfoMap(project->getBaseStandard(), hnCommon::ROAD_WORK_LARGE_RECT);
            auto measured = disease;
            auto lineResult = hnProjectDesignLineMeasure().measure(project, measured, rules.value(QString::fromLocal8Bit(disease.strDiseaseTableName)));
            if (lineResult == hnDesignLineMeasure::Unsupported)
            {
                return { QStringLiteral("待核对"), QStringLiteral("未找到适用的大框计量规则。"), true };
            }
            if (lineResult == hnDesignLineMeasure::Invalid)
            {
                return { QStringLiteral("计算异常"), QStringLiteral("请检查折线坐标、长度和计量参数。"), true };
            }
            if (!hnDesignLineMeasure().sameMeasurements(disease, measured))
            {
                return { QStringLiteral("待核对"), QStringLiteral("折线计量未更新，请检查成果库可写后重新打开工程。"), true };
            }
            if (lineResult == hnDesignLineMeasure::BelowThreshold)
            {
                return { QStringLiteral("不计入"), QStringLiteral("折线未达到面积计入条件。"), false };
            }
            if (lineResult == hnDesignLineMeasure::ZeroArea)
            {
                return { QStringLiteral("待核对"), QStringLiteral("外接矩形按大框规则计算的面积为零，请检查尺寸和计量参数。"), true };
            }
            return { QString(), QString(), false };
        }
        hnDiseaseAreaRule rule;
        if (!rule.needsReview(disease.dArea))
        {
            return { QString(), QString(), false };
        }
        bool bManualBox = disease.nDrawType == 0 && mode == hnCommon::ROAD_WORK_LARGE_RECT;
        bool bGeometry = !disease.vec3dRect.empty();
        // 旧库可能有框计数但缺少坐标数据，空坐标不得自动当作正常过滤。
        for (const auto& rect : disease.vec2dRect)
        {
            if (rect.p0.x != rect.p2.x || rect.p0.y != rect.p2.y || rect.p0.m_dmi != rect.p2.m_dmi ||
                rect.p1.x != rect.p3.x || rect.p1.y != rect.p3.y || rect.p1.m_dmi != rect.p3.m_dmi)
            {
                bGeometry = true;
                break;
            }
        }
        hnCommon::hnDiseaseSetInfo definition;
        bool bFound = false;
        if (bManualBox && bGeometry)
        {
            QString qstrStandard = QString::fromLocal8Bit(disease.strRoadStandard);
            auto standard = HnProjectEnums::roadTypeQStringToEnum(qstrStandard);
            if (qstrStandard.isEmpty())
            {
                standard = project->getBaseStandard();
            }
            const auto rows = hnApp::hnDataManager::getDataManager()->getTableNamesDiseaseInfoMap(standard, disease.nDrawType)
                .value(QString::fromLocal8Bit(disease.strDiseaseTableName));
            for (const auto& row : rows)
            {
                if (row.nRoadSurfaceType == disease.nRSurfaceType && row.nLevel == disease.nLevel)
                {
                    definition = row;
                    bFound = true;
                    break;
                }
            }
        }

        const auto reason = rule.evaluate(disease.dArea, bGeometry, bManualBox, bFound, definition.nAreaFormula,
            disease.dLength, disease.dWidth, disease.dRealLen, disease.dReaWidth,
            definition.fEffectWid, definition.fValidLen, definition.fValidArea);
        switch (reason)
        {
        case hnDiseaseAreaRule::BelowLength:
            return { QStringLiteral("不计入"), QStringLiteral("线裂长度 %1 m，未达到 %2 m。")
                .arg(std::hypot(disease.dLength, disease.dWidth), 0, 'f', 2).arg(definition.fValidLen, 0, 'g', 6), false };
        case hnDiseaseAreaRule::BelowArea:
            return { QStringLiteral("不计入"), QStringLiteral("标注面积 %1 m%3，未达到 %2 m%3。")
                .arg(disease.dLength * disease.dWidth, 0, 'f', 4).arg(definition.fValidArea, 0, 'g', 6)
                .arg(QChar(0x00b2)), false };
        case hnDiseaseAreaRule::InvalidArea:
            return { QStringLiteral("计算异常"), QStringLiteral("计算面积无效，请检查标注并重算。"), true };
        case hnDiseaseAreaRule::InvalidGeometry:
            return { QStringLiteral("计算异常"), QStringLiteral("标注尺寸无效，请检查原标注。"), true };
        case hnDiseaseAreaRule::MissingRule:
            return { QStringLiteral("计算异常"), QStringLiteral("未找到该病害的计量参数，请检查规范、材质和程度。"), true };
        case hnDiseaseAreaRule::InvalidThreshold:
            return { QStringLiteral("计算异常"), QStringLiteral("有效长度或面积门槛无效，请检查病害参数。"), true };
        case hnDiseaseAreaRule::InvalidWidth:
            return { QStringLiteral("计算异常"), QStringLiteral("影响宽度无效（%1 m），请检查该病害参数后重算。")
                .arg(definition.fEffectWid, 0, 'g', 6), true };
        case hnDiseaseAreaRule::MissingGeometry:
            return { QStringLiteral("待核对"), QStringLiteral("缺少原标注坐标，无法确认零面积原因。"), true };
        default:
            return { QStringLiteral("待核对"), QStringLiteral("无法确认零面积原因，请核对原标注和计量参数。"), true };
        }
    }

    // 用病害跨度判断是否落在报表分段；点病害和评分保持相同的半开边界。
    bool overlaps(const hnCommon::hnRoadDiseaseInfo& disease, double dStart, double dEnd) const
    {
        double dLow = qMin(dStart, dEnd), dHigh = qMax(dStart, dEnd);
        if (!std::isfinite(disease.dDmiStart) || !std::isfinite(disease.dDmiEnd))
        {
            return true;
        }
        double dFirst = qMin(disease.dDmiStart, disease.dDmiEnd);
        double dLast = qMax(disease.dDmiStart, disease.dDmiEnd);
        if (dFirst == dLast)
        {
            if (dFirst == 0.0 && std::isfinite(disease.dMileage) && disease.dMileage != 0.0)
            {
                dFirst = disease.dMileage;
            }
            return dFirst >= dLow && dFirst < dHigh;
        }
        return dFirst < dHigh && dLast > dLow;
    }

    // 工程内唯一标识，用来避免同一条跨段病害被重复计数。
    QString key(const hnCommon::hnRoadDiseaseInfo& disease) const
    {
        return QString::fromLocal8Bit(disease.strDiseaseTableName) + QLatin1Char('#') + QString::number(disease.nID);
    }

    // 使用用户看到的真实桩号，不显示采集内部距离。
    QString description(hnPro::hnProject* project, const hnCommon::hnRoadDiseaseInfo& disease, const Result& result) const
    {
        QString qstrMile = QStringLiteral("桩号未知");
        if (std::isfinite(disease.dMileage))
        {
            double dMile = project->enclToTrueMile(disease.dMileage);
            if (std::isfinite(dMile) && dMile >= 0.0)
            {
                qstrMile = QStringLiteral("K%1+%2").arg(static_cast<qint64>(dMile / 1000.0))
                    .arg(std::fmod(dMile, 1000.0), 6, 'f', 2, QLatin1Char('0'));
            }
        }
        return QStringLiteral("%1 · %2：%3").arg(qstrMile, QString::fromLocal8Bit(disease.strDisName), result.detail);
    }
};
