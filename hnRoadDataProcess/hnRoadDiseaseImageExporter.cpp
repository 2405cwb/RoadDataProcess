#include "../hnCommon/hnDiseaseFrameMile.h"
#include "hnRoadDiseaseImageExporter.h"
#include "../hnProject/hnProject.h"
#include "../hnProject/hn2DProject.h"
#include "../hnApplication/hnDataManager.h"
#include "xlsxdocument.h"
#include "xlsxformat.h"
#include <QDir>
#include <QFileInfo>
#include <QFontMetrics>
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPolygon>
#include <QRegularExpression>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
struct RoadImageFrame
{
    double dmi = 0.0;
    QString source;
    QImage image;
    int offsetY = 0;
};

QString formatStake(double trueMile)
{
    const qint64 rounded = qRound64(trueMile);
    const qint64 absolute = qAbs(rounded);
    return QStringLiteral("%1K%2+%3")
        .arg(rounded < 0 ? QStringLiteral("-") : QString())
        .arg(absolute / 1000).arg(absolute % 1000, 3, 10, QChar('0'));
}

int nearestFrame(const QVector<RoadImageFrame>& frames, double dmi)
{
    int selected = 0;
    double distance = qAbs(frames.first().dmi - dmi);
    for (int i = 1; i < frames.size(); ++i)
    {
        const double nextDistance = qAbs(frames.at(i).dmi - dmi);
        if (nextDistance < distance)
        {
            selected = i;
            distance = nextDistance;
        }
    }
    return selected;
}

QString diseaseDetail(const hnCommon::hnRoadDiseaseInfo& disease, const QString& stake)
{
    const double length = disease.dRealLen > 0.0 ? disease.dRealLen : disease.dLength;
    const double width = disease.dReaWidth > 0.0 ? disease.dReaWidth : disease.dWidth;
    return QStringLiteral("%1_%2\n桩号：%3\n计算长度：%4 m\n计算宽度：%5 m\n面积：%6 ㎡")
        .arg(QString::fromLocal8Bit(disease.strDisName)).arg(disease.nID).arg(stake)
        .arg(length, 0, 'f', 2).arg(width, 0, 'f', 2).arg(disease.dArea, 0, 'f', 2);
}

void drawDetail(QPainter& painter, const QSize& size, const QRect& diseaseBounds, const QString& detail)
{
    QFont font(QStringLiteral("SimHei"));
    font.setBold(true);
    int fontPixels = qBound(28, size.width() / 65, 72);
    QStringList lines = detail.split(QChar('\n'));
    int textWidth = 0;
    int lineHeight = 0;
    while (fontPixels >= 16)
    {
        font.setPixelSize(fontPixels);
        const QFontMetrics metrics(font);
        textWidth = 0;
        for (const QString& line : lines) textWidth = qMax(textWidth, metrics.width(line));
        lineHeight = metrics.height() + 4;
        if (textWidth + 24 <= size.width() || fontPixels == 16) break;
        fontPixels -= 2;
    }
    painter.setFont(font);
    const int labelWidth = qMin(size.width(), textWidth + 24);
    const int labelHeight = qMin(size.height(), lineHeight * lines.size() + 16);
    const int rightX = diseaseBounds.right() + 16;
    const int leftX = diseaseBounds.left() - labelWidth - 16;
    const int preferredX = rightX + labelWidth <= size.width() ? rightX : leftX;
    const int x = qBound(0, preferredX, qMax(0, size.width() - labelWidth));
    const int y = qBound(0, diseaseBounds.top(), qMax(0, size.height() - labelHeight));
    painter.fillRect(QRect(x, y, labelWidth, labelHeight), QColor(30, 30, 30, 210));
    painter.setPen(Qt::white);
    const QFontMetrics metrics(font);
    for (int i = 0; i < lines.size(); ++i)
    {
        const int baseline = y + 8 + metrics.ascent() + i * lineHeight;
        if (baseline <= y + labelHeight) painter.drawText(x + 12, baseline, lines.at(i));
    }
}
}

QString hnRoadDiseaseImageExporter::safeName(const QString& value) const
{
    QString result = value.trimmed();
    result.replace(QChar('\\'), QChar('_'));
    result.replace(QRegularExpression(QStringLiteral("[/:*?\"<>|]")), QStringLiteral("_"));
    result.replace(QRegularExpression(QStringLiteral("[. ]+$")), QString());
    return result.isEmpty() ? QStringLiteral("未命名病害") : result;
}

bool hnRoadDiseaseImageExporter::exportProject(hnPro::hnProject* project, const QString& root, int& exported,
    int& skipped, QStringList& details, QString& error,
    const std::function<bool(int, int, const QString&)>& progress,
    int& progressIndex, int total) const
{
    if (!project || !project->get2DProject() || !project->getDB()) return true;
    const QString projectFolder = QDir(root).filePath(safeName(project->get2DProName()));
    if (!QDir().mkpath(projectFolder))
    {
        error = QStringLiteral("无法创建病害图像目录：%1").arg(projectFolder);
        return false;
    }
    QVector<hnRoadDiseaseInfo> diseases;
    if (!project->getDB()->getDiseaseTable()->readAllDiseases_Service(
        project->getCurProSetInfo(), diseases, project->getCurrentMarkVector()))
    {
        error = QStringLiteral("无法读取工程“%1”的路面病害数据。").arg(project->getProjectName());
        return false;
    }

    // 病害坐标保存的是各原图的像素和采集里程，先保留原图的顺序映射，再按里程拼接。
    QVector<RoadImageFrame> frames;
    const QVector<hnMile> miles = project->getCurrentMileVector();
    for (int i = 0; i < miles.size(); ++i)
    {
        RoadImageFrame frame;
        frame.dmi = miles.at(i).dEnclMile;
        frame.source = miles.at(i).picturePath;
        if (!frame.source.isEmpty() && !QFileInfo(frame.source).isAbsolute())
            frame.source = QDir(project->get2DProPath()).filePath(
                QStringLiteral("RoadImg/Camera0/Image_%1/%2")
                    .arg(i / 1000, 4, 10, QChar('0')).arg(frame.source));
        frames.append(frame);
    }
    std::sort(frames.begin(), frames.end(), [](const RoadImageFrame& left, const RoadImageFrame& right) {
        return left.dmi < right.dmi;
    });
    // 图像和原图顶点做相同的镜像变换，再按帧里程拼接。
    bool bHorizontal = project->get2DProject()->getIsHMirrored();
    bool bVertical = project->get2DProject()->getIsVMirrored();
    const double scaleY = project->getCurProSetInfo().dRadioY;
    if (frames.isEmpty() || !std::isfinite(scaleY) || scaleY <= 0.0)
    {
        error = QStringLiteral("工程“%1”缺少有效的路面影像桩号或纵向比例，无法导出病害图像。")
            .arg(project->getProjectName());
        return false;
    }

    QXlsx::Document workbook;
    const QStringList headers = QStringList() << QStringLiteral("工程名称") << QStringLiteral("图片文件") << QStringLiteral("病害ID")
        << QStringLiteral("桩号(DMI)") << QStringLiteral("真实桩号") << QStringLiteral("病害名称") << QStringLiteral("病害表")
        << QStringLiteral("长度") << QStringLiteral("宽度") << QStringLiteral("面积") << QStringLiteral("深度")
        << QStringLiteral("设备GPS时间") << QStringLiteral("GPS UTC时间") << QStringLiteral("经度")
        << QStringLiteral("纬度") << QStringLiteral("高程") << QStringLiteral("备注");
    QXlsx::Format header;
    header.setFontBold(true);
    header.setPatternBackgroundColor(QColor(QStringLiteral("#dceef7")));
    for (int col = 0; col < headers.size(); ++col) workbook.write(1, col + 1, headers.at(col), header);
    int row = 2;
    for (const hnRoadDiseaseInfo& disease : diseases)
    {
        if (disease.ndiseaseType != 0) continue;
        if (progress && !progress(progressIndex, total, project->getProjectName()))
        {
            error = QStringLiteral("用户取消导出。");
            return false;
        }
        ++progressIndex;
        if (disease.vec2dRect.empty())
        {
            ++skipped;
            details.append(QStringLiteral("%1：病害 %2 缺少二维坐标。")
                .arg(project->getProjectName()).arg(disease.nID));
            continue;
        }

        // 选择拼接帧和投影顶点必须共用同一帧起点。
        const double dFrameMeters = project->getRoadSpace();
        int first = frames.size() - 1;
        int last = 0;
        for (const hn2dRectI& rect : disease.vec2dRect)
        {
            const hn2dPointWithMileI* corners[] = { &rect.p0, &rect.p2 };
            const int cornerCount = disease.nDrawType == 3 ? 1 : 2;
            for (int i = 0; i < cornerCount; ++i)
            {
                const double pointDmi = hnCommon::hnDiseaseFrameMile().restore(corners[i]->m_dmi, dFrameMeters);
                const int frameIndex = nearestFrame(frames,
                    std::isfinite(pointDmi) ? pointDmi : disease.dDmi);
                first = qMin(first, frameIndex);
                last = qMax(last, frameIndex);
            }
        }
        const hnProjectSetInfo setting = project->getCurProSetInfo();
        const qint64 estimatedPixels = qint64(last - first + 1) * setting.picPixelX * setting.picPixelY;
        if (estimatedPixels > 300000000)
        {
            ++skipped;
            details.append(QStringLiteral("%1：病害 %2 跨图范围过大，拼接图像超过内存限制。")
                .arg(project->getProjectName()).arg(disease.nID));
            continue;
        }
        QVector<RoadImageFrame> selected;
        bool missingImage = false;
        QString missingPath;
        double maximumTopDmi = -std::numeric_limits<double>::infinity();
        for (int i = first; i <= last; ++i)
        {
            RoadImageFrame frame = frames.at(i);
            frame.image = QImage(frame.source);
            if (frame.image.isNull()) { missingImage = true; missingPath = frame.source; break; }
            if (bHorizontal || bVertical)
            {
                frame.image = frame.image.mirrored(bHorizontal, bVertical);
                if (frame.image.isNull())
                {
                    error = QStringLiteral("路面图像镜像失败：%1").arg(frame.source);
                    return false;
                }
            }
            maximumTopDmi = qMax(maximumTopDmi, frame.dmi + frame.image.height() * scaleY);
            selected.append(frame);
        }
        if (missingImage || selected.isEmpty())
        {
            ++skipped;
            details.append(QStringLiteral("%1：病害 %2 缺少原图或图片无法读取：%3")
                .arg(project->getProjectName()).arg(disease.nID).arg(missingPath));
            continue;
        }

        int canvasWidth = 0;
        int canvasHeight = 0;
        for (RoadImageFrame& frame : selected)
        {
            frame.offsetY = qRound((maximumTopDmi - frame.dmi - frame.image.height() * scaleY) / scaleY);
            canvasWidth = qMax(canvasWidth, frame.image.width());
            canvasHeight = qMax(canvasHeight, frame.offsetY + frame.image.height());
        }
        if (canvasWidth <= 0 || canvasHeight <= 0 ||
            qint64(canvasWidth) * canvasHeight > 300000000)
        {
            ++skipped;
            details.append(QStringLiteral("%1：病害 %2 的拼接图像尺寸无效或超过内存限制。")
                .arg(project->getProjectName()).arg(disease.nID));
            continue;
        }
        QImage canvas(canvasWidth, canvasHeight, QImage::Format_RGB32);
        if (canvas.isNull())
        {
            ++skipped;
            details.append(QStringLiteral("%1：病害 %2 无法分配拼接图像内存。")
                .arg(project->getProjectName()).arg(disease.nID));
            continue;
        }
        canvas.fill(Qt::black);
        QPainter painter(&canvas);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);
        for (const RoadImageFrame& frame : selected)
            painter.drawImage(QPoint(0, frame.offsetY), frame.image);

        // 小框横向使用网格边界，允许右端等于图宽；大框、折线使用像素下标。
        int nLastOffset = 1;
        if (disease.nDrawType == 1)
        {
            nLastOffset = 0;
        }
        const auto mosaicPoint = [&selected, dFrameMeters, bHorizontal, bVertical, nLastOffset](const hn2dPointWithMileI& point)->QPoint {
            const double dOrigin = hnCommon::hnDiseaseFrameMile().restore(point.m_dmi, dFrameMeters);
            int closest = 0;
            double distance = qAbs(selected.first().dmi - dOrigin);
            for (int i = 1; i < selected.size(); ++i)
            {
                const double candidate = qAbs(selected.at(i).dmi - dOrigin);
                if (candidate < distance) { closest = i; distance = candidate; }
            }
            const RoadImageFrame& frame = selected.at(closest);
            QPoint pixel(point.x, point.y);
            if (bHorizontal)
            {
                pixel.setX(frame.image.width() - nLastOffset - pixel.x());
            }
            if (bVertical)
            {
                pixel.setY(frame.image.height() - 1 - pixel.y());
            }
            return pixel + QPoint(0, frame.offsetY);
        };
        painter.setPen(QPen(QColor(240, 35, 35), qMax(4, canvasWidth / 350)));
        QRect diseaseBounds;
        QPolygon line;
        for (const hn2dRectI& rect : disease.vec2dRect)
        {
            if (disease.nDrawType == 3)
            {
                const QPoint point = mosaicPoint(rect.p0);
                line << point;
                diseaseBounds = diseaseBounds.isNull() ? QRect(point, QSize(1, 1))
                    : diseaseBounds.united(QRect(point, QSize(1, 1)));
                continue;
            }
            const QPoint topLeft = mosaicPoint(rect.p0);
            const QPoint bottomRight = mosaicPoint(rect.p2);
            QPolygon polygon;
            polygon << topLeft << QPoint(bottomRight.x(), topLeft.y())
                << bottomRight << QPoint(topLeft.x(), bottomRight.y());
            painter.drawPolygon(polygon);
            diseaseBounds = diseaseBounds.isNull() ? polygon.boundingRect()
                : diseaseBounds.united(polygon.boundingRect());
        }
        if (!line.isEmpty()) painter.drawPolyline(line);
        const double sourceDmi = std::isfinite(disease.dMileage) && disease.dMileage > 0.0
            ? disease.dMileage : disease.dDmi;
        const QString stake = formatStake(project->enclToTrueMile(sourceDmi));
        drawDetail(painter, canvas.size(), diseaseBounds.intersected(canvas.rect()),
            diseaseDetail(disease, stake));
        painter.end();

        const QString fileName = QStringLiteral("%1_%2_%3.jpg")
            .arg(safeName(stake)).arg(disease.nID)
            .arg(safeName(QString::fromLocal8Bit(disease.strDisName)));
        const QString destination = QDir(projectFolder).filePath(fileName);
        if (QFileInfo::exists(destination))
        {
            error = QStringLiteral("目标文件已存在，导出已停止以避免覆盖：%1").arg(destination);
            return false;
        }
        if (!canvas.save(destination, "JPG", 95))
        {
            ++skipped;
            details.append(QStringLiteral("%1：病害 %2 图像保存失败：%3")
                .arg(project->getProjectName()).arg(disease.nID).arg(destination));
            continue;
        }
        workbook.write(row, 1, project->getProjectName()); workbook.write(row, 2, fileName); workbook.write(row, 3, disease.nID);
        workbook.write(row, 4, disease.dDmi); workbook.write(row, 5, project->enclToTrueMile(sourceDmi));
        workbook.write(row, 6, QString::fromLocal8Bit(disease.strDisName));
        workbook.write(row, 7, QString::fromLocal8Bit(disease.strDiseaseTableName)); workbook.write(row, 8, disease.dLength);
        workbook.write(row, 9, disease.dWidth); workbook.write(row, 10, disease.dArea); workbook.write(row, 11, disease.dDepth);
        QStringList gps; for (double value : disease.vecGpsTimer) gps << QString::number(value, 'f', 3);
        const hn2dRectI& firstRect = disease.vec2dRect.front();
        const QPoint center((firstRect.p0.x + firstRect.p2.x) / 2, (firstRect.p0.y + firstRect.p2.y) / 2);
        const _EXCELGPS_ gpsInfo = project->get2DProject()->findCloseGpsInfoFromDmi(disease.dDmi, center.x(), center.y());
        workbook.write(row, 12, gps.join(QStringLiteral(","))); workbook.write(row, 13, gpsInfo._utctime);
        workbook.write(row, 14, gpsInfo._longitude); workbook.write(row, 15, gpsInfo._latitude);
        workbook.write(row, 16, gpsInfo._elevation); workbook.write(row, 17, QString::fromLocal8Bit(disease.strRemark));
        ++row;
        ++exported;
    }
    const QString report = QDir(projectFolder).filePath(QStringLiteral("路面病害图像信息.xlsx"));
    if (!workbook.saveAs(report))
    {
        error = QStringLiteral("无法保存病害图像信息表：%1").arg(report);
        return false;
    }
    return true;
}

hnRoadDiseaseImageExporter::Result hnRoadDiseaseImageExporter::exportProjects(
    const std::vector<hnPro::hnProject*>& projects, const QString& outputRoot,
    const std::function<bool(int, int, const QString&)>& progress) const
{
    Result result;
    if (outputRoot.isEmpty())
    {
        result.error = QStringLiteral("未选择输出目录。");
        return result;
    }
    int total = 0;
    for (hnPro::hnProject* project : projects)
    {
        if (!project || !project->get2DProject() || !project->getDB()) continue;
        QVector<hnRoadDiseaseInfo> diseases;
        if (project->getDB()->getDiseaseTable()->readAllDiseases_Service(
            project->getCurProSetInfo(), diseases, project->getCurrentMarkVector()))
            for (const hnRoadDiseaseInfo& disease : diseases)
                if (disease.ndiseaseType == 0) ++total;
    }
    const QString output = QDir(outputRoot).filePath(QStringLiteral("路面病害图像"));
    if (!QDir().mkpath(output))
    {
        result.error = QStringLiteral("无法创建输出目录：%1").arg(output);
        return result;
    }
    int progressIndex = 0;
    for (hnPro::hnProject* project : projects)
    {
        if (!exportProject(project, output, result.exported, result.skipped, result.details, result.error,
            progress, progressIndex, total)) return result;
    }
    if (progress && !progress(progressIndex, qMax(1, total), QStringLiteral("全部工程")))
    {
        result.error = QStringLiteral("用户取消导出。");
        return result;
    }
    result.success = true;
    result.outputPath = output;
    return result;
}
