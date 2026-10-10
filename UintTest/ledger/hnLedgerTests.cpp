#include "hnLedgerTable.h"
#include "hnLedgerSamples.h"
#include <limits>
#include "xlsxdocument.h"
#include "xlsxcellformula.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <iostream>
#include <cstdlib>

void check(bool value, const char* message)
{
    if (!value)
    {
        std::cerr << "FAIL: " << message << std::endl;
        std::exit(1);
    }
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    hnLedgerTable parser;
    double value = 0;
    check(parser.parseMileage(QStringLiteral("K2+350.125"), value) && value == 2350.125, "stake decimals");
    check(parser.parseMileage(QStringLiteral("2.35"), value) && value == 2.35, "numeric unit is meters");
    check(!parser.parseMileage(QStringLiteral("K2+1350"), value), "reject invalid stake suffix");
    check(!parser.parseMileage(QStringLiteral("NaN"), value), "reject NaN");
    check(!parser.parseMileage(QStringLiteral("1,200"), value), "reject ambiguous numeric text");
    check(!parser.parseMileage(QStringLiteral("-10"), value), "reject negative stake");
    QVector<hnLedgerRow> rows;
    hnLedgerRow a;
    a.roadCode = QStringLiteral("001"); a.sourceRow = 2; a.start = 0; a.end = 2350;
    hnLedgerRow b = a;
    b.sourceRow = 3; b.start = 3000; b.end = 3200;
    rows << a << b;
    QStringList errors;
    check(parser.validateIntervals(rows, errors), "allow gaps without merging");
    check(rows[0].end == 2350 && rows[1].start == 3000, "preserve source boundaries");
    rows[1].start = 2350;
    check(parser.validateIntervals(rows, errors), "allow adjacent endpoints");
    rows[1].start = 2349;
    check(!parser.validateIntervals(rows, errors), "reject overlap");
    errors.clear(); rows[1].direction = -1;
    check(parser.validateIntervals(rows, errors), "directions independent");
    rows[0].direction = -1; rows[0].start = 2350; rows[0].end = 0;
    rows[1].start = 3200; rows[1].end = 3000;
    check(parser.validateIntervals(rows, errors), "descending stakes");
    QTemporaryDir temp;
    check(temp.isValid(), "temporary directory");
    QString path = temp.path() + QStringLiteral("/ledger.xlsx");
    check(parser.writeTemplate(path), "create real xlsx template");
    QXlsx::Document book(path);
    check(book.selectSheet(QStringLiteral("台账")), "named ledger sheet");
    book.write(2, 1, QStringLiteral("001"));
    book.write(2, 2, QStringLiteral("上行"));
    book.write(2, 3, QStringLiteral("K0+000"));
    book.write(2, 4, QStringLiteral("K2+350"));
    book.write(2, 5, QStringLiteral("沥青"));
    book.write(2, 6, QStringLiteral("四级"));
    book.write(2, 7, 7.5);
    check(book.saveAs(path), "save sample");
    check(parser.read(path, rows, errors), "read valid workbook");
    check(rows.size() == 1 && rows[0].roadCode == QStringLiteral("001") && rows[0].end == 2350, "preserve row and road code");
    check(rows[0].displayWidth == QStringLiteral("7.5"), "width is display metadata");
    book.write(2, 7, -1);
    book.saveAs(path);
    check(!parser.read(path, rows, errors) && errors.join(QString()).contains(QStringLiteral("第 2 行")), "row-addressed invalid width");
    book.write(2, 7, 8);
    book.write(2, 2, QStringLiteral("双向"));
    book.saveAs(path);
    check(!parser.read(path, rows, errors), "reject unknown direction");
    book.write(2, 2, QStringLiteral("上行"));
    book.write(2, 4, QStringLiteral("=100+100"));
    book.saveAs(path);
    check(!parser.read(path, rows, errors), "reject formula input");
    check(!parser.read(temp.path() + QStringLiteral("/missing.xlsx"), rows, errors), "missing file clears previous data");
    check(rows.isEmpty(), "no stale rows after failure");
    hnLedgerSamples samples;
    QVector<double> samples10;
    samples10 << 2.0 << 4.0 << 8.0;
    QString error;
    check(samples.mean(samples10, 5, 25, 10, value, error) && value == 4.5, "fractional overlap weighting");
    check(samples.mean(samples10, 10, 20, 10, value, error) && value == 4.0, "half open sample boundary");
    check(!samples.mean(samples10, 20, 31, 10, value, error), "reject partial coverage");
    samples10[1] = std::numeric_limits<double>::quiet_NaN();
    check(!samples.mean(samples10, 5, 25, 10, value, error), "reject interior invalid sample");
    check(samples.mean(samples10, 20, 30, 10, value, error) && value == 8.0, "invalid sample outside requested row does not contaminate result");
    samples10[0] = 0.0;
    check(samples.mean(samples10, 0, 10, 10, value, error) && value == 0, "valid zero is not replaced");
    check(!samples.mean(samples10, -1, 5, 10, value, error), "reject negative interval");
    check(!samples.mean(samples10, 5, 5, 10, value, error), "reject zero interval");
    check(!samples.mean(samples10, 0, 5, 0, value, error), "reject zero sample pitch");
    std::cout << "PASS: ledger XLSX, boundary, coverage and weighted-sampling checks" << std::endl;
    return 0;
}
