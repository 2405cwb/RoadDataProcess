#include "hnDiseaseSeamRepair.h"
#include "../hnCommon/hnDiseaseFrameMile.h"
#include "hnResultDbOperations.h"
#include "sqlite3.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUuid>
#include <QtEndian>
#include <QtGlobal>
#include <algorithm>
#include <cmath>

namespace
{
    const int kPointBytes = 24; // Windows 成果库：x、y、DMI、对齐填充、double 采集时间。
    const int kRectBytes = kPointBytes * 4;
    enum Measure { Length, Width, CalcLength, CalcWidth, Area, Begin, End, Center, MeasureCount };

    struct Database
    {
        sqlite3* handle = nullptr;
        ~Database() { if (handle) sqlite3_close(handle); }
        bool open(const QString& path, int flags)
        {
            if (sqlite3_open_v2(path.toUtf8().constData(), &handle, flags, nullptr) != SQLITE_OK) return false;
            sqlite3_busy_timeout(handle, 1000);
            return true;
        }
        bool run(const char* sql) { return sqlite3_exec(handle, sql, nullptr, nullptr, nullptr) == SQLITE_OK; }
        QString error() const { return handle ? QString::fromUtf8(sqlite3_errmsg(handle)) : QString(); }
    };

    struct Statement
    {
        sqlite3_stmt* handle = nullptr;
        ~Statement() { sqlite3_finalize(handle); }
        bool prepare(Database& db, const QByteArray& sql)
        {
            return sqlite3_prepare_v2(db.handle, sql.constData(), -1, &handle, nullptr) == SQLITE_OK;
        }
        int next() { return sqlite3_step(handle); }
    };

    struct Slice
    {
        double dmi = 0;
        int left = 0;
        int right = 0;
        int top = 0;
        int bottom = 0;
    };

    struct Bounds
    {
        double begin = 0;
        double end = 0;
    };

    bool safeTable(const QString& name)
    {
        const QRegularExpression allowed(QStringLiteral("^Dis[A-Za-z0-9_]+$"));
        return allowed.match(name).hasMatch();
    }

    QString nameColumn(sqlite3_stmt* row, int col)
    {
        const auto bytes = reinterpret_cast<const char*>(sqlite3_column_text(row, col));
        const int size = sqlite3_column_bytes(row, col);
        const QString utf8 = QString::fromUtf8(bytes, size);
        return utf8.contains(QChar::ReplacementCharacter) ? QString::fromLocal8Bit(bytes, size) : utf8;
    }

    double roundTo(double value, double factor)
    {
        return std::round(value * factor) / factor;
    }

    bool near(double left, double right, double epsilon)
    {
        return std::isfinite(left) && std::isfinite(right) && std::abs(left - right) <= epsilon;
    }

    bool getSeamBounds(const hnDiseaseSeamRepair::Calibration& cal, const QByteArray& geometry, int count,
        Bounds& legacy, Bounds& correct, double& width, int& widthPixels)
    {
        // 单帧必须有独立方向证据，跨帧还需核对两侧接缝。
        if (count < 1 || (count == 1 && !cal.repairSingleFrame) || geometry.size() % kRectBytes != 0 || geometry.size() / kRectBytes != count) return false;
        QVector<Slice> slices;
        slices.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            const auto data = reinterpret_cast<const uchar*>(geometry.constData()) + i * kRectBytes;
            const int x0 = qFromLittleEndian<qint32>(data);
            const int y0 = qFromLittleEndian<qint32>(data + 4);
            const int dmi = qFromLittleEndian<qint32>(data + 8);
            int left = x0, right = x0, top = y0, bottom = y0;
            for (int j = 0; j < 4; ++j)
            {
                const auto point = data + j * kPointBytes;
                const int x = qFromLittleEndian<qint32>(point);
                const int y = qFromLittleEndian<qint32>(point + 4);
                if (qFromLittleEndian<qint32>(point + 8) != dmi || x < 0 || x >= cal.widthPixels ||
                    y < 0 || y >= cal.heightPixels || dmi < 0) return false;
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
            if (right <= left || bottom <= top) return false;
            // 每个分片必须确实是矩形，排除错纵、错帧和不完整的几何。
            int corners = 0;
            for (int j = 0; j < 4; ++j)
            {
                const auto point = data + j * kPointBytes;
                const int x = qFromLittleEndian<qint32>(point);
                const int y = qFromLittleEndian<qint32>(point + 4);
                if ((x != left && x != right) || (y != top && y != bottom)) return false;
                corners |= 1 << ((x == right ? 2 : 0) + (y == bottom ? 1 : 0));
            }
            if (corners != 15) return false;
            Slice slice;
            // 旧顶点只存整米，先还原真实帧起点，再验证连续性。
            slice.dmi = hnCommon::hnDiseaseFrameMile().restore(dmi, cal.frameMeters); slice.left = left; slice.right = right; slice.top = top; slice.bottom = bottom;
            slices.append(slice);
        }
        std::sort(slices.begin(), slices.end(), [](const Slice& a, const Slice& b) { return a.dmi < b.dmi; });
        for (int i = 1; i < slices.size(); ++i)
        {
            const Slice& a = slices.at(i - 1);
            const Slice& b = slices.at(i);
            // 镜像后存回原图坐标，所以接缝必须是前帧底边接后帧顶边。
            if (!near(b.dmi - a.dmi, cal.frameMeters, 0.001) ||
                a.bottom != cal.heightPixels - 1 || b.top != 0 || a.left != b.left || a.right != b.right) return false;
        }
        const Slice& a = slices.first();
        const Slice& b = slices.last();
        const double pixel = cal.frameMeters / cal.heightPixels;
        const double oldStart = a.dmi + (cal.heightPixels - a.top) * pixel;
        const double oldEnd = b.dmi + (cal.heightPixels - b.bottom) * pixel;
        legacy.begin = qMin(oldStart, oldEnd);
        legacy.end = qMax(oldStart, oldEnd);
        correct.begin = a.dmi + (a.top + 1) * pixel;
        correct.end = b.dmi + (b.bottom + 1) * pixel;
        widthPixels = a.right - a.left;
        width = roundTo(widthPixels * cal.metersPerPixelX, 100.0);
        return correct.end > correct.begin;
    }

    bool validCalibration(const hnDiseaseSeamRepair::Calibration& cal)
    {
        return cal.widthPixels > 0 && cal.heightPixels > 0 && std::isfinite(cal.frameMeters) && cal.frameMeters > 0.0 &&
            std::isfinite(cal.metersPerPixelX) && cal.metersPerPixelX > 0.0 &&
            std::isfinite(cal.metersPerPixelY) && cal.metersPerPixelY > 0.0;
    }

    bool calculate(const hnDiseaseSeamRepair::Rule& rule, double* value)
    {
        const double length = value[Length];
        const double width = value[Width];
        double calcLength = length, calcWidth = width;
        switch (rule.formula)
        {
        case 0:
            if (rule.minimumArea != 0.0 && length * width < rule.minimumArea) calcLength = calcWidth = 0.0;
            break;
        case 1:
            calcLength = std::sqrt(length * length + width * width);
            calcWidth = rule.effectWidth;
            if (rule.minimumLength != 0.0 && calcLength < rule.minimumLength) calcLength = calcWidth = 0.0;
            break;
        case 2:
            calcLength = rule.effectWidth;
            calcWidth = 1.0;
            break;
        case 3:
            calcLength = qMax(length, width);
            calcWidth = rule.effectWidth;
            break;
        case 4:
            calcWidth = rule.effectWidth;
            break;
        default:
            // 板块及自定义公式缺少历史参数，不猜测。
            return false;
        }
        value[CalcLength] = roundTo(calcLength, 100.0);
        value[CalcWidth] = roundTo(calcWidth, 100.0);
        value[Area] = roundTo(calcLength * calcWidth, 10000.0);
        return std::isfinite(value[Area]) && value[Area] >= 0.0;
    }
}

hnDiseaseSeamRepair::Plan hnDiseaseSeamRepair::inspect(const QString& path, const Calibration& cal, const RuleLookup& ruleFor) const
{
    Plan plan;
    plan.path = path;
    if (!validCalibration(cal))
    {
        plan.error = QStringLiteral("缺少工程图像比例。");
        return plan;
    }
    Database db;
    if (!db.open(path, SQLITE_OPEN_READONLY))
    {
        plan.error = db.error();
        return plan;
    }
    Statement tables;
    // 完成记录只用于审计；复查当前病害，避免遗漏从旧版本新增或导入的数据。
    if (!tables.prepare(db, "SELECT name FROM sqlite_master WHERE type='table' AND name LIKE 'Dis%'"))
    {
        plan.error = db.error();
        return plan;
    }
    QStringList names;
    int status = SQLITE_OK;
    while ((status = tables.next()) == SQLITE_ROW)
    {
        const QString name = nameColumn(tables.handle, 0);
        if (safeTable(name)) names.append(name);
    }
    if (status != SQLITE_DONE)
    {
        plan.error = db.error();
        return plan;
    }
    for (const QString& table : names)
    {
        Statement query;
        // 原始方向明确时兼查单帧；其他工程只查跨帧及已知的城镇水泥线裂。
        QByteArray qbaFrameFilter("RectCnt>=2");
        if (cal.repairSingleFrame)
        {
            qbaFrameFilter = "RectCnt>=1";
        }
        else if (table == QStringLiteral("DisXLL"))
        {
            qbaFrameFilter = "(RectCnt>=2 OR (RectCnt=1 AND RSurfaceType=1 AND Level=0 AND ReaWidth=0 AND Area=0))";
        }
        const QByteArray sql = "SELECT ID,VecRect,RectCnt,Length,Width,RealLen,ReaWidth,Area,DmiDown,DmiUp,Mileage,"
            "PixelLen,PixelWid,RoadStandard,RSurfaceType,Level FROM \"" + table.toLatin1() +
            "\" WHERE DrawType=0 AND " + qbaFrameFilter + " AND COALESCE(CAST(AddFile4 AS TEXT),'') IN ('','0')";
        if (!query.prepare(db, sql))
        {
            plan.error = db.error();
            return plan;
        }
        while ((status = query.next()) == SQLITE_ROW)
        {
            sqlite3_stmt* row = query.handle;
            Record change;
            change.id = sqlite3_column_int64(row, 0);
            const QByteArray geometry = QByteArray::fromRawData(
                static_cast<const char*>(sqlite3_column_blob(row, 1)), sqlite3_column_bytes(row, 1));
            const int count = sqlite3_column_int(row, 2);
            if (geometry.size() % kRectBytes != 0 || geometry.size() / kRectBytes != count)
            {
                plan.review << QStringLiteral("%1 #%2：跨帧框坐标不完整。").arg(table).arg(change.id);
                continue;
            }
            for (int i = 0; i < MeasureCount; i++)
            {
                change.previous[i] = sqlite3_column_double(row, i + 3);
            }
            change.previousPixelLength = sqlite3_column_int(row, 11);
            const QString qstrStandard = nameColumn(row, 13);
            int nMaterial = sqlite3_column_int(row, 14);
            int nLevel = sqlite3_column_int(row, 15);
            int nWidthRepair = -1;
            // 只认旧版的明确特征：二维标注几何存在，对角线已算出，但派生宽度和面积都为零。
            if (table == QStringLiteral("DisXLL") && qstrStandard == QStringLiteral("城镇道路") &&
                nMaterial == 1 && nLevel == 0 && count > 0 && change.previous[CalcWidth] == 0.0 &&
                change.previous[Area] == 0.0 && change.previous[Length] > 0.0 && change.previous[Width] > 0.0)
            {
                const Rule stRule = ruleFor(qstrStandard, table, nMaterial, nLevel);
                double dMeasuredLen = std::hypot(change.previous[Length], change.previous[Width]);
                if (stRule.formula == 1 && near(stRule.effectWidth, 0.20, 0.00001) &&
                    dMeasuredLen >= stRule.minimumLength && dMeasuredLen >= 1.0 &&
                    near(change.previous[CalcLength], dMeasuredLen, 0.0051))
                {
                    // 与新标注算法一样，用未舍入的对角线计算面积；原坐标、桩号和有效长度不变。
                    for (int i = 0; i < MeasureCount; i++)
                    {
                        change.corrected[i] = change.previous[i];
                    }
                    change.table = table;
                    change.geometry = QByteArray(geometry.constData(), geometry.size());
                    change.corrected[CalcWidth] = roundTo(stRule.effectWidth, 100.0);
                    change.corrected[Area] = roundTo(dMeasuredLen * stRule.effectWidth, 10000.0);
                    change.correctedPixelLength = change.previousPixelLength;
                    nWidthRepair = plan.changes.size();
                    plan.changes.append(change);
                }
                else if (stRule.formula == 1 && near(stRule.effectWidth, 0.20, 0.00001) && change.previous[CalcLength] >= 1.0)
                {
                    plan.review << QStringLiteral("%1 #%2：线裂计量与原框不吻合。").arg(table).arg(change.id);
                }
            }
            // 若同一条还存在已证实的跨帧错误，在同一次事务里合并两种修复。
            Bounds legacy, correct;
            double width = 0.0;
            int widthPixels = 0;
            if (!getSeamBounds(cal, geometry, count, legacy, correct, width, widthPixels)) continue;
            const double oldLength = roundTo(legacy.end - legacy.begin, 100.0);
            const double newLength = roundTo(correct.end - correct.begin, 100.0);
            double tolerance = 2.0 * cal.frameMeters / cal.heightPixels + 1e-6;
            if (count == 1)
            {
                // 单帧只接受精确复现旧算法的记录，保护手工改桩。
                tolerance = 1e-7;
            }
            // 以范围而非长度判断是否需修复，避免漏掉单帧和等长偏移。
            if (newLength <= 0.0 ||
                (near(change.previous[Begin], correct.begin, 1e-7) && near(change.previous[End], correct.end, 1e-7)) ||
                !near(change.previous[Length], oldLength, 0.0051) ||
                !near(change.previous[Begin], legacy.begin, tolerance) ||
                !near(change.previous[End], legacy.end, tolerance) ||
                !near(change.previous[Center], (legacy.begin + legacy.end) * 0.5, tolerance) ||
                !near(change.previous[Width], width, 0.0051) ||
                sqlite3_column_int(row, 12) != widthPixels ||
                change.previousPixelLength != qRound(change.previous[Length] / cal.metersPerPixelY)) continue;

            const Rule rule = ruleFor(qstrStandard, table, nMaterial, nLevel);
            Rule stPreviousRule = rule;
            if (nWidthRepair >= 0)
            {
                stPreviousRule.effectWidth = 0.0;
            }
            double check[MeasureCount] = { oldLength, width };
            if (!calculate(stPreviousRule, check) ||
                !near(change.previous[CalcLength], check[CalcLength], 0.0051) ||
                !near(change.previous[CalcWidth], check[CalcWidth], 0.0051) ||
                !near(change.previous[Area], check[Area], 0.00011))
            {
                plan.review << QStringLiteral("%1 #%2：计量参数不一致。").arg(table).arg(change.id);
                continue;
            }
            change.table = table;
            change.geometry = QByteArray(geometry.constData(), geometry.size());
            change.corrected[Length] = newLength;
            change.corrected[Width] = width;
            change.corrected[Begin] = correct.begin;
            change.corrected[End] = correct.end;
            change.corrected[Center] = (correct.begin + correct.end) * 0.5;
            change.correctedPixelLength = qRound(newLength / cal.metersPerPixelY);
            if (!calculate(rule, change.corrected))
            {
                plan.review << QStringLiteral("%1 #%2：重算结果无效。").arg(table).arg(change.id);
                continue;
            }
            if (nWidthRepair >= 0)
            {
                plan.changes[nWidthRepair] = change;
            }
            else
            {
                plan.changes.append(change);
            }
        }
        if (status != SQLITE_DONE)
        {
            plan.error = db.error();
            return plan;
        }
    }
    return plan;
}

bool hnDiseaseSeamRepair::apply(const Plan& plan, QString& backup, QString& error, const Progress& progress) const
{
    backup.clear();
    error = plan.error;
    if (!error.isEmpty()) return false;
    if (plan.changes.isEmpty()) return true;

    Database db;
    if (!db.open(plan.path, SQLITE_OPEN_READWRITE) || !db.run("BEGIN IMMEDIATE"))
    {
        error = db.error();
        return false;
    }

    const QFileInfo info(plan.path);
    const QString backupPath = info.absoluteDir().filePath(info.fileName() + QStringLiteral(".before-seam-") +
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")) + QLatin1Char('-') +
        QUuid::createUuid().toString().mid(1, 8) + QStringLiteral(".bak"));
    hnResultDbOperations operations;
    if (!operations.snapshot(plan.path, backupPath, error))
    {
        db.run("ROLLBACK");
        return false;
    }
    backup = backupPath;

    int completed = 0;
    const auto update = [&]() -> bool
    {
        for (const Record& change : plan.changes)
        {
            if (!safeTable(change.table))
            {
                error = QStringLiteral("病害表名无效。");
                return false;
            }
            const QByteArray sql = "UPDATE \"" + change.table.toLatin1() +
                "\" SET Length=?,Width=?,RealLen=?,ReaWidth=?,Area=?,DmiDown=?,DmiUp=?,Mileage=?,PixelLen=?"
                " WHERE ID=? AND DrawType=0 AND COALESCE(CAST(AddFile4 AS TEXT),'') IN ('','0') AND VecRect=?"
                " AND Length IS ? AND Width IS ? AND RealLen IS ? AND ReaWidth IS ? AND Area IS ?"
                " AND DmiDown IS ? AND DmiUp IS ? AND Mileage IS ? AND PixelLen IS ?";
            Statement statement;
            if (!statement.prepare(db, sql)) return false;
            for (int i = 0; i < MeasureCount; ++i)
            {
                sqlite3_bind_double(statement.handle, 1 + i, change.corrected[i]);
                sqlite3_bind_double(statement.handle, 12 + i, change.previous[i]);
            }
            sqlite3_bind_int(statement.handle, 9, change.correctedPixelLength);
            sqlite3_bind_int64(statement.handle, 10, change.id);
            sqlite3_bind_blob(statement.handle, 11, change.geometry.constData(), change.geometry.size(), SQLITE_STATIC);
            sqlite3_bind_int(statement.handle, 20, change.previousPixelLength);
            if (statement.next() != SQLITE_DONE) return false;
            if (sqlite3_changes(db.handle) != 1)
            {
                error = QStringLiteral("病害记录已变化，未写入修复：%1 #%2。").arg(change.table).arg(change.id);
                return false;
            }
            ++completed;
            if (progress) progress(completed);
        }
        if (!db.run("CREATE TABLE IF NOT EXISTS HN_DISEASE_SEAM_REPAIR_V1 (Repaired INTEGER NOT NULL, Detail TEXT NOT NULL)") ||
            !db.run("DELETE FROM HN_DISEASE_SEAM_REPAIR_V1")) return false;
        Statement mark;
        if (!mark.prepare(db, "INSERT INTO HN_DISEASE_SEAM_REPAIR_V1 VALUES (?,?)")) return false;
        const QByteArray details = plan.review.join(QLatin1Char('\n')).toUtf8();
        sqlite3_bind_int(mark.handle, 1, completed);
        sqlite3_bind_text(mark.handle, 2, details.constData(), details.size(), SQLITE_STATIC);
        return mark.next() == SQLITE_DONE;
    };
    if (!update() || !db.run("COMMIT"))
    {
        if (error.isEmpty()) error = db.error();
        db.run("ROLLBACK");
        return false;
    }
    return true;
}
