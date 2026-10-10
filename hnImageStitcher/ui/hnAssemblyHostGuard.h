#pragma once

#include <QStringList>

// 宿主正在读取的工程目录不能同时执行相机目录替换。
class hnAssemblyHostGuard
{
public:
    QStringList conflictingProjects(const QString& qstrInput, const QStringList& loadedProjects) const;
private:
    QString normalizedPath(const QString& qstrPath) const;
};
