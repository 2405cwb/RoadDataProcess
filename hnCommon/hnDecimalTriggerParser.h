#pragma once

#include <QDateTime>
#include <QFile>
#include <QRegExp>
#include <QSaveFile>
#include <QStringList>
#include <QTextStream>
#include <QVector>
#include <QtMath>
#include <cmath>
#include <limits>

// 十进制图像序号、UTC 日期、时分秒、毫秒、微秒余数、编码器毫米值。
struct hnDecimalTriggerRecord
{
    quint64 frameIndex = 0;
    qint64 utcMicroseconds = 0;
    qint64 encoderMillimeters = 0;
};

class hnDecimalTriggerParser
{
public:
    // 非此格式时 recognized=false，调用方可继续使用原有 CDA/BDA/XRC 解析。
    bool parse(const QStringList& lines, QVector<hnDecimalTriggerRecord>& records,
        bool& recognized, QString& error) const
    {
        records.clear();
        recognized = false;
        error.clear();
        const QRegExp digits(QStringLiteral("[0-9]+"));
        int lineNumber = 0;
        bool sawLegacy = false;
        for (QString line : lines)
        {
            ++lineNumber;
            line = line.trimmed();
            if (line.startsWith(QChar(0xfeff))) line.remove(0, 1);
            if (line.isEmpty()) continue;
            const QStringList fields = line.split(QLatin1Char(','));
            QString frameText = fields.first().trimmed();
            if (frameText.startsWith(QLatin1Char('%'))) frameText.remove(0, 1);
            frameText = frameText.trimmed();
            if (!digits.exactMatch(frameText))
            {
                sawLegacy = sawLegacy || line.startsWith(QStringLiteral("%CDA")) ||
                    line.startsWith(QStringLiteral("%BDA")) || line.startsWith(QStringLiteral("%XRC"));
                if (!recognized || !sawLegacy) continue;
                error = QStringLiteral("trigger 第 %1 行混用了触发格式。").arg(lineNumber);
                return false;
            }
            recognized = true;
            if (sawLegacy)
            {
                error = QStringLiteral("trigger 第 %1 行混用了触发格式。").arg(lineNumber);
                return false;
            }
            if (fields.size() != 6 && fields.size() != 7)
            {
                error = QStringLiteral("trigger 第 %1 行字段数错误。").arg(lineNumber);
                return false;
            }
            bool frameOk = false;
            hnDecimalTriggerRecord record;
            record.frameIndex = frameText.toULongLong(&frameOk, 10);
            const QString dateText = fields.at(1).trimmed();
            const QString timeText = fields.at(2).trimmed();
            const QString milliText = fields.at(3).trimmed();
            const QString microText = fields.at(4).trimmed();
            const QString encoderText = fields.at(5).trimmed();
            bool encoderOk = false;
            record.encoderMillimeters = encoderText.toLongLong(&encoderOk, 10);
            const QDate date = QDate::fromString(dateText, QStringLiteral("yyyyMMdd"));
            const QTime time = QTime::fromString(timeText, QStringLiteral("HHmmss"));
            const int milliseconds = milliText.toInt();
            const int microseconds = microText.toInt();
            if (!frameOk || record.frameIndex == 0 || record.frameIndex > static_cast<quint64>((std::numeric_limits<qint64>::max)()) || !encoderOk || record.encoderMillimeters < 0
                || !digits.exactMatch(encoderText) || dateText.size() != 8 || timeText.size() != 6
                || !digits.exactMatch(dateText) || !digits.exactMatch(timeText)
                || !date.isValid() || !time.isValid() || milliText.size() > 3 || microText.size() > 3
                || !digits.exactMatch(milliText) || !digits.exactMatch(microText)
                || milliseconds > 999 || microseconds > 999)
            {
                error = QStringLiteral("trigger 第 %1 行序号、UTC 时间或编码器值无效。").arg(lineNumber);
                return false;
            }
            record.utcMicroseconds = QDateTime(date, time, Qt::UTC).toMSecsSinceEpoch() * 1000
                + milliseconds * 1000 + microseconds;
            // 同一图像重复上报取最后一条，随后按最终记录校验顺序。
            if (!records.isEmpty() && record.frameIndex == records.last().frameIndex)
                records.last() = record;
            else
                records.append(record);
        }
        for (int i = 1; i < records.size(); ++i)
        {
            const hnDecimalTriggerRecord& previous = records.at(i - 1);
            const hnDecimalTriggerRecord& current = records.at(i);
            if (current.frameIndex <= previous.frameIndex || current.utcMicroseconds <= previous.utcMicroseconds ||
                current.encoderMillimeters <= previous.encoderMillimeters)
            {
                error = QStringLiteral("线阵触发记录的图像序号、UTC 时间或编码器值未递增。");
                return false;
            }
        }
        if (recognized && records.size() < 2)
        {
            error = QStringLiteral("trigger 至少需要两条有效同步记录。");
            return false;
        }
        return true;
    }

    // 统一在工程范围内每 2 米取样，奇数终点单独保留，与二维输出相同的里程网格。
    bool writeMapping(const QString& outputPath, const QVector<hnDecimalTriggerRecord>& records,
        double endMeters, QString& error) const
    {
        if (records.size() < 2 || !qIsFinite(endMeters) || endMeters < 0.0)
        {
            error = QStringLiteral("trigger 映射记录或工程终点里程无效。");
            return false;
        }
        QSaveFile output(outputPath);
        if (!output.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            error = QStringLiteral("无法写入时间里程映射：%1").arg(output.errorString());
            return false;
        }
        QTextStream stream(&output);
        int right = 1;
        for (double dmi = 0.0; ; dmi = qMin(dmi + 2.0, endMeters))
        {
            while (right < records.size() - 1 && records.at(right).encoderMillimeters < dmi * 1000.0) ++right;
            stream << mappingLine(interpolateTime(records.at(right - 1), records.at(right), dmi), dmi) << '\n';
            if (dmi >= endMeters) break;
        }
        stream.flush();
        if (stream.status() != QTextStream::Ok || !output.commit())
        {
            error = QStringLiteral("保存时间里程映射失败：%1").arg(output.errorString());
            return false;
        }
        return true;
    }

private:
    qint64 interpolateTime(const hnDecimalTriggerRecord& first, const hnDecimalTriggerRecord& second,
        double meters) const
    {
        const double fraction = (meters * 1000.0 - first.encoderMillimeters)
            / (second.encoderMillimeters - first.encoderMillimeters);
        return first.utcMicroseconds +
            static_cast<qint64>(std::nearbyint((second.utcMicroseconds - first.utcMicroseconds) * 10.0 * fraction / 10.0));
    }

    QString mappingLine(qint64 utcMicroseconds, double meters) const
    {
        const QDateTime utc = QDateTime::fromMSecsSinceEpoch(utcMicroseconds / 1000, Qt::UTC);
        return utc.toString(QStringLiteral("HHmmsszzz"))
            + QStringLiteral("%1").arg(utcMicroseconds % 1000, 3, 10, QLatin1Char('0'))
            + QLatin1Char(' ') + QString::number(meters, 'f', 3);
    }
};
