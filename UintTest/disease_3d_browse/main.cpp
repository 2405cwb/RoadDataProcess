#include <QtTest/QTest>
#include "../../hnCommon/hnDiseaseFrameMile.h"
#include <QtMath>
#include <QMap>
#include <vector>
#include <algorithm>
#include <climits>
#include <sqlite3.h>
#include <QTemporaryDir>
#include <QSettings>
#include <QDir>
#include <limits>
#include <QFileInfo>
#include <QtConcurrent>
#include <QThreadPool>
#include "../../hnApplication/LittleFrameRenderPathBuilder.h"

using namespace hnApp;
using std::vector;
using std::string;

// Controlled project/image providers; the path method itself is extracted from production.
struct hn2dPointWithMileI
{
    int x, y;
    int m_dmi;
    double m_time = 0;
    hn2dPointWithMileI(int px = 0, int py = 0, double mile = 0) : x(px), y(py), m_dmi(static_cast<int>(mile)) {}
};
struct hn3dPointWithMileI
{
    int x, y, z, bottomEncoderMile;
    hn3dPointWithMileI(int px = 0, int py = 0, int pz = 0, int mile = 0)
        : x(px), y(py), z(pz), bottomEncoderMile(mile) {}
};
struct hn2dRectI { hn2dPointWithMileI p0, p1, p2, p3; };
struct hn3dRectI { hn3dPointWithMileI p0, p1, p2, p3; };
struct hnRoadDiseaseInfo
{
    double dMileage = 0, dDmiStart = 0, dDmiEnd = 0;
    int nID = 1;
    char strDiseaseTableName[32] = "DisJL";
    std::vector<hn2dRectI> vec2dRect;
    std::vector<hn3dRectI> vec3dRect;
    int nDrawType = 1;
};
struct hnProjectSetInfo { int picPixelX = 1024, picPixelY = 4096; double dRoadLength = 2.0, dRadioY = 8.0 / 4096; };
struct hnMile { double dEnclMile = 0; };
struct Project3d
{
    bool horizontal = false, vertical = false;
    int getImagePixelWidth() const { return 1024; }
    int height = 4096;
    int getImagePixelHeight() const { return height; }
    double getImageHeightScale() const { return 8.0 / height; }
    bool getIsHMirrored() const { return horizontal; }
    bool getIsVMirrored() const { return vertical; }
    double getMileByImage(const QString& name) const { return name.toDouble(); }
};
struct Project
{
    Project3d image;
    Project3d image2d;
    QString root;
    QString get2DProPath() const { return root; }
    Project3d* get3DProject() { return &image; }
    Project3d* get2DProject() { return &image2d; }
    hnProjectSetInfo settings;
    double mileDiff = 0;
    hnProjectSetInfo getCurProSetInfo() { return settings; }
    double get2d3dMileDiff() const { return mileDiff; }
};
struct hnDataManager
{
    struct GeometryService
    {
        int writes = 0;
        hnRoadDiseaseInfo saved;
        bool useSaved = false;
        bool findDisease(int, const QString&, hnRoadDiseaseInfo& result)
        { if (!useSaved) return false; result = saved; return true; }
        bool saveMissing3dGeometry(const hnRoadDiseaseInfo&, const hnRoadDiseaseInfo& mapped)
        { ++writes; saved = mapped; return true; }
    } geometry;
    Project project;
    bool available = true;
    static hnDataManager* getDataManager() { static hnDataManager manager; return &manager; }
    Project* getCurrentProject() { return available ? &project : nullptr; }
    bool isOpenProject() const { return available; }
    GeometryService* getDiseaseService() { return &geometry; }
};
namespace hnApp { using ::hnDataManager; }
struct hn2DProject
{
    QString m_strProjectPath;
    void checkMirroredFile(const QString&) {}
    void setIsVMirrored(bool);
};
struct hn2d3dCoordinates
{
    int single2dXToSingle3dX(int x) const { return x; }
    int single3dXToSingle2dX(int x) const { return x; }
};
enum WidgetType { WIDGET_2D, WIDGET_3D };
struct pixImagePoint { QString pixName; QPoint pixPoint; };
enum class hn3dImageMode { Gray, RGB };
enum SdkLittleFrameRenderMode { SdkLittleFrameRenderDenseRect, SdkLittleFrameRenderSparseCells };
struct hn2d3dPixBaseWidget
{
    int m_pixHeight = 2048;
    WidgetType m_widgetType = WIDGET_2D;
    double m_heightScale = 0.002;
    double m_imageDistanceMeters = 2.0;
    void loadRoadMileageDirection();
    void updateNewCellMileage(hnRoadDiseaseInfo&, double) const;
    bool m_bRoadYForward = false;
    bool m_isVMirrored = false;
    double sdkPixPointToEncoderMile(const pixImagePoint& point) const
    { return 16.0 + (m_pixHeight - point.pixPoint.y()) * 2.0 / m_pixHeight; }
    double sdkDiseasePointToEncoderMile(const pixImagePoint& point) const;
    QPainterPath sdkDiseaseScenePath(const hnRoadDiseaseInfo&) { return QPainterPath(); }
};
struct hn3dPixWidget : hn2d3dPixBaseWidget
{
    QVector<hnMile> m_2dMileVector;
    bool mapSdkPointTo2d(const QString&, const QPoint&, hn2dPointWithMileI&);
    QString pixName3dConvertWithoutPath(QString name) const
    { if (name.startsWith("GREY")) name = name.mid(4); return name; }
    QString m_selectedSdkDiseaseKey;
    QMap<double, QString> m_encoderMileGrayPixNameMap;
    hn3dImageMode m_3dImageMode = hn3dImageMode::Gray;
    double m_3dImageDistanceMeters = 8;
    QString m_strGreyImaePath, m_strRGBImagePath;
    bool m_isHMirrored = false, m_isVMirrored = false;
    int m_pixWidth = 1024, m_pixHeight = 4096;
    hn3dPixWidget()
    {
        for (int mile = 0; mile <= 128; mile += 8)
        {
            m_encoderMileGrayPixNameMap.insert(mile, QString::number(mile));
            hnMile frame; frame.dEnclMile = mile; m_2dMileVector.append(frame);
        }
    }
    QString sdkDiseaseKey(const hnRoadDiseaseInfo&) const { return QStringLiteral("DisJL#1"); }
    bool cachedSdkLittleFrameScenePath(const hnRoadDiseaseInfo&, QPainterPath&) { return false; }
    void cacheSdkLittleFrameScenePath(const hnRoadDiseaseInfo&, const QPainterPath&, SdkLittleFrameRenderMode) {}
    bool resolveSdkImageName(const QString& input, QString& output) { output = input; return true; }
    QPointF sdkPixPointToScenePoint(const pixImagePoint& point)
    {
        const int mile = point.pixName.mid(point.pixName.lastIndexOf("GREY") + 4).toInt();
        return QPointF(point.pixPoint.x(), point.pixPoint.y() - mile * 512);
    }
    QPainterPath sdkDiseaseScenePath(const hnRoadDiseaseInfo& disease);
    bool isSdkNavigationPreviewActive() const { return false; }
};

struct hn2dPixWidget
{
    bool m_bRoadYForward = false;
    bool m_isHMirrored = false, m_isVMirrored = false;
    int m_pixWidth = 1024, m_pixHeight = 4096;
    QMap<QString, hnMile> m_pixNameHnMileMap;
    hn2dPixWidget() { hnMile mile; mile.dEnclMile = 16; m_pixNameHnMileMap.insert(QStringLiteral("16"), mile); }
    bool resolveSdkImageName(const QString& name, QString& result) { result = name; return true; }
    bool mapSdkPointTo3d(const QString&, const QPoint&, hn3dPointWithMileI&);
};

#include "production-mapping.inc"

#include "production-path.inc"

struct hnRoadDiseaseTable
{
    struct DB
    {
        sqlite3* handle = nullptr;
        bool IsOpen() { return handle != nullptr; }
        sqlite3* getDb() { return handle; }
    } m_sqliteDB;
    std::vector<std::string> m_vecDiseaseTableName = { "DisJL" };
    bool saveMissing3dGeometry(const hnRoadDiseaseInfo&, const hnRoadDiseaseInfo&);
    static QVector<int> saveMissing3dGeometryBatch(const QString&, const vector<string>&,
        const QVector<QPair<hnRoadDiseaseInfo, hnRoadDiseaseInfo>>&);
    static bool saveMissing3dGeometryOnConnection(sqlite3*, const vector<string>&,
        const hnRoadDiseaseInfo&, const hnRoadDiseaseInfo&);
};
#include "production-save.inc"

class BrowseTests : public QObject
{
    Q_OBJECT
private slots:
    void cleanupTestCase()
    {
        QThreadPool::globalInstance()->waitForDone();
    }
    void backgroundBatchCommitsAndRejectsMissingDatabase()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.path() + QStringLiteral("/geometry.db");
        sqlite3* db = nullptr;
        QCOMPARE(sqlite3_open(path.toUtf8().constData(), &db), SQLITE_OK);
        QCOMPARE(sqlite3_exec(db, "CREATE TABLE DisJL(ID,DrawType,VecRect,RectCnt,Vec3dPoint,n3dCnt,Area)", nullptr, nullptr, nullptr), SQLITE_OK);
        hnRoadDiseaseInfo source;
        source.vec2dRect.push_back(hn2dRectI());
        sqlite3_stmt* stmt = nullptr;
        QCOMPARE(sqlite3_prepare_v2(db, "INSERT INTO DisJL VALUES(1,1,?,1,NULL,0,0.39)", -1, &stmt, nullptr), SQLITE_OK);
        sqlite3_bind_blob(stmt, 1, source.vec2dRect.data(), sizeof(hn2dRectI), SQLITE_TRANSIENT);
        QCOMPARE(sqlite3_step(stmt), SQLITE_DONE);
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        hnRoadDiseaseInfo mapped = source;
        mapped.vec3dRect.push_back(hn3dRectI());
        hnRoadDiseaseInfo stale = source;
        stale.vec2dRect[0].p0.x++;
        const QVector<QPair<hnRoadDiseaseInfo, hnRoadDiseaseInfo>> batch = { qMakePair(stale, mapped), qMakePair(source, mapped) };
        auto future = QtConcurrent::run([path, batch]()
        {
            return hnRoadDiseaseTable::saveMissing3dGeometryBatch(path, { "DisJL" }, batch);
        });
        future.waitForFinished();
        QCOMPARE(future.result(), QVector<int>() << 1);
        QVERIFY(hnRoadDiseaseTable::saveMissing3dGeometryBatch(path, { "DisJL" }, batch).isEmpty());
        QCOMPARE(sqlite3_open(path.toUtf8().constData(), &db), SQLITE_OK);
        QCOMPARE(sqlite3_prepare_v2(db, "SELECT n3dCnt,Area FROM DisJL", -1, &stmt, nullptr), SQLITE_OK);
        QCOMPARE(sqlite3_step(stmt), SQLITE_ROW);
        QCOMPARE(sqlite3_column_int(stmt, 0), 1);
        QCOMPARE(sqlite3_column_double(stmt, 1), 0.39);
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        const QString missing = directory.path() + QStringLiteral("/missing.db");
        QVERIFY(hnRoadDiseaseTable::saveMissing3dGeometryBatch(missing, { "DisJL" }, batch).isEmpty());
        QVERIFY(!QFileInfo::exists(missing));
    }
    void databaseGeometryOnlyUpdateAndNoOverwrite()
    {
        hnRoadDiseaseTable table;
        QVERIFY(sqlite3_open(":memory:", &table.m_sqliteDB.handle) == SQLITE_OK);
        sqlite3* db = table.m_sqliteDB.handle;
        QVERIFY(sqlite3_exec(db, "CREATE TABLE DisJL(ID,DrawType,VecRect,RectCnt,Vec3dPoint,n3dCnt,Area);", nullptr,nullptr,nullptr) == SQLITE_OK);
        hnRoadDiseaseInfo source;
        hn2dRectI cell;
        cell.p0 = {100,1500,16}; cell.p1 = {200,1500,16};
        cell.p2 = {200,1600,16}; cell.p3 = {100,1600,16};
        source.vec2dRect.push_back(cell);
        sqlite3_stmt* insert = nullptr;
        QVERIFY(sqlite3_prepare_v2(db,"INSERT INTO DisJL VALUES(1,1,?,1,NULL,0,0.39)",-1,&insert,nullptr) == SQLITE_OK);
        sqlite3_bind_blob(insert,1,source.vec2dRect.data(),sizeof(cell),SQLITE_TRANSIENT);
        QVERIFY(sqlite3_step(insert) == SQLITE_DONE); sqlite3_finalize(insert);
        hn3dPixWidget view; view.sdkDiseaseScenePath(source);
        hnRoadDiseaseInfo mapped = hnDataManager::getDataManager()->geometry.saved;
        // Padding bytes do not describe geometry and must not prevent persistence.
        reinterpret_cast<char*>(source.vec2dRect.data())[12] ^= 0x7f;
        hnRoadDiseaseInfo stale = source; stale.vec2dRect[0].p0.x++;
        QVERIFY(!table.saveMissing3dGeometry(stale,mapped));
        QVERIFY(table.saveMissing3dGeometry(source,mapped));
        QVERIFY(!table.saveMissing3dGeometry(source,mapped));
        sqlite3_stmt* read = nullptr;
        QVERIFY(sqlite3_prepare_v2(db,"SELECT n3dCnt,Vec3dPoint,Area,VecRect FROM DisJL",-1,&read,nullptr) == SQLITE_OK);
        QVERIFY(sqlite3_step(read) == SQLITE_ROW);
        QCOMPARE(sqlite3_column_int(read,0),1);
        QCOMPARE(sqlite3_column_bytes(read,1),int(sizeof(hn3dRectI)));
        QCOMPARE(QByteArray(static_cast<const char*>(sqlite3_column_blob(read,1)),sizeof(hn3dRectI)),
            QByteArray(reinterpret_cast<const char*>(mapped.vec3dRect.data()),sizeof(hn3dRectI)));
        QCOMPARE(sqlite3_column_double(read,2),0.39);
        QCOMPARE(sqlite3_column_bytes(read,3),int(sizeof(cell)));
        sqlite3_finalize(read); sqlite3_close(db);
    }
    void generatedGeometryIsSavedOnceAndStoredGeometryIsRead()
    {
        auto& service = hnDataManager::getDataManager()->geometry;
        service.writes = 0;
        hnRoadDiseaseInfo disease;
        hn2dRectI cell;
        cell.p0 = {100, 1500, 16}; cell.p1 = {200, 1500, 16};
        cell.p2 = {200, 1600, 16}; cell.p3 = {100, 1600, 16};
        disease.vec2dRect.push_back(cell);
        hn3dPixWidget view;
        const QPainterPath generated = view.sdkDiseaseScenePath(disease);
        QCOMPARE(service.writes, 1);
        QCOMPARE(service.saved.vec3dRect.size(), size_t(1));
        service.useSaved = true;
        QCOMPARE(view.sdkDiseaseScenePath(disease), generated);
        service.useSaved = false;
        QCOMPARE(view.sdkDiseaseScenePath(service.saved), generated);
        QCOMPARE(service.writes, 1);
        QVERIFY(disease.vec3dRect.empty());
        view.m_encoderMileGrayPixNameMap.clear();
        view.sdkDiseaseScenePath(disease);
        QCOMPARE(service.writes, 1);
    }
    void selectionDoesNotControlVisibility_data()
    {
        QTest::addColumn<int>("drawType");
        QTest::newRow("big-frame") << 0;
        QTest::newRow("little-frame") << 1;
        QTest::newRow("facets") << 2;
        QTest::newRow("line") << 3;
    }
    void selectionDoesNotControlVisibility()
    {
        QFETCH(int, drawType);
        hnRoadDiseaseInfo disease;
        disease.nDrawType = drawType;
        hn2dRectI cell;
        cell.p0 = {100, 1500, 16}; cell.p1 = {200, 1500, 16};
        cell.p2 = {200, 1600, 16}; cell.p3 = {100, 1600, 16};
        disease.vec2dRect.push_back(cell);
        cell.p0.x = 300;
        disease.vec2dRect.push_back(cell);
        hn3dPixWidget view;
        const QPainterPath browsing = view.sdkDiseaseScenePath(disease);
        QVERIFY(!browsing.isEmpty());
        view.m_selectedSdkDiseaseKey = QStringLiteral("DisJL#1");
        QCOMPARE(view.sdkDiseaseScenePath(disease), browsing);
        view.m_selectedSdkDiseaseKey.clear();
        QCOMPARE(view.sdkDiseaseScenePath(disease), browsing);
        view.m_selectedSdkDiseaseKey = QStringLiteral("DisJL#2");
        QCOMPARE(view.sdkDiseaseScenePath(disease), browsing);
        QVERIFY(disease.vec3dRect.empty());
        QCOMPARE(disease.vec2dRect.size(), size_t(2));
        QCOMPARE(disease.vec2dRect[0].p0.x, 100);
    }
    void storedGeometryAndMissingGeometry()
    {
        hn3dPixWidget view;
        hnRoadDiseaseInfo disease;
        QVERIFY(view.sdkDiseaseScenePath(disease).isEmpty());
        hn3dRectI cell;
        cell.p0 = {100, 1500, 0, 16}; cell.p1 = {200, 1500, 0, 16};
        cell.p2 = {200, 1600, 0, 16}; cell.p3 = {100, 1600, 0, 16};
        disease.vec3dRect.push_back(cell);
        const QPainterPath path = view.sdkDiseaseScenePath(disease);
        QVERIFY(!path.isEmpty());
        view.m_selectedSdkDiseaseKey = QStringLiteral("DisJL#1");
        QCOMPARE(view.sdkDiseaseScenePath(disease), path);
        QCOMPARE(disease.vec3dRect[0].p0.x, 100);
    }
    void littleFrameAcrossImageBoundary()
    {
        hn3dPixWidget view;
        hnRoadDiseaseInfo disease;
        hn3dRectI cell;
        cell.p0 = {100, 4050, 0, 16}; cell.p1 = {200, 4050, 0, 16};
        cell.p2 = {200, 50, 0, 8}; cell.p3 = {100, 50, 0, 8};
        disease.vec3dRect.push_back(cell);
        const QPainterPath path = view.sdkDiseaseScenePath(disease);
        QVERIFY(!path.isEmpty());
        QCOMPARE(path.boundingRect(), QRectF(100, -4142, 100, 96));
        QCOMPARE(disease.vec3dRect.size(), size_t(1));
    }
    void mirroredSourceMatchesDisplayedCoordinates_data()
    {
        QTest::addColumn<bool>("horizontal");
        QTest::addColumn<bool>("vertical");
        QTest::newRow("normal") << false << false;
        QTest::newRow("horizontal") << true << false;
        QTest::newRow("vertical") << false << true;
        QTest::newRow("both") << true << true;
    }
    void mirroredSourceMatchesDisplayedCoordinates()
    {
        QFETCH(bool, horizontal);
        QFETCH(bool, vertical);
        hnRoadDiseaseInfo source;
        hn2dRectI cell;
        cell.p0 = {100, 1500, 16}; cell.p1 = {200, 1500, 16};
        cell.p2 = {200, 1600, 16}; cell.p3 = {100, 1600, 16};
        source.vec2dRect.push_back(cell);
        hn3dPixWidget view;
        Project3d& mirror = hnDataManager::getDataManager()->project.image2d;
        mirror.horizontal = false;
        mirror.vertical = false;
        const QPainterPath expected = view.sdkDiseaseScenePath(source);
        QVERIFY(!expected.isEmpty());
        mirror.horizontal = horizontal;
        mirror.vertical = vertical;
        const QPainterPath mapped = view.sdkDiseaseScenePath(source);
        mirror.horizontal = false;
        mirror.vertical = false;
        QCOMPARE(mapped, expected);
        QCOMPARE(source.vec2dRect[0].p0.x, 100);
        QCOMPARE(source.vec2dRect[0].p0.y, 1500);
        QVERIFY(source.vec3dRect.empty());
    }

    void bothViewMirrorCombinationsKeepStoredGeometryStable()
    {
        auto manager = hnDataManager::getDataManager();
        manager->geometry.useSaved = false;
        hnRoadDiseaseInfo source;
        hn2dRectI cell;
        cell.p0 = {100, 1500, 16}; cell.p1 = {200, 1500, 16};
        cell.p2 = {200, 1600, 16}; cell.p3 = {100, 1600, 16};
        source.vec2dRect.push_back(cell);
        hn3dPixWidget baseline;
        baseline.sdkDiseaseScenePath(source);
        const hnRoadDiseaseInfo canonical = manager->geometry.saved;
        for (int two = 0; two < 4; ++two)
        {
            for (int three = 0; three < 4; ++three)
            {
                manager->project.image2d.horizontal = (two & 1) != 0;
                manager->project.image2d.vertical = (two & 2) != 0;
                manager->project.image.horizontal = (three & 1) != 0;
                manager->project.image.vertical = (three & 2) != 0;
                hn3dPixWidget view;
                view.m_isHMirrored = manager->project.image.horizontal;
                view.m_isVMirrored = manager->project.image.vertical;
                const QPainterPath expected = view.sdkDiseaseScenePath(canonical);
                QCOMPARE(view.sdkDiseaseScenePath(source), expected);
                QCOMPARE(manager->geometry.saved.vec3dRect[0].p0.x, canonical.vec3dRect[0].p0.x);
                QCOMPARE(manager->geometry.saved.vec3dRect[0].p0.y, canonical.vec3dRect[0].p0.y);
                QCOMPARE(manager->geometry.saved.vec3dRect[0].p0.bottomEncoderMile,
                    canonical.vec3dRect[0].p0.bottomEncoderMile);

                hn2dPixWidget twoView;
                twoView.m_isHMirrored = manager->project.image2d.horizontal;
                twoView.m_isVMirrored = manager->project.image2d.vertical;
                const QPoint displayed2d(twoView.m_isHMirrored ? 1023 - 100 : 100,
                    twoView.m_isVMirrored ? 4095 - 1500 : 1500);
                hn3dPointWithMileI mapped3d;
                QVERIFY(twoView.mapSdkPointTo3d(QStringLiteral("16"), displayed2d, mapped3d));
                QCOMPARE(mapped3d.x, 100);
                QCOMPARE(mapped3d.y, 1500);
                QCOMPARE(mapped3d.bottomEncoderMile, 16);
                const QPoint displayed3d(view.m_isHMirrored ? 1023 - 100 : 100,
                    view.m_isVMirrored ? 4095 - 1500 : 1500);
                hn2dPointWithMileI mapped2d;
                QVERIFY(view.mapSdkPointTo2d(QStringLiteral("GREY16"), displayed3d, mapped2d));
                QCOMPARE(mapped2d.x, 100);
                QCOMPARE(mapped2d.y, 1500);
                QCOMPARE(mapped2d.m_dmi, 16);
            }
        }
        manager->project.image2d.horizontal = manager->project.image2d.vertical = false;
        manager->project.image.horizontal = manager->project.image.vertical = false;
    }

    void differentFrameSizesAndMileageOffsetKeepCanonicalGeometry()
    {
        auto manager = hnDataManager::getDataManager();
        manager->project.settings.picPixelY = 1024;
        manager->project.settings.dRadioY = 2.0 / 1024;
        manager->project.mileDiff = 1.0;
        hn2dPixWidget twoView;
        twoView.m_pixHeight = 1024;
        hnMile frame; frame.dEnclMile = 18;
        twoView.m_pixNameHnMileMap.clear();
        twoView.m_pixNameHnMileMap.insert(QStringLiteral("18"), frame);
        hn3dPixWidget threeView;
        threeView.m_2dMileVector.clear();
        for (int mile = 0; mile < 40; mile += 2)
        { frame.dEnclMile = mile; threeView.m_2dMileVector.append(frame); }
        for (int flags = 0; flags < 4; ++flags)
        {
            twoView.m_isHMirrored = (flags & 1) != 0;
            twoView.m_isVMirrored = (flags & 2) != 0;
            hn3dPointWithMileI mapped3d;
            const QPoint displayed(twoView.m_isHMirrored ? 923 : 100, twoView.m_isVMirrored ? 523 : 500);
            QVERIFY(twoView.mapSdkPointTo3d(QStringLiteral("18"), displayed, mapped3d));
            QCOMPARE(mapped3d.x, 100);
            QCOMPARE(mapped3d.y, 3060);
            QCOMPARE(mapped3d.bottomEncoderMile, 16);
            threeView.m_isHMirrored = twoView.m_isHMirrored;
            threeView.m_isVMirrored = twoView.m_isVMirrored;
            hn2dPointWithMileI mapped2d;
            const QPoint threeDisplayed(threeView.m_isHMirrored ? 923 : 100,
                threeView.m_isVMirrored ? 1035 : 3060);
            QVERIFY(threeView.mapSdkPointTo2d(QStringLiteral("GREY16"), threeDisplayed, mapped2d));
            QCOMPARE(mapped2d.x, 100);
            QCOMPARE(mapped2d.y, 500);
            QCOMPARE(mapped2d.m_dmi, 18);
        }
        manager->project.settings = hnProjectSetInfo();
        manager->project.mileDiff = 0;
    }

    void calibrationSurvivesReopen()
    {
        // 首次打开不写旧工程；显示方向改变后，新建的视图仍按原方向换算。
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        auto& project = hnDataManager::getDataManager()->project;
        project.root = folder.path();
        hn2DProject road;
        road.m_strProjectPath = project.root;
        QSettings settings(project.root + QStringLiteral("/mirroredSetting.ini"), QSettings::IniFormat);
        settings.setValue(QStringLiteral("CONFIG/VMirrored"), true);
        settings.sync();
        hn2d3dPixBaseWidget original;
        original.loadRoadMileageDirection();
        QVERIFY(original.m_bRoadYForward);
        QVERIFY(!settings.contains(QStringLiteral("CONFIG/RoadYIncreasesWithMileage")));
        for (bool flip : { false, true, false })
        {
            road.setIsVMirrored(flip);
            hn2d3dPixBaseWidget reopened;
            reopened.loadRoadMileageDirection();
            QVERIFY(reopened.m_bRoadYForward);
            reopened.m_isVMirrored = flip;
            reopened.m_pixHeight = 2603;
            pixImagePoint point{QStringLiteral("frame"), QPoint(100, 1583)};
            if (flip) point.pixPoint.setY(2602 - 1583);
            QCOMPARE(reopened.sdkDiseasePointToEncoderMile(point), 16.0 + 1584 * 2.0 / 2603);
        }
        project.root.clear();
    }

    void cellRangesFromStoredPixels()
    {
        // 双向绘制以各自原图顶点计算范围，不依赖屏幕上下顺序。
        hn2d3dPixBaseWidget view;
        hnRoadDiseaseInfo disease;
        hn2dRectI cell;
        cell.p0 = cell.p1 = {100, 1290, 52};
        cell.p2 = cell.p3 = {100, 1875, 52};
        disease.vec2dRect.push_back(cell);
        view.m_pixHeight = 2603;
        view.m_heightScale = 2.0 / 2603;
        view.m_bRoadYForward = true;
        view.updateNewCellMileage(disease, 0);
        QCOMPARE(disease.dMileage, 52.0 + 1583.5 * 2.0 / 2603);
        // ͬһ�����ֶ� 52 ��Ӧ����֡��� 52.8 �ס�
        view.m_imageDistanceMeters = 2.4;
        view.m_pixHeight = 4000;
        view.m_heightScale = 0.0006;
        view.updateNewCellMileage(disease, 0);
        QCOMPARE(disease.dMileage, 52.8 + 1583.5 * 0.0006);
        hn3dRectI cloud;
        cloud.p0 = cloud.p1 = {100, 616, 0, 32};
        cloud.p2 = cloud.p3 = {100, 841, 0, 32};
        disease.vec3dRect.push_back(cloud);
        view.m_widgetType = WIDGET_3D;
        view.m_pixHeight = 4000;
        view.m_heightScale = 0.002;
        view.updateNewCellMileage(disease, 14.673476757587398);
        QVERIFY(qAbs(disease.dMileage - 53.21667) < 0.002);
    }

    void reverseAcquisitionBothDirections()
    {
        // K1114: 原图第 1290 至 1875 行在翻转后对应同一条白色标线。
        auto& project = hnDataManager::getDataManager()->project;
        project.settings.picPixelY = 2603;
        project.settings.dRadioY = 2.0 / 2603;
        project.image.height = 4000;
        project.mileDiff = 14.673476757587398;
        hn2dPixWidget road;
        hn3dPixWidget cloud;
        road.m_pixHeight = 2603;
        cloud.m_pixHeight = 4000;
        road.m_bRoadYForward = cloud.m_bRoadYForward = true;
        hnMile frame;
        frame.dEnclMile = 52;
        road.m_pixNameHnMileMap.insert(QStringLiteral("52"), frame);
        cloud.m_2dMileVector.clear();
        cloud.m_2dMileVector.append(frame);
        for (int flags = 0; flags < 16; flags++)
        {
            road.m_isHMirrored = (flags & 1) != 0;
            road.m_isVMirrored = (flags & 2) != 0;
            cloud.m_isHMirrored = (flags & 4) != 0;
            cloud.m_isVMirrored = (flags & 8) != 0;
            for (int row : { 1290, 1583, 1875 })
            {
                QPoint pixel(100, row);
                if (road.m_isHMirrored) pixel.setX(923);
                if (road.m_isVMirrored) pixel.setY(2602 - row);
                hn3dPointWithMileI mapped;
                QVERIFY(road.mapSdkPointTo3d(QStringLiteral("52"), pixel, mapped));
                QCOMPARE(mapped.bottomEncoderMile, 32);
                QCOMPARE(mapped.x, 100);
                QCOMPARE(mapped.y, qRound((40.0 - (52.0 + (row + 1) * 2.0 / 2603 - project.mileDiff)) * 500));
                if (row == 1583)
                {
                    QVERIFY(mapped.y >= 611 && mapped.y <= 839);
                }
                QPoint display(mapped.x, mapped.y);
                if (cloud.m_isHMirrored) display.setX(1023 - mapped.x);
                if (cloud.m_isVMirrored) display.setY(3999 - mapped.y);
                hn2dPointWithMileI back;
                QVERIFY(cloud.mapSdkPointTo2d(QStringLiteral("GREY32"), display, back));
                QCOMPARE(back.m_dmi, 52);
                QCOMPARE(back.x, 100);
                QVERIFY(qAbs(back.y - row) <= 1);
            }
        }
        project.settings = hnProjectSetInfo();
        project.image.height = 4096;
        project.mileDiff = 0;
    }

    void verticalMirrorDoesNotChangeSavedDiseaseMileage()
    {
        // 同一原图点在不同显示方向下应保持里程不变。
        hn2d3dPixBaseWidget view;
        pixImagePoint point{QStringLiteral("frame"), QPoint(100, 500)};
        const double expected = view.sdkDiseasePointToEncoderMile(point);
        view.m_isVMirrored = true;
        point.pixPoint.setY(2047 - 500);
        QCOMPARE(view.sdkDiseasePointToEncoderMile(point), expected);
    }
};
QTEST_APPLESS_MAIN(BrowseTests)
#include "main.moc"
