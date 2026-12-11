#include "hnGpsEmergencyRecoveryTool.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>
#include <QtMath>
#include <algorithm>
#include <limits>

// 经纬度使用球面距离，和二维版本保持同一米制计算口径。
double hnGpsEmergencyRecoveryTool::distance(const hnGpsEmergencyPoint& a, const hnGpsEmergencyPoint& b) const
{
    double dLat = qDegreesToRadians(b.latitude - a.latitude);
    double dLon = qDegreesToRadians(b.longitude - a.longitude);
    double dQ = qPow(qSin(dLat / 2), 2) + qCos(qDegreesToRadians(a.latitude)) * qCos(qDegreesToRadians(b.latitude)) * qPow(qSin(dLon / 2), 2);
    return 6371000 * 2 * qAsin(qSqrt(qBound(0.0, dQ, 1.0)));
}

// 仅接受整个时间区间相隔超过十秒，正常重叠以及普通长度异常不进入应急流程。
bool hnGpsEmergencyRecoveryTool::isTimeMismatch(const QVector<hnGpsEmergencyPoint>& gps, const QVector<hnGpsEmergencyPoint>& sync) const
{
    if (gps.size() < 2 || sync.size() < 2) return false;
    double dGpsMin = gps.first().seconds, dGpsMax = dGpsMin;
    double dSyncMin = sync.first().seconds, dSyncMax = dSyncMin;
    for (const auto& point : gps) { dGpsMin = qMin(dGpsMin, point.seconds); dGpsMax = qMax(dGpsMax, point.seconds); }
    for (const auto& point : sync) { dSyncMin = qMin(dSyncMin, point.seconds); dSyncMax = qMax(dSyncMax, point.seconds); }
    return dSyncMax < dGpsMin - 10 || dSyncMin > dGpsMax + 10;
}

double hnGpsEmergencyRecoveryTool::lengthInWindow(const QVector<hnGpsEmergencyPoint>& gps, double begin, double end) const
{
    double length = 0.0;
    for (int index = 1; index < gps.size(); ++index)
    {
        const auto& previous = gps.at(index - 1);
        const auto& next = gps.at(index);
        const double clippedBegin = qMax(begin, previous.seconds);
        const double clippedEnd = qMin(end, next.seconds);
        if (clippedBegin >= clippedEnd) continue;
        const double duration = next.seconds - previous.seconds;
        const double firstFraction = (clippedBegin - previous.seconds) / duration;
        const double lastFraction = (clippedEnd - previous.seconds) / duration;
        const double longitudeDelta = next.longitude - previous.longitude;
        const double latitudeDelta = next.latitude - previous.latitude;
        const hnGpsEmergencyPoint first = { clippedBegin, previous.longitude + firstFraction * longitudeDelta,
            previous.latitude + firstFraction * latitudeDelta, 0.0 };
        const hnGpsEmergencyPoint last = { clippedEnd, previous.longitude + lastFraction * longitudeDelta,
            previous.latitude + lastFraction * latitudeDelta, 0.0 };
        length += distance(first, last);
    }
    return length;
}

// 二分查询候选时刻的累计路程；应急拟合禁止区间外推。
double hnGpsEmergencyRecoveryTool::at(const QVector<double>& times, const QVector<double>& distances, double dTime) const
{
    if (dTime < times.first() - 0.000001 || dTime > times.last() + 0.000001) return std::numeric_limits<double>::infinity();
    int nIndex = int(std::lower_bound(times.constBegin(), times.constEnd(), dTime) - times.constBegin());
    if (nIndex == 0) return distances.first();
    if (nIndex >= times.size()) return distances.last();
    return distances[nIndex - 1] + (distances[nIndex] - distances[nIndex - 1]) * (dTime - times[nIndex - 1]) / (times[nIndex] - times[nIndex - 1]);
}

// 搜索使用最多128个均匀样本，结果仍以全部记录检查，不假定整段匀速。
double hnGpsEmergencyRecoveryTool::score(const QVector<double>& times, const QVector<double>& distances,
    const QVector<hnGpsEmergencyPoint>& sync, double dOffset) const
{
    int nCount = qMin(128, sync.size());
    double dSum = 0;
    for (int i = 0; i < nCount; i++)
    {
        int nIndex = int(qint64(i) * (sync.size() - 1) / (nCount - 1));
        double dError = at(times, distances, sync[nIndex].seconds + dOffset) - sync[nIndex].mile;
        dSum += dError * dError;
    }
    return dSum / nCount;
}

// 保守筛选：记录量、连续性、里程范围、跳点、候选唯一性、全段残差均通过才允许确认。
QSharedPointer<hnGpsEmergencyPlan> hnGpsEmergencyRecoveryTool::fit(const QVector<hnGpsEmergencyPoint>& gps,
    const QVector<hnGpsEmergencyPoint>& sync, QString& qstrError) const
{
    QSharedPointer<hnGpsEmergencyPlan> empty;
    qstrError.clear();
    if (!isTimeMismatch(gps, sync)) { qstrError = QStringLiteral("时间没有明显错位，无需应急估算。"); return empty; }
    if (gps.size() < 20 || sync.size() < 20 || gps.size() > 100000 || sync.size() > 200000)
    { qstrError = QStringLiteral("记录数量不适合应急估算，请联系售后。"); return empty; }
    QVector<double> times, distances;
    double dTotal = 0;
    for (int i = 0; i < gps.size(); i++)
    {
        const auto& point = gps[i];
        if (!qIsFinite(point.seconds) || !qIsFinite(point.latitude) || !qIsFinite(point.longitude)
            || qAbs(point.latitude) > 90 || qAbs(point.longitude) > 180)
        { qstrError = QStringLiteral("GPS 存在无效坐标，不能应急恢复。"); return empty; }
        if (i > 0)
        {
            double dSeconds = point.seconds - gps[i - 1].seconds;
            double dDistance = distance(gps[i - 1], point);
            if (dSeconds <= 0 || dSeconds > 5 || dDistance / dSeconds > 60)
            { qstrError = QStringLiteral("GPS 时间异常、缺测或跳点，不能应急恢复。"); return empty; }
            dTotal += dDistance;
        }
        times.append(point.seconds); distances.append(dTotal);
    }
    for (int i = 0; i < sync.size(); i++)
    {
        if (!qIsFinite(sync[i].seconds) || !qIsFinite(sync[i].mile)
            || (i > 0 && (sync[i].seconds <= sync[i - 1].seconds || sync[i].mile <= sync[i - 1].mile)))
        { qstrError = QStringLiteral("同步时间或编码器异常，不能应急恢复。"); return empty; }
    }
    double dSpan = sync.last().mile - sync.first().mile;
    if (dTotal <= 0 || dSpan < 50 || sync.last().seconds - sync.first().seconds < 20 || sync.first().mile < 0
        || sync.first().mile > 10 || dSpan / dTotal < 0.9 || dSpan / dTotal > 1.1)
    { qstrError = QStringLiteral("两套路程范围不一致或路程不足，不能应急恢复。"); return empty; }
    double dLower = times.first() - sync.first().seconds, dUpper = times.last() - sync.last().seconds;
    if (dUpper < dLower || dUpper - dLower > 1200)
    { qstrError = QStringLiteral("无法可靠确定完整 GPS 对应区间。"); return empty; }
    double dStep = qMax(0.1, (dUpper - dLower) / 10000), dBest = dLower;
    double dBestScore = std::numeric_limits<double>::infinity();
    for (double shift = dLower; shift <= dUpper; shift += dStep)
    {
        double value = score(times, distances, sync, shift);
        if (value < dBestScore) { dBestScore = value; dBest = shift; }
    }
    double dEnd = qMin(dUpper, dBest + dStep), dStart = qMax(dLower, dBest - dStep);
    for (double shift = dStart; shift <= dEnd; shift += 0.01)
    {
        double value = score(times, distances, sync, shift);
        if (value < dBestScore) { dBestScore = value; dBest = shift; }
    }
    for (double shift = dLower; shift <= dUpper; shift += dStep)
    {
        if (qAbs(shift - dBest) > 2 && qSqrt(score(times, distances, sync, shift)) <= qSqrt(dBestScore) + 0.5)
        { qstrError = QStringLiteral("多个时间候选过于接近，不能可靠应急恢复。"); return empty; }
    }
    double dSum = 0, dMax = 0;
    for (const auto& point : sync)
    {
        double value = qAbs(at(times, distances, point.seconds + dBest) - point.mile);
        dSum += value * value; dMax = qMax(dMax, value);
    }
    double dRms = qSqrt(dSum / sync.size());
    if (!qIsFinite(dRms) || dRms > qMin(10.0, qMax(3.0, dSpan * 0.01)) || dMax > qMin(25.0, qMax(8.0, dSpan * 0.02)))
    { qstrError = QStringLiteral("全段拟合误差过大，不能应急恢复。"); return empty; }
    QSharedPointer<hnGpsEmergencyPlan> result(new hnGpsEmergencyPlan);
    result->offsetSeconds = dBest; result->rmsMeters = dRms; result->maxMeters = dMax;
    return result;
}

// 检查确认前后输入和原成果是否变化，读取失败必须显式返回 false。
bool hnGpsEmergencyRecoveryTool::hashFile(const QString& qstrPath, QByteArray& hash) const
{
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QCryptographicHash digest(QCryptographicHash::Sha256);
    if (!digest.addData(&file)) return false;
    hash = digest.result(); return true;
}

// 校验最终成果文件的实际轨迹长度，不能只凭拟合分数宣告成功。
bool hnGpsEmergencyRecoveryTool::lengthFile(const QString& qstrPath, double& dLength) const
{
    dLength = 0;
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream stream(&file); hnGpsEmergencyPoint previous; bool bPrevious = false;
    while (!stream.atEnd())
    {
        QString line = stream.readLine().trimmed(); if (line.isEmpty()) continue;
        QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s+")), QString::SkipEmptyParts);
        if (fields.size() < 4) return false;
        bool bLon = false, bLat = false; hnGpsEmergencyPoint point;
        point.longitude = fields[1].toDouble(&bLon); point.latitude = fields[2].toDouble(&bLat);
        if (!bLon || !bLat || !qIsFinite(point.longitude) || !qIsFinite(point.latitude) || qAbs(point.latitude) > 90 || qAbs(point.longitude) > 180) return false;
        if (bPrevious) dLength += distance(previous, point);
        previous = point; bPrevious = true;
    }
    return bPrevious && stream.status() == QTextStream::Ok;
}

bool hnGpsEmergencyRecoveryTool::checkProjectTrack(const QString& qstrPath, double dProjectDmi, QString& qstrNote) const
{
    // 工程行驶里程是验收分母，不使用原始 GPS 折线长度或起终桩号之差。
    if (!(dProjectDmi > 0) || !qIsFinite(dProjectDmi))
    {
        qstrNote = QStringLiteral("工程行驶里程无效。");
        return false;
    }
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        qstrNote = QStringLiteral("匹配轨迹无法读取。");
        return false;
    }
    QTextStream stream(&file);
    QRegularExpression whitespace(QStringLiteral("\\s+"));
    hnGpsEmergencyPoint previous = {};
    double dLength = 0.0;
    int nCount = 0;
    while (!stream.atEnd())
    {
        const QStringList fields = stream.readLine().trimmed().split(whitespace, QString::SkipEmptyParts);
        if (fields.isEmpty())
        {
            continue;
        }
        if (fields.size() < 6)
        {
            qstrNote = QStringLiteral("匹配轨迹包含无效的坐标或累计里程。");
            return false;
        }
        bool bLon = false, bLat = false, bDmi = false;
        hnGpsEmergencyPoint point = {};
        point.longitude = fields.at(1).toDouble(&bLon);
        point.latitude = fields.at(2).toDouble(&bLat);
        point.mile = fields.at(4).toDouble(&bDmi);
        if (!bLon || !bLat || !bDmi || !qIsFinite(point.longitude) || !qIsFinite(point.latitude) ||
            !qIsFinite(point.mile) || qAbs(point.longitude) > 180 || qAbs(point.latitude) > 90)
        {
            qstrNote = QStringLiteral("匹配轨迹包含无效的坐标或累计里程。");
            return false;
        }
        // 确认文件从工程起点开始，累计里程不回退；不以不足全程的结果通过校验。
        if ((nCount == 0 && qAbs(point.mile) > 0.001) || (nCount > 0 && point.mile <= previous.mile))
        {
            qstrNote = QStringLiteral("匹配轨迹累计里程未从工程起点连续递增。");
            return false;
        }
        if (nCount > 0)
        {
            dLength += distance(previous, point);
        }
        previous = point;
        nCount++;
    }
    if (stream.status() != QTextStream::Ok || nCount < 2 || qAbs(previous.mile - dProjectDmi) > 0.001 ||
        !(dLength > 0) || !qIsFinite(dLength))
    {
        qstrNote = QStringLiteral("匹配轨迹不足，或累计里程未覆盖工程终点。");
        return false;
    }

    // 原始精度判定，显示时才保留两位小数；与二维一样包含恰好 5%。
    double dDifference = dLength - dProjectDmi;
    bool bPassed = qAbs(dDifference) <= dProjectDmi * 0.05 + 1e-8;
    qstrNote = QStringLiteral("工程行驶里程 %1 米，匹配轨迹 %2 米，差异 %3%（限值 ±5%）。")
        .arg(dProjectDmi, 0, 'f', 2).arg(dLength, 0, 'f', 2).arg(dDifference / dProjectDmi * 100.0, 0, 'f', 2);
    if (!bPassed)
    {
        qstrNote.prepend(QStringLiteral("工程里程校验未通过："));
    }
    return bPassed;
}

// 只在正常目录不存在时使用旧版留下的 SYN_ERROR，不混用新旧采集文件。
QString hnGpsEmergencyRecoveryTool::syncFolder(const QString& qstrRoot, const QString& qstrModule) const
{
    QString path = QDir(qstrRoot).filePath(qstrModule + QStringLiteral("Img/SYN"));
    if (!QDir(path).exists() && QDir(path + QStringLiteral("_ERROR")).exists()) path += QStringLiteral("_ERROR");
    return path;
}
