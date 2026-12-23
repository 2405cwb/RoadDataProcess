#pragma once
#include <QRect>
#include <QRegion>
#include <QSet>
#include <QString>
#include <QVector>
#include <QtMath>
#include <cmath>
#include <limits>
#include "hnLittleFrameMileRange.h"

namespace hnCommon
{
    // 识别网格只负责定位；有效区域和当前物理比例负责裁剪与计量。
    class hnLineCameraDiseaseGeometry
    {
    public:
        QVector<QRect> decode(const QString& indices, int imageWidth, int imageHeight,
            double sourceWidthMeters, int validLeft, int validRight) const
        {
            QVector<QRect> result;
            if (imageWidth <= 0 || imageHeight <= 0 || !std::isfinite(sourceWidthMeters)
                || sourceWidthMeters < 0.1 || validLeft < 0 || validRight > imageWidth || validLeft >= validRight)
            {
                return result;
            }
            // 例如 3.75 米按 37.5 计算格宽，但只编排 37 列；纵向固定 20 行。
            double columnsExact = sourceWidthMeters * 10.0;
            if (columnsExact > imageWidth) return result;
            int columns = static_cast<int>(qFloor(columnsExact + 1e-9));
            double pixelWidth = imageWidth / columnsExact;
            double pixelHeight = imageHeight / 20.0;
            QSet<int> seen;
            const QStringList tokens = indices.split(QLatin1Char('-'), QString::SkipEmptyParts);
            for (const QString& token : tokens)
            {
                bool ok = false;
                int index = token.toInt(&ok);
                if (!ok || index < 0 || index >= columns * 20 || seen.contains(index)) continue;
                seen.insert(index);
                int row = index / columns;
                int column = index % columns;
                // 各边界分别取整，避免先取整格宽再累加产生漂移。
                int left = qMax(validLeft, qRound(column * pixelWidth));
                int right = qMin(validRight, qRound((column + 1) * pixelWidth));
                int top = qRound(row * pixelHeight);
                int bottom = qRound((row + 1) * pixelHeight);
                if (left < right && top < bottom) result.append(QRect(QPoint(left, top), QPoint(right, bottom)));
            }
            return result;
        }

        // 按原图矩形的并集计量；重复框和合并后的重叠框不得重复计面积。
        template<class Disease>
        bool update(Disease& disease, int imageHeight, double meterPerPixelX,
            double meterPerPixelY, double currentRoadWidth) const
        {
            if (disease.nDrawType != 1 || disease.vec2dRect.empty() || imageHeight <= 0
                || !std::isfinite(meterPerPixelX) || !std::isfinite(meterPerPixelY)
                || meterPerPixelX <= 0.0 || meterPerPixelY <= 0.0 || currentRoadWidth <= 0.0)
            {
                return false;
            }
            // 每个小框独立还原帧起点，跨图面积和里程使用相同坐标。
            const double dStep = imageHeight * meterPerPixelY;
            const hnDiseaseFrameMile frames;
            double baseMile = frames.restore(disease.vec2dRect.front().p0.m_dmi, dStep);
            for (const auto& rect : disease.vec2dRect)
            {
                const decltype(rect.p0)* points[] = { &rect.p0, &rect.p1, &rect.p2, &rect.p3 };
                for (int i = 0; i < 4; i++) baseMile = qMin(baseMile, frames.restore(points[i]->m_dmi, dStep));
            }
            QRegion covered;
            int minX = (std::numeric_limits<int>::max)();
            int maxX = 0;
            for (const auto& rect : disease.vec2dRect)
            {
                int left = (std::numeric_limits<int>::max)();
                int right = 0;
                int top = (std::numeric_limits<int>::max)();
                int bottom = 0;
                const decltype(rect.p0)* points[] = { &rect.p0, &rect.p1, &rect.p2, &rect.p3 };
                for (int i = 0; i < 4; i++)
                {
                    if (points[i]->x < 0 || points[i]->y < 0 || points[i]->y > imageHeight) return false;
                    double globalY = (frames.restore(points[i]->m_dmi, dStep) - baseMile) / meterPerPixelY + imageHeight - points[i]->y;
                    if (!std::isfinite(globalY) || globalY < 0.0 || globalY > 2000000000.0) return false;
                    int y = qRound(globalY);
                    left = qMin(left, points[i]->x);
                    right = qMax(right, points[i]->x);
                    top = qMin(top, y);
                    bottom = qMax(bottom, y);
                }
                if (left >= right || top >= bottom) continue;
                // QRegion 使用宽高构造，避免 QRect 包含右下像素造成面积多一行或一列。
                covered += QRect(left, top, right - left, bottom - top);
                minX = qMin(minX, left);
                maxX = qMax(maxX, right);
            }
            hnLittleFrameMileRange mileRange;
            if (covered.isEmpty() || !mileRange.update(disease, imageHeight, meterPerPixelY)) return false;
            double pixelArea = 0.0;
            for (const QRect& rect : covered.rects()) pixelArea += static_cast<double>(rect.width()) * rect.height();
            disease.dRoadWidth = currentRoadWidth;
            disease.nPixelWid = maxX - minX;
            disease.dWidth = disease.nPixelWid * meterPerPixelX;
            disease.dLength = disease.dDmiEnd - disease.dDmiStart;
            disease.nPixelLen = qRound(disease.dLength / meterPerPixelY);
            disease.dReaWidth = disease.dWidth;
            disease.dRealLen = disease.dLength;
            disease.dArea = pixelArea * meterPerPixelX * meterPerPixelY;
            disease.nRectCnt = static_cast<int>(disease.vec2dRect.size());
            disease.dDmi = baseMile;
            return true;
        }
    };
}
