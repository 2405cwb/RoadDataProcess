#pragma once
#include <QMap>
#include <QSharedPointer>
#include <QString>
#include <QVector>

// 使用统一的相对秒数，避免相机默认日期和 GPS 日期不同导致整段外推。
struct hnGpsEmergencyPoint
{
    double seconds, longitude, latitude, mile;
};

struct hnGpsEmergencyPlan
{
    double offsetSeconds, rmsMeters, maxMeters;
    QMap<QString, QByteArray> sourceHashes, outputHashes;
    QMap<QString, bool> outputExisted;
    hnGpsEmergencyPlan() : offsetSeconds(0), rmsMeters(0), maxMeters(0) {}
};

// 只生成候选，不改原始文件。写入和确认由既有匹配事务及批量窗口管理。
class hnGpsEmergencyRecoveryTool
{
public:
    bool isTimeMismatch(const QVector<hnGpsEmergencyPoint>& gps, const QVector<hnGpsEmergencyPoint>& sync) const;
    QSharedPointer<hnGpsEmergencyPlan> fit(const QVector<hnGpsEmergencyPoint>& gps,
        const QVector<hnGpsEmergencyPoint>& sync, QString& qstrError) const;
    bool hashFile(const QString& qstrPath, QByteArray& hash) const;
    bool lengthFile(const QString& qstrPath, double& dLength) const;
    // 以工程行驶里程为基准，验证同一份最终匹配成果。
    bool checkProjectTrack(const QString& qstrPath, double dProjectDmi, QString& qstrNote) const;
    double lengthInWindow(const QVector<hnGpsEmergencyPoint>& gps, double begin, double end) const;
    QString syncFolder(const QString& qstrRoot, const QString& qstrModule) const;
private:
    double distance(const hnGpsEmergencyPoint& a, const hnGpsEmergencyPoint& b) const;
    double at(const QVector<double>& times, const QVector<double>& distances, double dTime) const;
    double score(const QVector<double>& times, const QVector<double>& distances,
        const QVector<hnGpsEmergencyPoint>& sync, double dOffset) const;
};
