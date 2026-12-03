#pragma once
#include <QMap>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

namespace hnCommon
{
    // 自动化模式按真实边缘间距合并记录，不新增连接小框或移动原始坐标。
    class hnAutomaticDiseaseMerge
    {
    public:
        template<class Disease>
        std::vector<Disease> merge(const std::vector<Disease>& source, int imageHeight,
            double scaleX, double scaleY, double imageInterval, int horizontalPixels,
            int verticalPixels, bool includeSameImage) const
        {
            if (source.size() < 2 || imageHeight <= 0 || !std::isfinite(scaleX) || !std::isfinite(scaleY)
                || scaleX <= 0 || scaleY <= 0 || !std::isfinite(imageInterval) || imageInterval <= 0
                || horizontalPixels < 0 || verticalPixels < 0) return source;
            int count = static_cast<int>(source.size());
            QVector<QVector<QRectF>> cells(count);
            QVector<QRectF> bounds(count);
            QVector<int> parents(count);
            std::vector<std::pair<double, int>> order;
            for (int i = 0; i < count; i++)
            {
                parents[i] = i;
                for (const auto& rect : source[i].vec2dRect)
                {
                    const decltype(rect.p0)* points[] = { &rect.p0, &rect.p1, &rect.p2, &rect.p3 };
                    double left = points[0]->x * scaleX, right = left;
                    double top = points[0]->m_dmi + (imageHeight - points[0]->y) * scaleY, bottom = top;
                    for (int p = 1; p < 4; p++)
                    {
                        double x = points[p]->x * scaleX;
                        double y = points[p]->m_dmi + (imageHeight - points[p]->y) * scaleY;
                        left = qMin(left, x); right = qMax(right, x);
                        top = qMin(top, y); bottom = qMax(bottom, y);
                    }
                    QRectF cell(QPointF(left, top), QPointF(right, bottom));
                    if (!cell.isValid()) continue;
                    cells[i].append(cell);
                    bounds[i] = bounds[i].united(cell);
                }
                order.push_back(std::make_pair(bounds[i].top(), i));
            }
            std::sort(order.begin(), order.end());
            double maxX = horizontalPixels * scaleX + 1e-9;
            double maxY = verticalPixels * scaleY + 1e-9;
            for (int a = 0; a < count; a++)
            {
                int i = order[a].second;
                for (int b = a + 1; b < count; b++)
                {
                    int j = order[b].second;
                    if (bounds[j].top() > bounds[i].bottom() + maxY) break;
                    if (root(parents, i) == root(parents, j) || !sameGroup(source[i], source[j])) continue;
                    // 图像间隔独立使用采集长度，不能与道路有效宽度混用。
                    double interval = std::abs(source[i].dDmi - source[j].dDmi);
                    if (interval < 0.01)
                    {
                        if (!includeSameImage) continue;
                    }
                    else if (std::abs(interval - imageInterval) > 0.01) continue;
                    if (!withinThreshold(bounds[i], bounds[j], maxX, maxY)) continue;
                    bool connected = false;
                    for (const QRectF& first : cells[i])
                    {
                        for (const QRectF& second : cells[j])
                        {
                            if (withinThreshold(first, second, maxX, maxY)) { connected = true; break; }
                        }
                        if (connected) break;
                    }
                    if (connected) parents[root(parents, j)] = root(parents, i);
                }
            }
            QMap<int, int> memberCounts;
            for (int i = 0; i < count; i++) memberCounts[root(parents, i)]++;
            std::vector<Disease> result;
            QMap<int, int> groups;
            QVector<QSet<QString>> seen;
            for (int i = 0; i < count; i++)
            {
                int group = root(parents, i);
                if (memberCounts.value(group) == 1)
                {
                    result.push_back(source[i]); seen.append(QSet<QString>()); continue;
                }
                int target = groups.value(group, -1);
                if (target < 0)
                {
                    target = static_cast<int>(result.size()); groups.insert(group, target);
                    result.push_back(source[i]); result.back().vec2dRect.clear();
                    result.back().vec3dRect.clear(); seen.append(QSet<QString>());
                }
                for (const auto& rect : source[i].vec2dRect)
                {
                    QString key;
                    const decltype(rect.p0)* points[] = { &rect.p0, &rect.p1, &rect.p2, &rect.p3 };
                    for (int p = 0; p < 4; p++) key += QStringLiteral("%1,%2,%3;").arg(points[p]->x).arg(points[p]->y).arg(points[p]->m_dmi);
                    if (seen[target].contains(key)) continue;
                    seen[target].insert(key); result[target].vec2dRect.push_back(rect);
                }
            }
            for (Disease& disease : result)
            {
                disease.nRectCnt = static_cast<int>(disease.vec2dRect.size());
                disease.n3dCnt = static_cast<int>(disease.vec3dRect.size());
            }
            return result;
        }

    private:
        // 连通分量允许连续多张图片传递合并，但每一条连接均须通过实际间距判断。
        int root(QVector<int>& parents, int index) const
        {
            while (parents[index] != index)
            {
                parents[index] = parents[parents[index]];
                index = parents[index];
            }
            return index;
        }
        bool withinThreshold(const QRectF& first, const QRectF& second, double maxX, double maxY) const
        {
            double x = qMax(0.0, qMax(first.left(), second.left()) - qMin(first.right(), second.right()));
            double y = qMax(0.0, qMax(first.top(), second.top()) - qMin(first.bottom(), second.bottom()));
            return x <= maxX && y <= maxY;
        }
        template<class Disease>
        bool sameGroup(const Disease& first, const Disease& second) const
        {
            return first.nDrawType == second.nDrawType && first.nLevel == second.nLevel
                && first.nRSurfaceType == second.nRSurfaceType
                && std::strcmp(first.strDiseaseTableName, second.strDiseaseTableName) == 0
                && std::strcmp(first.strRoadStandard, second.strRoadStandard) == 0
                && std::strcmp(first.strRemark, second.strRemark) == 0;
        }
    };
}
