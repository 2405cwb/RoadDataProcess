#pragma once

#include <QByteArray>
#include <QStringList>
#include <QVector>
#include <functional>

// 仅迁移可由分帧原始框和旧错误里程共同识别的二维手工大框。
class hnDiseaseSeamRepair
{
public:
    struct Calibration
    {
        int widthPixels = 0;
        int heightPixels = 0;
        double frameMeters = 0;
        double metersPerPixelX = 0;
        double metersPerPixelY = 0;
        // 只有原始拼接方向明确的纯二维工程才校正单帧中心。
        bool repairSingleFrame = false;
    };

    struct Rule
    {
        int formula = -1;
        double effectWidth = 0;
        double minimumLength = 0;
        double minimumArea = 0;
    };

    struct Record
    {
        QString table;
        qint64 id = 0;
        QByteArray geometry;
        double previous[8] = {};
        double corrected[8] = {};
        int previousPixelLength = 0;
        int correctedPixelLength = 0;
    };

    struct Plan
    {
        QString path;
        QVector<Record> changes;
        QStringList review;
        QString error;
    };

    typedef std::function<Rule(const QString&, const QString&, int, int)> RuleLookup;
    typedef std::function<void(int)> Progress;

    Plan inspect(const QString& path, const Calibration& calibration, const RuleLookup& ruleFor) const;
    bool apply(const Plan& plan, QString& backup, QString& error, const Progress& progress = Progress()) const;
};
