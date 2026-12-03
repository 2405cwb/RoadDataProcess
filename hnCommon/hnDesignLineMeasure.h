#pragma once

#include <cmath>

// 设计折线：正影响宽度用实际折线长度；没有宽度时将外接矩形交给大框公式。
class hnDesignLineMeasure
{
public:
    enum Result { Unsupported, Invalid, BelowThreshold, ZeroArea, Measured };

    // 判断可写回的成果，含按大框规则算出零面积但仍需核对的记录。
    bool hasMeasurements(Result result) const
    {
        return result == BelowThreshold || result == ZeroArea || result == Measured;
    }

    // 原记录与新结果相同则不更新，避免旧工程反复产生备份。
    template <typename Disease>
    bool sameMeasurements(const Disease& first, const Disease& second) const
    {
        return first.dRealLen == second.dRealLen && first.dReaWidth == second.dReaWidth && first.dArea == second.dArea;
    }

    // 规则已按规范和表名查出，再匹配同材质、同程度的人工路面病害。
    template <typename Disease, typename Rules, typename BoxCalculator>
    Result measureMatching(Disease& disease, const Rules& rules, double dScale2d, double dScale3d, const BoxCalculator& calculateBox) const
    {
        for (const auto& rule : rules)
        {
            if (rule.nDrawType == 0 && rule.nDiseaseType == 0 && rule.nRoadSurfaceType == disease.nRSurfaceType && rule.nLevel == disease.nLevel)
            {
                return measure(disease, rule, dScale2d, dScale3d, calculateBox);
            }
        }
        return Unsupported;
    }

    // 折线长度、DMI 和矩形尺寸均为米；只更新三个派生计量字段。
    template <typename Disease, typename Rule, typename BoxCalculator>
    Result measure(Disease& disease, const Rule& rule, double dScale2d, double dScale3d, const BoxCalculator& calculateBox) const
    {
        if ((disease.vec2dRect.size() < 2 && disease.vec3dRect.size() < 2)
            || !std::isfinite(disease.dLength) || disease.dLength <= 0.0
            || !std::isfinite(rule.fEffectWid) || rule.fEffectWid < 0.0)
        {
            return Invalid;
        }
        if (rule.fEffectWid > 0.0)
        {
            // 正影响宽度优先使用实际折线长度，不受外接框长宽或公式编号限制。
            if (!std::isfinite(rule.fValidLen) || rule.fValidLen < 0.0)
            {
                return Invalid;
            }
            if (disease.dLength < rule.fValidLen)
            {
                clearMeasurements(disease);
                return BelowThreshold;
            }
            double dArea = disease.dLength * rule.fEffectWid;
            if (!std::isfinite(dArea))
            {
                return Invalid;
            }
            disease.dRealLen = std::round(disease.dLength * 100.0) / 100.0;
            disease.dReaWidth = std::round(rule.fEffectWid * 100.0) / 100.0;
            disease.dArea = std::round(dArea * 10000.0) / 10000.0;
            if (disease.dArea == 0.0)
            {
                return BelowThreshold;
            }
            return Measured;
        }
        if (rule.nAreaFormula < 0 || rule.nAreaFormula > 5)
        {
            return Unsupported;
        }
        if (!std::isfinite(disease.dDmiStart) || !std::isfinite(disease.dDmiEnd))
        {
            return Invalid;
        }

        // DMI 范围保存了全部折线点的纵向极值；横向取同一视图全部顶点的像素跨度。
        double dBoxLength = std::abs(disease.dDmiEnd - disease.dDmiStart);
        double dBoxWidth = 0.0;
        if (!measureWidth(disease.vec2dRect, dScale2d, dBoxWidth) && !measureWidth(disease.vec3dRect, dScale3d, dBoxWidth))
        {
            return Invalid;
        }
        Disease box = disease;
        box.nDrawType = 2;
        box.dLength = dBoxLength;
        box.dWidth = dBoxWidth;
        clearMeasurements(box);
        calculateBox(rule, box);
        if (!std::isfinite(box.dArea) || !std::isfinite(box.dRealLen) || !std::isfinite(box.dReaWidth)
            || box.dArea < 0.0 || box.dRealLen < 0.0 || box.dReaWidth < 0.0)
        {
            return Invalid;
        }
        disease.dRealLen = box.dRealLen;
        disease.dReaWidth = box.dReaWidth;
        disease.dArea = box.dArea;
        // 采用大框同样的输入精度检查正常的门槛过滤，与无可用面积区分。
        double dRoundedLength = std::round(dBoxLength * 100.0) / 100.0;
        double dRoundedWidth = std::round(dBoxWidth * 100.0) / 100.0;
        if (disease.dArea > 0.0)
        {
            return Measured;
        }
        if ((rule.nAreaFormula == 0 && rule.fValidArea > 0.0 && dRoundedLength * dRoundedWidth < rule.fValidArea)
            || (rule.nAreaFormula == 1 && rule.fValidLen > 0.0 && std::hypot(dRoundedLength, dRoundedWidth) < rule.fValidLen))
        {
            return BelowThreshold;
        }
        return ZeroArea;
    }

private:
    // 使用原始点的横向极值，折回、反向绘制都不改变宽度。
    template <typename Points>
    bool measureWidth(const Points& points, double dScale, double& dWidth) const
    {
        if (points.size() < 2 || !std::isfinite(dScale) || dScale <= 0.0)
        {
            return false;
        }
        double dMinX = points.front().p0.x;
        double dMaxX = dMinX;
        for (const auto& point : points)
        {
            double dX = point.p0.x;
            if (dX < dMinX)
            {
                dMinX = dX;
            }
            if (dX > dMaxX)
            {
                dMaxX = dX;
            }
        }
        dWidth = (dMaxX - dMinX) * dScale;
        return std::isfinite(dWidth);
    }

    // 不清除原始尺寸，避免丢失历史折线的几何证据。
    template <typename Disease>
    void clearMeasurements(Disease& disease) const
    {
        disease.dRealLen = 0.0;
        disease.dReaWidth = 0.0;
        disease.dArea = 0.0;
    }
};
