#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QSaveFile>
#include <QRegularExpression>
#include <QtMath>
#include <QSet>
#include <QDebug>
#include <QException>
#include <QUuid>
#include <iostream>
#include <cmath>
#include "../../hnCommon/hnDecimalTriggerParser.h"
#include "../../hnQtCommon/GPSInfo.h"
#include "../../hnQtCommon/MapGPSMile.h"
#include "../../hnQtCommon/SynTrigInfo.h"
#include "../../hnQtCommon/TempGpsStrs.h"
#include "../../hnQtCommon/DataIdx.h"
#include "../../hnRoadDataProcess/hnGpsMatchingDialog.h"
#include "../../hnRoadDataProcess/hnGpsLowSpeedReviewTool.h"

namespace hnPro
{
struct hnTestSettings { double dEndEnclMile = 1422; };
class hnProject
{
public:
    QString root, _DataDate = QStringLiteral("20261024");
    bool descending = false;
    QVector<QPair<double, double>> mileAnchors;
    hnTestSettings settings;
    QString get2DProName() { return QStringLiteral("CBDG511381 园区路（下行）"); }
    QString get2DProPath() { return root; }
    hnProject* get2DProject() { return this; }
    hnTestSettings getCurProSetInfo() { return settings; }
    bool isLineCameraProject() { return false; }
    double enclToTrueMile(double mile)
    {
        for (int i = 1; i < mileAnchors.size(); ++i)
        {
            const auto a = mileAnchors.at(i - 1), b = mileAnchors.at(i);
            if (mile >= a.first && mile <= b.first)
                return (b.second - a.second) / (b.first - a.first) * (mile - a.first) + a.second;
        }
        if (!mileAnchors.isEmpty())
        {
            const auto edge = mile < mileAnchors.first().first ? mileAnchors.first() : mileAnchors.last();
            return edge.second + (descending ? -1.0 : 1.0) * (mile - edge.first);
        }
        return qRound(descending ? settings.dEndEnclMile - mile : mile);
    }
    void initGpsInfos() {}
};
}
class HighAccuracyPositioning
{
public:
    explicit HighAccuracyPositioning(hnPro::hnProject*) {}
    bool writeHighAccPicture() { return false; }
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
    struct hnEquipment { int equipType = 0; } equipment;
    hnEquipment* m_xrSetting = &equipment;
    hnGpsMatchResult MappingGPS2Mile(hnPro::hnProject*, QString, hnGpsMatchContext*);
    bool GetRoadGPSTime2Dmi(hnPro::hnProject*, QString, hnGpsMatchContext*);
    bool GetGPSMileMapping(hnPro::hnProject*, QString, hnGpsMatchContext*);
};
#include "production-gps.inc"
#include "production-backup.inc"
#include "production-dialog.inc"

#define CHECK(value) do { if (!(value)) { std::cerr << "FAIL line " << __LINE__ << std::endl; return 1; } count++; } while (false)

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    int count = 0;
    // 用固定行驶路段加停车区间，覆盖真实绕回、定位缺测、虚构触发及跨午夜。
    const QStringList qstrReviewCases = QStringList() << QStringLiteral("drift") << QStringLiteral("excursion")
        << QStringLiteral("gap") << QStringLiteral("missing-trigger") << QStringLiteral("normal") << QStringLiteral("midnight");
    for (const QString& qstrCase : qstrReviewCases)
    {
        QTemporaryDir reviewRoot;
        CHECK(reviewRoot.isValid());
        QDir reviewDir(reviewRoot.path());
        QFile trigger(reviewDir.filePath(QStringLiteral("trigger.txt")));
        QFile rawTrack(reviewDir.filePath(QStringLiteral("GPSInfo.txt")));
        QFile matchedTrack(reviewDir.filePath(QStringLiteral("GPS2Mile.txt")));
        CHECK(trigger.open(QIODevice::WriteOnly) && rawTrack.open(QIODevice::WriteOnly) && matchedTrack.open(QIODevice::WriteOnly));
        QTextStream triggerOut(&trigger), rawOut(&rawTrack), matchedOut(&matchedTrack);
        rawOut.setRealNumberPrecision(13);
        matchedOut.setRealNumberPrecision(13);
        QTime start(7, 0);
        if (qstrCase == QStringLiteral("midnight"))
        {
            start = QTime(23, 59, 20);
        }
        int nPause = 70;
        if (qstrCase == QStringLiteral("normal"))
        {
            nPause = 0;
        }
        // 帧 30 到 31 之间仅前进 2 米；异动样本在此期间真实离开并返回。
        for (int i = 0; i <= 100; i++)
        {
            int nSecond = i;
            if (i > 30)
            {
                nSecond += nPause;
            }
            QString qstrTime = start.addSecs(nSecond).toString(QStringLiteral("HHmmsszzz"));
            if (!(qstrCase == QStringLiteral("missing-trigger") && i == 31))
            {
                triggerOut << "%XRC," << QStringLiteral("%1").arg(i, 8, 16, QLatin1Char('0')) << ',' << qstrTime << ','
                    << QStringLiteral("%1").arg(i * 2000, 8, 16, QLatin1Char('0')) << ",0,0,0\n";
            }
            matchedOut << qstrTime << " 103.35 " << 30.0 + i * 2.0 / 111195.0 << " 0 " << i * 2 << ' ' << i * 2 << '\n';
        }
        for (int i = 0; i <= 100 + nPause; i++)
        {
            bool bParked = i > 30 && i <= 30 + nPause;
            int nFrame = i;
            if (bParked)
            {
                nFrame = 30;
            }
            else if (i > 30)
            {
                nFrame -= nPause;
            }
            if (qstrCase == QStringLiteral("gap") && bParked && i >= 44 && i <= 56)
            {
                continue;
            }
            double dLon = 103.35;
            if (bParked && i % 2)
            {
                dLon += 0.00003;
            }
            if (qstrCase == QStringLiteral("excursion") && bParked)
            {
                dLon += qMax(0.0, 1.0 - qAbs(i - 65) / 12.0) * 0.0003;
            }
            rawOut << start.addSecs(i).toString(QStringLiteral("HHmmsszzz")) << ' ' << dLon << ' '
                << 30.0 + nFrame * 2.0 / 111195.0 << " 0\n";
        }
        triggerOut.flush();
        rawOut.flush();
        matchedOut.flush();
        trigger.close();
        rawTrack.close();
        matchedTrack.close();
        hnGpsLowSpeedReviewTool reviewTool;
        hnGpsLowSpeedReviewTool::Result reviewResult;
        bool bReviewPassed = reviewTool.review(trigger.fileName(), rawTrack.fileName(), matchedTrack.fileName(), 200, reviewResult);
        CHECK(bReviewPassed == (qstrCase == QStringLiteral("drift") || qstrCase == QStringLiteral("midnight")));
        if (bReviewPassed)
        {
            CHECK(reviewResult.qstrExcluded.size() == 1 && qAbs(reviewResult.dRawLength - 198.0) < 0.01);
            CHECK(qAbs(reviewResult.dMatchedLength - 198.0) < 0.01);
        }
    }
    // 精确首尾可以取值；首尾任一越界（含线阵 1 微秒）均不写匹配成果。
    for (int nCase = 0; nCase < 4; nCase++)
    {
        QTemporaryDir coverage;
        CHECK(coverage.isValid());
        QDir dir(coverage.path());
        QFile gpsFile(dir.filePath(QStringLiteral("gps.txt")));
        QFile syncFile(dir.filePath(QStringLiteral("GPSTime2Dmi.txt")));
        CHECK(gpsFile.open(QIODevice::WriteOnly) && syncFile.open(QIODevice::WriteOnly));
        QTextStream gpsOut(&gpsFile), syncOut(&syncFile);
        for (int i = 0; i <= 5; i++)
        {
            gpsOut << "$GPGGA," << QTime(7, 0, 2 + i).toString(QStringLiteral("HHmmss"))
                << ".00,3020." << QStringLiteral("%1").arg(51000 + i * 100, 5, 10, QLatin1Char('0'))
                << ",N,10321.41888,E,1,09,0.96,545.4,M,-29.9,M,,*74\n";
        }
        QString qstrFirst = QStringLiteral("070002000"), qstrLast = QStringLiteral("070007000");
        if (nCase == 1)
        {
            qstrFirst = QStringLiteral("070001999");
        }
        if (nCase == 2)
        {
            qstrLast = QStringLiteral("070007001");
        }
        if (nCase == 3)
        {
            qstrLast = QStringLiteral("070007000001");
        }
        syncOut << qstrFirst << " 0\n070004500 2\n" << qstrLast << " 4\n";
        gpsOut.flush();
        syncOut.flush();
        gpsFile.close();
        syncFile.close();
        hnPro::hnProject project;
        project.root = coverage.path();
        hnRoadDataProcess runner;
        hnGpsMatchContext context;
        bool bMatched = runner.GetGPSMileMapping(&project, gpsFile.fileName(), &context);
        CHECK(bMatched == (nCase == 0));
        CHECK(QFile::exists(dir.filePath(QStringLiteral("GPS2Mile.txt"))) == bMatched);
        CHECK(bMatched || context.error.contains(QStringLiteral("GPS 定位未覆盖同步时刻")));
    }
    hnGpsEmergencyRecoveryTool tool;
    QVector<hnGpsEmergencyPoint> gps, sync;
    for (int i = 0; i <= 120; i++)
    {
        double travel = 0;
        if (i > 20) travel = 4 * (i - 20) + 15 * qSin((i - 20) / 10.0);
        gps.append({10000.0 + i, 110, 30 + travel / (6371000 * M_PI / 180), 0});
    }
    for (int i = 0; i <= 100; i++) sync.append({500.0 + i, 0, 0, 4 * i + 15 * qSin(i / 10.0)});
    QString error;
    auto plan = tool.fit(gps, sync, error);
    CHECK(plan && qAbs(plan->offsetSeconds - 9520) < 0.03);
    auto normal = sync;
    for (auto& point : normal) point.seconds += 9520;
    QVector<hnGpsEmergencyPoint> straightTrack;
    const double degreesPerMeter = 180.0 / (6371000.0 * M_PI);
    straightTrack.append({0.0, 110.0, 30.0, 0.0});
    straightTrack.append({10.0, 110.0, 30.0 + 100.0 * degreesPerMeter, 0.0});
    straightTrack.append({20.0, 110.0, 30.0 + 200.0 * degreesPerMeter, 0.0});
    CHECK(qAbs(tool.lengthInWindow(straightTrack, 2.5, 12.5) - 100.0) < 0.01);
    CHECK(tool.lengthInWindow(straightTrack, 30.0, 40.0) == 0.0);
    CHECK(!tool.fit(gps, normal, error));
    CHECK(!tool.fit(gps.mid(0, 10), sync, error));
    auto reset = sync; reset[30].mile = 0;
    CHECK(!tool.fit(gps, reset, error));
    auto jump = gps; jump[30].latitude += 1;
    CHECK(!tool.fit(jump, sync, error));
    auto gap = gps; gap.remove(30, 10);
    CHECK(!tool.fit(gap, sync, error));
    auto mismatch = sync; for (auto& point : mismatch) point.mile /= 2;
    CHECK(!tool.fit(gps, mismatch, error));
    QTemporaryDir transaction;
    CHECK(transaction.isValid());
    QString originalPath = QDir(transaction.path()).filePath(QStringLiteral("GPS2Mile.txt"));
    QFile original(originalPath); CHECK(original.open(QIODevice::WriteOnly)); original.write("original"); original.close();
    hnGpsMatchBackup backup;
    CHECK(backup.prepare(transaction.path(), error));
    CHECK(original.open(QIODevice::WriteOnly)); original.write("new"); original.close();
    CHECK(backup.restore(error));
    CHECK(original.open(QIODevice::ReadOnly)); CHECK(original.readAll() == QByteArray("original")); original.close();
    CHECK(!QFile::exists(QDir(transaction.path()).filePath(QStringLiteral("GPSInfo.txt"))));
    if (argc == 3 && QString::fromLatin1(argv[1]) == QStringLiteral("--cumulative"))
    {
        const QDir source(QString::fromLocal8Bit(argv[2]));
        const QString sourceTrigger = QDir(tool.syncFolder(source.path(), QStringLiteral("Road"))).filePath(QStringLiteral("trigger.txt"));
        QTemporaryDir temporary;
        CHECK(temporary.isValid());
        const QDir root(temporary.path());
        CHECK(root.mkpath(QStringLiteral("RoadImg/SYN")) && root.mkpath(QStringLiteral("StreetImg/SYN_ERROR")));
        const QString invalidTrigger = root.filePath(QStringLiteral("RoadImg/SYN/trigger.txt"));
        QFile invalid(invalidTrigger);
        CHECK(invalid.open(QIODevice::WriteOnly));
        invalid.write("%DMI,1,00\n");
        invalid.close();
        const QString trigger = root.filePath(QStringLiteral("StreetImg/SYN_ERROR/trigger.txt"));
        CHECK(QFile::copy(sourceTrigger, trigger));
        CHECK(QFile::copy(source.filePath(QStringLiteral("IRIMTD/SYN0/gps.txt")),
            root.filePath(QStringLiteral("StreetImg/SYN_ERROR/gps.txt"))));
        QByteArray before, after;
        CHECK(tool.hashFile(trigger, before));
        hnPro::hnProject project;
        project.root = root.path();
        project.settings.dEndEnclMile = 75070;
        hnGpsMatchContext context;
        hnRoadDataProcess runner;
        const hnGpsMatchResult result = runner.MappingGPS2Mile(&project, project.root, &context);
        if (!result.success) std::cerr << result.summary().toLocal8Bit().constData() << std::endl;
        CHECK(result.success && result.triggerPath == trigger && !result.emergencyUsed);
        CHECK(QFile::exists(invalidTrigger) && !root.exists(QStringLiteral("RoadImg/SYN_ERROR")));
        CHECK(tool.hashFile(trigger, after) && before == after);
        CHECK(result.matchedRows == 37536 && result.lastPile == 75070);
        const QStringList syncRows = MyCommonMethods::ReadAllLines(root.filePath(QStringLiteral("GPSTime2Dmi.txt")));
        const QString resetRow = syncRows.at(15092).trimmed();
        const QString endRow = syncRows.last().trimmed();
        CHECK(resetRow.endsWith(QStringLiteral(" 30184")) && qAbs(resetRow.left(9).toInt() - 22917214) <= 1);
        CHECK(endRow.endsWith(QStringLiteral(" 75070")) && qAbs(endRow.left(9).toInt() - 32953944) <= 1);
        double raw = 0, mapped = 0;
        CHECK(tool.lengthFile(root.filePath(QStringLiteral("GPSInfo.txt")), raw));
        CHECK(tool.lengthFile(root.filePath(QStringLiteral("GPS2Mile.txt")), mapped));
        CHECK(qAbs(mapped - raw) < 100);
        const QString mappedFile = root.filePath(QStringLiteral("GPS2Mile.txt"));
        CHECK(tool.hashFile(mappedFile, before));
        CHECK(QFile::remove(trigger));
        const hnGpsMatchResult failed = runner.MappingGPS2Mile(&project, project.root, &context);
        CHECK(!failed.success && tool.hashFile(mappedFile, after) && before == after);
        std::cout << "CDA fallback length=" << mapped << "/" << raw << std::endl;
    }
    else if (argc > 3 && QByteArray(argv[1]) == "--batch")
    {
        const QDir input(QString::fromLocal8Bit(argv[2])), output(QString::fromLocal8Bit(argv[3]));
        CHECK(input.exists() && QDir().mkpath(output.absolutePath()));
        QFile manifest(output.filePath(QStringLiteral("results.tsv")));
        CHECK(manifest.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream report(&manifest);
        report.setCodec("UTF-8");
        report << "Project\tSuccess\tPending\tSync\tGps\tRows\tFirst\tLast\n";
        for (const QFileInfo& entry : input.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        {
            QTemporaryDir work;
            CHECK(work.isValid());
            const QDir source(entry.absoluteFilePath()), root(work.path());
            const QStringList inputs = QStringList() << QStringLiteral("RoadImg/SYN/trigger.txt")
                << QStringLiteral("RoadImg/SYN/gps.txt") << QStringLiteral("StreetImg/SYN/trigger.txt")
                << QStringLiteral("StreetImg/SYN/gps.txt") << QStringLiteral("IRIMTD/SYN0/gps.txt")
                << QStringLiteral("IRIMTD/SYN1/gps.txt") << QStringLiteral("RoadImg/SYN_ERROR/trigger.txt")
                << QStringLiteral("StreetImg/SYN_ERROR/trigger.txt") << QStringLiteral("StreetImg/SYN_ERROR/gps.txt")
                << QStringLiteral("RoadImg/SYN_ERROR/gps.txt") << QStringLiteral("GPSModel/gps.txt") << QStringLiteral("gps.dat")
                << QStringLiteral("camera0/gps.txt") << QStringLiteral("camera1/gps.txt");
            for (const QString& file : inputs)
            {
                if (!source.exists(file)) continue;
                CHECK(QDir().mkpath(QFileInfo(root.filePath(file)).absolutePath()));
                CHECK(QFile::copy(source.filePath(file), root.filePath(file)));
            }
            hnPro::hnProject project;
            project.root = root.path();
            const QStringList anchors = MyCommonMethods::ReadAllLines(source.filePath(QStringLiteral("Dmi2Mile.txt")));
            for (const QString& line : anchors)
            {
                const auto fields = line.trimmed().split(QRegularExpression(QStringLiteral("\\s+")), QString::SkipEmptyParts);
                if (fields.size() == 2) project.mileAnchors.append(qMakePair(fields.at(0).toDouble(), fields.at(1).toDouble()));
            }
            CHECK(project.mileAnchors.size() >= 2);
            project.settings.dEndEnclMile = project.mileAnchors.last().first;
            project.descending = project.mileAnchors.first().second > project.mileAnchors.last().second;
            project._DataDate = QStringLiteral("20261101");
            hnRoadDataProcess runner;
            runner.equipment.equipType = 1;
            hnGpsMatchContext context;
            const hnGpsMatchResult result = runner.MappingGPS2Mile(&project, project.root, &context);
            const QString tag = entry.fileName();
            report << tag << '\t' << result.success << '\t' << bool(result.emergencyPlan) << '\t'
                << root.relativeFilePath(result.triggerPath) << '\t' << root.relativeFilePath(result.gpsPath) << '\t'
                << result.matchedRows << '\t' << result.firstPile << '\t' << result.lastPile << '\n';
            QFile detail(output.filePath(tag + QStringLiteral(".log")));
            CHECK(detail.open(QIODevice::WriteOnly) && detail.write(result.summary().toUtf8()) > 0);
            if (result.success)
                CHECK(QFile::copy(root.filePath(QStringLiteral("GPS2Mile.txt")), output.filePath(tag + QStringLiteral(".txt"))));
        }
    }
    else if (argc > 2 && QByteArray(argv[1]) == "--rounds")
    {
        const QDir source(QString::fromLocal8Bit(argv[2]));
        QTemporaryDir temporary;
        CHECK(temporary.isValid());
        const QDir root(temporary.path());
        const QStringList inputs = QStringList() << QStringLiteral("RoadImg/SYN/trigger.txt")
            << QStringLiteral("RoadImg/SYN/gps.txt") << QStringLiteral("StreetImg/SYN/trigger.txt")
            << QStringLiteral("StreetImg/SYN/gps.txt") << QStringLiteral("IRIMTD/SYN0/gps.txt");
        for (const QString& input : inputs)
        {
            CHECK(QDir().mkpath(QFileInfo(root.filePath(input)).absolutePath()));
            CHECK(QFile::copy(source.filePath(input), root.filePath(input)));
        }
        hnPro::hnProject project;
        project.root = root.path();
        project.settings.dEndEnclMile = 1752;
        project.descending = true;
        project._DataDate = QStringLiteral("20261101");
        hnRoadDataProcess runner;
        runner.equipment.equipType = 1;
        hnGpsMatchResult result;
        hnGpsMatchingDialog dialog(QVector<hnPro::hnProject*>() << &project, 1,
            [&runner, &result](hnPro::hnProject* current, int, hnGpsMatchContext* context)
            {
                result = runner.MappingGPS2Mile(current, current->get2DProPath(), context);
                return result;
            });
        dialog.show();
        QApplication::processEvents();
        for (QPushButton* button : dialog.findChildren<QPushButton*>())
            if (button->text() == QStringLiteral("开始匹配")) button->click();
        if (!result.success) std::cerr << result.summary().toLocal8Bit().constData() << std::endl;
        CHECK(result.success && !result.emergencyUsed && !result.emergencyPlan && result.rounds.size() == 2);
        CHECK(result.rounds.first().source == QStringLiteral("路面相机") && result.rounds.first().attempts.first().hasEmergencyCandidate);
        CHECK(result.triggerModule == QStringLiteral("景观相机") && result.gpsPath.endsWith(inputs.at(1)));
        CHECK(result.matchedRows == 877 && result.lengthCheck.contains(QStringLiteral("-0.11%")) &&
            result.lengthScope.contains(QStringLiteral("9 条")));
        std::cout << result.summary(false).toLocal8Bit().constData() << std::endl;
        QPlainTextEdit* details = dialog.findChild<QPlainTextEdit*>();
        QCheckBox* process = dialog.findChild<QCheckBox*>();
        CHECK(details && process && process->isEnabled() && !process->isChecked());
        CHECK(details->toPlainText().contains(QStringLiteral("采用轮次：第 2 轮")) &&
            !details->toPlainText().contains(QStringLiteral("应急候选")));
        process->click();
        CHECK(details->toPlainText().contains(QStringLiteral("第 1 轮 · 路面相机 · 未采用")));
        CHECK(details->toPlainText().contains(QStringLiteral("第 2 轮 · 景观相机 · 已采用")));
        CHECK(details->toPlainText().contains(QStringLiteral("应急候选，未采用")) &&
            !details->toPlainText().contains(QStringLiteral("待确认应急恢复")));
        if (argc > 3 && argv[3][0]) CHECK(dialog.grab().save(QString::fromLocal8Bit(argv[3])));
        process->click();
        CHECK(!details->toPlainText().contains(QStringLiteral("第 1 轮")));

        CHECK(QFile::remove(root.filePath(inputs.at(2))));
        hnGpsMatchContext pendingContext;
        hnGpsMatchResult pending = runner.MappingGPS2Mile(&project, project.root, &pendingContext);
        CHECK(!pending.success && pending.emergencyPlan && pending.rounds.size() == 1);
        CHECK(pending.processText().contains(QStringLiteral("GPS 1：RoadImg\\SYN\\gps.txt · 待确认应急恢复")));
        pending.emergencyPlan.clear();
        CHECK(!pending.processText().contains(QStringLiteral("待确认应急恢复")));
        CHECK(!pending.processText().contains(QStringLiteral("已采用")));
    }
    else if (argc > 2 && QByteArray(argv[1]) == "--matched-range")
    {
        const QDir source(QString::fromLocal8Bit(argv[2]));
        QTemporaryDir temporary;
        CHECK(temporary.isValid());
        const QDir root(temporary.path());
        CHECK(root.mkpath(QStringLiteral("StreetImg/SYN")));
        const QString gpsName = QStringLiteral("StreetImg/SYN/gps.txt");
        const QString triggerName = QStringLiteral("StreetImg/SYN/trigger.txt");
        CHECK(QFile::copy(source.filePath(gpsName), root.filePath(gpsName)));
        CHECK(QFile::copy(source.filePath(triggerName), root.filePath(triggerName)));
        QByteArray before, after;
        CHECK(tool.hashFile(root.filePath(gpsName), before));
        hnPro::hnProject project;
        project.root = root.path();
        project.settings.dEndEnclMile = 3478;
        project.descending = true;
        project._DataDate = QStringLiteral("20260830");
        hnRoadDataProcess runner;
        runner.equipment.equipType = 1;
        hnGpsMatchContext context;
        const hnGpsMatchResult result = runner.MappingGPS2Mile(&project, project.root, &context);
        if (!result.success) std::cerr << result.summary().toLocal8Bit().constData() << std::endl;
        CHECK(result.success && !result.emergencyUsed);
        std::cout << "matched rows=" << result.matchedRows << ", first=" << result.firstPile << ", last=" << result.lastPile << std::endl;
        CHECK(result.firstPile == 3478 && result.lastPile == 0 && result.matchedRows == 352);
        CHECK(tool.hashFile(root.filePath(gpsName), after) && before == after);
        double raw = 0, mapped = 0;
        CHECK(tool.lengthFile(root.filePath(QStringLiteral("GPSInfo.txt")), raw));
        CHECK(tool.lengthFile(root.filePath(QStringLiteral("GPS2Mile.txt")), mapped));
        CHECK(mapped < raw * 0.9);
        CHECK(context.outsideGpsRows > 0 && qAbs(mapped - context.synchronizedGpsLength) < 10.0);
        CHECK(QFile::exists(root.filePath(QStringLiteral("GenerateGPSMessage.txt"))));
        std::cout << "mapped=" << mapped << ", full raw=" << raw << std::endl;
    }
    else if (argc > 1)
    {
        QString source = QString::fromLocal8Bit(argv[1]);
        QString folder = tool.syncFolder(source, QStringLiteral("Road"));
        QTemporaryDir temporary; CHECK(temporary.isValid());
        QString destination = QDir(temporary.path()).filePath(QStringLiteral("RoadImg/SYN"));
        CHECK(QDir().mkpath(destination));
        QString trigger = QDir(folder).filePath(QStringLiteral("trigger.txt"));
        QString gpsFile = QDir(folder).filePath(QStringLiteral("gps.txt"));
        QByteArray triggerHash, gpsHash, after;
        CHECK(tool.hashFile(trigger, triggerHash) && tool.hashFile(gpsFile, gpsHash));
        CHECK(QFile::copy(trigger, QDir(destination).filePath(QStringLiteral("trigger.txt"))));
        CHECK(QFile::copy(gpsFile, QDir(destination).filePath(QStringLiteral("gps.txt"))));
        hnPro::hnProject project; project.root = temporary.path();
        hnRoadDataProcess runner; hnGpsMatchContext context;
        CHECK(runner.GetRoadGPSTime2Dmi(&project, QStringLiteral("Road"), &context));
        QString input = QDir(destination).filePath(QStringLiteral("gps.txt"));
        CHECK(!runner.GetGPSMileMapping(&project, input, &context));
        CHECK(context.emergencyPlan && !context.emergencyUsed);
        CHECK(!QFile::exists(QDir(project.root).filePath(QStringLiteral("GPS2Mile.txt"))));
        CHECK(qAbs(context.emergencyPlan->offsetSeconds - 20880.795) < 0.1);
        hnGpsMatchContext declined;
        CHECK(!runner.GetGPSMileMapping(&project, input, &declined) && !declined.emergencyUsed);
        hnGpsMatchContext approved;
        approved.emergencyApproved = true; approved.approvedPlan = context.emergencyPlan;
        CHECK(runner.GetGPSMileMapping(&project, input, &approved));
        CHECK(approved.emergencyUsed);
        double raw = 0, mapped = 0;
        CHECK(tool.lengthFile(QDir(project.root).filePath(QStringLiteral("GPSInfo.txt")), raw));
        CHECK(tool.lengthFile(QDir(project.root).filePath(QStringLiteral("GPS2Mile.txt")), mapped));
        CHECK(mapped > raw * 0.9 && mapped < raw * 1.1);
        CHECK(tool.hashFile(trigger, after) && after == triggerHash);
        CHECK(tool.hashFile(gpsFile, after) && after == gpsHash);
        std::cout << "customer offset=" << approved.approvedPlan->offsetSeconds << " length=" << mapped << "/" << raw << std::endl;
        // 将正常 GPS 范围内的时间映射写入临时目录，确认普通匹配不会被误标应急。
        QFile normalSync(QDir(project.root).filePath(QStringLiteral("GPSTime2Dmi.txt")));
        CHECK(normalSync.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream stream(&normalSync);
        for (int i = 0; i < 20; i++) stream << QTime(6, 32, 32).addSecs(i).toString(QStringLiteral("HHmmsszzz")) << " " << i * 2 << "\n";
        stream.flush(); normalSync.close();
        hnGpsMatchContext regular;
        CHECK(runner.GetGPSMileMapping(&project, input, &regular) && !regular.emergencyUsed && !regular.emergencyPlan);
    }
    std::cout << count << " checks passed" << std::endl;
    return 0;
}
