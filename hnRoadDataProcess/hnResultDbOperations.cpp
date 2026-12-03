#include "hnResultDbOperations.h"
#include "sqlite3.h"
#include <QHostInfo>

QString hnResultDbOperations::normalizedPath(const QString& path) const
{
    const QFileInfo file(QDir::fromNativeSeparators(path));
    return QDir::cleanPath(file.exists() ? file.canonicalFilePath() : file.absoluteFilePath());
}

bool hnResultDbOperations::samePath(const QString& source, const QString& target) const
{
    return normalizedPath(source).compare(normalizedPath(target), Qt::CaseInsensitive) == 0;
}

bool hnResultDbOperations::validate(const QString& path, const std::vector<std::string>& tables, bool writable, QString& error) const
{
    error.clear();
    const QFileInfo file(path);
    if (!file.isFile() || !file.isReadable() || (writable && !file.isWritable()))
    {
        error = QStringLiteral("成果库不存在或没有所需读写权限：%1").arg(path);
        return false;
    }
    sqlite3* db = NULL;
    const int result = sqlite3_open_v2(path.toUtf8().constData(), &db, writable ? SQLITE_OPEN_READWRITE : SQLITE_OPEN_READONLY, NULL);
    if (result != SQLITE_OK)
    {
        error = QStringLiteral("无法打开成果库：%1").arg(path);
        if (db) sqlite3_close(db);
        return false;
    }
    bool valid = !tables.empty();
    sqlite3_stmt* statement = NULL;
    if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table' AND name='SETTING_INFO'", -1, &statement, NULL) != SQLITE_OK
        || sqlite3_step(statement) != SQLITE_ROW) valid = false;
    sqlite3_finalize(statement);
    for (const std::string& table : tables)
    {
        if (!valid) break;
        if (table.find('"') != std::string::npos) { valid = false; break; }
        const std::string query = "SELECT ID,Mileage,RoadStandard,RSurfaceType,DrawType,Level,Length,Width,Area,Depth,PixelLen,PixelWid,RealLen,ReaWidth,VecRect,RectCnt,Vec3dPoint,n3dCnt,GpsTimer,GpsTimerCnt,Remark,DiseaseTableName,DiseaseType,Weight,DisName,AddFile4,AddFile5,Dmi,DmiUp,DmiDown,RoadWidth FROM \"" + table + "\" LIMIT 0";
        statement = NULL;
        if (sqlite3_prepare_v2(db, query.c_str(), -1, &statement, NULL) != SQLITE_OK) valid = false;
        sqlite3_finalize(statement);
    }
    if (valid && writable)
    {
        valid = sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) == SQLITE_OK;
        if (valid) sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
    }
    sqlite3_close(db);
    if (!valid) error = QStringLiteral("库结构与当前工程不匹配，或目标库被占用：%1").arg(path);
    return valid;
}

bool hnResultDbOperations::snapshot(const QString& source, const QString& target, QString& error) const
{
    sqlite3* from = NULL;
    sqlite3* to = NULL;
    bool ok = sqlite3_open_v2(source.toUtf8().constData(), &from, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK;
    if (ok) ok = sqlite3_open_v2(target.toUtf8().constData(), &to, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) == SQLITE_OK;
    if (ok)
    {
        sqlite3_backup* copy = sqlite3_backup_init(to, "main", from, "main");
        if (!copy) ok = false;
        else
        {
            const int step = sqlite3_backup_step(copy, -1);
            const int finish = sqlite3_backup_finish(copy);
            ok = step == SQLITE_DONE && finish == SQLITE_OK;
        }
    }
    if (from) sqlite3_close(from);
    if (to && sqlite3_close(to) != SQLITE_OK) ok = false;
    if (!ok) error = QStringLiteral("无法生成一致性数据库快照，请检查文件权限、占用和磁盘空间");
    return ok;
}

bool hnResultDbOperations::publishFile(const QString& source, const QString& target, QString& error) const
{
    QFile input(source);
    QSaveFile output(target);
    output.setDirectWriteFallback(false);
    if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly))
    {
        error = QStringLiteral("无法发布文件，原目标文件保持不变：%1").arg(target);
        return false;
    }
    while (!input.atEnd())
    {
        const QByteArray block = input.read(1024 * 1024);
        if (input.error() != QFile::NoError || output.write(block) != block.size())
        {
            output.cancelWriting();
            error = QStringLiteral("文件读取或写入失败，原目标文件保持不变：%1").arg(target);
            return false;
        }
    }
    if (!output.commit())
    {
        error = QStringLiteral("文件发布失败，原目标文件保持不变：%1").arg(target);
        return false;
    }
    return true;
}

bool hnResultDbOperations::createBlank(const QString& source, const QString& target, const std::vector<std::string>& tables,
    QString& backup, QString& error, const StageCallback& stage) const
{
    backup.clear(); error.clear();
    if (stage) stage(QStringLiteral("正在检查来源成果库及操作权限"));
    if (samePath(source, target))
    {
        error = QStringLiteral("来源与目标不能是同一个成果库");
        return false;
    }
    if (!validate(source, tables, false, error)) return false;
    const QFileInfo destination(target);
    if (!destination.dir().exists() || !QFileInfo(destination.absolutePath()).isWritable())
    {
        error = QStringLiteral("目标目录不存在或不可写");
        return false;
    }
    if (destination.exists())
    {
        if (!validate(target, tables, true, error)) return false;
        // WAL/回滚日志属于目标库的一部分，不能仅替换主文件。
        if (QFileInfo::exists(target + "-wal") || QFileInfo::exists(target + "-journal"))
        {
            error = QStringLiteral("目标库存在活动日志，请关闭使用该库的软件后重试");
            return false;
        }
    }
    QTemporaryFile temporary(destination.dir().filePath(".blank-result-XXXXXX.db"));
    if (!temporary.open()) { error = QStringLiteral("无法创建临时成果库"); return false; }
    const QString temporaryPath = temporary.fileName(); temporary.close();
    if (stage) stage(QStringLiteral("正在生成一致性数据库快照"));
    if (!snapshot(source, temporaryPath, error)) return false;
    if (stage) stage(QStringLiteral("正在清空临时成果库的病害"));
    sqlite3* db = NULL;
    bool ok = sqlite3_open_v2(temporaryPath.toUtf8().constData(), &db, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK;
    if (ok) ok = sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) == SQLITE_OK;
    for (const std::string& table : tables)
    {
        if (!ok) break;
        const std::string sql = "DELETE FROM \"" + table + "\"";
        ok = sqlite3_exec(db, sql.c_str(), NULL, NULL, NULL) == SQLITE_OK;
        sqlite3_stmt* count = NULL;
        if (ok)
        {
            const std::string query = "SELECT COUNT(*) FROM \"" + table + "\"";
            ok = sqlite3_prepare_v2(db, query.c_str(), -1, &count, NULL) == SQLITE_OK
                && sqlite3_step(count) == SQLITE_ROW && sqlite3_column_int64(count, 0) == 0;
        }
        sqlite3_finalize(count);
    }
    if (ok) ok = sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK;
    if (!ok && db) sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
    if (db) sqlite3_close(db);
    if (!ok) { error = QStringLiteral("临时成果库清空或验证失败，未修改目标库"); return false; }
    if (stage) stage(QStringLiteral("正在验证空白成果库"));
    if (!validate(temporaryPath, tables, false, error)) return false;
    if (destination.exists())
    {
        if (stage) stage(QStringLiteral("正在备份已有目标成果库"));
        backup = target + "." + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz") + ".bak";
        if (QFileInfo::exists(backup))
        {
            error = QStringLiteral("备份名称已存在，请稍后重试"); backup.clear(); return false;
        }
        if (!snapshot(target, backup, error))
        {
            QFile::remove(backup); backup.clear(); return false;
        }
    }
    // QSaveFile 以原子替换发布；发布失败无需删除或重建原目标。
    if (stage) stage(QStringLiteral("正在发布空白成果库"));
    return publishFile(temporaryPath, target, error);
}

QString hnResultDbOperations::nextDatabase(const QString& directory) const
{
    QSettings settings(QDir(directory).filePath("dbSetting.txt"), QSettings::IniFormat);
    settings.setIniCodec("GBK");
    QString path = settings.value(QString("Project/DB_%1").arg(QHostInfo::localHostName())).toString();
    if (path.isEmpty()) path = QDir(directory).filePath(QStringLiteral("成果.db"));
    else if (QDir::isRelativePath(path)) path = QDir(directory).filePath(path);
    return normalizedPath(path);
}

bool hnResultDbOperations::setNextDatabase(const QString& directory, const QString& path, QString& error) const
{
    error.clear();
    const QString target = QDir(directory).filePath("dbSetting.txt");
    if (QFileInfo::exists(target) && !QFileInfo(target).isWritable())
    {
        error = QStringLiteral("dbSetting.txt 不可写，未更改下次打开的库"); return false;
    }
    QTemporaryDir temporary(QDir(directory).filePath(".db-setting-XXXXXX"));
    if (!temporary.isValid()) { error = QStringLiteral("无法创建配置临时目录"); return false; }
    const QString staging = QDir(temporary.path()).filePath("dbSetting.txt");
    if (QFileInfo::exists(target) && !QFile::copy(target, staging))
    {
        error = QStringLiteral("原配置复制失败，未更改下次打开的库"); return false;
    }
    {
        QSettings settings(staging, QSettings::IniFormat);
        settings.setIniCodec("GBK");
        settings.setValue(QString("Project/DB_%1").arg(QHostInfo::localHostName()), normalizedPath(path));
        settings.sync();
        if (settings.status() != QSettings::NoError) { error = QStringLiteral("配置写入失败，未更改下次打开的库"); return false; }
    }
    return publishFile(staging, target, error);
}
