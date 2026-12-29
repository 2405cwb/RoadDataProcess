#include <QApplication>
#include <QLocale>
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
    QTextStream(stdout) << "PASS: mileage, batch dialog and route naming" << endl;
    return 0;
}
