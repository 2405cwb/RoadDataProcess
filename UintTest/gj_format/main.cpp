#include <QApplication>
#include <QLocale>
#include <QTemporaryDir>
#include <QProcessEnvironment>
#include <QDir>
#include "../../hnRoadDataProcess/hnReportSpeed.h"
#include "../../hnRoadDataProcess/hnGjBatchDialog.h"
#include <QTextStream>
#include "../../hnRoadDataProcess/hnGjNumberFormat.h"

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::German));
    const double values[] = {0.0, 1.0, 12.34, 12.341, 12.349, 12.35, -12.341, 12.3499};
    const char* expected[] = {"0.00", "1.00", "12.34", "12.341", "12.349", "12.35", "-12.341", "12.35"};
    for (int i = 0; i < 8; ++i)
    {
        const QString actual = hnGjNumberFormat::tenMetreMileage(values[i]);
        if (actual != QLatin1String(expected[i]))
        {
            QTextStream(stderr) << "FAIL: " << actual << " expected " << expected[i] << endl;
            return 1;
        }
    }
    // 验证临时改号、非连续工程序号和不同原区划。
    hnGjBatchDialog dialog(nullptr);
    dialog.addProject(0, QStringLiteral("Route 650"), QStringLiteral("620122"), QStringLiteral("650"));
    dialog.addProject(2, QStringLiteral("Long route"), QStringLiteral("445302"), QStringLiteral("G12345"));
    dialog.addProject(3, QStringLiteral("Combined"), QStringLiteral("511702"), QStringLiteral("X283511702"));
    dialog.show();
    app.processEvents();
    dialog.findChild<QLineEdit*>(QString(), Qt::FindDirectChildrenOnly)->setText(QStringLiteral("445302"));
    if (argc > 1)
        dialog.grab().save(QString::fromLocal8Bit(argv[1]));
    const auto mapOriginal = dialog.routeCodes();
    if (mapOriginal.value(0) != QStringLiteral("650") || mapOriginal.value(3) != QStringLiteral("X283")
        || hnGjNaming::routeName(mapOriginal.value(0), dialog.countyCode(), -1) != QStringLiteral("650445302B")
        || hnGjNaming::routeName(mapOriginal.value(2), dialog.countyCode(), 1) != QStringLiteral("G12345445302A")
        || hnGjNaming::routeName(QStringLiteral("X283445302"), dialog.countyCode(), 1) != QStringLiteral("X283445302A")
        || hnGjNaming::validRoute(QStringLiteral("  ")) || hnGjNaming::validRoute(QStringLiteral("a/b"))
        || hnGjNaming::validRoute(QStringLiteral("a\\b")) || hnGjNaming::validCounty(QStringLiteral("44530x"))
        || !hnGjNaming::validRoute(QStringLiteral("1")) || !hnGjNaming::validCounty(QStringLiteral("012345")))
        return 2;
    auto pTable = dialog.findChild<QTableWidget*>();
    qobject_cast<QLineEdit*>(pTable->cellWidget(0, 2))->setText(QStringLiteral(" S650 "));
    dialog.accept();
    if (dialog.result() != QDialog::Accepted || dialog.routeCodes().value(0) != QStringLiteral("S650")
        || dialog.routeCodes().value(2) != QStringLiteral("G12345") || dialog.routeCodes().contains(1))
        return 3;
    // 检查单侧目录、缺测占位、跨段平均与连续缺测回填。
    QTemporaryDir dir;
    QDir root(dir.path());
    if (!dir.isValid() || !root.mkdir(QStringLiteral("DAQ1")) || hnReportSpeed(dir.path(), true).hasData())
    {
        return 4;
    }
    QFile right(root.filePath(QStringLiteral("DAQ1/Speed_10m.txt")));
    if (!right.open(QIODevice::WriteOnly) || right.write("1 30\n2 inf\n3\t50\n4 0\n") < 0)
    {
        return 5;
    }
    right.close();
    if (hnReportSpeed(dir.path(), false).interval(0, 10, 0) != 30
        || hnReportSpeed(dir.path(), true).interval(0, 10, 0) != 30)
    {
        return 6;
    }
    QFile left(root.filePath(QStringLiteral("DAQ0/Speed_10m.txt")));
    if (!root.mkdir(QStringLiteral("DAQ0")) || !left.open(QIODevice::WriteOnly)
        || left.write("1  20\n2 40\n3 -1\n4 nan\n5 60\n") < 0)
    {
        return 7;
    }
    left.close();
    hnReportSpeed speeds(dir.path(), true);
    if (speeds.interval(0, 10, 0) != 25 || speeds.interval(10, 20, 25) != 40
        || speeds.interval(20, 30, 40) != 50 || speeds.interval(30, 40, 50) != 50
        || speeds.interval(40, 50, 50) != 60 || speeds.interval(50, 60, 60) != 60
        || speeds.interval(0, 100, 0) != 40 || speeds.interval(0, 1000, 0) != 40
        || speeds.interval(5.5, 5.6, 0) != 25 || speeds.interval(5.6, 5.7, 25) != 40)
    {
        return 8;
    }
    // 可选实测回放：直接读取 X587 两侧采集文件。
    QString qstrRoot = QProcessEnvironment::systemEnvironment().value(QStringLiteral("HN_X587_IRI"));
    if (!qstrRoot.isEmpty())
    {
        hnReportSpeed actual(qstrRoot, true);
        double dExpected[] = {14.692, 14.33145, 12.3518, 7.715895};
        for (int i = 0; i < 4; ++i)
        {
            double dValue = actual.interval(i * 10, i * 10 + 10, 0);
            if (qAbs(dValue - dExpected[i]) > 1e-8)
            {
                return 9;
            }
        }
        QTextStream(stdout) << "PASS: X587 dual-channel replay" << endl;
    }
    QTextStream(stdout) << "PASS: mileage, batch dialog, route naming and speed intervals" << endl;
    return 0;
}
