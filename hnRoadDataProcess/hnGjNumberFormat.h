#ifndef HNGJNUMBERFORMAT_H
#define HNGJNUMBERFORMAT_H

#include <QString>

namespace hnGjNumberFormat
{
    // 10 m 成果桩号最少两位小数，保留非零的第三位。
    inline QString tenMetreMileage(double kilometres)
    {
        QString text = QString::number(kilometres, 'f', 3);
        if (text.endsWith(QLatin1Char('0')))
            text.chop(1);
        return text;
    }
}

#endif
