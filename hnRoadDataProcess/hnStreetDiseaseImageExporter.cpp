#include "hnStreetDiseaseImageExporter.h"
#include "../hnApplication/hnStreetDiseaseOverlay.h"
#include "../hnApplication/hnDataManager.h"
#include "../hnProject/hnProject.h"
#include "../hnProject/hn2DProject.h"
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>
#include <QMap>
#include <QTemporaryDir>
#include <QUrl>
#include <algorithm>
#include "xlsxdocument.h"
#include "xlsxworksheet.h"

namespace
{
// 照片和明细共用同一计分口径，不改变当前窗口选用的道路标准。
class hnStreetPhotoLabel
{
public:
    QString text(const hnCommon::hnRoadDiseaseInfo& disease) const
    {
        // 自定义标注及缺少单位扣分的记录只标名称，不能把未评分写成零分。
        QString qstrName = QString::fromLocal8Bit(disease.strDisName);
        if (disease.ndiseaseType != 1 && disease.ndiseaseType != 2)
        {
            return qstrName;
        }

        // 按记录所属标准、类别及带等级的全名查找单位扣分，计量取保存值。
        auto standard = HnProjectEnums::roadTypeQStringToEnum(QString::fromLocal8Bit(disease.strRoadStandard));
        auto settings = hnApp::hnDataManager::getDataManager()->getCurrentProjectStreetDiseases(standard, disease.ndiseaseType);
        for (const auto& item : settings)
        {
            if (QString::fromLocal8Bit(item.strDiseaseTypeName) == qstrName)
            {
                return qstrName + QStringLiteral("\n扣分：%1").arg(disease.dArea * item.nDWKF, 0, 'g', 7);
            }
        }
        return qstrName;
    }

    // 无框病害没有像素位置，另加说明区，不在图中虚构落点或遮挡原有框。
    QImage appendPointLabels(const QImage& image, const QStringList& labels) const
    {
        // 按原图宽度换行，多条记录保留各自的桩号、病害名称和扣分。
        QFont font;
        font.setBold(true);
        font.setPixelSize(qBound(20, image.width() / 75, 64));
        QFontMetrics metrics(font);
        int nPadding = font.pixelSize() / 2;
        int nWidth = qMax(1, image.width() - 2 * nPadding);
        int nFlags = Qt::AlignLeft | Qt::AlignTop | Qt::TextWrapAnywhere;
        QVector<int> vecHeights;
        int nHeight = image.height() + nPadding;
        for (const QString& qstrLabel : labels)
        {
            int nTextHeight = metrics.boundingRect(0, 0, nWidth, 0, nFlags, qstrLabel).height();
            vecHeights.append(nTextHeight);
            nHeight += nTextHeight + nPadding;
        }

        // 原图区域保持原尺寸，内存不足时由调用方终止本次成果发布。
        QImage result(image.width(), nHeight, QImage::Format_RGB32);
        if (result.isNull())
        {
            return result;
        }
        QPainter painter(&result);
        painter.drawImage(0, 0, image);
        painter.fillRect(0, image.height(), image.width(), nHeight - image.height(), QColor(96, 18, 18));
        painter.setFont(font);
        painter.setPen(Qt::white);
        int nTop = image.height() + nPadding;
        for (int i = 0; i < labels.size(); i++)
        {
            painter.drawText(nPadding, nTop, nWidth, vecHeights.at(i), nFlags, labels.at(i));
            nTop += vecHeights.at(i) + nPadding;
        }
        painter.end();
        return result;
    }
};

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
        // 只改变图上文字，保留原有文件命名和点选、框选布局。
        QString qstrLabel = hnStreetPhotoLabel().text(task.disease);
        if (visibleBounds.width() >= 2 && visibleBounds.height() >= 2)
        {
            hnApp::hnStreetDiseaseOverlay::draw(painter, canvas.size(), bounds, qstrLabel);
        }
        else
        {
            hnApp::hnStreetDiseaseOverlay::drawPointLabel(painter, canvas.size(), qstrLabel);
        }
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

hnStreetDiseaseImageExporter::Result hnStreetDiseaseImageExporter::exportDetailReport(
    hnPro::hnProject* project, const QString& qstrOutputRoot, const QVector<QPair<double, double>>& ranges) const
{
    Result result;
    if (!project || !project->get2DProject() || !project->getDB())
    {
        result.error = QStringLiteral("当前工程没有二维景观数据，无法导出景观病害明细。");
        return result;
    }
    QString qstrProject = project->get2DProName();
    if (ranges.isEmpty())
    {
        result.error = QStringLiteral("工程 %1 没有可用的出表范围。").arg(qstrProject);
        return result;
    }
    // 用完整采集里程查询成果库，不以能否找到照片决定病害能否进入明细。
    QVector<hnMile> vecQueryMiles = project->getCurrentMileVector();
    QVector<hnMile> vecLeft;
    QVector<hnMile> vecRight;
    if (!project->get2DProject()->getLeftStreetPicturePath().isEmpty())
    {
        vecLeft = project->getLeftStreetMiles();
    }
    if (!project->get2DProject()->getRightStreetPicturePath().isEmpty())
    {
        vecRight = project->getRightStreetMiles();
    }
    vecQueryMiles += vecLeft;
    vecQueryMiles += vecRight;
    if (vecQueryMiles.isEmpty())
    {
        result.error = QStringLiteral("工程 %1 没有可用的采集里程。").arg(qstrProject);
        return result;
    }
    QSet<QString> standards;
    standards.insert(HnProjectEnums::roadTypeEnumToQString(project->getBaseStandard()));
    for (const hnMile& mile : vecQueryMiles)
    {
        standards.insert(HnProjectEnums::roadTypeEnumToQString(mile.roadStandard));
    }
    const auto projectInfo = project->getCurProSetInfo();
    QVector<hnCommon::hnRoadDiseaseInfo> vecDiseases;
    for (const QString& qstrStandard : standards)
    {
        QVector<hnCommon::hnRoadDiseaseInfo> vecRecords;
        if (!project->getDB()->getDiseaseTable()->readStreetData_Service(qstrStandard, vecQueryMiles,
            vecRecords, projectInfo.nLineType, project->getRoadSpace()))
        {
            result.error = QStringLiteral("工程 %1 无法读取景观病害。").arg(qstrProject);
            return result;
        }
        vecDiseases += vecRecords;
    }

    // 建立分侧图像索引；使用图像锚点找原图，真实桩号只用于范围过滤和出表。
    QMap<double, QString> leftImages;
    QMap<double, QString> rightImages;
    for (const hnMile& mile : vecLeft)
    {
        if (!mile.leftStreetPicPath.isEmpty())
        {
            leftImages.insert(mile.dEnclMile, mile.leftStreetPicPath);
        }
    }
    for (const hnMile& mile : vecRight)
    {
        if (!mile.rightStreetPicPath.isEmpty())
        {
            rightImages.insert(mile.dEnclMile, mile.rightStreetPicPath);
        }
    }
    struct hnDetailRow
    {
        int nDiseaseIndex;
        double dBegin;
        double dEnd;
        QString qstrSide;
        QString qstrImage;
        QString qstrPhoto;

        // 同桩号保留数据库读取顺序。
        bool operator<(const hnDetailRow& other) const
        {
            return dBegin < other.dBegin;
        }
    };
    QVector<hnDetailRow> vecRows;
    int nNoPhoto = 0;
    for (int i = 0; i < vecDiseases.size(); i++)
    {
        const auto& disease = vecDiseases.at(i);
        double dBegin = project->enclToTrueMile(disease.dDmiStart);
        double dEnd = project->enclToTrueMile(disease.dDmiEnd);
        // 旧点状病害可能未填起止里程，使用保留的原始里程。
        if (disease.dDmiStart == 0.0 && disease.dDmiEnd == 0.0 && disease.dDmi != 0.0)
        {
            dBegin = project->enclToTrueMile(disease.dDmi);
            dEnd = dBegin;
        }
        // 只收录与至少一个范围相交的病害；跨多段也只保留一条原始明细。
        bool bInRange = false;
        for (const auto& range : ranges)
        {
            if (qMax(dBegin, dEnd) >= qMin(range.first, range.second) && qMin(dBegin, dEnd) <= qMax(range.first, range.second))
            {
                bInRange = true;
                break;
            }
        }
        if (!bInRange)
        {
            continue;
        }
        bool bRight = disease.nDrawType == 1 || disease.nDrawType == 11;
        hnDetailRow row = {i, dBegin, dEnd, QStringLiteral("左侧"), QString(), QString()};
        const auto& images = bRight ? rightImages : leftImages;
        if (bRight)
        {
            row.qstrSide = QStringLiteral("右侧");
        }
        // 与独立照片导出保持同一里程容差，不拿邻近但不对应的帧替代。
        // 点选和框选共用采集里程，矩形只决定照片上的标注方式。
        auto imageIt = images.lowerBound(disease.dDmi - 0.005);
        if (imageIt != images.constEnd() && qAbs(imageIt.key() - disease.dDmi) <= 0.005)
        {
            row.qstrImage = imageIt.value();
        }
        else
        {
            nNoPhoto++;
        }
        vecRows.append(row);
    }
    std::stable_sort(vecRows.begin(), vecRows.end());

    // 先写到同目录的临时包；成功后整体发布，重复导出不覆盖历史成果。
    QDir output(qstrOutputRoot);
    QTemporaryDir staging(output.filePath(QStringLiteral(".street-detail-XXXXXX")));
    if (!staging.isValid())
    {
        result.error = QStringLiteral("工程 %1 无法创建景观成果目录。").arg(qstrProject);
        return result;
    }
    QDir package(staging.path());
    QMap<QPair<QString, QString>, QVector<int>> photoGroups;
    for (int i = 0; i < vecRows.size(); i++)
    {
        if (!vecRows.at(i).qstrImage.isEmpty())
        {
            photoGroups[qMakePair(vecRows.at(i).qstrSide, vecRows.at(i).qstrImage)].append(i);
        }
    }

    int nImageSequence = 0;
    for (auto it = photoGroups.constBegin(); it != photoGroups.constEnd(); it++)
    {
        // 一张原图只输出一次，绘制所有对应病害并将照片相对路径回填到各明细行。
        const QVector<int>& indices = it.value();
        QImage canvas(it.key().second);
        if (canvas.isNull())
        {
            nNoPhoto += indices.size();
            continue;
        }
        canvas = canvas.convertToFormat(QImage::Format_RGB32);
        QStringList qstrPointLabels;
        hnStreetPhotoLabel photoLabel;
        QVector<QRect> vecLabels;
        QPainter painter(&canvas);
        for (int nIndex : indices)
        {
            const auto& row = vecRows.at(nIndex);
            const auto& disease = vecDiseases.at(row.nDiseaseIndex);
            QString qstrLabel = formatStake(row.dBegin) + QStringLiteral(" ") + photoLabel.text(disease);
            QRect bounds = hnApp::hnStreetDiseaseOverlay::rawBounds(disease).intersected(canvas.rect());
            if (bounds.width() < 2 || bounds.height() < 2)
            {
                // 多条点选记录汇总到同一张照片，避免标签相互覆盖。
                qstrPointLabels.append(qstrLabel);
                continue;
            }
            hnApp::hnStreetDiseaseOverlay::drawWithLabels(painter, canvas.size(), bounds, qstrLabel, &vecLabels);
        }
        painter.end();
        if (!qstrPointLabels.isEmpty())
        {
            canvas = photoLabel.appendPointLabels(canvas, qstrPointLabels);
            if (canvas.isNull())
            {
                result.error = QStringLiteral("工程 %1 无法生成景观照片标注。").arg(qstrProject);
                return result;
            }
        }
        QString qstrFolder = QStringLiteral("照片/") + it.key().first;
        nImageSequence++;
        QString qstrFile = QStringLiteral("%1/%2.jpg").arg(qstrFolder).arg(nImageSequence, 6, 10, QChar('0'));
        if (!package.mkpath(qstrFolder) || !canvas.save(package.filePath(qstrFile), "JPG", 95))
        {
            result.error = QStringLiteral("工程 %1 无法写入景观照片：%2").arg(qstrProject, qstrFile);
            return result;
        }
        for (int nIndex : indices)
        {
            vecRows[nIndex].qstrPhoto = qstrFile;
        }
        result.exported++;
    }

    QXlsx::Document book;
    QString qstrSheet = QStringLiteral("景观病害明细表");
    book.renameSheet(QStringLiteral("Sheet1"), qstrSheet);
    QStringList headers = QStringList() << QStringLiteral("路线代码") << QStringLiteral("路线编号")
        << QStringLiteral("方向") << QStringLiteral("开始桩号（m）") << QStringLiteral("结束桩号（m）")
        << QStringLiteral("病害名称") << QStringLiteral("程度") << QStringLiteral("数量/长度/面积")
        << QStringLiteral("备注") << QStringLiteral("经度") << QStringLiteral("纬度") << QStringLiteral("高程")
        << QStringLiteral("病害分类") << QStringLiteral("侧别") << QStringLiteral("照片");
    book.setColumnWidth(1, 5, 17);
    book.setColumnWidth(6, 6, 24);
    book.setColumnWidth(7, 14, 16);
    book.setColumnWidth(15, 15, 34);
    auto sheet = book.currentWorksheet();
    for (int i = 0; i < headers.size(); i++)
    {
        sheet->writeString(1, i + 1, headers.at(i));
    }
    QString qstrRoute = QString::fromLocal8Bit(projectInfo.strRoadNO);
    QString qstrCode = project->get2DProject()->_RoadCode;
    QString qstrDirection = QStringLiteral("上行");
    if (projectInfo.nLineType != 1)
    {
        qstrDirection = QStringLiteral("下行");
    }
    const QStringList levels = QStringList() << QString() << QStringLiteral("轻") << QStringLiteral("中") << QStringLiteral("重");
    const QStringList categories = QStringList() << QString() << QStringLiteral("沿线设施") << QStringLiteral("路基") << QStringLiteral("自定义景观");
    for (int i = 0; i < vecRows.size(); i++)
    {
        const auto& row = vecRows.at(i);
        const auto& disease = vecDiseases.at(row.nDiseaseIndex);
        int nExcelRow = i + 2;
        // GPS 按病害里程查找。缺失时留空，不把零坐标写成实测值。
        auto gps = project->get2DProject()->findCloseGpsInfoFromDmi(disease.dMileage, 0, 0);
        sheet->writeString(nExcelRow, 1, qstrCode);
        sheet->writeString(nExcelRow, 2, qstrRoute);
        sheet->writeString(nExcelRow, 3, qstrDirection);
        book.write(nExcelRow, 4, row.dBegin);
        book.write(nExcelRow, 5, row.dEnd);
        sheet->writeString(nExcelRow, 6, QString::fromLocal8Bit(disease.strDisName));
        sheet->writeString(nExcelRow, 7, levels.value(disease.nLevel));
        // 景观计量由成果库保存，不随当前出表模式重新计算。
        book.write(nExcelRow, 8, disease.dArea);
        sheet->writeString(nExcelRow, 9, QString::fromLocal8Bit(disease.strRemark));
        if (gps._dmi >= 0 && (gps._longitude != 0 || gps._latitude != 0))
        {
            book.write(nExcelRow, 10, gps._longitude);
            book.write(nExcelRow, 11, gps._latitude);
            book.write(nExcelRow, 12, gps._elevation);
        }
        sheet->writeString(nExcelRow, 13, categories.value(disease.ndiseaseType));
        sheet->writeString(nExcelRow, 14, row.qstrSide);
        if (!row.qstrPhoto.isEmpty())
        {
            sheet->writeHyperlink(nExcelRow, 15, QUrl(row.qstrPhoto), QXlsx::Format(), row.qstrPhoto);
        }
    }
    QString qstrBook = safeName(qstrProject) + QStringLiteral("_景观病害明细表.xlsx");
    if (!book.saveAs(package.filePath(qstrBook)))
    {
        result.error = QStringLiteral("工程 %1 无法保存景观病害明细表。").arg(qstrProject);
        return result;
    }
    QString qstrPackage = qstrSheet;
    for (int i = 2; output.exists(qstrPackage); i++)
    {
        qstrPackage = QStringLiteral("%1 (%2)").arg(qstrSheet).arg(i);
    }
    if (!output.rename(staging.path(), output.filePath(qstrPackage)))
    {
        result.error = QStringLiteral("工程 %1 无法发布景观病害明细成果。").arg(qstrProject);
        return result;
    }
    staging.setAutoRemove(false);
    result.outputPath = output.filePath(qstrPackage);
    result.skipped = nNoPhoto;
    if (nNoPhoto > 0)
    {
        result.details.append(QStringLiteral("工程 %1 有 %2 条病害未匹配到有效照片，已保留明细。").arg(qstrProject).arg(nNoPhoto));
    }
    result.success = true;
    return result;
}
