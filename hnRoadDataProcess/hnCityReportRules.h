#pragma once

#include <QString>
#include <cmath>

// 城镇道路使用二维报表的 IRI 分级与车辙取整口径。
class hnCityReportRules
{
public:
    double roundEven(double dValue, int nDecimals) const
    {
        // 与二维 Math.Round 默认的中点取偶一致。
        double dScale = std::pow(10.0, nDecimals);
        double dScaled = dValue * dScale;
        double dFloor = std::floor(dScaled);
        double dFraction = dScaled - dFloor;
        if (dFraction > 0.5 || (dFraction == 0.5 && std::fmod(dFloor, 2.0) != 0.0))
        {
            dFloor += 1.0;
        }
        return dFloor / dScale;
    }

    QString iriGradeFormula(const QString& qstrRoadLevel, int nRow, bool bDual, int nLeftColumn = 5) const
    {
        // 对应二维 ParaVal.xml 的城镇道路 IRI 区间，端点归较优等级。
        QString qstrA = QStringLiteral("4.1");
        QString qstrB = QStringLiteral("5.7");
        QString qstrC = QStringLiteral("7.8");
        if (qstrRoadLevel == QStringLiteral("快速路"))
        {
            qstrA = QStringLiteral("2.6");
            qstrB = QStringLiteral("4.1");
            qstrC = QStringLiteral("7.3");
        }
        else if (qstrRoadLevel == QStringLiteral("支路"))
        {
            qstrA = QStringLiteral("4.6");
            qstrB = QStringLiteral("6.6");
            qstrC = QStringLiteral("8.3");
        }
        else if (qstrRoadLevel != QStringLiteral("主干路") && qstrRoadLevel != QStringLiteral("次干路") &&
                 qstrRoadLevel != QStringLiteral("主干路次干路"))
        {
            return QString();
        }
        // 二维原始 IRI 单侧取左值，双侧取左右均值，不跟随 RQI 的代表值选项。
        QString qstrLeft = QString(QChar('A' + nLeftColumn - 1)) + QString::number(nRow);
        QString qstrIri = qstrLeft;
        if (bDual)
        {
            QString qstrRight = QString(QChar('A' + nLeftColumn)) + QString::number(nRow);
            qstrIri = QStringLiteral("AVERAGE(%1:%2)").arg(qstrLeft, qstrRight);
        }
        return QStringLiteral("=IF(%1<=%2,\"A\",IF(%1<=%3,\"B\",IF(%1<=%4,\"C\",\"D\")))").arg(qstrIri, qstrA, qstrB, qstrC);
    }
};
