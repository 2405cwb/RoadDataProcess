#include "hnLedgerTable.h"
#include "xlsxdocument.h"
#include "xlsxcellrange.h"
#include "xlsxcell.h"
#include <QFileInfo>
#include <QRegularExpression>
#include <QMap>
#include <QtMath>
#include <algorithm>

bool hnLedgerTable::parseMileage(const QString& text, double& value) const
{
    // 模板中纯数字的单位固定为米，避免把 2.35 静默解释为公里。
    QString qstrValue = text.trimmed().toUpper();
    QRegularExpression expression(QStringLiteral("^K([0-9]+)\\+([0-9]{1,3}(?:\\.[0-9]+)?)$"));
    QRegularExpressionMatch match = expression.match(qstrValue);
    if (match.hasMatch())
    {
        value = match.captured(1).toDouble() * 1000.0 + match.captured(2).toDouble();
        return qIsFinite(value);
    }
    QRegularExpression numeric(QStringLiteral("^[0-9]+(?:\\.[0-9]+)?$"));
    bool ok = false;
    value = qstrValue.toDouble(&ok);
    return ok && numeric.match(qstrValue).hasMatch() && qIsFinite(value);
}

bool hnLedgerTable::validateIntervals(const QVector<hnLedgerRow>& rows, QStringList& errors) const
{
    // 分组排序只用于发现重叠，不改变台账顺序，也不补齐台账间隙。
    QMap<QString, QVector<hnLedgerRow>> groups;
    for (const hnLedgerRow& row : rows)
    {
        groups[row.roadCode + QStringLiteral("/") + QString::number(row.direction)].append(row);
    }
    for (auto group = groups.begin(); group != groups.end(); group++)
    {
        QVector<hnLedgerRow>& values = group.value();
        struct Less
        {
            bool operator()(const hnLedgerRow& a, const hnLedgerRow& b) const
            {
                return qMin(a.start, a.end) < qMin(b.start, b.end);
            }
        };
        std::sort(values.begin(), values.end(), Less());
        double coveredEnd = -1.0;
        int coveredRow = 0;
        for (const hnLedgerRow& row : values)
        {
            if (qMin(row.start, row.end) < coveredEnd - 0.000001)
            {
                errors << QStringLiteral("第 %1 行：与第 %2 行的道路编号、上下行及区间重叠。").arg(row.sourceRow).arg(coveredRow);
            }
            if (qMax(row.start, row.end) > coveredEnd)
            {
                coveredEnd = qMax(row.start, row.end);
                coveredRow = row.sourceRow;
            }
        }
    }
    return errors.isEmpty();
}

bool hnLedgerTable::read(const QString& path, QVector<hnLedgerRow>& rows, QStringList& errors) const
{
    rows.clear();
    errors.clear();
    if (!QFileInfo(path).isFile() || QFileInfo(path).suffix().compare(QStringLiteral("xlsx"), Qt::CaseInsensitive) != 0)
    {
        errors << QStringLiteral("请选择存在的 .xlsx 台账文件。");
        return false;
    }
    QXlsx::Document book(path);
    if (!book.selectSheet(QStringLiteral("台账")))
    {
        errors << QStringLiteral("缺少“台账”工作表，请使用标准模板，或将数据工作表重命名为“台账”。");
        return false;
    }
    QStringList required = QStringList() << QStringLiteral("道路编号") << QStringLiteral("上下行")
        << QStringLiteral("起点桩号") << QStringLiteral("终点桩号") << QStringLiteral("路面材质") << QStringLiteral("道路等级");
    QMap<QString, int> columns;
    QXlsx::CellRange range = book.dimension();
    if (range.lastRow() > 100001 || range.lastColumn() > 256)
    {
        errors << QStringLiteral("台账范围过大，请删除多余格式行列；最多支持 100000 条记录和 256 列。");
        return false;
    }
    for (int col = 1; col <= range.lastColumn(); col++)
    {
        QString qstrName = book.read(1, col).toString().trimmed();
        if (qstrName.isEmpty()) continue;
        if (columns.contains(qstrName)) errors << QStringLiteral("第 1 行：列名“%1”重复。").arg(qstrName);
        columns[qstrName] = col;
    }
    for (const QString& name : required)
    {
        if (!columns.contains(name)) errors << QStringLiteral("缺少必填列：%1。").arg(name);
    }
    if (!errors.isEmpty()) return false;
    QStringList fields = required;
    fields << QStringLiteral("路面宽度") << QStringLiteral("单元类型") << QStringLiteral("备注");
    for (int rowIndex = 2; rowIndex <= range.lastRow(); rowIndex++)
    {
        QStringList values;
        bool hasValue = false;
        bool hasFormula = false;
        for (const QString& field : fields)
        {
            QString value;
            if (columns.contains(field))
            {
                int col = columns.value(field);
                value = book.read(rowIndex, col).toString().trimmed();
                QXlsx::Cell* cell = book.cellAt(rowIndex, col);
                if (cell && cell->hasFormula()) hasFormula = true;
            }
            values << value;
            hasValue = hasValue || !value.isEmpty();
        }
        if (!hasValue && !hasFormula) continue;
        int previousErrors = errors.size();
        QString prefix = QStringLiteral("第 %1 行：").arg(rowIndex);
        if (hasFormula) errors << prefix + QStringLiteral("台账字段含公式，请粘贴为数值后导入，避免使用过期公式缓存。");
        for (int field = 0; field < required.size(); field++)
        {
            if (values[field].isEmpty()) errors << prefix + required[field] + QStringLiteral("不能为空。");
        }
        hnLedgerRow row;
        row.sourceRow = rowIndex;
        row.roadCode = values[0].toUpper();
        if (values[1] == QStringLiteral("上行")) row.direction = 1;
        else if (values[1] == QStringLiteral("下行")) row.direction = -1;
        else errors << prefix + QStringLiteral("上下行只能填写“上行”或“下行”。");
        if (!parseMileage(values[2], row.start) || !parseMileage(values[3], row.end) || qAbs(row.start - row.end) < 0.000001)
            errors << prefix + QStringLiteral("起终点须为不同的有效桩号，例如 K0+000、K2+350，或以米为单位的数字。");
        QStringList surfaces = QStringList() << QStringLiteral("沥青") << QStringLiteral("水泥") << QStringLiteral("砂石");
        row.surface = surfaces.indexOf(values[4]);
        if (row.surface < 0) errors << prefix + QStringLiteral("路面材质只能填写沥青、水泥或砂石。");
        row.grade = values[5];
        row.displayWidth = values[6];
        if (!row.displayWidth.isEmpty())
        {
            bool ok = false;
            double width = row.displayWidth.toDouble(&ok);
            if (!ok || !qIsFinite(width) || width <= 0.0) errors << prefix + QStringLiteral("路面宽度须为空或大于 0 的米数，仅用于展示。");
        }
        row.unit = values[7];
        row.remark = values[8];
        if (errors.size() == previousErrors) rows.append(row);
    }
    if (rows.isEmpty() && errors.isEmpty()) errors << QStringLiteral("台账没有有效数据行。");
    validateIntervals(rows, errors);
    return errors.isEmpty();
}

bool hnLedgerTable::writeTemplate(const QString& path) const
{
    QXlsx::Document book;
    book.addSheet(QStringLiteral("台账"));
    QStringList names = QStringList() << QStringLiteral("道路编号") << QStringLiteral("上下行")
        << QStringLiteral("起点桩号") << QStringLiteral("终点桩号") << QStringLiteral("路面材质")
        << QStringLiteral("道路等级") << QStringLiteral("路面宽度") << QStringLiteral("单元类型") << QStringLiteral("备注");
    for (int col = 0; col < names.size(); col++) book.write(1, col + 1, names[col]);
    book.setColumnWidth(1, 9, 20);
    book.addSheet(QStringLiteral("填写说明"));
    QStringList help = QStringList()
        << QStringLiteral("请在“台账”工作表填写数据，第 1 行为表头；列顺序可调整。")
        << QStringLiteral("前六列为必填；道路编号应设为文本，保持前导零。上下行填写上行或下行。")
        << QStringLiteral("桩号支持 K0+000 和纯数字；纯数字单位为米。下行允许起点大于终点。")
        << QStringLiteral("材质填写沥青、水泥或砂石；道路等级须与对应标准的计算参数名称一致。")
        << QStringLiteral("一行对应一个统计段；允许区间间隙，不允许同一道路、方向的区间重叠。")
        << QStringLiteral("每行须被唯一对应工程完整覆盖，不进行多工程拼接。")
        << QStringLiteral("路面宽度单位为米，仅为展示备注，不改变计算宽度。")
        << QStringLiteral("桥梁、隧道、路口等填写在单元类型；需要分段时请拆为独立行。")
        << QStringLiteral("字段中不接受公式；请复制并粘贴为数值。导入后修改文件须点击重新读取。");
    for (int row = 0; row < help.size(); row++) book.write(row + 1, 1, help[row]);
    book.setColumnWidth(1, 1, 110);
    book.selectSheet(QStringLiteral("台账"));
    return book.saveAs(path);
}
