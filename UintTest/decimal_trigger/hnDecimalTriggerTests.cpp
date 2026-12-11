#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QCryptographicHash>
#include <QDebug>
#include <QException>
#include <QSet>
#include <cmath>
#include <iostream>
#include "../../hnCommon/hnDecimalTriggerParser.h"
#include "../../hnRoadDataProcess/hnGpsEmergencyRecoveryTool.h"
#include "../../hnQtCommon/GPSInfo.h"
#include "../../hnQtCommon/MapGPSMile.h"
#include "../../hnQtCommon/SynTrigInfo.h"
#include "../../hnQtCommon/TempGpsStrs.h"
#include "../../hnQtCommon/DataIdx.h"

namespace hnPro
{
struct TestSettings { double dEndEnclMile = 1582.0; };
struct hnProject
{
    QString root;
    QString _DataDate = QStringLiteral("20261027");
    bool lineCamera = false;
    TestSettings settings;
    QString get2DProPath() { return root; }
    hnProject* get2DProject() { return this; }
    TestSettings getCurProSetInfo() { return settings; }
    bool isLineCameraProject() { return lineCamera; }
    int enclToTrueMile(double dmi) { return qRound(dmi); }
};
}
struct hnGpsMatchContext
{
    QString error, triggerPath, outputRoot;
    QStringList warnings;
    double synchronizedGpsLength = 0.0;
    int outsideGpsRows = 0;
    QStringList partialTrack;
    bool emergencyApproved = false, emergencyUsed = false;
    QSharedPointer<hnGpsEmergencyPlan> emergencyPlan, approvedPlan;
    bool report(int, const QString&) { return true; }
};
struct MyCommonMethods
{
    static int csharpRoundToInt(double value) { return static_cast<int>(std::nearbyint(value)); }

    static QStringList ReadAllLines(const QString& path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return QStringList();
        return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    }
};
struct hnRoadDataProcess
{
    struct Equipment { int equipType = 0; } equipment;
    Equipment* m_xrSetting = &equipment;
    bool GetRoadGPSTime2Dmi(hnPro::hnProject* project, QString source, hnGpsMatchContext* context);
    bool GetGPSMileMapping(hnPro::hnProject* project, QString path, hnGpsMatchContext* context);
};
#include "production-gps.inc"

#define CHECK(condition) do { if (!(condition)) { std::cerr << "FAIL line " << __LINE__ << ": " #condition << std::endl; return 1; } } while (false)

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    CHECK(argc == 2);
    const QString sourceRoot = QString::fromLocal8Bit(argv[1]);
    const QString triggerPath = QDir(sourceRoot).filePath(QStringLiteral("RoadImg/SYN/trigger.txt"));
    const QString gpsPath = QDir(sourceRoot).filePath(QStringLiteral("RoadImg/SYN/gps.txt"));
    const QStringList source = MyCommonMethods::ReadAllLines(triggerPath);
    hnDecimalTriggerParser parser;
    QVector<hnDecimalTriggerRecord> records;
    bool recognized = false;
    QString error;
    CHECK(parser.parse(source, records, recognized, error) && recognized);
    CHECK(records.size() == 791 && records.first().frameIndex == 1 && records.last().frameIndex == 791);
    CHECK(records.first().encoderMillimeters == 2000 && records.last().encoderMillimeters == 1582000);
    CHECK(records.first().utcMicroseconds % 1000000 == 818828);
    CHECK(QDateTime::fromMSecsSinceEpoch(records.first().utcMicroseconds / 1000, Qt::UTC).time() == QTime(6, 36, 28, 818));
    CHECK(records.at(9).frameIndex == 10);
    const QStringList validPair = source.mid(0, 2);
    const QStringList legacy = QStringList() << QStringLiteral("%XRC,00000000,063617164,00000000,0,0,4F");
    CHECK(parser.parse(legacy, records, recognized, error) && !recognized);
    QStringList invalid = validPair;
    invalid[1].replace(QStringLiteral(",151,419,"), QStringLiteral(",151,1000,"));
    CHECK(!parser.parse(invalid, records, recognized, error) && recognized && !error.isEmpty());
    invalid = validPair;
    invalid[1].replace(QStringLiteral("20261027"), QStringLiteral("20260230"));
    CHECK(!parser.parse(invalid, records, recognized, error));
    invalid = validPair;
    invalid[1].replace(QStringLiteral("0000004000"), QStringLiteral("0000001000"));
    CHECK(!parser.parse(invalid, records, recognized, error));
    invalid = validPair;
    invalid[0].replace(QStringLiteral("%0000000001"), QStringLiteral("%0000000000"));
    CHECK(!parser.parse(invalid, records, recognized, error));
    CHECK(!parser.parse(source.mid(0, 1), records, recognized, error));
    const QStringList midnight = QStringList()
        << QStringLiteral("1,20261027,235959,999,999,2000")
        << QStringLiteral("2,20261028,000000,000,001,4000");
    CHECK(parser.parse(midnight, records, recognized, error));
    CHECK(records.at(1).utcMicroseconds - records.at(0).utcMicroseconds == 2);
    QStringList duplicates = validPair;
    duplicates.insert(1, duplicates.first());
    CHECK(parser.parse(duplicates, records, recognized, error) && records.size() == 2);
    duplicates[1].replace(QStringLiteral(",818,828,"), QStringLiteral(",819,829,"));
    CHECK(parser.parse(duplicates, records, recognized, error) && records.size() == 2);
    CHECK(records.first().utcMicroseconds % 1000000 == 819829);

    // 原始最后一帧在工程终点之后时，不延长轨迹；奇数终点也保留。
    QTemporaryDir sampling;
    CHECK(sampling.isValid());
    const QString gridPath = QDir(sampling.path()).filePath(QStringLiteral("GPSTime2Dmi.txt"));
    CHECK(parser.writeMapping(gridPath, records, 3, error));
    const QStringList grid = MyCommonMethods::ReadAllLines(gridPath);
    CHECK(grid.size() == 3 && grid.at(1).trimmed() == QStringLiteral("063628819829 2.000"));
    CHECK(grid.last().trimmed() == QStringLiteral("063631985624 3.000"));

    // Exercise production entry and GPS interpolation with the real source files, writing only to a temp project.
    QTemporaryDir temporary;
    CHECK(temporary.isValid());
    hnPro::hnProject project;
    project.root = temporary.path();
    CHECK(QDir().mkpath(project.root + QStringLiteral("/RoadImg/SYN")));
    CHECK(QFile::copy(triggerPath, project.root + QStringLiteral("/RoadImg/SYN/trigger.txt")));
    CHECK(QFile::copy(gpsPath, project.root + QStringLiteral("/RoadImg/SYN/gps.txt")));
    hnRoadDataProcess processor;
    hnGpsMatchContext context;
    CHECK(processor.GetRoadGPSTime2Dmi(&project, QStringLiteral("Road"), &context));
    const QString mappingPath = project.root + QStringLiteral("/GPSTime2Dmi.txt");
    const QStringList mapping = MyCommonMethods::ReadAllLines(mappingPath);
    CHECK(mapping.size() == 792);
    CHECK(mapping.at(1).trimmed() == QStringLiteral("063628818828 2.000"));
    CHECK(mapping.last().trimmed() == QStringLiteral("064542183794 1582.000"));
    CHECK(processor.GetGPSMileMapping(&project, gpsPath, &context));
    const QStringList output = MyCommonMethods::ReadAllLines(project.root + QStringLiteral("/GPS2Mile.txt"));
    CHECK(output.size() == mapping.size());
    CHECK(output.at(1).startsWith(QStringLiteral("063628818 ")));
    for (const QString& line : output)
    {
        const QStringList fields = line.simplified().split(QLatin1Char(' '));
        CHECK(fields.size() == 6);
        CHECK(fields.at(1).toDouble() > 103.0 && fields.at(1).toDouble() < 104.0);
        CHECK(fields.at(2).toDouble() > 30.0 && fields.at(2).toDouble() < 31.0);
    }
    // A recognized invalid file must fail without replacing the existing derived file.
    QFile badFile(project.root + QStringLiteral("/RoadImg/SYN/trigger.txt"));
    CHECK(badFile.open(QIODevice::WriteOnly));
    badFile.write("%0000000001,20260230,063628,818,828,2000,?\n");
    badFile.close();
    CHECK(!processor.GetRoadGPSTime2Dmi(&project, QStringLiteral("Road"), &context));
    CHECK(MyCommonMethods::ReadAllLines(mappingPath) == mapping);
    // Legacy CDA remains on the existing parser path.
    CHECK(badFile.open(QIODevice::WriteOnly));
    badFile.write("%CDA,00000001,20261027,063628000,0,2,G\n%CDA,00000002,20261027,063629000,0,4,G\n%CDA,00000003,20261027,063630000,0,6,G\n");
    badFile.close();
    project.settings.dEndEnclMile = 6;
    CHECK(processor.GetRoadGPSTime2Dmi(&project, QStringLiteral("Road"), &context));
    CHECK(MyCommonMethods::ReadAllLines(mappingPath).size() >= 3);
    std::cout << "PASS: 791 decimal triggers, 792 GPS/pile matches including origin; UTC microseconds, decimal frame 10, midnight, malformed input, duplicate, legacy CDA, atomic preservation" << std::endl;
    return 0;
}
