#include "../../hnRoadDataProcess/hnDiseaseSeamRepair.h"
#include "../../hnRoadDataProcess/hnResultDbOperations.h"
#include "../../hnCommon/hnDiseaseAreaRule.h"
#include <limits>
#include "sqlite3.h"
#include <QApplication>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QStandardItemModel>
#include <QHeaderView>
#include <QDir>
#include <QFileInfo>
#include <QMap>
#include <QMessageBox>
#include <QProgressDialog>
#include <QSet>
#include <QSettings>
#include "../../hnRoadDataProcess/hnMeasurementChannels.h"
#include <QTimer>
#include <vector>
#include <QTemporaryDir>
#include <iostream>
#include <cmath>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL " << __LINE__ << ": " #expr << std::endl; return 1; } } while (false)

namespace
{
    struct Db
    {
        sqlite3* handle = nullptr;
        Db(const QString& path, int flags)
        { sqlite3_open_v2(path.toUtf8().constData(), &handle, flags, nullptr); }
        ~Db() { if (handle) sqlite3_close(handle); }
        bool execute(const char* sql) { return sqlite3_exec(handle, sql, nullptr, nullptr, nullptr) == SQLITE_OK; }
        QByteArray read(const char* sql)
        {
            sqlite3_stmt* statement = nullptr;
            QByteArray result;
            if (sqlite3_prepare_v2(handle, sql, -1, &statement, nullptr) == SQLITE_OK)
            {
                while (sqlite3_step(statement) == SQLITE_ROW)
                {
                    for (int i = 0; i < sqlite3_column_count(statement); ++i)
                    {
                        result.append(reinterpret_cast<const char*>(sqlite3_column_text(statement, i)), sqlite3_column_bytes(statement, i));
                        result.append('|');
                    }
                    result.append('\n');
                }
            }
            sqlite3_finalize(statement);
            return result;
        }
    };

    bool near(double a, double b) { return std::abs(a-b) < 0.000001; }
}

// 使用生产的批处理窗口编排，替换工程列表与外部病害参数。
enum { PROJECT_2D_TYPE, PROJECT_23D_TYPE };
namespace HnProjectEnums
{
    enum { CityRoad, DegreeRoad2018 };
    int roadTypeQStringToEnum(const QString&) { return CityRoad; }
}

struct ProjectStub
{
    QString path, name;
    double _RoadImgDis = 2;
    const ProjectStub* get2DProject() const { return this; }
    // 既有联测样本是二三维联合工程，不启用单帧修复。
    const ProjectStub* get3DProject() const { return this; }
    bool getIsVMirrored() const { return false; }
    QString get2DProPath() const { return QFileInfo(path).absolutePath(); }
    int getProjectType() const { return PROJECT_23D_TYPE; }
    QString getDbResultFilePath() const { return path; }
    QString getProjectName() const { return name; }
    struct Settings
    {
        int picPixelX = 4740, picPixelY = 2603;
        double dRadioX = 3.75 / 4740, dRadioY = 2.0 / 2603;
    };
    Settings getCurProSetInfo() const { return Settings(); }
};

struct ProjectManagerStub
{
    struct Rule
    {
        int nLevel = 1, nRoadSurfaceType = 0, nAreaFormula = 0;
        double fEffectWid = 0, fValidLen = 0, fValidArea = 0;
    };
    QVector<ProjectStub*> projects;
    bool bCityParameters = false;
    ProjectManagerStub* getProjectManager() { return this; }
    QVector<ProjectStub*> getAllBaseProject() const { return projects; }
    QMap<QString, std::vector<Rule>> getTableNamesDiseaseInfoMap(int, int) const
    {
        QMap<QString, std::vector<Rule>> result;
        result.insert(QStringLiteral("DisJL"), { Rule() });
        // 复用生产批处理，模拟已对齐的城镇水泥线裂参数。
        if (bCityParameters)
        {
            Rule stCity;
            stCity.nLevel = 0;
            stCity.nRoadSurfaceType = 1;
            stCity.nAreaFormula = 1;
            stCity.fEffectWid = 0.20;
            stCity.fValidLen = 1.0;
            result.insert(QStringLiteral("DisXLL"), { stCity });
        }
        return result;
    }
};

class hnRoadDataProcess : public QWidget
{
public:
    ProjectManagerStub* m_projects = nullptr;
    QStringList m_diseaseSeamRepairIssues;
    void repairImportedDiseaseSeams();
    bool showImportedDiseaseAreaSummary(int, int, int, int, const QStringList&)
    {
        // 既有批量数据库回归不打开新的导航窗口。
        return false;
    }
};

#include "production-batch.inc"

enum { ROAD_LQ_SURFACE };
struct hnRoadTypeSetInfo
{
    double dRutThreslodDown = 10.0;
    double dRutThreslodUp = 15.0;
};
namespace hnApp
{
    class hnDataManager
    {
    public:
        static hnDataManager* getDataManager()
        {
            static hnDataManager manager;
            return &manager;
        }
        bool getRoadTypeSetInfo(int, const QString&, int, int, hnRoadTypeSetInfo&)
        {
            return true;
        }
    };
}
namespace hnCommon
{
    struct hnRoadDiseaseInfo
    {
        double dDmiStart, dDmiEnd, dDmi, dMileage, dLength, dRealLen, dWidth, dReaWidth, dArea, dRoadWidth, diseaseWeight;
        int nRSurfaceType, nDrawType, nLevel;
        char strDiseaseTableName[32], strDisName[32];
    };
}
struct hnOutExcelMile
{
    double start = 0.0, end = 1.0;
    int RoadSurface = 0, RoadGrad = 2;
    QString RoadDegreestr;
    double getStartDmi() const { return start; }
    double getEndDmi() const { return end; }
    double getStartMile() const { return start; }
    double getEndMile() const { return end; }
};
struct hnRutProjectStub
{
    // 报表入口会按采集通道判断是否缺少车辙文件。
    int _RutMode = 0;
    hnRutProjectStub* get2DProject() { return this; }
    QString getBasePath() const { return QString(); }
    int getBaseDrawType() const { return 0; }
};
struct hnReportProjectInfo
{
    static double roadWidth(hnRutProjectStub*) { return 3.5; }
};
class hnOutExcelMileManage
{
public:
    struct Set { double RutDisWidth = 0.4; int czDisOutSelectExcel = 1; int sheetRoundingOffNum = 1; } setting;
    struct ProjectSet { int nDrawType = 0; } m_projectSet;
    struct Equipment { bool PQI = false; } m_equipMentList;
    hnRutProjectStub project;
    hnRutProjectStub* m_project = &project;
    Set* m_xrSetting = &setting;
    int m_standard = HnProjectEnums::CityRoad;
    QVector<hnCommon::hnRoadDiseaseInfo> rutDiss;
    QVector<double> maxDepth, left, right;
    bool readRutDiseaseDepths(QVector<hnOutExcelMile>& cells, QVector<double>& max, QVector<double>& l, QVector<double>& r)
    {
        max = maxDepth;
        l = left;
        r = right;
        return cells.size() == max.size() && max.size() == l.size() && l.size() == r.size();
    }
    void reportExcelError(const QString&) {}
    bool appendRutDiseases(QVector<hnOutExcelMile>& vecCells);
};
#include "../../hnRoadDataProcess/hnCityReportRules.h"
#include "../../hnRoadDataProcess/DrPciCalculator.h"
#include "production-rut.inc"

// 检查实际出表函数的阈值、左右轮迹、共享分段边界以及二维未闭合尾段规则。
int checkRutDiseaseThreshold()
{
    hnOutExcelMileManage worker;
    worker.maxDepth << 15.0 << 16.0 << 15.1;
    worker.left << 15.0 << 16.0 << 15.1;
    worker.right << 10.0 << 15.1 << 0.0;
    QVector<hnOutExcelMile> cells(3);
    cells[1].start = 1.0;
    cells[1].end = 2.0;
    cells[2].start = 2.5;
    cells[2].end = 2.0;
    CHECK(worker.appendRutDiseases(cells));
    CHECK(worker.rutDiss.size() == 1);
    // 左侧末段仍超阈值，二维不生成；右侧起点在下一段，面积不向前分摊。
    const auto& rut = worker.rutDiss.at(0);
    CHECK(near(rut.dArea, 0.4) && near(rut.dDmiStart, 2.0) && near(rut.dDmiEnd, 2.0));
    CHECK(rut.nLevel == 0);
    double area = 0.0;
    CHECK(hnDrPci::clippedWeightedArea(rut.dDmiStart, rut.dDmiEnd, rut.dArea, 1.0, 0.0, 2.0, area) && near(area, 0.0));
    CHECK(hnDrPci::clippedWeightedArea(rut.dDmiStart, rut.dDmiEnd, rut.dArea, 1.0, 2.0, 3.0, area) && near(area, 0.4));

    worker.left[0] = 15.6;
    worker.left[2] = 15.0;
    CHECK(worker.appendRutDiseases(cells));
    CHECK(worker.rutDiss.size() == 2);
    CHECK(near(worker.rutDiss.at(0).dArea, 0.8) && near(worker.rutDiss.at(0).dDmiStart, 2.0));
    CHECK(near(worker.rutDiss.at(1).dArea, 0.4) && near(worker.rutDiss.at(1).dDmiStart, 2.0));

    hnCityReportRules cityRules;
    CHECK(near(cityRules.roundEven(14.5, 0), 14.0) && near(cityRules.roundEven(15.5, 0), 16.0));
    struct IriCase { const char* road; const char* a; const char* b; const char* c; };
    const IriCase cases[] = {
        {u8"快速路", "2.6", "4.1", "7.3"}, {u8"主干路", "4.1", "5.7", "7.8"},
        {u8"次干路", "4.1", "5.7", "7.8"}, {u8"支路", "4.6", "6.6", "8.3"}
    };
    for (const auto& item : cases)
    {
        const QString road = QString::fromUtf8(item.road);
        const QString pattern = QStringLiteral("=IF(%1<=%2,\"A\",IF(%1<=%3,\"B\",IF(%1<=%4,\"C\",\"D\")))");
        const QString a = QString::fromLatin1(item.a);
        const QString b = QString::fromLatin1(item.b);
        const QString c = QString::fromLatin1(item.c);
        CHECK(cityRules.iriGradeFormula(road, 4, false) == pattern.arg(QStringLiteral("E4"), a, b, c));
        CHECK(cityRules.iriGradeFormula(road, 4, true) == pattern.arg(QStringLiteral("AVERAGE(E4:F4)"), a, b, c));
    }
    worker.m_standard = HnProjectEnums::DegreeRoad2018;
    CHECK(worker.appendRutDiseases(cells));
    CHECK(worker.rutDiss.size() == 3);
    CHECK(worker.rutDiss.at(0).nLevel == 1 && worker.rutDiss.at(1).nLevel == 2 && worker.rutDiss.at(2).nLevel == 2);
    return 0;
}

// 对真实客户库只读，批量修复只作用于两个独立快照，第三个入口故意重复同一库。
int checkLegacyCity(const QString& qstrSource)
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    hnResultDbOperations database;
    QString qstrError;
    ProjectStub first, second, duplicate;
    first.path = QDir(temp.path()).filePath(QStringLiteral("first.db"));
    second.path = QDir(temp.path()).filePath(QStringLiteral("second.db"));
    CHECK(database.snapshot(qstrSource, first.path, qstrError));
    CHECK(database.snapshot(qstrSource, second.path, qstrError));
    first.name = QStringLiteral("第一工程");
    second.name = QStringLiteral("第二工程");
    duplicate = first;

    // 用生产导入后执行的批处理检查次数与结果，而不是直接执行 SQL 修补。
    ProjectManagerStub manager;
    manager.bCityParameters = true;
    manager.projects << &first << &duplicate << &second;
    hnRoadDataProcess window;
    window.m_projects = &manager;
    bool bTotalCorrect = false;
    QTimer observe;
    QObject::connect(&observe, &QTimer::timeout, [&]()
    {
        for (QWidget* widget : QApplication::topLevelWidgets())
        {
            auto* message = qobject_cast<QMessageBox*>(widget);
            if (!message || !message->isVisible())
            {
                continue;
            }
            bTotalCorrect = message->text().contains(QStringLiteral("检查 2 个工程，修复 6 条"));
            message->accept();
        }
    });
    observe.start(1);
    window.repairImportedDiseaseSeams();
    observe.stop();
    CHECK(bTotalCorrect);
    CHECK(window.m_diseaseSeamRepairIssues.isEmpty());

    // 仅派生宽度和面积变化，原框、桩号、短线过滤规则不随修复改写。
    Db original(qstrSource, SQLITE_OPEN_READONLY);
    const char* dimensions = "SELECT ID,Length,Width,RealLen,Mileage,DmiUp,DmiDown,PixelLen,hex(VecRect) FROM DisXLL ORDER BY ID";
    const char* areas = "SELECT ID,round(ReaWidth,2),round(Area,4) FROM DisXLL ORDER BY ID";
    Db firstDb(first.path, SQLITE_OPEN_READONLY), secondDb(second.path, SQLITE_OPEN_READONLY);
    CHECK(!original.read(dimensions).isEmpty());
    CHECK(firstDb.read(dimensions) == original.read(dimensions));
    CHECK(secondDb.read(dimensions) == original.read(dimensions));
    CHECK(firstDb.read(areas) == "1|0.2|0.4649|\n2|0.2|0.4416|\n3|0.2|0.4383|\n");
    CHECK(firstDb.read(areas) == secondDb.read(areas));
    CHECK(original.read(areas) == "1|0.0|0.0|\n2|0.0|0.0|\n3|0.0|0.0|\n");
    window.repairImportedDiseaseSeams();
    CHECK(window.m_diseaseSeamRepairIssues.isEmpty());
    CHECK(QDir(temp.path()).entryList(QStringList(QStringLiteral("*.bak")), QDir::Files).size() == 2);
    std::cout << "PASS: 3 old linear cracks per project, 2 unique projects, geometry unchanged, rerun skipped\n";
    return 0;
}

// 验证和手工计量共用的阈值：门槛内外、缺参数、历史证据不全及不受影响的非零记录。
int checkAreaReasons()
{
    hnDiseaseAreaRule rule;
    CHECK(rule.evaluate(0.0, true, true, true, 1, 0.78, 0.0, 0.0, 0.0, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::BelowLength);
    CHECK(rule.evaluate(0.0, true, true, true, 1, 1.0, 0.0, 0.0, 0.0, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::Unconfirmed);
    CHECK(rule.evaluate(0.0, true, true, true, 0, 0.5, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0)
        == hnDiseaseAreaRule::BelowArea);
    CHECK(rule.evaluate(0.0, true, true, true, 1, 1.92, 1.31, 2.32, 0.0, 0.0, 1.0, 0.0)
        == hnDiseaseAreaRule::InvalidWidth);
    CHECK(rule.evaluate(0.0, true, true, true, 1, 1.92, 1.31, 2.32, 0.0, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::Unconfirmed);
    CHECK(rule.evaluate(0.0, false, true, true, 1, 0.7, 0.1, 0.0, 0.0, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::MissingGeometry);
    CHECK(rule.evaluate(0.0, true, true, false, -1, 2.0, 0.1, 0.0, 0.0, 0.0, 0.0, 0.0)
        == hnDiseaseAreaRule::MissingRule);
    CHECK(rule.evaluate(0.0, true, false, true, 1, 0.7, 0.1, 0.0, 0.0, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::Unconfirmed);
    CHECK(rule.evaluate((std::numeric_limits<double>::quiet_NaN)(), true, true, true, 1, 2.0, 0.1, 0.0, 0.0, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::InvalidArea);
    CHECK(rule.evaluate(0.4649, true, true, true, 1, 1.92, 1.31, 2.32, 0.2, 0.2, 1.0, 0.0)
        == hnDiseaseAreaRule::NoIssue);
    return 0;
}

#include "production-area-display.inc"

class hnTestDiseaseAreaDelegate : public hnDiseaseAreaDelegate
{
public:
    explicit hnTestDiseaseAreaDelegate(QObject* parent) : hnDiseaseAreaDelegate(parent)
    {
        // 暴露生产委托的绘制属性供测试断言。
    }
    using hnDiseaseAreaDelegate::initStyleOption;
};

int checkAreaDisplay()
{
    // 数字数据不变，状态与原因只改变显示。
    QTableView view;
    QStandardItemModel model(4, 3, &view);
    model.setHorizontalHeaderLabels(QStringList() << QStringLiteral("桩号") << QStringLiteral("病害") << QStringLiteral("计算面积"));
    QStringList labels;
    labels << QStringLiteral("不计入") << QStringLiteral("计算异常") << QStringLiteral("待核对") << QString();
    for (int i = 0; i < labels.size(); i++)
    {
        model.setData(model.index(i, 0), QStringLiteral("K1114+20%1").arg(i));
        model.setData(model.index(i, 1), QStringLiteral("水泥线裂"));
        model.setData(model.index(i, 2), i == 3 ? 0.4649 : 0.0, Qt::EditRole);
        model.setData(model.index(i, 2), labels[i], Qt::UserRole + 1);
    }
    model.setData(model.index(0, 2), QStringLiteral("线裂长度 0.78 m，未达到 1.00 m。"), Qt::ToolTipRole);
    auto* delegate = new hnTestDiseaseAreaDelegate(&view);
    view.setItemDelegate(delegate);
    view.setModel(&model);
    view.setColumnWidth(0, 98);
    view.setColumnWidth(1, 105);
    view.setColumnWidth(2, 138);
    view.verticalHeader()->setDefaultSectionSize(35);
    for (int i = 0; i < labels.size(); i++)
    {
        QStyleOptionViewItem option;
        delegate->initStyleOption(&option, model.index(i, 2));
        CHECK(model.index(i, 2).data(Qt::EditRole).type() == QVariant::Double);
        if (!labels[i].isEmpty())
        {
            CHECK(option.text.endsWith(labels[i]));
        }
        else
        {
            CHECK(!option.text.contains(QChar(0x00b7)));
        }
    }
    CHECK(model.index(0, 2).data(Qt::ToolTipRole).toString().contains(QStringLiteral("0.78 m")));
    QString qstrPreview = QString::fromLocal8Bit(qgetenv("HN_AREA_PREVIEW"));
    if (!qstrPreview.isEmpty())
    {
        view.resize(384, 181);
        view.show();
        QApplication::processEvents();
        CHECK(view.grab().save(qstrPreview));
    }
    return 0;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    CHECK(app.arguments().size() >= 2);
    CHECK(checkAreaReasons() == 0);
    CHECK(checkAreaDisplay() == 0);
    CHECK(checkRutDiseaseThreshold() == 0);
    const QString source = app.arguments().at(1);
    if (source == QStringLiteral("--city-report"))
    {
        std::cout << "PASS: City IRI thresholds, two rut tracks, shared boundary and unclosed tail\n";
        return 0;
    }
    if (app.arguments().contains(QStringLiteral("--city")))
    {
        return checkLegacyCity(source);
    }
    hnDiseaseSeamRepair worker;
    hnDiseaseSeamRepair::Calibration cal;
    cal.widthPixels = 4740;
    cal.heightPixels = 2603;
    cal.frameMeters = 2.0;
    cal.metersPerPixelX = 3.75 / 4740.0;
    cal.metersPerPixelY = 2.0 / 2603.0;
    const auto ruleFor = [](const QString&, const QString& table, int, int)
    {
        hnDiseaseSeamRepair::Rule rule;
        if (table == QStringLiteral("DisJL")) rule.formula = 0;
        return rule;
    };
    const auto scan = [&](const QString& path) { return worker.inspect(path, cal, ruleFor); };
    // 环山坪超车道修复前副本：四条单帧、两条跨帧，保留所有原图顶点。
    if (app.arguments().contains(QStringLiteral("--mirror")))
    {
        cal.widthPixels = 6365;
        cal.heightPixels = 4000;
        cal.frameMeters = 2.4;
        cal.metersPerPixelX = 0.000588;
        cal.metersPerPixelY = 0.0006;
        CHECK(scan(source).changes.size() == 2);
        cal.repairSingleFrame = true;
        QTemporaryDir temp;
        QString qstrCopy = QDir(temp.path()).filePath(QStringLiteral("mirror.db"));
        QString qstrBackup, qstrError;
        CHECK(temp.isValid() && hnResultDbOperations().snapshot(source, qstrCopy, qstrError));
        auto mirrorPlan = scan(qstrCopy);
        CHECK(mirrorPlan.error.isEmpty() && mirrorPlan.changes.size() == 6);
        double centers[] = {104.2323, 102.9939, 103.1658, 0.9606, 4.3224, 3.9885};
        double lengths[] = {0.47, 0.65, 1.02, 0.90, 0.91, 0.79};
        double areas[] = {0.5875, 0.689, 0.8568, 0.639, 0.546, 0.5767};
        for (const auto& record : mirrorPlan.changes)
        {
            int index = int(record.id) - 1;
            CHECK(index >= 0 && index < 6 && record.table == QStringLiteral("DisJL"));
            CHECK(near(record.corrected[7], centers[index]) && near(record.corrected[0], lengths[index]));
            CHECK(near(record.corrected[4], areas[index]));
        }
        CHECK(worker.apply(mirrorPlan, qstrBackup, qstrError));
        Db fixed(qstrCopy, SQLITE_OPEN_READONLY), saved(qstrBackup, SQLITE_OPEN_READONLY);
        CHECK(fixed.read("SELECT hex(VecRect) FROM DisJL ORDER BY ID") == saved.read("SELECT hex(VecRect) FROM DisJL ORDER BY ID"));
        CHECK(scan(qstrBackup).changes.size() == 6);
        auto repeated = scan(qstrCopy);
        CHECK(repeated.error.isEmpty() && repeated.changes.isEmpty());
        std::cout << "PASS: 6 mirrored records, precise stakes, lengths, areas, backup and reopen\n";
        return 0;
    }
    const auto baseline = scan(source);
    if (!baseline.error.isEmpty()) std::cerr << baseline.error.toUtf8().constData() << std::endl;
    CHECK(baseline.error.isEmpty());
    CHECK(baseline.changes.size() >= 2);
    const char* originals = "SELECT ID,Length,Width,RealLen,ReaWidth,Area,DmiUp,DmiDown,Mileage,PixelLen,"
        "hex(VecRect),hex(Vec3dPoint),hex(AddFile5),Remark FROM DisJL WHERE ID IN (105,106) ORDER BY ID";
    const char* abnormal = "SELECT ID,Length,Width,Area,DmiUp,DmiDown,hex(VecRect),hex(AddFile5) "
        "FROM DisJL WHERE ID IN (126,128) ORDER BY ID";
    const char* geometry = "SELECT ID,hex(VecRect),hex(Vec3dPoint),hex(AddFile5),Remark "
        "FROM DisJL WHERE ID IN (126,128) ORDER BY ID";
    Db original(source, SQLITE_OPEN_READONLY);
    const QByteArray normalBefore = original.read(originals);
    const QByteArray abnormalBefore = original.read(abnormal);
    const QByteArray geometryBefore = original.read(geometry);
    CHECK(!normalBefore.isEmpty() && !abnormalBefore.isEmpty() && !geometryBefore.isEmpty());

    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QDir work(temp.path());
    const QString copy = work.filePath(QStringLiteral("test.db"));
    const QString stale = work.filePath(QStringLiteral("stale.db"));
    hnResultDbOperations database;
    QString backup, error;
    CHECK(database.snapshot(source, copy, error));
    CHECK(database.snapshot(source, stale, error));
    auto plan = scan(copy);
    CHECK(plan.error.isEmpty() && plan.changes.size() == baseline.changes.size());
    bool first = false, second = false;
    for (const auto& change : plan.changes)
    {
        if (change.table != QStringLiteral("DisJL")) continue;
        CHECK(change.id != 105 && change.id != 106);
        if (change.id == 126) first = near(change.corrected[0], 0.08) && near(change.corrected[4], 0.144);
        if (change.id == 128) second = near(change.corrected[0], 0.18) && near(change.corrected[4], 0.5328);
    }
    CHECK(first && second);
    QVector<int> progress;
    if (!worker.apply(plan, backup, error, [&](int n) { progress.append(n); }))
    {
        std::cerr << error.toUtf8().constData() << std::endl;
        return 1;
    }
    CHECK(progress.size() == plan.changes.size() && progress.first() == 1 && progress.last() == plan.changes.size());
    Db saved(backup, SQLITE_OPEN_READONLY), repaired(copy, SQLITE_OPEN_READONLY);
    CHECK(saved.read(abnormal) == abnormalBefore);
    CHECK(repaired.read(originals) == normalBefore);
    CHECK(repaired.read(geometry) == geometryBefore);
    CHECK(repaired.read("SELECT round(Length,2),round(Area,4) FROM DisJL WHERE ID IN (126,128) ORDER BY ID")
        == "0.08|0.144|\n0.18|0.5328|\n");
    CHECK(repaired.read("SELECT count(*) FROM HN_DISEASE_SEAM_REPAIR_V1") == "1|\n");
    auto secondRun = scan(copy);
    CHECK(secondRun.error.isEmpty() && secondRun.changes.isEmpty());
    CHECK(original.read(abnormal) == abnormalBefore);

    auto conflict = scan(stale);
    CHECK(conflict.changes.size() >= 2);
    Db changed(stale, SQLITE_OPEN_READWRITE);
    CHECK(changed.execute("UPDATE DisJL SET Length=123.45 WHERE ID=128"));
    const QByteArray beforeConflict = changed.read(abnormal);
    progress.clear();
    CHECK(!worker.apply(conflict, backup, error, [&](int n) { progress.append(n); }));
    CHECK(!progress.isEmpty() && changed.read(abnormal) == beforeConflict);
    CHECK(changed.read("SELECT count(*) FROM sqlite_master WHERE name='HN_DISEASE_SEAM_REPAIR_V1'") == "0|\n");
    const QString strip = work.filePath(QStringLiteral("strip.db"));
    CHECK(database.snapshot(source, strip, error));
    Db stripDb(strip, SQLITE_OPEN_READWRITE);
    CHECK(stripDb.execute("INSERT INTO DisXBTZ SELECT 900126,Mileage,RoadStandard,RSurfaceType,DrawType,Level,"
        "Length,Width,0.8627,Depth,PixelLen,PixelWid,4.31,0.2,VecRect,RectCnt,Vec3dPoint,n3dCnt,GpsTimer,GpsTimerCnt,"
        "Remark,'DisXBTZ',DiseaseType,Weight,DisName,AddFile4,AddFile5,Dmi,DmiUp,DmiDown,RoadWidth "
        "FROM DisJL WHERE ID=126"));
    const auto stripRule = [](const QString&, const QString& table, int, int)
    {
        hnDiseaseSeamRepair::Rule rule;
        if (table == QStringLiteral("DisXBTZ"))
        {
            rule.formula = 1;
            rule.effectWidth = 0.20;
        }
        return rule;
    };
    const auto stripPlan = worker.inspect(strip, cal, stripRule);
    CHECK(stripPlan.error.isEmpty());
    bool stripFound = false;
    for (const auto& change : stripPlan.changes)
        if (change.table == QStringLiteral("DisXBTZ") && change.id == 900126)
            stripFound = near(change.corrected[2], 1.80) && near(change.corrected[3], 0.20) &&
                near(change.corrected[4], 0.3604);
    CHECK(stripFound);

    // 旧 DLL 混装可能在完成标记写入后继续增加坏记录；重开必须识别新增记录。
    if (app.arguments().size() >= 4)
    {
        const QString alreadyMarked = work.filePath(QStringLiteral("already-marked.db"));
        CHECK(database.snapshot(app.arguments().at(3), alreadyMarked, error));
        Db marked(alreadyMarked, SQLITE_OPEN_READONLY);
        CHECK(marked.read("SELECT count(*) FROM HN_DISEASE_SEAM_REPAIR_V1") == "1|\n");
        const auto late = scan(alreadyMarked);
        CHECK(late.error.isEmpty() && late.changes.size() == 1);
        CHECK(late.changes.first().id == 129 && near(late.changes.first().corrected[0], 0.26));
        CHECK(worker.apply(late, backup, error));
        CHECK(marked.read("SELECT round(Length,2),round(Area,4) FROM DisJL WHERE ID=129") == "0.26|0.0962|\n");
        CHECK(scan(alreadyMarked).changes.isEmpty());
    }

    ProjectStub projectA, projectB, clean;
    projectA.path = work.filePath(QStringLiteral("project-a.db"));
    projectA.name = QStringLiteral("贵州遵义 · 工程一");
    projectB.path = work.filePath(QStringLiteral("project-b.db"));
    projectB.name = QStringLiteral("贵州遵义 · 工程二");
    clean.path = copy;
    clean.name = QStringLiteral("已修复工程");
    CHECK(database.snapshot(source, projectA.path, error));
    CHECK(database.snapshot(source, projectB.path, error));
    ProjectManagerStub manager;
    manager.projects << &projectA << &projectB << &clean;
    hnRoadDataProcess window;
    window.m_projects = &manager;
    window.resize(800, 520);
    window.show();
    bool sawProgress = false;
    bool sawSummary = false;
    bool grabbing = false;
    bool savedScreenshot = app.arguments().size() < 3 || app.arguments().at(2) == QStringLiteral("-");
    QTimer observe;
    observe.setInterval(0);
    QObject::connect(&observe, &QTimer::timeout, [&]()
    {
        for (QWidget* widget : QApplication::topLevelWidgets())
        {
            if (!widget->isVisible()) continue;
            if (auto* progressWindow = qobject_cast<QProgressDialog*>(widget))
            {
                sawProgress = sawProgress || progressWindow->maximum() == 6;
                if (!savedScreenshot && !grabbing && progressWindow->labelText().contains(QStringLiteral("正在修复病害")))
                {
                    grabbing = true;
                    savedScreenshot = progressWindow->grab().save(app.arguments().at(2));
                    grabbing = false;
                }
            }
            if (auto* message = qobject_cast<QMessageBox*>(widget))
            {
                sawSummary = message->text().contains(QStringLiteral("检查 3 个工程，修复 4 条"));
                observe.stop();
                QTimer::singleShot(0, message, &QMessageBox::accept);
                break;
            }
        }
    });
    observe.start();
    window.repairImportedDiseaseSeams();
    observe.stop();
    CHECK(sawProgress && sawSummary && savedScreenshot);
    CHECK(window.m_diseaseSeamRepairIssues.isEmpty());
    CHECK(scan(projectA.path).changes.isEmpty() && scan(projectB.path).changes.isEmpty());
    Db a(projectA.path, SQLITE_OPEN_READONLY), b(projectB.path, SQLITE_OPEN_READONLY);
    CHECK(a.read(abnormal) == repaired.read(abnormal));
    CHECK(b.read(abnormal) == repaired.read(abnormal));
    std::cout << "PASS: " << plan.changes.size() << " candidate records, unchanged controls, backup, rollback, and multi-project progress\n";
    return 0;
}
