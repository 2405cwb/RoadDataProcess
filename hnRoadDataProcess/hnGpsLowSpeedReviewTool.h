#pragma once

#include <QHash>
#include <QStringList>
#include <QVector>

// 长度复核仅使用暂存成果和原始触发，不修改 GPS、坐标或桩号。
class hnGpsLowSpeedReviewTool
{
public:
    struct Result
    {
        double dRawLength;
        double dMatchedLength;
        QStringList qstrExcluded;
    };

    bool review(const QString& qstrTrigger, const QString& qstrRaw, const QString& qstrMatched,
        double dEndDmi, Result& result) const;

private:
    // 时间使用展开后的毫秒；帧号和原始编码器距离来自真实 XRC 记录。
    struct Point { qint64 nTime; double dLon, dLat, dDmi; };
    struct Trigger { quint32 nFrame, nMillimeters; };

    bool readTrack(const QString& qstrPath, bool bMatched, QVector<Point>& vecPoints) const;
    bool readTriggers(const QString& qstrPath, QHash<int, Trigger>& triggers) const;
    bool findTrigger(const QHash<int, Trigger>& triggers, qint64 nTime, Trigger& trigger) const;
    double distance(const Point& first, const Point& last) const;
    QString utc(qint64 nTime) const;
};
