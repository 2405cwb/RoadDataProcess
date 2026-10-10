#pragma once

#include "../hnCommon/hnRoadStruct.h"
#include "../hnProject/hnLineCameraConfig.h"
#include <QVector>

// 打开窗口的数据库快照；工程原始路径信息仍用于定位成果目录。
struct hnOpenProjectSettingsSnapshot
{
    QString qstrDbPath;
    hnCommon::hnProjectSetInfo settings;
};

struct hnOpenProjectSettingsChange
{
    hnOpenProjectSettingsSnapshot original;
    hnCommon::hnProjectSetInfo settings;
};

// 只读取、更新打开窗口负责的五项设置，不重写校桩、打标和病害。
class hnOpenProjectSettingsService
{
public:
    bool load(const hnCommon::hnProjectDataInfo& project, hnOpenProjectSettingsSnapshot& snapshot, QString& qstrError);
    bool save(const QVector<hnOpenProjectSettingsChange>& changes,
        const QVector<hnPro::hnLineCameraInfo>& lineAreas, QString& qstrError);

private:
    QString resultDbPath(const hnCommon::hnProjectDataInfo& project);
};
