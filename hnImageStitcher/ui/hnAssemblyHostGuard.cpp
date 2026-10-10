#include "hnAssemblyHostGuard.h"
#include "hnAssemblyIO.h"
#include <QDir>
#include <QFileInfo>

QString hnAssemblyHostGuard::normalizedPath(const QString& qstrPath) const
{
    // 消除相对路径和目录联接的别名，Windows 下按不区分大小写比较。
    if (qstrPath.trimmed().isEmpty()) return QString();
    QFileInfo info(qstrPath);
    QString qstrNormalized = info.canonicalFilePath();
    if (qstrNormalized.isEmpty()) qstrNormalized = info.absoluteFilePath();
    return QDir::cleanPath(QDir::fromNativeSeparators(qstrNormalized));
}

QStringList hnAssemblyHostGuard::conflictingProjects(const QString& qstrInput, const QStringList& loadedProjects) const
{
    // 与拼接引擎使用同一项目扫描规则，父目录批处理也逐个核对。
    QStringList conflicts;
    QStringList targets = hnAssemblyIO().findProjects(qstrInput);
    for (int i = 0; i < targets.size(); i++)
    {
        QString qstrTarget = normalizedPath(targets.at(i));
        for (int j = 0; j < loadedProjects.size(); j++)
        {
            QString qstrLoaded = normalizedPath(loadedProjects.at(j));
            if (qstrLoaded.isEmpty()) continue;
            if (qstrTarget.compare(qstrLoaded, Qt::CaseInsensitive) == 0 ||
                qstrTarget.startsWith(qstrLoaded + QLatin1Char('/'), Qt::CaseInsensitive) ||
                qstrLoaded.startsWith(qstrTarget + QLatin1Char('/'), Qt::CaseInsensitive))
            {
                conflicts.append(QDir::toNativeSeparators(targets.at(i)));
                break;
            }
        }
    }
    return conflicts;
}
