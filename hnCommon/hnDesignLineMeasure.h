#pragma once

#include <cmath>

// 折线采用对应人工大框的影响宽度和有效门槛，不把折线伪造为面或板块。
class hnDesignLineMeasure
{
public:
    enum Result { Unsupported, Invalid, BelowThreshold, Measured };

    // 规则已按规范和表名查出，再匹配同材质、同程度的人工路面病害。
    template <typename Disease, typename Rules>
    Result measureMatching(Disease& disease, const Rules& rules) const
    {
        for (const auto& rule : rules)
        {
            if (rule.nDrawType == 0 && rule.nDiseaseType == 0 && rule.nRoadSurfaceType == disease.nRSurfaceType && rule.nLevel == disease.nLevel)
            {
                return measure(disease, rule);
            }
        }
        return Unsupported;
    }

    // 原始折线长度及起止 DMI 均为米；仅输出三个派生计量字段。
    template <typename Disease, typename Rule>
    Result measure(Disease& disease, const Rule& rule) const
    {
        if (rule.nAreaFormula != 1 && rule.nAreaFormula != 3 && rule.nAreaFormula != 4)
        {
            return Unsupported;
        }
        if ((disease.vec2dRect.size() < 2 && disease.vec3dRect.size() < 2)
            || !std::isfinite(disease.dLength) || disease.dLength <= 0.0
            || !std::isfinite(rule.fEffectWid) || rule.fEffectWid <= 0.0
            || !std::isfinite(disease.dDmiStart) || !std::isfinite(disease.dDmiEnd))
        {
            return Invalid;
        }

        double dLength = disease.dLength;
        if (rule.nAreaFormula == 4)
        {
            // 沿路线方向的规则用桩距投影；横穿路线的折线不能按全长替代。
            dLength = std::abs(disease.dDmiEnd - disease.dDmiStart);
        }
        if (rule.nAreaFormula == 1)
        {
            if (!std::isfinite(rule.fValidLen) || rule.fValidLen < 0.0)
            {
                return Invalid;
            }
            if (dLength < rule.fValidLen)
            {
                disease.dRealLen = 0.0;
                disease.dReaWidth = 0.0;
                disease.dArea = 0.0;
                return BelowThreshold;
            }
        }

        double dArea = dLength * rule.fEffectWid;
        if (!std::isfinite(dArea))
        {
            return Invalid;
        }
        disease.dRealLen = std::round(dLength * 100.0) / 100.0;
        disease.dReaWidth = std::round(rule.fEffectWid * 100.0) / 100.0;
        disease.dArea = std::round(dArea * 10000.0) / 10000.0;
        return Measured;
    }
};
