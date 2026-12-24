#pragma once
#include "../hnCommon/hnDiseaseFrameMile.h"
#include <cmath>
#include <limits>

namespace hnCommon
{
    // 小框以原图行号保存。只在计量期间换到拼接方向，写库、回显仍用原图顶点。
    template<class Disease>
    class hnCellRowScope
    {
    public:
        hnCellRowScope(Disease& disease, int nHeight, bool bForward)
            : m_disease(disease), m_nHeight(nHeight), m_bReverse(bForward && disease.nDrawType == 1 && nHeight > 0)
        {
            reverseRows();
        }

        ~hnCellRowScope()
        {
            reverseRows();
        }

    private:
        hnCellRowScope(const hnCellRowScope&) = delete;
        hnCellRowScope& operator=(const hnCellRowScope&) = delete;

        void reverseRows()
        {
            if (!m_bReverse)
            {
                return;
            }
            for (auto& rect : m_disease.vec2dRect)
            {
                for (auto point : { &rect.p0, &rect.p1, &rect.p2, &rect.p3 })
                {
                    point->y = m_nHeight - 1 - point->y;
                }
            }
        }

        Disease& m_disease;
        int m_nHeight;
        bool m_bReverse;
    };

    // 按已保存的原图坐标计算小框里程，避免首帧兼容大图坐标无法反查图名。
    class hnLittleFrameMileRange
    {
    public:
        // 模板仅依赖病害记录的几何和里程字段，不依赖界面或数据库连接。
        template<class Disease>
        bool update(Disease& disease, int imageHeight, double meterPerPixel) const
        {
            if (disease.nDrawType != 1 || disease.vec2dRect.empty() || imageHeight <= 0
                || !std::isfinite(meterPerPixel) || meterPerPixel <= 0.0)
            {
                return false;
            }
            double beginMile = (std::numeric_limits<double>::max)();
            double endMile = -(std::numeric_limits<double>::max)();
            for (const auto& rect : disease.vec2dRect)
            {
                const decltype(rect.p0)* points[] = { &rect.p0, &rect.p1, &rect.p2, &rect.p3 };
                for (int i = 0; i < 4; i++)
                {
                    // 零里程是合法首帧；原图坐标已消除显示镜像，不再翻转。
                    if (points[i]->m_dmi < 0 || points[i]->y < 0 || points[i]->y > imageHeight)
                    {
                        return false;
                    }
                    double mile = hnCommon::hnDiseaseFrameMile().restore(points[i]->m_dmi, imageHeight * meterPerPixel) + (imageHeight - points[i]->y) * meterPerPixel;
                    if (mile < beginMile) beginMile = mile;
                    if (mile > endMile) endMile = mile;
                }
            }
            // 无纵向跨度的异常几何继续交给原来的无效记录过滤逻辑。
            if (beginMile >= endMile || !std::isfinite(endMile))
            {
                return false;
            }
            disease.dDmiStart = beginMile;
            disease.dDmiEnd = endMile;
            disease.dMileage = (beginMile + endMile) * 0.5;
            return true;
        }
    };
}
