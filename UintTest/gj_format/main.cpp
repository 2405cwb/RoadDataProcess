#include <QCoreApplication>
#include <QLocale>
#include <QTextStream>
#include "../../hnRoadDataProcess/hnGjNumberFormat.h"

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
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
    QTextStream(stdout) << "PASS: 8 Qt mileage format cases" << endl;
    return 0;
}
