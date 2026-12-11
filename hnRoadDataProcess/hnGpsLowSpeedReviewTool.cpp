#include "hnGpsLowSpeedReviewTool.h"

#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <QTime>
#include <QtMath>

namespace
{
    // 与二维的路面 XRC 复核一致：一个正常帧步长、连续定位、有限的漂移范围。
    const int nDayMs = 86400000;
    const int nRolloverMs = 72000000;
    const int nMinimumPauseMs = 15000;
    const int nMaximumFixGapMs = 5000;
    const double dMaximumFrameDmi = 2.5;
    const double dMaximumRadius = 8.0;
    const double dMinimumMovingDmi = 100.0;
}

bool hnGpsLowSpeedReviewTool::review(const QString& qstrTrigger, const QString& qstrRaw, const QString& qstrMatched,
    double dEndDmi, Result& result) const
{
    // 先确认两条暂存轨迹有完整时间和工程覆盖；无覆盖时不把外推位置作为停车证据。
    QVector<Point> vecRaw, vecMatched;
    if (!readTrack(qstrRaw, false, vecRaw) || !readTrack(qstrMatched, true, vecMatched) ||
        vecMatched.first().dDmi != 0 || vecMatched.last().dDmi != dEndDmi)
    {
        return false;
    }
    qint64 nDayShift = 0;
    int nWindowCount = 0;
    for (int nDay = -1; nDay <= 1; nDay++)
    {
        qint64 nShift = qint64(nDay) * nDayMs;
        if (vecRaw.first().nTime <= vecMatched.first().nTime + nShift &&
            vecRaw.last().nTime >= vecMatched.last().nTime + nShift)
        {
            nDayShift = nShift;
            nWindowCount++;
        }
    }
    if (nWindowCount != 1)
    {
        return false;
    }
    for (Point& point : vecMatched)
    {
        point.nTime += nDayShift;
    }
    for (int i = 1; i < vecRaw.size(); i++)
    {
        if (vecRaw.at(i).nTime > vecMatched.first().nTime && vecRaw.at(i - 1).nTime < vecMatched.last().nTime &&
            vecRaw.at(i).nTime - vecRaw.at(i - 1).nTime > nMaximumFixGapMs)
        {
            return false;
        }
    }

    QHash<int, Trigger> triggers;
    if (!readTriggers(qstrTrigger, triggers))
    {
        return false;
    }
    Result reviewResult = {};
    int nFix = 0;
    double dMovingDmi = 0.0;
    for (int i = 1; i < vecMatched.size(); i++)
    {
        const Point& first = vecMatched.at(i - 1);
        const Point& last = vecMatched.at(i);
        double dStep = last.dDmi - first.dDmi;
        if (!(dStep > 0 && dStep <= dMaximumFrameDmi))
        {
            return false;
        }

        // 只信任与原始 XRC 帧号及编码器增量都相符的相邻帧，不使用补帧或尾部外推。
        Trigger firstTrigger, lastTrigger;
        bool bPause = last.nTime - first.nTime >= nMinimumPauseMs &&
            findTrigger(triggers, first.nTime, firstTrigger) && findTrigger(triggers, last.nTime, lastTrigger) &&
            qint64(lastTrigger.nFrame) - firstTrigger.nFrame == 1 &&
            qint64(lastTrigger.nMillimeters) - firstTrigger.nMillimeters == dStep * 1000.0;

        Point previous = first;
        double dRaw = 0.0;
        double dRadius = 0.0;
        while (nFix < vecRaw.size() && vecRaw.at(nFix).nTime < last.nTime)
        {
            const Point& fix = vecRaw.at(nFix++);
            if (fix.nTime <= first.nTime)
            {
                continue;
            }
            dRaw += distance(previous, fix);
            if (bPause)
            {
                dRadius = qMax(dRadius, distance(first, fix));
            }
            previous = fix;
        }
        dRaw += distance(previous, last);
        double dChord = distance(first, last);
        if (bPause)
        {
            // 全程位置不能偏离起点太远；即使绕回起点，也不能把真实行驶当漂移。
            if (qMax(dRadius, dChord) > dMaximumRadius)
            {
                return false;
            }
            reviewResult.qstrExcluded.append(utc(first.nTime) + QStringLiteral("–") + utc(last.nTime));
        }
        else
        {
            reviewResult.dRawLength += dRaw;
            reviewResult.dMatchedLength += dChord;
            dMovingDmi += dStep;
        }
    }

    // 两边同时排除同一时间段，不跨段补线，且有效行驶里程和 ±10% 保持原口径。
    if (reviewResult.qstrExcluded.isEmpty() || dMovingDmi < qMax(dMinimumMovingDmi, dEndDmi * 0.5) ||
        !(reviewResult.dRawLength > 0 && reviewResult.dMatchedLength >= reviewResult.dRawLength * 0.9 &&
            reviewResult.dMatchedLength <= reviewResult.dRawLength * 1.1))
    {
        return false;
    }
    result = reviewResult;
    return true;
}

bool hnGpsLowSpeedReviewTool::readTrack(const QString& qstrPath, bool bMatched, QVector<Point>& vecPoints) const
{
    // 暂存文件中的时间按午夜展开；不接受倒序、重复时刻或不合法的坐标。
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return false;
    }
    QTextStream stream(&file);
    QRegularExpression whitespace(QStringLiteral("\\s+"));
    int nPreviousClock = -1;
    qint64 nDayOffset = 0;
    while (!stream.atEnd())
    {
        const QStringList fields = stream.readLine().trimmed().split(whitespace, QString::SkipEmptyParts);
        if (fields.isEmpty())
        {
            continue;
        }
        if (fields.size() < 4 || (bMatched && fields.size() < 6))
        {
            return false;
        }
        QTime time = QTime::fromString(fields.at(0), QStringLiteral("HHmmsszzz"));
        bool bLonOk = false, bLatOk = false, bDmiOk = true;
        Point point = {};
        point.dLon = fields.at(1).toDouble(&bLonOk);
        point.dLat = fields.at(2).toDouble(&bLatOk);
        if (bMatched)
        {
            point.dDmi = fields.at(4).toDouble(&bDmiOk);
        }
        if (!time.isValid() || !bLonOk || !bLatOk || !bDmiOk || !qIsFinite(point.dLon) || !qIsFinite(point.dLat) ||
            !qIsFinite(point.dDmi) || qAbs(point.dLon) > 180 || qAbs(point.dLat) > 90)
        {
            return false;
        }

        int nClock = time.msecsSinceStartOfDay();
        if (nPreviousClock - nClock > nRolloverMs)
        {
            nDayOffset += nDayMs;
        }
        point.nTime = nDayOffset + nClock;
        if (!vecPoints.isEmpty() && point.nTime <= vecPoints.last().nTime)
        {
            return false;
        }
        vecPoints.append(point);
        nPreviousClock = nClock;
    }
    return vecPoints.size() >= 2 && stream.status() == QTextStream::Ok;
}

bool hnGpsLowSpeedReviewTool::readTriggers(const QString& qstrPath, QHash<int, Trigger>& triggers) const
{
    // 跳过帧零心跳和坏记录；同一时间若对应不同帧或里程，则不可作为证据。
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return false;
    }
    QTextStream stream(&file);
    QSet<int> ambiguous;
    while (!stream.atEnd())
    {
        QString qstrLine = stream.readLine();
        if (!qstrLine.startsWith(QStringLiteral("%XRC,")))
        {
            continue;
        }
        const QStringList fields = qstrLine.split(QLatin1Char(','));
        if (fields.size() != 7)
        {
            continue;
        }
        bool bFrameOk = false, bDmiOk = false;
        Trigger trigger = { fields.at(1).toUInt(&bFrameOk, 16), fields.at(3).toUInt(&bDmiOk, 16) };
        QTime time = QTime::fromString(fields.at(2), QStringLiteral("HHmmsszzz"));
        if (!bFrameOk || trigger.nFrame == 0 || !bDmiOk || !time.isValid())
        {
            continue;
        }
        int nClock = time.msecsSinceStartOfDay();
        auto old = triggers.constFind(nClock);
        if (old != triggers.constEnd() && (old->nFrame != trigger.nFrame || old->nMillimeters != trigger.nMillimeters))
        {
            ambiguous.insert(nClock);
        }
        triggers.insert(nClock, trigger);
    }
    for (int nClock : ambiguous)
    {
        triggers.remove(nClock);
    }
    return triggers.size() >= 2 && stream.status() == QTextStream::Ok;
}

bool hnGpsLowSpeedReviewTool::findTrigger(const QHash<int, Trigger>& triggers, qint64 nTime, Trigger& trigger) const
{
    // 旧时间格式允许向下截断 1 ms；两个候选都存在时不猜测。
    int nClock = int(nTime % nDayMs);
    auto exact = triggers.constFind(nClock);
    auto next = triggers.constFind(nClock + 1);
    if ((exact == triggers.constEnd()) == (next == triggers.constEnd()))
    {
        return false;
    }
    if (exact != triggers.constEnd())
    {
        trigger = exact.value();
    }
    else
    {
        trigger = next.value();
    }
    return true;
}

double hnGpsLowSpeedReviewTool::distance(const Point& first, const Point& last) const
{
    // 与正式轨迹长度使用相同的球面距离和地球半径。
    double dLat = qDegreesToRadians(last.dLat - first.dLat);
    double dLon = qDegreesToRadians(last.dLon - first.dLon);
    double dTerm = qPow(qSin(dLat / 2), 2) + qCos(qDegreesToRadians(first.dLat)) *
        qCos(qDegreesToRadians(last.dLat)) * qPow(qSin(dLon / 2), 2);
    return 6371000.0 * 2.0 * qAsin(qSqrt(qBound(0.0, dTerm, 1.0)));
}

QString hnGpsLowSpeedReviewTool::utc(qint64 nTime) const
{
    // 明细沿用 UTC 时分秒，区间日期已在内部展开。
    return QTime::fromMSecsSinceStartOfDay(int(nTime % nDayMs)).toString(QStringLiteral("HH:mm:ss.zzz"));
}
