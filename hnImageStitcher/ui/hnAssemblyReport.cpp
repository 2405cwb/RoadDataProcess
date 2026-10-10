#include "hnAssemblyReport.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

QJsonObject hnAssemblyReport::toJson(const hnAssemblyResult &result) const
{
    QJsonObject report;
    report.insert(QStringLiteral("total"), result.nTotal);
    report.insert(QStringLiteral("completed"), result.nCompleted);
    report.insert(QStringLiteral("resumed"), result.nResumed);
    report.insert(QStringLiteral("skipped"), result.nSkipped);
    report.insert(QStringLiteral("blackFilled"), result.nBlackFilled);
    report.insert(QStringLiteral("failedProjects"), result.nFailedProjects);
    report.insert(QStringLiteral("replacedProjects"), result.nReplacedProjects);
    report.insert(QStringLiteral("replaceFailedProjects"), result.nReplaceFailedProjects);
    report.insert(QStringLiteral("cleanupPendingProjects"), result.nCleanupPendingProjects);
    report.insert(QStringLiteral("residualDirectories"), QJsonArray::fromStringList(result.residualDirectories));
    report.insert(QStringLiteral("canceled"), result.bCanceled);
    report.insert(QStringLiteral("elapsedMs"), static_cast<double>(result.nElapsedMs));
    report.insert(QStringLiteral("messages"), QJsonArray::fromStringList(result.messages));
    report.insert(QStringLiteral("outputDirectories"), QJsonArray::fromStringList(result.outputDirectories));
    report.insert(QStringLiteral("performance"), result.performance.toJson());
    QJsonArray projects;
    for (int i = 0; i < result.projectPerformance.size(); i++)
    {
        projects.append(result.projectPerformance.at(i).toJson());
    }
    report.insert(QStringLiteral("projectPerformance"), projects);
    return report;
}

QString hnAssemblyReport::savePerformance(const hnAssemblyResult &result, QString *error) const
{
    error->clear();
    QByteArray bytes = QJsonDocument(toJson(result)).toJson();
    QString id = QUuid::createUuid().toString().remove(QLatin1Char('{')).remove(QLatin1Char('}')).left(8);
    QString name = QStringLiteral("performance-%1-%2.json")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")), id);
    QStringList directories;
    directories << QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("performance-reports"))
        << QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("performance-reports"));
    for (int i = 0; i < directories.size(); i++)
    {
        if (!QDir().mkpath(directories.at(i))) { continue; }
        QString path = QDir(directories.at(i)).filePath(name);
        QSaveFile file(path);
        file.setDirectWriteFallback(false);
        if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit())
        {
            return path;
        }
        *error = file.errorString();
    }
    if (error->isEmpty()) { *error = QStringLiteral("无法创建性能报告目录"); }
    return QString();
}
