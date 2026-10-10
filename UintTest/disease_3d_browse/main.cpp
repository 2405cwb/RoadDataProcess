#include <QtTest/QTest>
#include <QtMath>
#include <QMap>
#include <vector>
#include <algorithm>
#include <climits>
#include <sqlite3.h>
#include <QTemporaryDir>
#include <QFileInfo>
#include <QtConcurrent>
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
    int nID = 1;
    char strDiseaseTableName[32] = "DisJL";
    std::vector<hn2dRectI> vec2dRect;
    std::vector<hn3dRectI> vec3dRect;
    int nDrawType = 1;
};
struct hnProjectSetInfo { int picPixelX = 1024, picPixelY = 4096; double dRadioY = 8.0 / 4096; };
struct Project3d
{
    bool horizontal = false, vertical = false;
    int getImagePixelWidth() const { return 1024; }
    int getImagePixelHeight() const { return 4096; }
    double getImageHeightScale() const { return 8.0 / 4096; }
    bool getIsHMirrored() const { return horizontal; }
    bool getIsVMirrored() const { return vertical; }
};
struct Project
{
    Project3d image;
    Project3d image2d;
    Project3d* get3DProject() { return &image; }
    Project3d* get2DProject() { return &image2d; }
    hnProjectSetInfo getCurProSetInfo() { return hnProjectSetInfo(); }
    double get2d3dMileDiff() const { return 0; }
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
    GeometryService* getDiseaseService() { return &geometry; }
};
struct hn2d3dCoordinates { int single2dXToSingle3dX(int x) const { return x; } };
struct pixImagePoint { QString pixName; QPoint pixPoint; };
enum class hn3dImageMode { Gray, RGB };
enum SdkLittleFrameRenderMode { SdkLittleFrameRenderDenseRect, SdkLittleFrameRenderSparseCells };
struct hn2d3dPixBaseWidget
{
    QPainterPath sdkDiseaseScenePath(const hnRoadDiseaseInfo&) { return QPainterPath(); }
};
struct hn3dPixWidget : hn2d3dPixBaseWidget
{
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
            m_encoderMileGrayPixNameMap.insert(mile, QString::number(mile));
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
        hnRoadDiseaseInfo displayed = source;
        hn2dRectI& displayCell = displayed.vec2dRect[0];
        for (auto point : { &displayCell.p0, &displayCell.p1, &displayCell.p2, &displayCell.p3 })
        {
            if (horizontal) point->x = 1023 - point->x;
            if (vertical) point->y = 4095 - point->y;
        }
        hn3dPixWidget view;
        Project3d& mirror = hnDataManager::getDataManager()->project.image2d;
        mirror.horizontal = false;
        mirror.vertical = false;
        const QPainterPath expected = view.sdkDiseaseScenePath(displayed);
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
};
QTEST_APPLESS_MAIN(BrowseTests)
#include "main.moc"
