#include "hnOpenProjectSettingsService.h"
#include "sqlite3.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostInfo>
#include <QSettings>
#include <QSaveFile>
#include <QSet>
#include <cstring>

QString hnOpenProjectSettingsService::resultDbPath(const hnCommon::hnProjectDataInfo& project)
{
    // 与 hnProject::getOrCreateResultDb/getResultDB 使用同一目录和本机选库规则。
    QString qstrRoot = QDir::fromNativeSeparators(QString::fromLocal8Bit(project.strProjectPath));
    QString qstrName = QString::fromLocal8Bit(project.str2DProName);
    bool has2d = !qstrName.isEmpty() && (QDir(QDir(qstrRoot).filePath(qstrName)).exists()
        || project.proSetInfo.nWorkType == hnCommon::PROJECT_2D_TYPE);
    if (!has2d)
    {
        qstrName = QString::fromLocal8Bit(project.str3DProName);
    }
    QString qstrResult = QDir(qstrRoot).filePath(QStringLiteral("成果数据"));
    QString qstrOldDir = QDir(qstrResult).filePath(qstrName);
    QString qstrDir = qstrOldDir;
    QString qstrNumber = QString::fromLocal8Bit(project.proSetInfo.strNumber);
    if (has2d && !qstrNumber.isEmpty())
    {
        QString qstrLine = QStringLiteral("下行");
        if (project.proSetInfo.nLineType == 1)
        {
            qstrLine = QStringLiteral("上行");
        }
        qstrDir = QDir(qstrResult).filePath(QStringLiteral("%1_%2_%3_%4").arg(qstrNumber, qstrLine)
            .arg(project.proSetInfo.dBegMile, 0, 'f', 2).arg(project.proSetInfo.dEndMile, 0, 'f', 2));
    }
    QString qstrConfig = QDir(qstrDir).filePath(QStringLiteral("dbSetting.txt"));
    if (QFileInfo::exists(qstrConfig))
    {
        QSettings config(qstrConfig, QSettings::IniFormat);
        config.setIniCodec("GBK");
        QString qstrSelected = config.value(QStringLiteral("Project/DB_%1").arg(QHostInfo::localHostName())).toString();
        if (!qstrSelected.isEmpty())
        {
            return QDir::fromNativeSeparators(qstrSelected);
        }
    }
    // 旧格式的库会在实际打开时移动到成果.db，窗口这里只读预览。
    QString qstrOldDb = QDir(qstrOldDir).filePath(qstrName + QStringLiteral(".db"));
    if (QFileInfo::exists(qstrOldDb))
    {
        return qstrOldDb;
    }
    QString qstrDb = QDir(qstrDir).filePath(QStringLiteral("成果.db"));
    if (QFileInfo::exists(qstrDb))
    {
        return qstrDb;
    }
    return QString();
}

bool hnOpenProjectSettingsService::load(const hnCommon::hnProjectDataInfo& project,
    hnOpenProjectSettingsSnapshot& snapshot, QString& qstrError)
{
    qstrError.clear();
    snapshot.qstrDbPath = resultDbPath(project);
    snapshot.settings = project.proSetInfo;
    if (snapshot.qstrDbPath.isEmpty())
    {
        return true;
    }
    // 必须只读打开；缺失、损坏或缺少设置的已有成果库不能静默退回文本。
    sqlite3* db = nullptr;
    sqlite3_stmt* statement = nullptr;
    bool ok = sqlite3_open_v2(snapshot.qstrDbPath.toUtf8().constData(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK;
    if (ok)
    {
        ok = sqlite3_prepare_v2(db, "SELECT ID,RoadType,DrawType,Width,RSurfaceType,RoadLevel,BegMile,EndMile FROM SETTING_INFO", -1, &statement, nullptr) == SQLITE_OK;
    }
    if (ok)
    {
        ok = sqlite3_step(statement) == SQLITE_ROW;
    }
    if (ok)
    {
        hnCommon::hnProjectSetInfo& settings = snapshot.settings;
        settings.nID = sqlite3_column_int(statement, 0);
        const char* standard = reinterpret_cast<const char*>(sqlite3_column_text(statement, 1));
        const char* level = reinterpret_cast<const char*>(sqlite3_column_text(statement, 5));
        ok = standard && level && strlen(standard) < sizeof(settings.strRoadStandard) && strlen(level) < sizeof(settings.strRoadLevel);
        if (ok)
        {
            strcpy(settings.strRoadStandard, standard);
            strcpy(settings.strRoadLevel, level);
            settings.nDrawType = sqlite3_column_int(statement, 2);
            settings.dRoadWidth = sqlite3_column_double(statement, 3);
            settings.nRSurfaceType = sqlite3_column_int(statement, 4);
            settings.dBegMile = sqlite3_column_double(statement, 6);
            settings.dEndMile = sqlite3_column_double(statement, 7);
            ok = sqlite3_step(statement) == SQLITE_DONE;
        }
    }
    if (!ok)
    {
        qstrError = QStringLiteral("无法读取成果库的唯一工程设置，请检查数据库：\n%1\n%2")
            .arg(snapshot.qstrDbPath, QString::fromUtf8(sqlite3_errmsg(db)));
    }
    sqlite3_finalize(statement);
    sqlite3_close(db);
    return ok;
}

bool hnOpenProjectSettingsService::save(const QVector<hnOpenProjectSettingsChange>& changes,
    const QVector<hnPro::hnLineCameraInfo>& lineAreas, QString& qstrError)
{
    qstrError.clear();
    sqlite3* db = nullptr;
    QStringList paths;
    QVector<hnOpenProjectSettingsChange> updates;
    // 不写未修改的工程；保留字段原始字节，避免改变旧库中的中文编码。
    for (const hnOpenProjectSettingsChange& change : changes)
    {
        const hnCommon::hnProjectSetInfo& before = change.original.settings;
        const hnCommon::hnProjectSetInfo& after = change.settings;
        if (change.original.qstrDbPath.isEmpty() || (strcmp(before.strRoadStandard, after.strRoadStandard) == 0
            && before.nDrawType == after.nDrawType && before.dRoadWidth == after.dRoadWidth
            && before.nRSurfaceType == after.nRSurfaceType && strcmp(before.strRoadLevel, after.strRoadLevel) == 0))
        {
            continue;
        }
        if (!qIsFinite(after.dRoadWidth) || after.dRoadWidth <= 0.0 || after.nDrawType < 0 || after.nDrawType > 2
            || after.nRSurfaceType < 0 || after.nRSurfaceType > 2 || !after.strRoadStandard[0] || !after.strRoadLevel[0])
        {
            qstrError = QStringLiteral("工程设置无效：道路宽度必须大于零，标准、模式、材质和等级必须有效。");
            return false;
        }
        QString qstrPath = QFileInfo(change.original.qstrDbPath).canonicalFilePath();
        if (qstrPath.isEmpty() || paths.contains(qstrPath, Qt::CaseInsensitive))
        {
            qstrError = QStringLiteral("成果库不存在或多个工程选中了同一个成果库：%1").arg(change.original.qstrDbPath);
            return false;
        }
        paths.append(qstrPath);
        updates.append(change);
    }
    bool ok = true;
    // 多工程使用同一事务：任何一项失败都回滚，不能留下前面工程已经修改的半成品。
    if (!updates.isEmpty())
    {
        ok = sqlite3_open_v2(paths.first().toUtf8().constData(), &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK;
        if (ok)
        {
            sqlite3_busy_timeout(db, 3000);
            if (updates.size() - 1 > sqlite3_limit(db, SQLITE_LIMIT_ATTACHED, -1))
            {
                qstrError = QStringLiteral("本次修改的成果库数量超过数据库单事务上限，请分批选择工程修改。");
                ok = false;
            }
        }
        for (int i = 1; ok && i < paths.size(); i++)
        {
            sqlite3_stmt* statement = nullptr;
            QByteArray sql = QStringLiteral("ATTACH DATABASE ? AS project%1").arg(i).toLatin1();
            ok = sqlite3_prepare_v2(db, sql.constData(), -1, &statement, nullptr) == SQLITE_OK;
            if (ok)
            {
                ok = sqlite3_bind_text(statement, 1, paths[i].toUtf8().constData(), -1, SQLITE_TRANSIENT) == SQLITE_OK
                    && sqlite3_step(statement) == SQLITE_DONE;
            }
            sqlite3_finalize(statement);
        }
        if (ok)
        {
            ok = sqlite3_exec(db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) == SQLITE_OK;
        }
        for (int i = 0; ok && i < updates.size(); i++)
        {
            const hnCommon::hnProjectSetInfo& before = updates[i].original.settings;
            const hnCommon::hnProjectSetInfo& after = updates[i].settings;
            QString qstrSchema = QStringLiteral("main");
            if (i > 0)
            {
                qstrSchema = QStringLiteral("project%1").arg(i);
            }
            // 用原值作条件，检测窗口打开后其它进程修改，拒绝覆盖新的设置。
            QByteArray sql = QStringLiteral("UPDATE %1.SETTING_INFO SET RoadType=?,DrawType=?,Width=?,RSurfaceType=?,RoadLevel=? "
                "WHERE ID=? AND RoadType=? AND DrawType=? AND Width=? AND RSurfaceType=? AND RoadLevel=?").arg(qstrSchema).toLatin1();
            sqlite3_stmt* statement = nullptr;
            ok = sqlite3_prepare_v2(db, sql.constData(), -1, &statement, nullptr) == SQLITE_OK;
            if (ok)
            {
                ok = sqlite3_bind_text(statement, 1, after.strRoadStandard, -1, SQLITE_TRANSIENT) == SQLITE_OK
                    && sqlite3_bind_int(statement, 2, after.nDrawType) == SQLITE_OK
                    && sqlite3_bind_double(statement, 3, after.dRoadWidth) == SQLITE_OK
                    && sqlite3_bind_int(statement, 4, after.nRSurfaceType) == SQLITE_OK
                    && sqlite3_bind_text(statement, 5, after.strRoadLevel, -1, SQLITE_TRANSIENT) == SQLITE_OK
                    && sqlite3_bind_int(statement, 6, before.nID) == SQLITE_OK
                    && sqlite3_bind_text(statement, 7, before.strRoadStandard, -1, SQLITE_TRANSIENT) == SQLITE_OK
                    && sqlite3_bind_int(statement, 8, before.nDrawType) == SQLITE_OK
                    && sqlite3_bind_double(statement, 9, before.dRoadWidth) == SQLITE_OK
                    && sqlite3_bind_int(statement, 10, before.nRSurfaceType) == SQLITE_OK
                    && sqlite3_bind_text(statement, 11, before.strRoadLevel, -1, SQLITE_TRANSIENT) == SQLITE_OK
                    && sqlite3_step(statement) == SQLITE_DONE;
                if (ok && sqlite3_changes(db) != 1)
                {
                    qstrError = QStringLiteral("成果库设置已被其它操作修改，请重新打开工程窗口后再试：%1").arg(paths[i]);
                    ok = false;
                }
            }
            sqlite3_finalize(statement);
        }
    }
    // 有效区域采用原子文件保存；数据库提交失败时恢复之前已写的配置。
    QStringList areaPaths;
    QVector<QByteArray> areaContents;
    QVector<bool> areaExisted;
    for (int i = 0; ok && i < lineAreas.size(); i++)
    {
        QString qstrPath = hnPro::hnLineCameraConfig::validAreaConfigPath(lineAreas[i].projectRoot);
        QFile file(qstrPath);
        bool existed = file.exists();
        if (existed && !file.open(QIODevice::ReadOnly))
        {
            qstrError = QStringLiteral("无法读取原有效区域配置：%1").arg(qstrPath);
            ok = false;
            break;
        }
        QByteArray contents;
        if (existed)
        {
            contents = file.readAll();
            ok = file.error() == QFileDevice::NoError;
            file.close();
        }
        if (!ok)
        {
            qstrError = QStringLiteral("读取原有效区域配置失败：%1").arg(qstrPath);
            break;
        }
        ok = hnPro::hnLineCameraConfig::saveValidArea(lineAreas[i], &qstrError);
        if (ok)
        {
            areaPaths.append(qstrPath);
            areaContents.append(contents);
            areaExisted.append(existed);
        }
    }
    if (ok && db)
    {
        ok = sqlite3_exec(db, "COMMIT", nullptr, nullptr, nullptr) == SQLITE_OK;
    }
    if (!ok)
    {
        if (qstrError.isEmpty())
        {
            qstrError = QStringLiteral("保存工程设置失败，数据库修改已回滚：%1").arg(QString::fromUtf8(sqlite3_errmsg(db)));
        }
        if (db)
        {
            sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
        }
        for (int i = areaPaths.size() - 1; i >= 0; i--)
        {
            bool restored = false;
            if (areaExisted[i])
            {
                QSaveFile output(areaPaths[i]);
                restored = output.open(QIODevice::WriteOnly) && output.write(areaContents[i]) == areaContents[i].size() && output.commit();
            }
            else
            {
                restored = QFile::remove(areaPaths[i]);
            }
            if (!restored)
            {
                qstrError += QStringLiteral("\n恢复有效区域配置失败，请检查：%1").arg(areaPaths[i]);
            }
        }
    }
    sqlite3_close(db);
    return ok;
}
