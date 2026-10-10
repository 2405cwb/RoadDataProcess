#include "hnAssemblyReplaceService.h"
#include "hnAssemblyTiming.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QJsonDocument>
#include <QRegExp>
#include <QSaveFile>
#include <QSet>
#include <QUuid>
#include <QThread>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#endif

bool hnAssemblyReplaceService::isLink(const QString &path) const
{
    if (QFileInfo(path).isSymLink()) { return true; }
#ifdef Q_OS_WIN
    DWORD attributes = GetFileAttributesW(reinterpret_cast<LPCWSTR>(path.utf16()));
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#else
    return false;
#endif
}

bool hnAssemblyReplaceService::safeRoad(const QString &project, QString *road, QString *error) const
{
    // 所有父目录也检查，防止经由项目上级目录联接操作其他位置。
    QString ancestor = QFileInfo(project).absoluteFilePath();
    for (;;)
    {
        if (isLink(ancestor)) { *error = QStringLiteral("项目路径包含目录链接：%1").arg(ancestor); return false; }
        QString parent = QFileInfo(ancestor).absolutePath();
        if (parent == ancestor) { break; }
        ancestor = parent;
    }
    *road = QDir(project).absoluteFilePath(QStringLiteral("RoadImg"));
    if (!QFileInfo(*road).isDir() || isLink(project) || isLink(*road))
    {
        *error = QStringLiteral("项目/RoadImg 不存在或是目录链接，禁止替换：%1").arg(*road);
        return false;
    }
    return true;
}

bool hnAssemblyReplaceService::validateLocation(const QString &project, QString *error) const
{
    QString road;
    if (!safeRoad(project, &road, error)) { return false; }
    if (isLink(QDir(project).filePath(QStringLiteral(".image-assembly.lock"))))
    {
        *error = QStringLiteral("项目锁文件是链接，禁止处理");
        return false;
    }
    return true;
}

bool hnAssemblyReplaceService::collect(const QString &root, const QString &relative,
                                       QMap<QString, QString> *files, QString *error) const
{
    QString path = QDir(root).filePath(relative);
    if (isLink(path))
    {
        *error = QStringLiteral("禁止跟随目录或文件链接：%1").arg(path);
        return false;
    }
    QFileInfo info(path);
    if (!info.exists()) { return true; }
    if (info.isFile())
    {
        files->insert(relative, QString::number(info.size()) + QLatin1Char(':') +
                      QString::number(info.lastModified().toMSecsSinceEpoch()));
        return true;
    }
    if (!info.isDir())
    {
        *error = QStringLiteral("不支持的文件类型：%1").arg(path);
        return false;
    }
    if (!info.isReadable())
    {
        *error = QStringLiteral("目录不可读取：%1").arg(path);
        return false;
    }
    files->insert(relative + QLatin1Char('/'), QStringLiteral("directory"));
    QFileInfoList children = QDir(path).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (int i = 0; i < children.size(); i++)
    {
        if (!collect(root, relative + QLatin1Char('/') + children.at(i).fileName(), files, error)) { return false; }
    }
    return true;
}

bool hnAssemblyReplaceService::snapshot(const QString &project, QMap<QString, QString> *files, QString *error) const
{
    files->clear();
    QString road;
    if (!safeRoad(project, &road, error)) { return false; }
    QStringList names;
    names << QStringLiteral("Camera0") << QStringLiteral("Camera1") << QStringLiteral("SYN0") << QStringLiteral("SYN1");
    for (int i = 0; i < names.size(); i++)
    {
        if (!collect(road, names.at(i), files, error)) { return false; }
    }
    return true;
}

bool hnAssemblyReplaceService::snapshotBackup(const QString &project, QMap<QString, QString> *files, QString *error) const
{
    files->clear();
    QString road;
    if (!safeRoad(project, &road, error)) return false;
    QString backup = QDir(road).filePath(QStringLiteral("原始数据"));
    if (!QFileInfo(backup).isDir() || isLink(backup))
    {
        *error = QStringLiteral("缺失备份数据：%1").arg(backup);
        return false;
    }
    QStringList names;
    names << QStringLiteral("Camera0") << QStringLiteral("Camera1") << QStringLiteral("SYN0") << QStringLiteral("SYN1");
    foreach (const QString &name, names) if (!collect(backup, name, files, error)) return false;
    return true;
}

bool hnAssemblyReplaceService::preflightBackup(const QString &project, QString *error) const
{
    QString road;
    if (!safeRoad(project, &road, error)) return false;
    QDir backup(QDir(road).filePath(QStringLiteral("原始数据")));
    QStringList required;
    required << QStringLiteral("Camera0") << QStringLiteral("Camera1") << QStringLiteral("SYN0");
    foreach (const QString &name, required)
    {
        if (!QFileInfo(backup.filePath(name)).isDir() || isLink(backup.filePath(name)))
        {
            *error = QStringLiteral("缺失备份数据：%1").arg(backup.filePath(name));
            return false;
        }
    }
    QStringList configs;
    configs << QStringLiteral("Camera0/LineCamSetting.ini") << QStringLiteral("Camera1/LineCamSetting.ini");
    foreach (const QString &name, configs)
    {
        if (!QFileInfo(backup.filePath(name)).isFile())
        {
            *error = QStringLiteral("缺失备份参数：%1").arg(backup.filePath(name));
            return false;
        }
    }
    if (!QFileInfo(QDir(road).filePath(QStringLiteral("Camera0"))).isDir() ||
        !QFileInfo(QDir(road).filePath(QStringLiteral("SYN"))).isDir())
    {
        *error = QStringLiteral("当前 Camera0/SYN 成果缺失，不能重新安装拼接成果");
        return false;
    }
    QMap<QString, QString> checked;
    return snapshotBackup(project, &checked, error) && collect(road, QStringLiteral("AssemblingImg"), &checked, error) &&
        collect(road, QStringLiteral("Camera0"), &checked, error) && collect(road, QStringLiteral("SYN"), &checked, error);
}

bool hnAssemblyReplaceService::writeRebuildJournal(const QString &road, const QJsonObject &journal)
{
    QString path = QDir(road).filePath(QStringLiteral(".assembly-restitch.json"));
    if (isLink(path)) return false;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    QByteArray bytes = QJsonDocument(journal).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

bool hnAssemblyReplaceService::recoverRebuild(const QString &project, QString *error)
{
    QString road;
    if (!safeRoad(project, &road, error)) return false;
    QDir dir(road);
    QString path = dir.filePath(QStringLiteral(".assembly-restitch.json"));
    QString old = dir.filePath(QStringLiteral(".restitch-old"));
    QString syn = dir.filePath(QStringLiteral(".restitch-syn"));
    if (!QFileInfo::exists(path))
    {
        if (QFileInfo::exists(old) || QFileInfo::exists(syn) || isLink(old) || isLink(syn))
        {
            *error = QStringLiteral("重新拼接暂存目录缺少日志，保留现场：%1").arg(old);
            return false;
        }
        return true;
    }
    QMap<QString, QString> checked;
    QStringList names;
    names << QStringLiteral(".assembly-restitch.json") << QStringLiteral(".restitch-old") << QStringLiteral(".restitch-syn") << QStringLiteral("AssemblingImg") << QStringLiteral("Camera0") << QStringLiteral("SYN");
    foreach (const QString &name, names)
        if (!collect(road, name, &checked, error)) return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { *error = QStringLiteral("重新拼接日志无法读取"); return false; }
    QJsonParseError parse;
    QJsonObject journal = QJsonDocument::fromJson(file.readAll(), &parse).object(); file.close();
    QString state = journal.value(QStringLiteral("state")).toString();
    QString direction = journal.value(QStringLiteral("direction")).toString();
    int done = journal.value(QStringLiteral("done")).toInt(-1), intent = journal.value(QStringLiteral("intent")).toInt(-2);
    if (parse.error != QJsonParseError::NoError || journal.value(QStringLiteral("version")).toInt() != 1 ||
        (state != QLatin1String("preparing") && state != QLatin1String("moving") && state != QLatin1String("committed")) ||
        (direction != QLatin1String("forward") && direction != QLatin1String("rollback")) || done < 0 || done > 4 || intent < -1 || intent > 3 ||
        (state == QLatin1String("preparing") && (done != 0 || intent != -1)) ||
        (state == QLatin1String("committed") && (done != 4 || intent != -1)) ||
        (intent >= 0 && intent != (direction == QLatin1String("forward") ? done : done - 1)))
    {
        *error = QStringLiteral("重新拼接日志无效，保留现场：%1").arg(path);
        return false;
    }
    QStringList from, to;
    from << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("SYN")) << dir.filePath(QStringLiteral("AssemblingImg")) << syn;
    to << QDir(old).filePath(QStringLiteral("Camera0")) << QDir(old).filePath(QStringLiteral("SYN")) << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("SYN"));
    if (state == QLatin1String("committed"))
    {
        if (!QFileInfo(from.at(0)).isDir() || !QFileInfo(from.at(1)).isDir())
        {
            *error = QStringLiteral("已提交的重新拼接成果缺失，禁止清理"); return false;
        }
        if (QFileInfo::exists(old) && !removeTree(old)) { *error = QStringLiteral("旧拼接成果清理失败：%1").arg(old); return false; }
    }
    else
    {
        // 每次回滚也先落盘，进程退出后可继续回滚，原始备份从不参与改名。
        if (intent >= 0)
        {
            bool source = QFileInfo::exists(from.at(intent)), target = QFileInfo::exists(to.at(intent));
            if (source == target) { *error = QStringLiteral("重新拼接恢复目录状态冲突"); return false; }
            done = direction == QLatin1String("forward") ? (target ? intent + 1 : intent) : (source ? intent : intent + 1);
        }
        journal.insert(QStringLiteral("state"), QStringLiteral("moving"));
        journal.insert(QStringLiteral("direction"), QStringLiteral("rollback"));
        journal.insert(QStringLiteral("done"), done); journal.insert(QStringLiteral("intent"), -1);
        if (!writeRebuildJournal(road, journal)) { *error = QStringLiteral("重新拼接恢复日志保存失败"); return false; }
        while (done > 0)
        {
            int index = done - 1;
            journal.insert(QStringLiteral("intent"), index);
            if (!writeRebuildJournal(road, journal) || !move(to.at(index), from.at(index), error)) return false;
            journal.insert(QStringLiteral("done"), --done); journal.insert(QStringLiteral("intent"), -1);
            if (!writeRebuildJournal(road, journal)) { *error = QStringLiteral("重新拼接回滚记录失败"); return false; }
        }
        if (QFileInfo::exists(syn) && !removeTree(syn)) { *error = QStringLiteral("重新拼接同步暂存清理失败"); return false; }
        if (QFileInfo::exists(old) && !QDir().rmdir(old)) { *error = QStringLiteral("重新拼接暂存目录非空，保留现场"); return false; }
    }
    if (!QFile::remove(path)) { *error = QStringLiteral("重新拼接日志清理失败"); return false; }
    return true;
}

hnAssemblyReplaceResult hnAssemblyReplaceService::replaceBackup(const hnAssemblyProject &project,
    const std::function<void(const QString &)> &stage, const std::function<bool()> &canceled,
    hnAssemblyPerformance *performance, const hnAssemblyStageProgress &progress)
{
    m_stageProgress = progress;
    hnAssemblyReplaceResult result;
    QString road;
    if (!safeRoad(project.qstrPath, &road, &result.qstrError) ||
        !verify(project, &result.qstrError, performance, canceled)) { result.bCanceled = canceled && canceled(); return result; }
    QDir dir(road);
    QFile config(dir.filePath(QStringLiteral("原始数据/Camera0/LineCamSetting.ini")));
    if (!config.open(QIODevice::ReadOnly)) { result.qstrError = QStringLiteral("备份相机参数无法读取"); return result; }
    QByteArray bytes = config.readAll(); bool readOk = config.error() == QFile::NoError; config.close();
    QSaveFile target(QDir(project.qstrOutput).filePath(QStringLiteral("LineCamSetting.ini")));
    if (!readOk || !target.open(QIODevice::WriteOnly) || target.write(bytes) != bytes.size() || !target.commit())
    { result.qstrError = QStringLiteral("备份相机参数保存失败，当前成果保留"); return result; }
    QMap<QString, QString> outputSnapshot;
    if (!collect(road, QStringLiteral("AssemblingImg"), &outputSnapshot, &result.qstrError)) return result;
    QString old = dir.filePath(QStringLiteral(".restitch-old")), syn = dir.filePath(QStringLiteral(".restitch-syn"));
    if (QFileInfo::exists(old) || QFileInfo::exists(syn) || isLink(old) || isLink(syn) ||
        QFileInfo::exists(dir.filePath(QStringLiteral(".assembly-restitch.json"))))
    { result.qstrError = QStringLiteral("重新拼接事务目录已存在，禁止覆盖"); return result; }
    QJsonObject journal;
    journal.insert(QStringLiteral("version"), 1); journal.insert(QStringLiteral("state"), QStringLiteral("preparing"));
    journal.insert(QStringLiteral("direction"), QStringLiteral("forward")); journal.insert(QStringLiteral("done"), 0); journal.insert(QStringLiteral("intent"), -1);
    if (!writeRebuildJournal(road, journal)) { result.qstrError = QStringLiteral("无法创建重新拼接日志"); return result; }
    bool success = dir.mkdir(QStringLiteral(".restitch-old"));
    int copied = 0, total = 0;
    for (auto i = project.inputSnapshot.constBegin(); i != project.inputSnapshot.constEnd(); ++i) if (i.key().startsWith(QLatin1String("SYN0/"))) ++total;
    if (stage) stage(QStringLiteral("从备份复制同步数据"));
    success = success && copyTree(dir.filePath(QStringLiteral("原始数据/SYN0")), syn, canceled, &result.qstrError, &copied, total);
    QStringList from, to;
    from << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("SYN")) << project.qstrOutput << syn;
    to << QDir(old).filePath(QStringLiteral("Camera0")) << QDir(old).filePath(QStringLiteral("SYN")) << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("SYN"));
    journal.insert(QStringLiteral("state"), QStringLiteral("moving"));
    for (int i = 0; success && i < 4; ++i)
    {
        if (canceled && canceled()) { result.bCanceled = true; success = false; break; }
        if (stage) stage(i < 2 ? QStringLiteral("暂存当前拼接成果") : QStringLiteral("安装重新拼接成果"));
        if (m_stageProgress) m_stageProgress(QStringLiteral("安装重新拼接成果"), i, 4, from.at(i));
        journal.insert(QStringLiteral("intent"), i);
        success = writeRebuildJournal(road, journal) && move(from.at(i), to.at(i), &result.qstrError);
        if (!success) break;
        journal.insert(QStringLiteral("done"), i + 1); journal.insert(QStringLiteral("intent"), -1);
        success = writeRebuildJournal(road, journal);
    }
    if (success)
    {
        QMap<QString, QString> backup, installed, normalized;
        success = snapshotBackup(project.qstrPath, &backup, &result.qstrError) && backup == project.inputSnapshot &&
            collect(road, QStringLiteral("Camera0"), &installed, &result.qstrError);
        for (auto i = installed.constBegin(); i != installed.constEnd(); ++i) normalized.insert(QStringLiteral("AssemblingImg/") + i.key().mid(8), i.value());
        success = success && normalized == outputSnapshot;
        if (canceled && canceled()) { result.bCanceled = true; success = false; }
    }
    if (success)
    {
        journal.insert(QStringLiteral("state"), QStringLiteral("committed"));
        success = writeRebuildJournal(road, journal);
    }
    result.bReplaced = success;
    if (!success && result.qstrError.isEmpty()) result.qstrError = result.bCanceled ? QStringLiteral("已取消重新拼接，恢复当前成果") : QStringLiteral("重新拼接安装失败，恢复当前成果");
    QString recoveryError;
    if (!recoverRebuild(project.qstrPath, &recoveryError))
    {
        result.bCleanupPending = success;
        result.qstrResidual = old;
        result.qstrError += QStringLiteral("；") + recoveryError;
    }
    return result;
}

bool hnAssemblyReplaceService::preflight(const QString &project, QString *error) const
{
    QString road;
    if (!safeRoad(project, &road, error)) { return false; }
    QDir dir(road);
    if (!QFileInfo(dir.filePath(QStringLiteral("SYN0"))).isDir() ||
        QFileInfo(dir.filePath(QStringLiteral("SYN"))).exists() || isLink(dir.filePath(QStringLiteral("SYN"))))
    {
        *error = QStringLiteral("自动替换要求 SYN0 存在且目标 SYN 不存在");
        return false;
    }
    if (!QFileInfo(dir.filePath(QStringLiteral("Camera0/LineCamSetting.ini"))).isFile())
    {
        *error = QStringLiteral("缺少需要原样保留的 Camera0/LineCamSetting.ini");
        return false;
    }
    QString backup = dir.filePath(QStringLiteral("原始数据"));
    if (QFileInfo(backup).exists() || isLink(backup))
    {
        *error = QStringLiteral("原始数据目录已存在，禁止合并或覆盖：%1").arg(backup);
        return false;
    }
    QMap<QString, QString> ignored;
    if (!snapshot(project, &ignored, error)) { return false; }
    return collect(road, QStringLiteral("AssemblingImg"), &ignored, error);
}

bool hnAssemblyReplaceService::verify(const hnAssemblyProject &project, QString *error, hnAssemblyPerformance *performance, const std::function<bool()> &canceled) const
{
    Q_UNUSED(performance);
    if (m_stageProgress) { m_stageProgress(QStringLiteral("核对原始文件清单"), 0, 0, QString()); }
    QMap<QString, QString> current;
    if (!(project.bFromBackup ? snapshotBackup(project.qstrPath, &current, error) : snapshot(project.qstrPath, &current, error))) { return false; }
    if (current != project.inputSnapshot)
    {
        *error = QStringLiteral("原始图片、配置或同步文件在处理期间变化，禁止替换");
        return false;
    }
    if (!(project.bFromBackup ? preflightBackup(project.qstrPath, error) : preflight(project.qstrPath, error))) { return false; }
    QSet<QString> expected;
    QDir leftDir(QDir(project.qstrPath).filePath(project.bFromBackup ? QStringLiteral("RoadImg/原始数据/Camera0") : QStringLiteral("RoadImg/Camera0")));
    int validated = 0;
    if (m_stageProgress) { m_stageProgress(QStringLiteral("核对写入完成记录"), 0, project.leftFrames.size(), QString()); }
    for (auto it = project.leftFrames.constBegin(); it != project.leftFrames.constEnd(); it++)
    {
        if (canceled && canceled())
        {
            *error = QStringLiteral("已取消文件清单核对，原始数据保留");
            return false;
        }
        hnAssemblyFrame right = project.rightFrames.value(it.key());
        if (it.value().bDuplicate || right.bDuplicate || right.qstrPath.isEmpty())
        {
            *error = QStringLiteral("存在重复或未配对图片，禁止替换");
            return false;
        }
        QString relative = leftDir.relativeFilePath(it.value().qstrPath);
        expected.insert(relative);
        // 图像尺寸、灰度转换和 JPEG 写入已在拼接流水线完成；此处仅核对提交记录。
        QFileInfo output(QDir(project.qstrOutput).filePath(relative));
        QString metadata = QString::number(output.size()) + QLatin1Char(':') +
            QString::number(output.lastModified().toMSecsSinceEpoch());
        if (!output.isFile() || output.size() <= 0 ||
            !project.completedOutputs.contains(relative) || project.completedOutputs.value(relative) != metadata)
        {
            *error = QStringLiteral("缺少本次成功写入记录，或输出文件已变化：%1").arg(relative);
            return false;
        }
        validated++;
        if (m_stageProgress) { m_stageProgress(QStringLiteral("核对写入完成记录"), validated, project.leftFrames.size(), relative); }
    }
    if (m_stageProgress) { m_stageProgress(QStringLiteral("核对拼接结果文件清单"), 0, 0, QString()); }
    QSet<QString> originals;
    for (auto it = current.constBegin(); it != current.constEnd(); it++)
    {
        QString suffix = QFileInfo(it.key()).suffix().toLower();
        if (it.key().startsWith(QLatin1String("Camera0/")) &&
            (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg")))
        {
            originals.insert(it.key().mid(8));
        }
    }
    QMap<QString, QString> outputs;
    QString road = QDir(project.qstrPath).filePath(QStringLiteral("RoadImg"));
    if (!collect(road, QStringLiteral("AssemblingImg"), &outputs, error)) { return false; }
    QSet<QString> actual;
    for (auto it = outputs.constBegin(); it != outputs.constEnd(); it++)
    {
        if (!it.key().endsWith(QLatin1Char('/')) && it.key() != QLatin1String("AssemblingImg/LineCamSetting.ini"))
        {
            actual.insert(it.key().mid(14));
        }
    }
    if (expected.isEmpty() || expected != originals || expected != actual)
    {
        *error = QStringLiteral("拼接结果清单不完整，或存在无效命名/额外旧文件，禁止替换");
        return false;
    }
    return true;
}

bool hnAssemblyReplaceService::renameDirectory(const QString &source, const QString &target)
{
    m_qstrRenameError.clear();
#ifdef Q_OS_WIN
    // 原生接口保留失败原因；短暂文件占用仅有限重试，不覆盖目标目录。
    QString from = QDir::toNativeSeparators(source);
    QString to = QDir::toNativeSeparators(target);
    DWORD code = ERROR_SUCCESS;
    for (int attempt = 0; attempt < 3; attempt++)
    {
        if (MoveFileW(reinterpret_cast<LPCWSTR>(from.utf16()), reinterpret_cast<LPCWSTR>(to.utf16())))
        {
            return true;
        }
        code = GetLastError();
        if (attempt == 2 || (code != ERROR_SHARING_VIOLATION && code != ERROR_LOCK_VIOLATION && code != ERROR_ACCESS_DENIED))
        {
            break;
        }
        QThread::msleep(100);
    }
    LPWSTR message = 0;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        0, code, 0, reinterpret_cast<LPWSTR>(&message), 0, 0);
    m_qstrRenameError = QStringLiteral("Windows 错误 %1：%2").arg(code)
        .arg(message ? QString::fromWCharArray(message).trimmed() : QStringLiteral("无法获取系统错误说明"));
    if (message) { LocalFree(message); }
    return false;
#else
    return QDir().rename(source, target);
#endif
}

bool hnAssemblyReplaceService::copyTree(const QString &source, const QString &target,
    const std::function<bool()> &canceled, QString *error, int *done, int total)
{
    if (canceled && canceled()) { *error = QStringLiteral("已取消同步数据复制，原始目录保留"); return false; }
    if (isLink(source) || isLink(target) || QFileInfo(target).exists())
    {
        *error = QStringLiteral("同步数据包含链接或复制目标已存在：%1").arg(target);
        return false;
    }
    if (QFileInfo(source).isDir())
    {
        if (!QDir().mkdir(target)) { *error = QStringLiteral("无法创建同步副本目录：%1").arg(target); return false; }
        QFileInfoList children = QDir(source).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        for (int i = 0; i < children.size(); i++)
        {
            if (!copyTree(children.at(i).absoluteFilePath(), QDir(target).filePath(children.at(i).fileName()), canceled, error, done, total)) { return false; }
        }
    }
    else
    {
        QFile file(source);
        if (!QFileInfo(source).isFile() || !file.copy(target))
        {
            *error = QStringLiteral("同步文件复制失败：%1（%2）").arg(source, file.errorString());
            return false;
        }
    }
    if (m_stageProgress) { m_stageProgress(QStringLiteral("复制 SYN0 到新的 SYN"), ++(*done), total, source); }
    return true;
}

bool hnAssemblyReplaceService::move(const QString &source, const QString &target, QString *error)
{
    m_qstrRenameError.clear();
    if (isLink(source) || isLink(target) || !QFileInfo(source).isDir() || QFileInfo(target).exists() ||
        !renameDirectory(source, target))
    {
        *error = QStringLiteral("目录改名失败：%1 → %2；%3").arg(source, target,
            m_qstrRenameError.isEmpty() ? QStringLiteral("源目录/目标目录状态异常，或改名被拒绝") : m_qstrRenameError);
        return false;
    }
    return true;
}

bool hnAssemblyReplaceService::writeJournal(const QString &road, const QJsonObject &journal)
{
    QString path = QDir(road).filePath(QStringLiteral(".assembly-replace.json"));
    if (isLink(path)) { return false; }
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    QByteArray bytes = QJsonDocument(journal).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

QStringList hnAssemblyReplaceService::sources(const QString &road, const QJsonObject &journal) const
{
    QDir dir(road);
    if (journal.value(QStringLiteral("version")).toInt() == 2)
    {
        QStringList paths;
        paths << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("Camera1")) << dir.filePath(QStringLiteral("SYN0"));
        if (journal.value(QStringLiteral("syn1")).toBool()) { paths << dir.filePath(QStringLiteral("SYN1")); }
        paths << dir.filePath(QStringLiteral("AssemblingImg")) << dir.filePath(journal.value(QStringLiteral("synTemp")).toString());
        return paths;
    }
    QStringList paths;
    paths << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("AssemblingImg"))
          << dir.filePath(QStringLiteral("SYN0")) << dir.filePath(QStringLiteral("Camera1"));
    if (journal.value(QStringLiteral("syn1")).toBool()) { paths << dir.filePath(QStringLiteral("SYN1")); }
    return paths;
}

QStringList hnAssemblyReplaceService::targets(const QString &road, const QJsonObject &journal) const
{
    QDir dir(road);
    QDir old(dir.filePath(journal.value(QStringLiteral("stage")).toString()));
    if (journal.value(QStringLiteral("version")).toInt() == 2)
    {
        QStringList paths;
        paths << old.filePath(QStringLiteral("Camera0")) << old.filePath(QStringLiteral("Camera1")) << old.filePath(QStringLiteral("SYN0"));
        if (journal.value(QStringLiteral("syn1")).toBool()) { paths << old.filePath(QStringLiteral("SYN1")); }
        paths << dir.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("SYN"));
        return paths;
    }
    QStringList paths;
    paths << old.filePath(QStringLiteral("Camera0")) << dir.filePath(QStringLiteral("Camera0"))
          << dir.filePath(QStringLiteral("SYN")) << old.filePath(QStringLiteral("Camera1"));
    if (journal.value(QStringLiteral("syn1")).toBool()) { paths << old.filePath(QStringLiteral("SYN1")); }
    return paths;
}

bool hnAssemblyReplaceService::rollback(const QString &road, QJsonObject journal, QString *error)
{
    QStringList from = sources(road, journal);
    QStringList to = targets(road, journal);
    int done = journal.value(QStringLiteral("done")).toInt();
    if (m_stageProgress) { m_stageProgress(QStringLiteral("回滚目录替换"), 0, done, QString()); }
    for (int i = done - 1; i >= 0; i--)
    {
        journal.insert(QStringLiteral("direction"), QStringLiteral("rollback"));
        journal.insert(QStringLiteral("intent"), i);
        if (!writeJournal(road, journal) || !move(to.at(i), from.at(i), error))
        {
            if (error->isEmpty()) { *error = QStringLiteral("回滚日志写入失败"); }
            return false;
        }
        journal.insert(QStringLiteral("done"), i);
        journal.insert(QStringLiteral("intent"), -1);
        if (!writeJournal(road, journal)) { *error = QStringLiteral("回滚日志提交失败"); return false; }
        if (m_stageProgress) { m_stageProgress(QStringLiteral("回滚目录替换"), done - i, done, from.at(i)); }
    }
    if (journal.value(QStringLiteral("version")).toInt() == 2)
    {
        QString temporary = QDir(road).filePath(journal.value(QStringLiteral("synTemp")).toString());
        // 只删除本事务创建的同步副本；原 SYN0 已按逆序移回。
        if (!removeTree(temporary)) { *error = QStringLiteral("同步副本回滚清理失败：%1").arg(temporary); return false; }
    }
    QString stage = QDir(road).filePath(journal.value(QStringLiteral("stage")).toString());
    if (QFileInfo(stage).exists() && !QDir().rmdir(stage)) { *error = QStringLiteral("回滚暂存目录非空，保留现场：%1").arg(stage); return false; }
    return QFile::remove(QDir(road).filePath(QStringLiteral(".assembly-replace.json")));
}

bool hnAssemblyReplaceService::removeTree(const QString &path)
{
    if (isLink(path)) { return false; }
    if (!QFileInfo(path).exists()) { return true; }
    if (!QFileInfo(path).isDir())
    {
        bool removed = QFile::remove(path);
        if (removed && m_stageProgress)
        {
            m_stageProgress(QStringLiteral("清理未安装的同步副本（原始目录不删除）"), ++m_nCleanupDone, m_nCleanupTotal, path);
        }
        return removed;
    }
    if (!QFileInfo(path).isReadable()) { return false; }
    QFileInfoList children = QDir(path).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (int i = 0; i < children.size(); i++)
    {
        if (!removeTree(children.at(i).absoluteFilePath())) { return false; }
    }
    bool removed = QDir().rmdir(path);
    if (removed && m_stageProgress)
    {
        m_stageProgress(QStringLiteral("清理未安装的同步副本（原始目录不删除）"), ++m_nCleanupDone, m_nCleanupTotal, path);
    }
    return removed;
}

int hnAssemblyReplaceService::recover(const QString &project, QString *error, QString *residual, const hnAssemblyStageProgress &progress)
{
    m_stageProgress = progress;
    error->clear();
    residual->clear();
    QString road;
    if (!safeRoad(project, &road, error)) { return -1; }
    QString path = QDir(road).filePath(QStringLiteral(".assembly-replace.json"));
    if (isLink(path)) { *error = QStringLiteral("替换日志是链接，禁止恢复"); return -1; }
    if (!QFileInfo(path).exists()) { return 0; }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { *error = QStringLiteral("无法读取替换日志"); return -1; }
    QJsonParseError parseError;
    QJsonObject journal = QJsonDocument::fromJson(file.readAll(), &parseError).object();
    file.close();
    QString state = journal.value(QStringLiteral("state")).toString();
    int version = journal.value(QStringLiteral("version")).toInt();
    bool retained = version == 2;
    QRegExp validStage(QStringLiteral("^\\.assembly-old-[a-f0-9]{32}$"));
    QRegExp validSyn(QStringLiteral("^\\.assembly-syn-[a-f0-9]{32}$"));
    QString stageName = journal.value(QStringLiteral("stage")).toString();
    int done = journal.value(QStringLiteral("done")).toInt(-1);
    int intent = journal.value(QStringLiteral("intent")).toInt(-2);
    QString direction = journal.value(QStringLiteral("direction")).toString();
    int count = sources(road, journal).size();
    if (parseError.error != QJsonParseError::NoError || (version != 1 && version != 2) ||
        (retained ? (stageName != QStringLiteral("原始数据") || !validSyn.exactMatch(journal.value(QStringLiteral("synTemp")).toString())) : !validStage.exactMatch(stageName)) || done < 0 || done > count || intent < -1 || intent >= count ||
        (direction != QLatin1String("forward") && direction != QLatin1String("rollback")) ||
        (state != QLatin1String("moving") && state != QLatin1String("committed") && state != QLatin1String("done") && !(retained && state == QLatin1String("preparing"))))
    {
        *error = QStringLiteral("替换日志无效，保留目录并停止：%1").arg(path);
        return -1;
    }
    QString stagePath = QDir(road).filePath(stageName);
    if (!journal.value(QStringLiteral("syn1")).isBool() ||
        (state == QLatin1String("moving") && intent >= 0 &&
         ((direction == QLatin1String("forward") && intent != done) ||
          (direction == QLatin1String("rollback") && intent != done - 1))))
    {
        *error = QStringLiteral("日志操作顺序无效，保留现场");
        return -1;
    }
    if (isLink(stagePath)) { *error = QStringLiteral("暂存目录是链接，禁止恢复"); return -1; }
    if (retained && isLink(QDir(road).filePath(journal.value(QStringLiteral("synTemp")).toString())))
    {
        *error = QStringLiteral("同步副本目录是链接，禁止恢复");
        return -1;
    }
    if (retained && state == QLatin1String("preparing"))
    {
        if (done != 0 || intent != -1 || direction != QLatin1String("forward"))
        {
            *error = QStringLiteral("准备阶段日志状态异常，保留现场"); return -1;
        }
        if (!rollback(road, journal, error)) { *residual = stagePath; return -1; }
        return 0;
    }
    if (state == QLatin1String("moving"))
    {
        if (intent >= 0)
        {
            bool fromExists = QFileInfo(sources(road, journal).at(intent)).exists();
            bool toExists = QFileInfo(targets(road, journal).at(intent)).exists();
            if (fromExists == toExists) { *error = QStringLiteral("目录状态与未完成日志冲突，保留现场"); return -1; }
            done = toExists ? intent + 1 : intent;
            journal.insert(QStringLiteral("done"), done);
            journal.insert(QStringLiteral("intent"), -1);
            if (!writeJournal(road, journal)) { *error = QStringLiteral("恢复日志写入失败"); return -1; }
        }
        if (!rollback(road, journal, error))
        {
            *residual = stagePath;
            if (error->isEmpty()) { *error = QStringLiteral("回滚或移除日志失败"); }
            return -1;
        }
        return 0;
    }
    // 提交之后绝不回滚，先确认新数据存在，再清理原始暂存数据。
    if (!QFileInfo(QDir(road).filePath(QStringLiteral("Camera0"))).isDir() ||
        !QFileInfo(QDir(road).filePath(QStringLiteral("SYN"))).isDir() || done != count || intent != -1)
    {
        *error = QStringLiteral("已提交项目的新 Camera0/SYN 或日志状态异常，禁止清理");
        return -1;
    }
    QMap<QString, QString> checked;
    if (!collect(road, QStringLiteral("Camera0"), &checked, error) ||
        !collect(road, QStringLiteral("SYN"), &checked, error)) { return -1; }
    if (QFileInfo(QDir(road).filePath(QStringLiteral("Camera1"))).exists() ||
        QFileInfo(QDir(road).filePath(QStringLiteral("SYN0"))).exists() ||
        QFileInfo(QDir(road).filePath(QStringLiteral("SYN1"))).exists())
    {
        *error = QStringLiteral("完成标记与当前原始目录冲突，禁止清理或重复拼接");
        return -1;
    }
    if (retained)
    {
        QMap<QString, QString> backupFiles;
        if (!QFileInfo(stagePath).isDir() || !collect(road, stageName, &backupFiles, error) ||
            !QFileInfo(QDir(stagePath).filePath(QStringLiteral("Camera0"))).isDir() ||
            !QFileInfo(QDir(stagePath).filePath(QStringLiteral("Camera1"))).isDir() ||
            !QFileInfo(QDir(stagePath).filePath(QStringLiteral("SYN0"))).isDir() ||
            (journal.value(QStringLiteral("syn1")).toBool() && !QFileInfo(QDir(stagePath).filePath(QStringLiteral("SYN1"))).isDir()) ||
            QFileInfo(QDir(road).filePath(journal.value(QStringLiteral("synTemp")).toString())).exists())
        {
            if (error->isEmpty()) { *error = QStringLiteral("原始数据备份或同步副本状态异常，保留现场"); }
            return -1;
        }
    }
    // 新版本始终保留原数据；旧版已提交但尚未删除的暂存原件也不再删除。
    else if (QFileInfo(stagePath).exists())
    {
        QMap<QString, QString> legacy;
        if (!collect(road, stageName, &legacy, error)) { return -1; }
        journal.insert(QStringLiteral("retainedLegacy"), true);
    }
    if (state == QLatin1String("done")) { return 1; }
    if (m_stageProgress) { m_stageProgress(QStringLiteral("保存完成标记（原始数据保留）"), 0, 1, stagePath); }
    journal.insert(QStringLiteral("state"), QStringLiteral("done"));
    if (!writeJournal(road, journal))
    {
        *residual = path;
        *error = QStringLiteral("备份和替换已完成，完成标记写入失败，下次启动继续恢复");
        return 2;
    }
    if (m_stageProgress) { m_stageProgress(QStringLiteral("保存完成标记（原始数据保留）"), 1, 1, stagePath); }
    return 1;
}

hnAssemblyReplaceResult hnAssemblyReplaceService::replace(const hnAssemblyProject &project,
    const std::function<void(const QString &)> &stage, const std::function<bool()> &canceled, hnAssemblyPerformance *performance, const hnAssemblyStageProgress &progress)
{
    if (project.bFromBackup) return replaceBackup(project, stage, canceled, performance, progress);
    m_stageProgress = progress;
    hnAssemblyReplaceResult result;
    QString road;
    if (stage) { stage(QStringLiteral("核对写入完成记录")); }
    {
        hnAssemblyElapsedScope validationTimer(performance ? &performance->nValidationNs : 0);
        if (!safeRoad(project.qstrPath, &road, &result.qstrError) || !verify(project, &result.qstrError, performance, canceled))
        {
            result.bCanceled = canceled && canceled();
            return result;
        }
    }
    hnAssemblyElapsedScope replaceTimer(performance ? &performance->nReplaceNs : 0);
    if (m_stageProgress) { m_stageProgress(QStringLiteral("保留原标定配置并复核数据"), 0, 0, QString()); }
    QString setting = QDir(road).filePath(QStringLiteral("Camera0/LineCamSetting.ini"));
    QFile config(setting);
    if (!config.open(QIODevice::ReadOnly)) { result.qstrError = QStringLiteral("无法读取原 Camera0 配置"); return result; }
    QByteArray bytes = config.readAll();
    if (config.error() != QFile::NoError) { result.qstrError = QStringLiteral("读取原配置失败"); return result; }
    config.close();
    QSaveFile target(QDir(project.qstrOutput).filePath(QStringLiteral("LineCamSetting.ini")));
    target.setDirectWriteFallback(false);
    if (!target.open(QIODevice::WriteOnly) || target.write(bytes) != bytes.size() || !target.commit())
    {
        result.qstrError = QStringLiteral("原相机配置保存失败，禁止替换");
        return result;
    }
    QMap<QString, QString> current;
    if (!snapshot(project.qstrPath, &current, &result.qstrError) || current != project.inputSnapshot)
    {
        if (result.qstrError.isEmpty()) { result.qstrError = QStringLiteral("校验期间原始数据变化，禁止替换"); }
        return result;
    }
    QMap<QString, QString> outputSnapshot;
    if (!collect(road, QStringLiteral("AssemblingImg"), &outputSnapshot, &result.qstrError)) { return result; }
    if (canceled && canceled()) { result.bCanceled = true; result.qstrError = QStringLiteral("已取消，原目录保留"); return result; }
    QJsonObject journal;
    journal.insert(QStringLiteral("version"), 2);
    journal.insert(QStringLiteral("state"), QStringLiteral("preparing"));
    journal.insert(QStringLiteral("direction"), QStringLiteral("forward"));
    journal.insert(QStringLiteral("done"), 0);
    journal.insert(QStringLiteral("intent"), -1);
    journal.insert(QStringLiteral("syn1"), QFileInfo(QDir(road).filePath(QStringLiteral("SYN1"))).exists());
    QString stageName = QStringLiteral("原始数据");
    QString synName = QStringLiteral(".assembly-syn-") + QUuid::createUuid().toString().remove(QLatin1Char('{')).remove(QLatin1Char('}')).remove(QLatin1Char('-'));
    journal.insert(QStringLiteral("stage"), stageName);
    journal.insert(QStringLiteral("synTemp"), synName);
    QString stagePath = QDir(road).filePath(stageName);
    QString synPath = QDir(road).filePath(synName);
    if (QFileInfo(QDir(road).filePath(QStringLiteral(".assembly-replace.json"))).exists() ||
        QFileInfo(stagePath).exists() || isLink(stagePath) || QFileInfo(synPath).exists() || isLink(synPath))
    {
        result.qstrError = QStringLiteral("备份或事务目标已存在，原数据保留，禁止覆盖"); return result;
    }
    if (!QDir(road).mkdir(stageName) || !writeJournal(road, journal))
    {
        result.qstrError = QStringLiteral("无法创建原始数据目录或操作日志，原目录保留");
        QDir().rmdir(stagePath);
        return result;
    }
    int copied = 0, total = 0;
    for (auto it = project.inputSnapshot.constBegin(); it != project.inputSnapshot.constEnd(); it++)
    {
        if (it.key().startsWith(QLatin1String("SYN0/"))) { total++; }
    }
    if (stage) { stage(QStringLiteral("复制 SYN0 到新的 SYN")); }
    if (m_stageProgress) { m_stageProgress(QStringLiteral("复制 SYN0 到新的 SYN"), 0, total, QString()); }
    bool prepared = copyTree(QDir(road).filePath(QStringLiteral("SYN0")), synPath, canceled, &result.qstrError, &copied, total);
    if (prepared)
    {
        journal.insert(QStringLiteral("state"), QStringLiteral("moving"));
        prepared = writeJournal(road, journal);
    }
    if (!prepared)
    {
        QString recoveryError;
        if (result.qstrError.isEmpty()) { result.qstrError = QStringLiteral("同步副本或操作日志准备失败"); }
        if (recover(project.qstrPath, &recoveryError, &result.qstrResidual, progress) < 0)
        {
            result.qstrError += QStringLiteral("；准备阶段恢复未完成：") + recoveryError;
        }
        result.bCanceled = canceled && canceled();
        return result;
    }
    QStringList from = sources(road, journal);
    QStringList to = targets(road, journal);
    bool success = true;
    int backupCount = journal.value(QStringLiteral("syn1")).toBool() ? 4 : 3;
    for (int i = 0; i < from.size(); i++)
    {
        QString phase = i < backupCount ? QStringLiteral("备份原始目录") :
            (i == backupCount ? QStringLiteral("安装拼接图片到 Camera0") : QStringLiteral("安装同步数据 SYN"));
        int phaseDone = i < backupCount ? i : 0;
        int phaseTotal = i < backupCount ? backupCount : 1;
        if (stage && (i == 0 || i >= backupCount)) { stage(phase); }
        if (m_stageProgress) { m_stageProgress(phase, phaseDone, phaseTotal, from.at(i)); }
        journal.insert(QStringLiteral("intent"), i);
        if (!writeJournal(road, journal) || !move(from.at(i), to.at(i), &result.qstrError)) { success = false; break; }
        journal.insert(QStringLiteral("done"), i + 1);
        journal.insert(QStringLiteral("intent"), -1);
        if (!writeJournal(road, journal)) { success = false; break; }
        if (m_stageProgress) { m_stageProgress(phase, phaseDone + 1, phaseTotal, to.at(i)); }
    }
    if (success)
    {
        if (m_stageProgress) { m_stageProgress(QStringLiteral("提交前复核目录变化"), 0, 0, QString()); }
        // 改名期间仍可能有采集进程写入旧目录；提交前再次对照暂存原件。
        QMap<QString, QString> moved;
        QMap<QString, QString> normalized;
        success = collect(road, stageName, &moved, &result.qstrError) &&
            collect(road, QStringLiteral("SYN"), &moved, &result.qstrError);
        for (auto it = moved.constBegin(); it != moved.constEnd(); it++)
        {
            if (it.key().startsWith(stageName + QLatin1Char('/')) && it.key() != stageName + QLatin1Char('/'))
            {
                normalized.insert(it.key().mid(stageName.size() + 1), it.value());
            }
            else if (journal.value(QStringLiteral("version")).toInt() == 1 && it.key().startsWith(QLatin1String("SYN/")))
            {
                normalized.insert(QStringLiteral("SYN0/") + it.key().mid(4), it.value());
            }
        }
        QMap<QString, QString> newOutput;
        QMap<QString, QString> normalizedOutput;
        success = success && collect(road, QStringLiteral("Camera0"), &newOutput, &result.qstrError);
        for (auto it = newOutput.constBegin(); it != newOutput.constEnd(); it++)
        {
            normalizedOutput.insert(QStringLiteral("AssemblingImg/") + it.key().mid(8), it.value());
        }
        if (!success || normalized != project.inputSnapshot || normalizedOutput != outputSnapshot)
        {
            result.qstrError = QStringLiteral("目录替换期间数据发生变化，回滚并保留原件");
            success = false;
        }
    }
    if (success)
    {
        journal.insert(QStringLiteral("state"), QStringLiteral("committed"));
        success = writeJournal(road, journal);
    }
    if (!success)
    {
        if (result.qstrError.isEmpty()) { result.qstrError = QStringLiteral("替换日志写入失败"); }
        QString recoveryError;
        int recovered = recover(project.qstrPath, &recoveryError, &result.qstrResidual, progress);
        if (recovered < 0) { if (result.qstrResidual.isEmpty()) { result.qstrResidual = stagePath; } result.qstrError += QStringLiteral("；回滚未完成：") + recoveryError; }
        else { result.qstrError += QStringLiteral("；已回滚，原目录和拼接结果均保留"); }
        return result;
    }
    result.bReplaced = true;
    if (stage) { stage(QStringLiteral("保存完成标记，原始数据不删除")); }
    int recovered = recover(project.qstrPath, &result.qstrError, &result.qstrResidual, progress);
    replaceTimer.finish();
    result.bCleanupPending = recovered != 1;
    return result;
}
