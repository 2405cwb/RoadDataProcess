#pragma once
#include <QString>
#include <QVector>

// 固定采样单元按相交长度加权，缺失或无效样本不允许沿用相邻数值。
class hnLedgerSamples
{
public:
    bool read(const QString& path, int column, bool commaSeparated, QVector<double>& values, QString& error) const;
    bool mean(const QVector<double>& values, double start, double end, double pitch, double& result, QString& error) const;
};
