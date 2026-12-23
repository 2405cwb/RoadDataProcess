#pragma once

#include <cmath>
#include <QMap>
#include <QString>

namespace hnCommon
{
    // VecRect 中的帧起点是截断到整米的旧字段，不能按任意里程向前找图。
    class hnDiseaseFrameMile
    {
    public:
        double restore(double dStored, double dStep) const
        {
            // 只有步长至少一米、且候选帧截断后与原值相同，才能唯一还原。
            if (dStored <= 0 || !std::isfinite(dStored) || dStored != std::floor(dStored)
                || !std::isfinite(dStep) || dStep < 1 || dStep == std::floor(dStep)) return dStored;
            const double dFrame = std::ceil(dStored / dStep) * dStep;
            return std::floor(dFrame) == dStored ? dFrame : dStored;
        }

        QMap<double, QString>::const_iterator find(const QMap<double, QString>& frames, double dStored) const
        {
            // 优先匹配实际帧表的精确起点或唯一落在同一个整米区间内的帧。
            auto it = frames.lowerBound(dStored);
            if (it != frames.constEnd())
            {
                if (it.key() == dStored) return it;
                if (dStored >= 0 && std::floor(it.key()) == dStored)
                {
                    auto next = it;
                    next++;
                    if (next == frames.constEnd() || next.key() >= dStored + 1) return it;
                }
            }
            // 非帧起点和存在歧义的旧数据沿用原有的前一桩定位。
            if (it == frames.constBegin()) return frames.constEnd();
            return --it;
        }
    };
}
