#include "hnOpenProjectSettingsService.h"
#include "sqlite3.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QHostInfo>
#include <QCryptographicHash>
#include <iostream>
#include <stdexcept>

// 临时数据库回归；不打开软件或写入客户工程。
class hnOpenSettingsTests
{
public:
    void require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    void sql(const QString& path, const char* sqlText)
    {
        sqlite3* db = nullptr;
        require(sqlite3_open(path.toUtf8().constData(), &db) == SQLITE_OK, "open fixture");
        int result = sqlite3_exec(db, sqlText, nullptr, nullptr, nullptr);
        sqlite3_close(db);
        require(result == SQLITE_OK, "fixture sql");
    }

    QByteArray bytes(const QString& path)
    {
        QFile file(path);
        require(file.open(QIODevice::ReadOnly), "read bytes");
        return file.readAll();
    }

    hnCommon::hnProjectDataInfo project(const QString& root)
    {
        hnCommon::hnProjectDataInfo value;
        strcpy(value.strProjectPath, root.toLocal8Bit().constData());
        strcpy(value.str2DProName, "images");
        value.proSetInfo.nWorkType = hnCommon::PROJECT_2D_TYPE;
        value.proSetInfo.nDrawType = 1;
        QDir().mkpath(root + QStringLiteral("/images"));
        return value;
    }

    QString fixture(const QString& root)
    {
        QString dir = root + QStringLiteral("/成果数据/images");
        QDir().mkpath(dir);
        QString path = dir + QStringLiteral("/成果.db");
        sql(path, "CREATE TABLE SETTING_INFO(ID INTEGER PRIMARY KEY,RoadType TEXT,DrawType INT,Width REAL,RSurfaceType INT,RoadLevel TEXT,BegMile REAL,EndMile REAL,Remark BLOB);"
            "INSERT INTO SETTING_INFO VALUES(1,'standard',0,3.75123456789,1,'level',1000,2000,X'81fe00');"
            "CREATE TABLE DISEASE(ID INT,DrawType INT,Content BLOB);INSERT INTO DISEASE VALUES(42,0,X'001122');");
        return path;
    }

    // 仅接受带测试标记的副本目录，用真实成果库结构验证保存范围。
    void runCopy(const QString& root)
    {
        require(QFileInfo::exists(root + "/open-settings-copy.fixture"), "copy fixture marker required");
        auto info = project(root);
        hnOpenProjectSettingsService service;
        hnOpenProjectSettingsChange change;
        QString error;
        require(service.load(info, change.original, error), "customer copy load");
        require(!change.original.qstrDbPath.isEmpty(), "customer copy exists");
        change.settings = change.original.settings;
        change.settings.nDrawType = 1;
        change.settings.dRoadWidth = 4.25;
        change.settings.nRSurfaceType = 0;
        strcpy(change.settings.strRoadStandard, QStringLiteral("城镇道路").toLocal8Bit().constData());
        strcpy(change.settings.strRoadLevel, QStringLiteral("主干路").toLocal8Bit().constData());
        require(service.save({change}, {}, error), "customer copy save");
        hnOpenProjectSettingsSnapshot snapshot;
        require(service.load(info, snapshot, error) && snapshot.settings.nDrawType == 1, "customer copy reload");
        std::cout << "PASS: customer database copy save and reload\n";
    }

    void run()
    {
        QTemporaryDir temp;
        require(temp.isValid(), "temp");
        hnOpenProjectSettingsService service;
        QString error;
        auto first = project(temp.path() + "/first");
        QString path = fixture(QString::fromLocal8Bit(first.strProjectPath));
        hnOpenProjectSettingsSnapshot snapshot;
        QByteArray original = bytes(path);
        require(service.load(first, snapshot, error), "load");
        require(snapshot.settings.nDrawType == 0 && first.proSetInfo.nDrawType == 1, "database overrides text without changing input identity");
        require(bytes(path) == original, "read/cancel must not write database");
        hnOpenProjectSettingsChange change;
        change.original = snapshot;
        change.settings = snapshot.settings;
        require(service.save({change}, {}, error), "no-op");
        require(bytes(path) == original, "no-op bytes");

        // 五个字段分别保存并重读，检查每次确认均持久化。
        for (int i = 0; i < 5; i++)
        {
            require(service.load(first, change.original, error), "reload");
            change.settings = change.original.settings;
            if (i == 0) change.settings.nDrawType = 1;
            if (i == 1) strcpy(change.settings.strRoadStandard, "new-standard");
            if (i == 2) change.settings.dRoadWidth = 4.25;
            if (i == 3) change.settings.nRSurfaceType = 0;
            if (i == 4) strcpy(change.settings.strRoadLevel, "new-level");
            require(service.save({change}, {}, error), "save field");
            require(service.load(first, snapshot, error), "roundtrip");
            require(snapshot.settings.nDrawType == change.settings.nDrawType
                && snapshot.settings.dRoadWidth == change.settings.dRoadWidth
                && snapshot.settings.nRSurfaceType == change.settings.nRSurfaceType
                && strcmp(snapshot.settings.strRoadStandard, change.settings.strRoadStandard) == 0
                && strcmp(snapshot.settings.strRoadLevel, change.settings.strRoadLevel) == 0, "five-field roundtrip");
        }
        sql(path, "CREATE TRIGGER preserve_other BEFORE UPDATE ON SETTING_INFO WHEN NEW.Remark != OLD.Remark OR NEW.BegMile != OLD.BegMile OR NEW.EndMile != OLD.EndMile BEGIN SELECT RAISE(ABORT,'other field changed'); END;");
        auto second = project(temp.path() + "/second");
        QString secondPath = fixture(QString::fromLocal8Bit(second.strProjectPath));
        hnOpenProjectSettingsChange secondChange;
        require(service.load(second, secondChange.original, error), "second load");
        secondChange.settings = secondChange.original.settings;
        secondChange.settings.nDrawType = 1;
        change.original = snapshot;
        change.settings = snapshot.settings;
        change.settings.nDrawType = 0;
        sql(secondPath, "CREATE TRIGGER fail BEFORE UPDATE ON SETTING_INFO BEGIN SELECT RAISE(ABORT,'injected failure'); END;");
        original = bytes(path);
        require(!service.save({change, secondChange}, {}, error), "batch failure");
        require(bytes(path) == original, "first database rollback");
        sql(secondPath, "DROP TRIGGER fail;");
        require(service.save({change, secondChange}, {}, error), "batch success");
        require(service.load(first, snapshot, error) && snapshot.settings.nDrawType == 0, "first persisted");
        require(service.load(second, snapshot, error) && snapshot.settings.nDrawType == 1, "second persisted");

        // 并发修改被拒绝；没有用户确认的外部修改不能被旧窗口覆盖。
        require(!service.save({change}, {}, error), "stale snapshot refused");
        require(service.load(first, change.original, error), "load for lock");
        change.settings = change.original.settings;
        change.settings.nDrawType = 1;
        sqlite3* lock = nullptr;
        require(sqlite3_open(path.toUtf8().constData(), &lock) == SQLITE_OK, "lock open");
        require(sqlite3_exec(lock, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) == SQLITE_OK, "lock begin");
        require(!service.save({change}, {}, error), "locked database refused");
        sqlite3_exec(lock, "ROLLBACK", nullptr, nullptr, nullptr);
        sqlite3_close(lock);

        // 线阵第一项保存后第二项失败，应同时恢复配置原字节并回滚数据库。
        hnPro::hnLineCameraInfo area;
        area.projectRoot = temp.path() + "/area";
        area.isLineCamera = true;
        area.cameraConfigValid = true;
        area.validAreaConfigured = true;
        area.imageWidth = 100;
        area.leftPixel = 10;
        area.rightPixel = 90;
        QDir().mkpath(area.projectRoot + "/RoadImg");
        require(hnPro::hnLineCameraConfig::saveValidArea(area, &error), "area setup");
        QString areaPath = hnPro::hnLineCameraConfig::validAreaConfigPath(area.projectRoot);
        QByteArray areaBefore = bytes(areaPath);
        area.leftPixel = 20;
        hnPro::hnLineCameraInfo badArea = area;
        badArea.projectRoot = temp.path() + "/missing/area";
        original = bytes(path);
        require(!service.save({change}, {area, badArea}, error), "area failure");
        require(bytes(areaPath) == areaBefore && bytes(path) == original, "area and database restored");
        require(service.save({change}, {area}, error), "area and database success");

        // 本机选库优先于默认成果.db；无成果库的新工程不创建数据库。
        QString selected = QFileInfo(path).dir().filePath(QStringLiteral("成果1.db"));
        require(QFile::copy(path, selected), "copy selected");
        sql(selected, "UPDATE SETTING_INFO SET DrawType=2;");
        {
            QSettings config(QFileInfo(path).dir().filePath("dbSetting.txt"), QSettings::IniFormat);
            config.setIniCodec("GBK");
            config.setValue(QStringLiteral("Project/DB_%1").arg(QHostInfo::localHostName()), selected);
            config.sync();
        }
        require(service.load(first, snapshot, error) && snapshot.settings.nDrawType == 2, "selected database authoritative");
        auto fresh = project(temp.path() + "/fresh");
        require(service.load(fresh, snapshot, error) && snapshot.qstrDbPath.isEmpty(), "new project fallback");
        require(!QDir(temp.path() + "/fresh/成果数据").exists(), "preview creates no files");
        std::cout << "PASS: five fields, no-op/cancel, batch rollback, concurrency, locks, line-area rollback, selected DB, new project\n";
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    try
    {
        hnOpenSettingsTests tests;
        if (app.arguments().size() == 2)
        {
            tests.runCopy(app.arguments()[1]);
        }
        else
        {
            tests.run();
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << std::endl;
        return 1;
    }
}
