#pragma once

#include <QDir>
#include <QFileInfo>

namespace hnPro
{
    // 各业务入口共用通道优先级，不把不同通道的配套数据混在一起。
    class hnPointCloudCamera
    {
    public:
        QString find(const QString& qstrProjectRoot) const
        {
            // 老工程优先使用通道 1，命中时无需枚举其他目录。
            QDir cloudDir(QDir(qstrProjectRoot).filePath(QStringLiteral("PointCloud")));
            QString qstrPath = findInChannel(cloudDir.filePath(QStringLiteral("1")));
            if (!qstrPath.isEmpty())
            {
                return qstrPath;
            }

            // 仅查直接子目录，按名称排序保证多个通道同时存在时结果一致。
            QStringList channels = cloudDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name | QDir::IgnoreCase);
            for (const QString& qstrChannel : channels)
            {
                if (qstrChannel == QStringLiteral("1"))
                {
                    continue;
                }
                qstrPath = findInChannel(cloudDir.filePath(qstrChannel));
                if (!qstrPath.isEmpty())
                {
                    return qstrPath;
                }
            }
            return QString();
        }

    private:
        QString findInChannel(const QString& qstrDirectory) const
        {
            // 同一通道优先 Mms，跳过同名目录和不可读文件。
            QDir channel(qstrDirectory);
            QStringList names;
            names << QStringLiteral("Mms-Cam-1.cam") << QStringLiteral("iScan-Cam-1.cam");
            for (const QString& qstrName : names)
            {
                QFileInfo file(channel, qstrName);
                if (file.isFile() && file.isReadable())
                {
                    return file.absoluteFilePath();
                }
            }
            return QString();
        }
    };
}
