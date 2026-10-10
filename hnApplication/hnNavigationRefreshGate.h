#pragma once

#include <QElapsedTimer>
#include <QtGlobal>

// 按刷新时间节流，而非反复重启防抖计时，保证持续拖动也能看到病害。
class hnNavigationRefreshGate
{
public:
    bool allowRefresh(bool dragging)
    {
        if (!dragging)
        {
            m_clock.invalidate();
            return true;
        }
        if (m_clock.isValid() && m_clock.elapsed() < 100) return false;
        m_clock.start();
        return true;
    }
    int delayMs() const
    {
        return m_clock.isValid() ? int(qMax<qint64>(0, 100 - m_clock.elapsed())) : 0;
    }
    void reset() { m_clock.invalidate(); }
    bool wasDragging() const { return m_clock.isValid(); }
private:
    QElapsedTimer m_clock;
};
