#pragma once

#include <cmath>

// 手工框的有效长度和面积判定。计量与零面积解释共用同一条件。
class hnDiseaseAreaRule
{
public:
    enum Reason
    {
        NoIssue, BelowLength, BelowArea, InvalidArea, MissingGeometry, MissingRule,
        InvalidGeometry, InvalidWidth, InvalidThreshold, Unconfirmed
    };

    bool belowLength(double dLength, double dMinimum) const
    {
        return dMinimum > 0.0 && dLength < dMinimum;
    }

    bool belowArea(double dArea, double dMinimum) const
    {
        return dMinimum > 0.0 && dArea < dMinimum;
    }

    bool needsReview(double dArea) const
    {
        return !std::isfinite(dArea) || dArea <= 0.0;
    }

    Reason evaluate(double dArea, bool bGeometryPresent, bool bManualBox, bool bHasRule, int nFormula,
        double dLength, double dWidth, double dCalcLength, double dCalcWidth, double dEffectWidth,
        double dMinLength, double dMinArea) const
    {
        if (!std::isfinite(dArea) || dArea < 0.0)
        {
            return InvalidArea;
        }
        if (dArea > 0.0)
        {
            return NoIssue;
        }
        if (!bGeometryPresent)
        {
            return MissingGeometry;
        }
        if (!bManualBox)
        {
            return Unconfirmed;
        }
        if (!bHasRule)
        {
            return MissingRule;
        }
        if (!std::isfinite(dLength) || !std::isfinite(dWidth) || dLength < 0.0 || dWidth < 0.0)
        {
            return InvalidGeometry;
        }
        if ((nFormula == 1 && (!std::isfinite(dMinLength) || dMinLength < 0.0)) ||
            (nFormula == 0 && (!std::isfinite(dMinArea) || dMinArea < 0.0)))
        {
            return InvalidThreshold;
        }
        // 只有符合实际过滤条件、且保存的派生尺寸也为零时，才允许作为正常零面积出表。
        if (dCalcLength == 0.0 && dCalcWidth == 0.0)
        {
            if (nFormula == 1 && (dLength > 0.0 || dWidth > 0.0) &&
                belowLength(std::hypot(dLength, dWidth), dMinLength))
            {
                return BelowLength;
            }
            if (nFormula == 0 && dLength > 0.0 && dWidth > 0.0 && belowArea(dLength * dWidth, dMinArea))
            {
                return BelowArea;
            }
        }
        if ((nFormula == 1 || nFormula == 2 || nFormula == 3 || nFormula == 4) &&
            (!std::isfinite(dEffectWidth) || dEffectWidth <= 0.0))
        {
            return InvalidWidth;
        }
        return Unconfirmed;
    }
};
