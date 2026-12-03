#pragma once
#include <QtCore>
#include <vector>
#include <string>
#include <functional>

// 一致性快照、空库发布和配置写入，与窗口交互分开。
class hnResultDbOperations
{
public:
    typedef std::function<void(const QString&)> StageCallback;
    QString normalizedPath(const QString& path) const;
    bool samePath(const QString& source, const QString& target) const;
    bool validate(const QString& path, const std::vector<std::string>& tables, bool writable, QString& error) const;
    bool createBlank(const QString& source, const QString& target, const std::vector<std::string>& tables,
        QString& backup, QString& error, const StageCallback& stage = StageCallback()) const;
    bool setNextDatabase(const QString& directory, const QString& path, QString& error) const;
    QString nextDatabase(const QString& directory) const;
    bool snapshot(const QString& source, const QString& target, QString& error) const;
private:
    bool publishFile(const QString& source, const QString& target, QString& error) const;
};
