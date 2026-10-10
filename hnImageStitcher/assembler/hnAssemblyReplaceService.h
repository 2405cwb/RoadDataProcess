#ifndef HNASSEMBLYREPLACESERVICE_H
#define HNASSEMBLYREPLACESERVICE_H

#include "hnAssemblyIO.h"
#include <QJsonObject>
#include <functional>

struct hnAssemblyReplaceResult
{
    hnAssemblyReplaceResult() : bReplaced(false), bCleanupPending(false), bCanceled(false) {}
    bool bReplaced;
    bool bCleanupPending;
    bool bCanceled;
    QString qstrError;
    QString qstrResidual;
};

typedef std::function<void(const QString &, int, int, const QString &)> hnAssemblyStageProgress;

// 仅操作项目 RoadImg 内的固定目录，日志先落盘再改名；提交前可回滚。
class hnAssemblyReplaceService
{
public:
    hnAssemblyReplaceService() : m_nCleanupDone(0), m_nCleanupTotal(0) {}
    virtual ~hnAssemblyReplaceService() {}
    bool validateLocation(const QString &project, QString *error) const;
    bool snapshot(const QString &project, QMap<QString, QString> *files, QString *error) const;
    bool preflight(const QString &project, QString *error) const;
    bool snapshotBackup(const QString &project, QMap<QString, QString> *files, QString *error) const;
    bool preflightBackup(const QString &project, QString *error) const;
    bool recoverRebuild(const QString &project, QString *error);
    // 0 无日志或已回滚，1 已完成，2 已提交但完成标记未写完，-1 恢复失败。
    int recover(const QString &project, QString *error, QString *residual,
        const hnAssemblyStageProgress &progress = hnAssemblyStageProgress());
    hnAssemblyReplaceResult replace(const hnAssemblyProject &project,
        const std::function<void(const QString &)> &stage = std::function<void(const QString &)>(),
        const std::function<bool()> &canceled = std::function<bool()>(),
        hnAssemblyPerformance *performance = 0,
        const hnAssemblyStageProgress &progress = hnAssemblyStageProgress());

protected:
    virtual bool renameDirectory(const QString &source, const QString &target);
    virtual bool removeTree(const QString &path);
    virtual bool writeJournal(const QString &road, const QJsonObject &journal);
    virtual bool writeRebuildJournal(const QString &road, const QJsonObject &journal);

private:
    bool isLink(const QString &path) const;
    bool safeRoad(const QString &project, QString *road, QString *error) const;
    bool collect(const QString &root, const QString &relative, QMap<QString, QString> *files, QString *error) const;
    bool verify(const hnAssemblyProject &project, QString *error, hnAssemblyPerformance *performance, const std::function<bool()> &canceled) const;
    bool copyTree(const QString &source, const QString &target, const std::function<bool()> &canceled,
        QString *error, int *done, int total);
    bool move(const QString &source, const QString &target, QString *error);
    QStringList sources(const QString &road, const QJsonObject &journal) const;
    QStringList targets(const QString &road, const QJsonObject &journal) const;
    bool rollback(const QString &road, QJsonObject journal, QString *error);
    hnAssemblyReplaceResult replaceBackup(const hnAssemblyProject &project,
        const std::function<void(const QString &)> &stage, const std::function<bool()> &canceled,
        hnAssemblyPerformance *performance, const hnAssemblyStageProgress &progress);
    hnAssemblyStageProgress m_stageProgress;
    QString m_qstrRenameError;
    int m_nCleanupDone;
    int m_nCleanupTotal;
};
#endif
