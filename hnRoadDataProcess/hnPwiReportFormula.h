#pragma once

#include <QStringList>

// 二维磨耗表的 WR、PWI 及分级公式；参数按当前分段道路等级读取。
class hnPwiReportFormula
{
public:
    // 以 E/F/G 列的左、右、基准 MTD（mm）计算 WR（%）。
    QString wearRate(int nRow) const
    {
        return QString("=IF(G%1<=0,0,MAX(0,100*(G%1-MIN(E%1,F%1))/G%1))").arg(nRow);
    }

    // 输入 WR 的单元格或表达式，不在计算前舍入。
    template <typename Parameters>
    QString score(const QString& qstrWearRate, const Parameters& parameters) const
    {
        return QString("=100-%1*POWER(%2,%3)")
            .arg(QString::number(parameters.dPWI_a0, 'g', 15), qstrWearRate, QString::number(parameters.dPWI_a1, 'g', 15));
    }

    // 读取 PWI 专用的四级分界值；没有完整阈值时保留空等级。
    template <typename Parameters>
    QString grade(const QString& qstrScore, const Parameters& parameters) const
    {
        QStringList qstrLevels = QString::fromLocal8Bit(parameters.strPWILevel).split(' ', QString::SkipEmptyParts);
        if (qstrLevels.size() < 4)
        {
            return QString();
        }
        return QStringLiteral(R"pwi(=IF(%1>=%2,"优",IF(%1>=%3,"良",IF(%1>=%4,"中",IF(%1>=%5,"次","差")))))pwi")
            .arg(qstrScore, qstrLevels.at(0), qstrLevels.at(1), qstrLevels.at(2), qstrLevels.at(3));
    }
};
