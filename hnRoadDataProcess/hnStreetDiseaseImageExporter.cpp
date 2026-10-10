#include "hnStreetDiseaseImageExporter.h"
#include "../hnApplication/hnStreetDiseaseOverlay.h"
#include "../hnProject/hnProject.h"
#include "../hnProject/hn2DProject.h"
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>

namespace
{
QString safeName(QString value)
{
    value = value.trimmed();
    value.replace(QChar('\\'), QChar('_'));
    value.replace(QRegularExpression(QStringLiteral("[/:*?\"<>|]")), QStringLiteral("_"));
    value.replace(QRegularExpression(QStringLiteral("[. ]+$")), QString());
    return value.isEmpty() ? QStringLiteral("未命名") : value;
}

QString formatStake(double trueMile)
{
    const qint64 rounded = qRound64(trueMile);
    const qint64 absolute = qAbs(rounded);
    return QStringLiteral("%1K%2+%3")
        .arg(rounded < 0 ? QStringLiteral("-") : QString())
        .arg(absolute / 1000).arg(absolute % 1000, 3, 10, QChar('0'));
}

const hnMile* findImage(const QVector<hnMile>& miles, double dmi)
{
    for (const hnMile& mile : miles)
    {
        if (qAbs(mile.dEnclMile - dmi) <= 0.005) return &mile;
    }
    return nullptr;
}
}

hnStreetDiseaseImageExporter::Result hnStreetDiseaseImageExporter::exportProjects(
    const std::vector<hnPro::hnProject*>& projects, const QString& outputRoot,
    const std::function<bool(int, int, const QString&)>& progress) const
{
    Result result;
    if (outputRoot.isEmpty())
    {
        result.error = QStringLiteral("未选择输出目录。");
        return result;
    }
    struct Task
    {
        hnPro::hnProject* project;
        hnCommon::hnRoadDiseaseInfo disease;
        QString source;
        QString side;
    };
    std::vector<Task> tasks;
    bool hasLandscapeProject = false;
    for (hnPro::hnProject* project : projects)
    {
        if (!project || !project->get2DProject() || !project->getDB()) continue;
        hasLandscapeProject = true;
        QVector<hnMile> left;
        QVector<hnMile> right;
        if (!project->get2DProject()->getLeftStreetPicturePath().isEmpty())
            left = project->getLeftStreetMiles();
        if (!project->get2DProject()->getRightStreetPicturePath().isEmpty())
            right = project->getRightStreetMiles();
        QVector<hnMile> both = left;
        both += right;
        if (both.isEmpty()) continue;
        QVector<hnCommon::hnRoadDiseaseInfo> diseases;
        QSet<QString> standards;
        standards.insert(HnProjectEnums::roadTypeEnumToQString(project->getBaseStandard()));
        for (const hnMile& mile : both)
            standards.insert(HnProjectEnums::roadTypeEnumToQString(mile.roadStandard));
        bool readOk = true;
        for (const QString& standard : standards)
        {
            QVector<hnCommon::hnRoadDiseaseInfo> standardDiseases;
            if (!project->getDB()->getDiseaseTable()->readStreetData_Service(standard, both,
                standardDiseases, project->getCurProSetInfo().nLineType, 0.0))
            {
                readOk = false;
                break;
            }
            diseases += standardDiseases;
        }
        if (!readOk)
        {
            result.error = QStringLiteral("无法读取工程“%1”的景观病害数据库。").arg(project->getProjectName());
            return result;
        }
        for (const hnCommon::hnRoadDiseaseInfo& disease : diseases)
        {
            const bool rightSide = disease.nDrawType == 1 || disease.nDrawType == 11;
            const hnMile* mile = findImage(rightSide ? right : left, disease.dDmi);
            if (!mile)
            {
                ++result.skipped;
                result.details.append(QStringLiteral("%1：病害 %2 找不到%3景观桩号 %4 对应的图片。")
                    .arg(project->getProjectName()).arg(disease.nID)
                    .arg(rightSide ? QStringLiteral("右侧") : QStringLiteral("左侧"))
                    .arg(disease.dDmi, 0, 'f', 3));
                continue;
            }
            Task task;
            task.project = project;
            task.disease = disease;
            task.source = rightSide ? mile->rightStreetPicPath : mile->leftStreetPicPath;
            task.side = rightSide ? QStringLiteral("右侧") : QStringLiteral("左侧");
            tasks.push_back(task);
        }
    }
    if (!hasLandscapeProject)
    {
        result.error = QStringLiteral("已打开的工程没有可导出的二维景观影像。");
        return result;
    }

    const QString output = QDir(outputRoot).filePath(QStringLiteral("景观病害图像"));
    if (!QDir().mkpath(output))
    {
        result.error = QStringLiteral("无法创建输出目录：%1").arg(output);
        return result;
    }
    result.outputPath = output;
    QString cachedPath;
    QImage cachedImage;
    for (size_t index = 0; index < tasks.size(); ++index)
    {
        const Task& task = tasks.at(index);
        if (progress && !progress(int(index), int(tasks.size()), task.project->getProjectName()))
        {
            result.error = QStringLiteral("用户取消导出，已生成 %1 张图片。").arg(result.exported);
            return result;
        }
        const QString projectDirectory = QDir(output).filePath(safeName(task.project->get2DProName()));
        const QString sideDirectory = QDir(projectDirectory).filePath(task.side);
        if (!QDir().mkpath(sideDirectory))
        {
            result.error = QStringLiteral("无法创建工程输出目录：%1").arg(sideDirectory);
            return result;
        }
        const QString diseaseName = QString::fromLocal8Bit(task.disease.strDisName);
        const QString stake = formatStake(task.project->enclToTrueMile(task.disease.dDmi));
        const QString fileName = QStringLiteral("%1_%2_%3.jpg")
            .arg(safeName(stake)).arg(task.disease.nID).arg(safeName(diseaseName));
        const QString destination = QDir(sideDirectory).filePath(fileName);
        if (QFileInfo::exists(destination))
        {
            result.error = QStringLiteral("目标文件已存在，导出已停止以避免覆盖：%1").arg(destination);
            return result;
        }
        if (cachedPath != task.source)
        {
            cachedPath = task.source;
            cachedImage = QImage(task.source);
        }
        if (cachedImage.isNull())
        {
            ++result.skipped;
            result.details.append(QStringLiteral("%1：病害 %2 原图无法读取：%3")
                .arg(task.project->getProjectName()).arg(task.disease.nID).arg(task.source));
            continue;
        }
        QImage canvas = cachedImage.convertToFormat(QImage::Format_RGB32);
        QPainter painter(&canvas);
        const QRect bounds = hnApp::hnStreetDiseaseOverlay::rawBounds(task.disease);
        const QRect visibleBounds = bounds.intersected(canvas.rect());
        if (visibleBounds.width() >= 2 && visibleBounds.height() >= 2)
            hnApp::hnStreetDiseaseOverlay::draw(painter, canvas.size(), bounds, diseaseName);
        else
            hnApp::hnStreetDiseaseOverlay::drawPointLabel(painter, canvas.size(), diseaseName);
        painter.end();
        if (!canvas.save(destination, "JPG", 95))
        {
            ++result.skipped;
            result.details.append(QStringLiteral("%1：病害 %2 图片保存失败：%3")
                .arg(task.project->getProjectName()).arg(task.disease.nID).arg(destination));
            continue;
        }
        ++result.exported;
    }
    if (progress && !progress(int(tasks.size()), int(tasks.size()), QStringLiteral("全部工程")))
    {
        result.error = QStringLiteral("用户取消导出，已生成 %1 张图片。").arg(result.exported);
        return result;
    }
    result.success = true;
    return result;
}
