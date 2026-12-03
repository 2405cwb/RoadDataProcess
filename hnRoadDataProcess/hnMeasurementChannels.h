#ifndef HNMEASUREMENTCHANNELS_H
#define HNMEASUREMENTCHANNELS_H

#include <QDir>

namespace hnMeasurementChannels
{
    // 单通道项目保留采集目录的侧别，双通道项目仍校验两侧。
    inline int primarySide(const QString& root, const QString& prefix, bool dual)
    {
        const QDir dir(root);
        if (dual || QDir(dir.filePath(prefix + QStringLiteral("0"))).exists())
        {
            return 0;
        }
        return QDir(dir.filePath(prefix + QStringLiteral("1"))).exists() ? 1 : 0;
    }

    inline QString daq(int side)
    {
        return QStringLiteral("DAQ%1").arg(side);
    }
}

#endif
