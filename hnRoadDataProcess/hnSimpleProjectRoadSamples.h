#pragma once
#include <QDir>
#include <QStringList>

class hnSimpleProjectRoadSamples
{
public:
    // 保留开头最多五张原图；不要跨段抽样，以免旧加载器按序号补齐后超过简易工程阈值。
    QStringList select(const QString& cameraDirectory) const
    {
        QStringList images;
        QDir camera(cameraDirectory);
        const QStringList folders = camera.entryList(QStringList() << QStringLiteral("Image_*"),
            QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
        for (int folderIndex = 0; folderIndex < folders.size() && images.size() < 5; ++folderIndex)
        {
            QDir folder(camera.filePath(folders.at(folderIndex)));
            const QFileInfoList files = folder.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase);
            for (int fileIndex = 0; fileIndex < files.size() && images.size() < 5; ++fileIndex)
            {
                if (files.at(fileIndex).suffix().compare(QStringLiteral("jpg"), Qt::CaseInsensitive) == 0)
                {
                    // 旧工程加载器会按全局图像序号填补空缺，只保留前五帧范围内的原图。
                    const QString serialText = (folders.at(folderIndex) + files.at(fileIndex).fileName())
                        .split(QLatin1Char('_')).value(1);
                    bool hasSerial = false;
                    const int serial = serialText.toInt(&hasSerial);
                    if (hasSerial && (serial < 0 || serial >= 5))
                    {
                        continue;
                    }
                    images.append(files.at(fileIndex).absoluteFilePath());
                }
            }
        }
        return images;
    }
};
