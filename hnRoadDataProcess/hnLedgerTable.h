#pragma once

#include <QStringList>
#include <QVector>

// 台账记录保存原始行号；宽度仅为展示文字，不进入计算宽度。
struct hnLedgerRow
{
    int sourceRow = 0;
    QString roadCode;
    int direction = 1;
    double start = 0.0;
    double end = 0.0;
    int surface = 0;
    QString grade;
    QString displayWidth;
    QString unit;
    QString remark;
};

class hnLedgerTable
{
public:
    bool read(const QString& path, QVector<hnLedgerRow>& rows, QStringList& errors) const;
    bool writeTemplate(const QString& path) const;
    bool parseMileage(const QString& text, double& value) const;
    bool validateIntervals(const QVector<hnLedgerRow>& rows, QStringList& errors) const;
};
