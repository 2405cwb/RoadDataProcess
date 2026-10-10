#include "hnLedgerSamples.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QtMath>
#include <limits>

bool hnLedgerSamples::read(const QString& path, int column, bool commaSeparated, QVector<double>& values, QString& error) const
{
    values.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        error = QStringLiteral("无法读取指标文件：%1").arg(path);
        return false;
    }
    QTextStream stream(&file);
    while (!stream.atEnd())
    {
        QString text = stream.readLine().trimmed();
        QStringList fields;
        if (commaSeparated) fields = text.split(',');
        else fields = text.split(QRegularExpression(QStringLiteral("\\s+")), QString::SkipEmptyParts);
        bool ok = false;
        double value = fields.value(column).toDouble(&ok);
        // 无效行占据原采样位置，不能删除后让后续样本里程前移。
        if (!ok || !qIsFinite(value)) value = std::numeric_limits<double>::quiet_NaN();
        values.append(value);
    }
    if (values.isEmpty())
    {
        error = QStringLiteral("指标文件没有数据：%1").arg(path);
        return false;
    }
    return true;
}

bool hnLedgerSamples::mean(const QVector<double>& values, double start, double end, double pitch, double& result, QString& error) const
{
    result = 0.0;
    if (!qIsFinite(start) || !qIsFinite(end) || !qIsFinite(pitch) || pitch <= 0 || start < 0 || end <= start)
    {
        error = QStringLiteral("指标统计区间或采样间隔无效。");
        return false;
    }
    if (end > values.size() * pitch + 0.000001)
    {
        error = QStringLiteral("指标仅覆盖采集里程 0～%1 米，台账要求 %2～%3 米。")
            .arg(values.size() * pitch, 0, 'g', 12).arg(start, 0, 'g', 12).arg(end, 0, 'g', 12);
        return false;
    }
    int first = qMax(0, static_cast<int>(qFloor(start / pitch)));
    int last = qMin(values.size(), static_cast<int>(qCeil(end / pitch)));
    double covered = 0.0;
    double sum = 0.0;
    for (int i = first; i < last; i++)
    {
        double overlap = qMin(end, (i + 1) * pitch) - qMax(start, i * pitch);
        if (overlap <= 0.000000001) continue;
        if (!qIsFinite(values[i]) || values[i] < 0)
        {
            error = QStringLiteral("采集里程 %1～%2 米的指标缺失或无效。").arg(i * pitch, 0, 'g', 12).arg((i + 1) * pitch, 0, 'g', 12);
            return false;
        }
        covered += overlap;
        sum += values[i] * overlap;
    }
    if (covered <= 0.0 || covered < end - start - 0.000001)
    {
        error = QStringLiteral("台账区间的指标未完整覆盖。");
        return false;
    }
    result = sum / covered;
    return qIsFinite(result);
}
