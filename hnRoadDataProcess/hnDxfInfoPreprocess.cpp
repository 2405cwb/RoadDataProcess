#include "hnDxfInfoPreprocess.h"
#include "hnOutputRoadDiseaseXR.h"
#include "hnOutputRoadDiseaseXR_ProvinceRoad.h"
#include <QFileInfo>
#include <QDir>
#include <QTemporaryFile>
#include <QRegExp>
#include <QtMath>
#include <cmath>

hnDxfInfoPreprocess::hnDxfInfoPreprocess(QObject* parent)
    : QObject(parent), m_writtenFiles(0)
{
}

bool hnDxfInfoPreprocess::parseMileage(const QString& text, double& value) const
{
    const QString input = text.trimmed();
    QRegExp pile(QStringLiteral("^[Kk](\\d+)\\+(\\d{1,3}(?:\\.\\d+)?)$"));
    bool ok = false;
    if (pile.exactMatch(input))
    {
        const double tail = pile.cap(2).toDouble(&ok);
        value = pile.cap(1).toDouble() * 1000.0 + tail;
        return ok && tail < 1000.0 && std::isfinite(value);
    }
    value = input.toDouble(&ok);
    return ok && std::isfinite(value) && value >= 0.0;
}

int hnDxfInfoPreprocess::materialType(const QString& material) const
{
    const QString name = material.trimmed();
    return name == QStringLiteral("沥青") ? 1 : name == QStringLiteral("水泥") ? 2 : 0;
}

QString hnDxfInfoPreprocess::materialError(QXlsx::Document& doc, int row, const QString& fallback) const
{
    QString material = doc.read(row, 16).toString().trimmed();
    if (material.isEmpty()) material = fallback.trimmed();
    if (!materialType(material))
        return QStringLiteral("路面材质缺失或不受支持：%1（支持沥青、水泥）").arg(material.isEmpty() ? QStringLiteral("空") : material);
    const QString type = doc.read(row, 3).toString().trimmed();
    QStringList supported;
    supported << QStringLiteral("车辙") << QStringLiteral("横向裂缝") << QStringLiteral("纵向裂缝")
        << QStringLiteral("修补") << QStringLiteral("条状修补") << QStringLiteral("块状修补");
    if (materialType(material) == 1)
        supported << QStringLiteral("龟裂") << QStringLiteral("块状裂缝") << QStringLiteral("坑槽")
            << QStringLiteral("松散") << QStringLiteral("沉陷") << QStringLiteral("泛油") << QStringLiteral("唧浆") << QStringLiteral("波浪拥包");
    else
        supported << QStringLiteral("破碎板") << QStringLiteral("板角断裂") << QStringLiteral("错台")
            << QStringLiteral("拱起") << QStringLiteral("边角剥落") << QStringLiteral("接缝料损坏")
            << QStringLiteral("坑洞") << QStringLiteral("唧泥") << QStringLiteral("露骨") << QStringLiteral("裂缝");
    return supported.contains(type) ? QString() : QStringLiteral("%1路面不支持病害“%2”").arg(material).arg(type);
}

bool hnDxfInfoPreprocess::inspectReport(const QString& path, hnDxfReportInfo& info)
{
    info = hnDxfReportInfo();
    info.path = path;
    const QFileInfo file(path);
    if (!file.isFile() || !file.isReadable() || file.suffix().compare("xlsx", Qt::CaseInsensitive) != 0)
    {
        info.error = QStringLiteral("请选择可读取的 .xlsx 报表");
        return false;
    }
    QXlsx::Document doc(path);
    if (!doc.load() || !doc.selectSheet(QStringLiteral("工程信息")))
    {
        info.error = QStringLiteral("无法读取文件或缺少“工程信息”工作表");
        return false;
    }
    QMap<QString, QVariant> fields;
    for (int row = 2; row <= 40; ++row)
        fields.insert(doc.read(row, 1).toString().trimmed(), doc.read(row, 2));
    info.standard = fields.value(QStringLiteral("道路规范")).toString();
    info.mode = fields.value(QStringLiteral("绘制模式")).toString();
    info.surface = fields.value(QStringLiteral("路面材质")).toString();
    bool widthOk = false;
    info.width = fields.value(QStringLiteral("路面宽度（m）")).toDouble(&widthOk);
    double first = 0, last = 0;
    QStringList errors;
    if (!parseMileage(fields.value(QStringLiteral("起点桩号")).toString(), first)
        || !parseMileage(fields.value(QStringLiteral("终点桩号")).toString(), last) || first == last)
        errors << QStringLiteral("起止桩号无效");
    info.begin = qMin(first, last);
    info.end = qMax(first, last);
    if (!widthOk || !std::isfinite(info.width) || info.width <= 0) errors << QStringLiteral("车道宽度无效");
    if (!info.standard.contains(QStringLiteral("H20-2018"))) errors << QStringLiteral("当前展布图仅支持等级公路 JTG H20-2018");
    info.smallFrame = info.mode == QStringLiteral("自动化模式");
    if (!info.smallFrame && info.mode != QStringLiteral("人工模式") && info.mode != QStringLiteral("设计模式"))
        errors << QStringLiteral("绘制模式不受支持");
    if (!doc.selectSheet(QStringLiteral("病害列表")))
        errors << QStringLiteral("缺少“病害列表”工作表");
    else
    {
        const QStringList headers = QStringList() << QStringLiteral("桩号") << QStringLiteral("车道")
            << QStringLiteral("病害类型") << QStringLiteral("病害程度") << QStringLiteral("病害框长度")
            << QStringLiteral("病害框宽度") << QStringLiteral("距右侧") << QStringLiteral("病害面积")
            << QStringLiteral("病害计算长度") << QStringLiteral("病害计算宽度");
        for (int col = 1; col <= headers.size(); ++col)
        {
            if (!doc.read(2, col).toString().contains(headers[col - 1]))
            {
                errors << QStringLiteral("第 %1 列字段不匹配：%2").arg(col).arg(headers[col - 1]);
            }
        }
        if (doc.read(2, 16).toString() != QStringLiteral("路面材质")) errors << QStringLiteral("缺少路面材质字段");
        for (int row = 3; row <= doc.dimension().lastRow(); ++row)
        {
            if (!doc.read(row, 1).isValid()) continue;
            const QString error = materialError(doc, row, info.surface);
            if (!error.isEmpty())
                errors << QStringLiteral("第 %1 行，桩号 %2：%3").arg(row).arg(doc.read(row, 1).toString()).arg(error);
            else
            {
                QString material = doc.read(row, 16).toString().trimmed();
                if (material.isEmpty()) material = info.surface.trimmed();
                if (!info.materials.contains(material)) info.materials << material;
            }
        }
        if (info.materials.isEmpty() && materialType(info.surface)) info.materials << info.surface.trimmed();
        if (info.materials.removeAll(QStringLiteral("沥青"))) info.materials.prepend(QStringLiteral("沥青"));
    }
    info.error = errors.join(QStringLiteral("；"));
    return info.valid();
}

bool hnDxfInfoPreprocess::readDiseases(const QStringList& files, const QVector<double>& reportWidths, double width, bool smallFrame,
    std::vector<Disease_C>& diseases)
{
    for (int lane = 0; lane < files.size(); ++lane)
    {
        emit stageChanged(QStringLiteral("正在读取车道 %1 / %2 的病害").arg(lane + 1).arg(files.size()));
        QXlsx::Document doc(files[lane]);
        if (!doc.load() || !doc.selectSheet(QStringLiteral("工程信息")))
        {
            m_error = QStringLiteral("病害读取失败：%1").arg(files[lane]);
            return false;
        }
        QString fallback;
        for (int row = 2; row <= 40; ++row)
            if (doc.read(row, 1).toString().trimmed() == QStringLiteral("路面材质")) fallback = doc.read(row, 2).toString();
        if (!doc.selectSheet(QStringLiteral("病害列表")))
        {
            m_error = QStringLiteral("缺少病害列表：%1").arg(files[lane]);
            return false;
        }
        for (int row = 3; row <= doc.dimension().lastRow(); ++row)
        {
            if (!doc.read(row, 1).isValid()) continue;
            Disease_C disease = {};
            double mileage = 0;
            bool ok = parseMileage(doc.read(row, 1).toString(), mileage) && mileage < 2147483647.0;
            disease.beginTrueMile = static_cast<int>(mileage);
            disease.roadNum = lane + 1;
            const QByteArray type = doc.read(row, 3).toString().trimmed().toLocal8Bit();
            const QByteArray degree = doc.read(row, 4).toString().trimmed().toLocal8Bit();
            if (type.isEmpty() || type.size() >= sizeof(disease.diseaseType) || degree.size() >= sizeof(disease.diseaseDegree)) ok = false;
            qstrncpy(disease.diseaseType, type.constData(), sizeof(disease.diseaseType));
            qstrncpy(disease.diseaseDegree, degree.constData(), sizeof(disease.diseaseDegree));
            double numbers[7];
            for (int col = 5; col <= 10; ++col)
            {
                bool numeric = false;
                numbers[col - 5] = doc.read(row, col).toDouble(&numeric);
                if (!numeric || !std::isfinite(numbers[col - 5])) ok = false;
            }
            disease.rectHeight = numbers[0];
            disease.rectWidth = numbers[1];
            // G 列是显示右侧距离，转换到统一的内部左侧坐标。
            disease.distToCenter = width - numbers[2];
            disease.diseaseArea = numbers[3];
            disease.calcHeight = numbers[4];
            disease.calcWidth = numbers[5];
            if (disease.rectHeight <= 0 || disease.rectWidth <= 0 || numbers[2] < 0 || numbers[2] > reportWidths[lane] || disease.diseaseArea < 0) ok = false;
            if (smallFrame)
            {
                const bool transverse = doc.read(row, 3).toString() == QStringLiteral("横向裂缝");
                // 保留小框横向裂缝适配以及已有长宽修复。
                disease.calcHeight = transverse ? disease.rectWidth : disease.rectHeight;
                disease.calcWidth = transverse ? disease.rectHeight : disease.rectWidth;
            }
            else if (disease.calcHeight < 0 || disease.calcWidth < 0) ok = false;
            const QString materialProblem = materialError(doc, row, fallback);
            if (!materialProblem.isEmpty())
            {
                m_error = QStringLiteral("%1 第 %2 行，桩号 %3：%4").arg(QFileInfo(files[lane]).fileName()).arg(row).arg(doc.read(row, 1).toString()).arg(materialProblem);
                return false;
            }
            QString material = doc.read(row, 16).toString().trimmed();
            if (material.isEmpty()) material = fallback;
            disease.nRoadType = materialType(material);
            if (!ok)
            {
                m_error = QStringLiteral("%1 第 %2 行：病害数值无效").arg(QFileInfo(files[lane]).fileName()).arg(row);
                return false;
            }
            diseases.push_back(disease);
        }
    }
    return true;
}

int hnDxfInfoPreprocess::preprocess(bool provincial, const QStringList& files, double begin, double end,
    const QString& output, double width, int direction)
{
    m_error.clear();
    m_writtenFiles = 0;
    m_materialCounts.clear();
    m_materialDirectories.clear();
    if (files.isEmpty() || !std::isfinite(begin) || !std::isfinite(end) || begin >= end
        || !std::isfinite(width) || width <= 0 || end / 1000 > 999999)
    {
        m_error = QStringLiteral("车道、桩号范围或宽度无效");
        return -1;
    }
    hnDxfReportInfo first;
    QVector<double> reportWidths;
    for (int i = 0; i < files.size(); ++i)
    {
        emit stageChanged(QStringLiteral("正在校验报表 %1 / %2").arg(i + 1).arg(files.size()));
        hnDxfReportInfo info;
        if (!inspectReport(files[i], info))
        {
            m_error = files[i] + QStringLiteral("：") + info.error;
            return -2;
        }
        if (i == 0) first = info;
        if (info.standard != first.standard || info.mode != first.mode
            || begin < info.begin || end > info.end)
        {
            m_error = QStringLiteral("报表的标准、模式或输出范围不一致：%1").arg(files[i]);
            return -3;
        }
        reportWidths.append(info.width);
    }
    std::vector<Disease_C> diseases;
    if (!readDiseases(files, reportWidths, width, first.smallFrame, diseases)) return -4;
    GridDisease_C grid = {};
    grid.dBegMileage = begin; grid.dEndMileage = end; grid.dRoadWidth = width; grid.nRoadTotalNum = files.size();
    qstrncpy(grid.strName, "DXF", sizeof(grid.strName));
    qstrncpy(grid.strBegMile, QString::number(begin, 'f', 3).toLocal8Bit().constData(), sizeof(grid.strBegMile));
    qstrncpy(grid.strEndMile, QString::number(end, 'f', 3).toLocal8Bit().constData(), sizeof(grid.strEndMile));
    hnGridDiseaseInfo nativeGrid;
    nativeGrid.strName = grid.strName; nativeGrid.strBegMile = grid.strBegMile; nativeGrid.strEndMile = grid.strEndMile;
    nativeGrid.dBegMileage = begin; nativeGrid.dEndMileage = end; nativeGrid.dRoadWidth = width; nativeGrid.nRoadTotalNum = files.size();
    // 各材质独立出图和初始化图例，车道数与桩号基准保持一致。
    for (int surface = 1; surface <= 2; ++surface)
    {
        const QString material = surface == 1 ? QStringLiteral("沥青") : QStringLiteral("水泥");
        std::vector<Disease_C> selected;
        for (const Disease_C& disease : diseases)
        {
            const bool transverse = QString::fromLocal8Bit(disease.diseaseType) == QStringLiteral("横向裂缝");
            const double length = provincial ? disease.rectHeight : transverse ? disease.calcWidth : disease.calcHeight;
            if (disease.nRoadType == surface && disease.beginTrueMile < end && disease.beginTrueMile + length >= begin)
                selected.push_back(disease);
        }
        if (selected.empty()) continue;
        const QString path = QDir(output).filePath(material + QDir::separator()
            + (direction > 0 ? QStringLiteral("上行") : QStringLiteral("下行")));
        m_materialCounts.insert(material, 0);
        m_materialDirectories.insert(material, path);
        QTemporaryFile probe(QDir(path).filePath(".dxf-write-XXXXXX"));
        if (!QDir().mkpath(path) || !probe.open())
        {
            m_error = QStringLiteral("%1：无法创建或写入输出目录：%2").arg(material).arg(path);
            return -5;
        }
        probe.close();
        emit stageChanged(QStringLiteral("正在导出%1路面病害，请稍候").arg(material));
        bool success = false;
        int written = 0;
        try
        {
            if (provincial)
            {
                hnOutputRoadDiseaseXRProvinceRoad writer(500);
                success = writer.outDisease(path.toLocal8Bit().constData(), selected, nativeGrid, direction, surface, NULL, &written, true);
            }
            else
            {
                hnOutputRoadDiseaseXR writer(500);
                success = writer.outDisease(path.toLocal8Bit().constData(), selected, nativeGrid, direction, surface, NULL, &written, true);
            }
        }
        catch (...)
        {
            m_error = QStringLiteral("%1：DXF 计算或写入发生异常").arg(material);
        }
        m_writtenFiles += written;
        m_materialCounts[material] = written;
        if (!success)
        {
            if (m_error.isEmpty()) m_error = QStringLiteral("%1：DXF 计算或实际写入失败；已成功 %2 个文件。请检查文件权限、占用及磁盘空间。目录：%3").arg(material).arg(written).arg(path);
            return -6;
        }
    }
    return 0;
}
