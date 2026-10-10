#include "hnLedgerReportPlan.h"
#include "../hnApplication/hnDataManager.h"
#include <QtMath>
#include <cstring>
#include <algorithm>

bool hnLedgerReportPlan::read(const QString& path)
{
    m_sourcePath = path;
    m_projectRows.clear();
    m_rowStatus.clear();
    bool ok = hnLedgerTable().read(path, m_rows, m_readErrors);
    m_errors = m_readErrors;
    return ok;
}

bool hnLedgerReportPlan::validate(const std::vector<hnPro::hnProject*>& projects)
{
    // 每次导出重新读取工程基本信息，旧匹配结果不可跨工程状态复用。
    m_errors = m_readErrors;
    m_projectRows.clear();
    m_rowStatus.clear();
    if (m_rows.isEmpty() && m_errors.isEmpty()) m_errors << QStringLiteral("请先导入台账。");
    QMap<QString, QVector<hnPro::hnProject*>> matches;
    QMap<hnPro::hnProject*, hnCommon::hnProjectSetInfo> settings;
    for (hnPro::hnProject* project : projects)
    {
        hnCommon::hnProjectSetInfo info;
        if (!project || !project->getCurDB() || !project->getCurDB()->isOpen()
            || !project->getCurDB()->m_projectSetTable.readData(info))
        {
            m_errors << QStringLiteral("无法读取待导出工程的数据库信息，请重新打开工程。");
            continue;
        }
        settings[project] = info;
        QString key = QString::fromLocal8Bit(info.strNumber).trimmed().toUpper() + QStringLiteral("/") + QString::number(info.nLineType);
        matches[key].append(project);
    }
    for (const hnLedgerRow& row : m_rows)
    {
        QString prefix = QStringLiteral("第 %1 行（%2/%3，%4～%5 米）：").arg(row.sourceRow).arg(row.roadCode)
            .arg(row.direction == 1 ? QStringLiteral("上行") : QStringLiteral("下行"))
            .arg(row.start, 0, 'g', 12).arg(row.end, 0, 'g', 12);
        QVector<hnPro::hnProject*> candidates = matches.value(row.roadCode + QStringLiteral("/") + QString::number(row.direction));
        QStringList problems;
        if (candidates.size() != 1)
        {
            problems << QStringLiteral("匹配到 %1 个工程，必须按道路编号及上下行唯一匹配；不会拼接工程。").arg(candidates.size());
        }
        else
        {
            hnPro::hnProject* project = candidates.first();
            const hnCommon::hnProjectSetInfo& info = settings[project];
            double low = qMin(row.start, row.end);
            double high = qMax(row.start, row.end);
            if (low < qMin(info.dBegMile, info.dEndMile) - 0.000001 || high > qMax(info.dBegMile, info.dEndMile) + 0.000001)
                problems << QStringLiteral("超出工程覆盖范围 %1～%2 米。").arg(info.dBegMile, 0, 'g', 12).arg(info.dEndMile, 0, 'g', 12);
            if (project->getProjectType() != PROJECT_TYPE::PROJECT_23D_TYPE && project->getProjectType() != PROJECT_TYPE::PROJECT_2D_TYPE)
                problems << QStringLiteral("当前台账模式支持二维及二三维工程，独立三维工程尚未适配。");
            if (project->getBaseDrawType() == 2)
                problems << QStringLiteral("设计模式的病害换算尚未适配台账导出。");
            HnProjectEnums::StandardParmTypeEnum standard = project->getBaseStandard();
            if (standard != HnProjectEnums::DegreeRoad2018 && standard != HnProjectEnums::RuralRoadlowLevel && standard != HnProjectEnums::CityRoad)
                problems << QStringLiteral("当前评价标准不支持台账分段。");
            hnCommon::hnRoadTypeSetInfo parameters;
            if (!hnApp::hnDataManager::getDataManager()->getRoadTypeSetInfo(standard, row.grade,
                static_cast<hnCommon::ROAD_SURFACE_TYPE>(row.surface), project->getBaseDrawType(), parameters))
                problems << QStringLiteral("该标准、材质及道路等级没有对应计算参数，请检查道路等级名称。");
            // 使用成果库实际校桩记录；图像里程序列不包含工程终点，不能作为校桩覆盖边界。
            std::vector<hnCommon::hnMilePile> miles;
            const bool pilesLoaded = project->getCurDB()->m_milePileTable.readData(miles);
            std::sort(miles.begin(), miles.end(), [](const hnCommon::hnMilePile& left, const hnCommon::hnMilePile& right)
            {
                return left.dEnclMile < right.dEnclMile;
            });
            if (!pilesLoaded || miles.size() < 2) problems << QStringLiteral("校桩信息不足，无法确认完整覆盖。");
            else
            {
                double coveredLow = qMin(miles.front().dTrueMile, miles.back().dTrueMile);
                double coveredHigh = qMax(miles.front().dTrueMile, miles.back().dTrueMile);
                if (low < coveredLow - 0.000001 || high > coveredHigh + 0.000001)
                    problems << QStringLiteral("超出有效校桩覆盖范围 %1～%2 米。").arg(coveredLow, 0, 'g', 12).arg(coveredHigh, 0, 'g', 12);
                for (int i = 1; i < miles.size(); i++)
                {
                    if (!qIsFinite(miles[i - 1].dTrueMile) || !qIsFinite(miles[i - 1].dEnclMile)
                        || !qIsFinite(miles[i].dTrueMile) || !qIsFinite(miles[i].dEnclMile)
                        || (miles[i].dTrueMile - miles[i - 1].dTrueMile) * info.nLineType <= 0
                        || miles[i].dEnclMile <= miles[i - 1].dEnclMile)
                    {
                        problems << QStringLiteral("校桩存在重复、断链或非单调里程，无法唯一确定台账区间。");
                        break;
                    }
                }
                double begin = project->trueMileToEncl(low);
                double end = project->trueMileToEncl(high);
                if (!qIsFinite(begin) || !qIsFinite(end) || qAbs(begin - end) < 0.000001)
                    problems << QStringLiteral("起终点无法映射到有效采集里程。");
            }
            if (problems.isEmpty())
            {
                m_projectRows[project].append(row);
                m_rowStatus[row.sourceRow] = QStringLiteral("通过：%1").arg(project->getProjectName());
            }
        }
        if (!problems.isEmpty())
        {
            m_errors << prefix + problems.join(QStringLiteral("；"));
            m_rowStatus[row.sourceRow] = problems.join(QStringLiteral("；"));
        }
    }
    for (hnPro::hnProject* project : projects)
    {
        if (project && !m_projectRows.contains(project))
            m_errors << QStringLiteral("工程“%1”没有匹配通过的台账记录。").arg(project->getProjectName());
    }
    if (m_errors.isEmpty())
    {
        for (hnPro::hnProject* project : projects)
        {
            QVector<hnCommon::hnRoadDiseaseInfo> diseases;
            QString error;
            if (!readDiseases(project, diseases, error))
            {
                m_errors << QStringLiteral("工程“%1”：%2").arg(project->getProjectName(), error);
                continue;
            }
            for (const hnLedgerRow& row : m_projectRows.value(project))
            {
                int rejected = 0;
                filterDiseases(project, row, diseases, &rejected);
                m_rowStatus[row.sourceRow] += QStringLiteral("；材质/病害类型过滤 %1 条").arg(rejected);
            }
        }
    }
    return m_errors.isEmpty();
}

bool hnLedgerReportPlan::readDiseases(hnPro::hnProject* project, QVector<hnCommon::hnRoadDiseaseInfo>& diseases, QString& error) const
{
    // 独立只读查询，跳过原工程的材质打标过滤，不影响显示缓存。
    diseases.clear();
    hnCommon::hnProjectSetInfo info;
    if (!project || !project->getCurDB() || !project->getCurDB()->m_projectSetTable.readData(info))
    {
        error = QStringLiteral("读取工程数据库信息失败。");
        return false;
    }
    // 与普通病害服务保持相同的数据集宽度选择；数据库中的出表宽度只用于计算分母。
    info.dRoadWidth = project->getCurProSetInfo().dRoadWidth;
    try
    {
        if (project->getCurDB()->getDiseaseTable()->readRoadDiseaseData_Service(info, project->getCurrentMileVector(),
            diseases, QVector<hnCommon::hnMarkInfo>(), project->getRoadSpace(), false)) return true;
    }
    catch (const std::exception& exception)
    {
        error = QString::fromLocal8Bit(exception.what());
        return false;
    }
    error = QStringLiteral("读取台账报表病害数据失败。");
    return false;
}

QVector<hnCommon::hnRoadDiseaseInfo> hnLedgerReportPlan::filterDiseases(hnPro::hnProject* project,
    const hnLedgerRow& row, const QVector<hnCommon::hnRoadDiseaseInfo>& diseases, int* rejected) const
{
    if (rejected) *rejected = 0;
    hnMile mile;
    mile.roadStandard = project->getBaseStandard();
    mile.drawType = project->getBaseDrawType();
    mile.roadType = static_cast<hnCommon::ROAD_SURFACE_TYPE>(row.surface);
    QVector<hnCommon::hnDiseaseSetInfo> definitions = hnApp::hnDataManager::getDataManager()->getCurrentProjectRoadDiseases(mile);
    QVector<hnCommon::hnRoadDiseaseInfo> result;
    double a = project->trueMileToEncl(row.start);
    double b = project->trueMileToEncl(row.end);
    for (const hnCommon::hnRoadDiseaseInfo& disease : diseases)
    {
        if (qMax(disease.dDmiStart, disease.dDmiEnd) <= qMin(a, b)
            || qMin(disease.dDmiStart, disease.dDmiEnd) >= qMax(a, b)) continue;
        bool found = false;
        for (const hnCommon::hnDiseaseSetInfo& definition : definitions)
        {
            // 依据病害表标识匹配适用类型，禁止仅凭原记录材质过滤共用病害。
            if (std::strcmp(definition.strDBTableName, disease.strDiseaseTableName) == 0 && definition.nLevel == disease.nLevel)
            {
                hnCommon::hnRoadDiseaseInfo copy = disease;
                copy.nRSurfaceType = row.surface;
                copy.diseaseWeight = definition.fWidget;
                result.append(copy);
                found = true;
                break;
            }
        }
        if (!found && rejected) (*rejected)++;
    }
    return result;
}

const QVector<hnLedgerRow>& hnLedgerReportPlan::rows() const { return m_rows; }
QVector<hnLedgerRow> hnLedgerReportPlan::rowsFor(hnPro::hnProject* project) const { return m_projectRows.value(project); }
bool hnLedgerReportPlan::directedBounds(hnPro::hnProject* project, double& start, double& end) const
{
    const QVector<hnLedgerRow> rows = rowsFor(project);
    if (rows.isEmpty()) return false;
    double low = qMin(rows.first().start, rows.first().end);
    double high = qMax(rows.first().start, rows.first().end);
    for (const hnLedgerRow& row : rows)
    {
        low = qMin(low, qMin(row.start, row.end));
        high = qMax(high, qMax(row.start, row.end));
    }
    start = rows.first().direction == 1 ? low : high;
    end = rows.first().direction == 1 ? high : low;
    return true;
}

QString hnLedgerReportPlan::attributeSummary(hnPro::hnProject* project, bool grade) const
{
    const QVector<hnLedgerRow> rows = rowsFor(project);
    if (rows.isEmpty()) return QString();
    const QStringList surfaces = QStringList() << QStringLiteral("沥青") << QStringLiteral("水泥") << QStringLiteral("砂石");
    const auto value = [&](const hnLedgerRow& row) -> QString
    {
        return grade ? row.grade : surfaces.value(row.surface);
    };
    const QString first = value(rows.first());
    bool uniform = true;
    for (const hnLedgerRow& row : rows) if (value(row) != first) uniform = false;
    if (uniform) return first;
    QStringList lines;
    for (const hnLedgerRow& row : rows)
        lines << QStringLiteral("%1～%2 米：%3").arg(row.start, 0, 'g', 12)
            .arg(row.end, 0, 'g', 12).arg(value(row));
    return lines.join(QStringLiteral("\n"));
}

double hnLedgerReportPlan::surfaceLength(hnPro::hnProject* project, int surface) const
{
    double length = 0.0;
    for (const hnLedgerRow& row : rowsFor(project))
        if (row.surface == surface) length += qAbs(row.end - row.start);
    return length;
}

QVector<hnCommon::hnRoadDiseaseInfo> hnLedgerReportPlan::areaDiseases(hnPro::hnProject* project,
    const QVector<hnCommon::hnRoadDiseaseInfo>& diseases) const
{
    QVector<hnCommon::hnRoadDiseaseInfo> result;
    for (const hnLedgerRow& row : rowsFor(project))
    {
        const double low = qMin(project->trueMileToEncl(row.start), project->trueMileToEncl(row.end));
        const double high = qMax(project->trueMileToEncl(row.start), project->trueMileToEncl(row.end));
        for (hnCommon::hnRoadDiseaseInfo disease : filterDiseases(project, row, diseases))
        {
            const double originalLow = qMin(disease.dDmiStart, disease.dDmiEnd);
            const double originalHigh = qMax(disease.dDmiStart, disease.dDmiEnd);
            const double overlapLow = qMax(originalLow, low);
            const double overlapHigh = qMin(originalHigh, high);
            if (overlapHigh <= overlapLow || originalHigh <= originalLow) continue;
            const double fraction = (overlapHigh - overlapLow) / (originalHigh - originalLow);
            disease.dArea *= fraction;
            disease.dLength *= fraction;
            disease.dRealLen *= fraction;
            disease.dDmiStart = overlapLow;
            disease.dDmiEnd = overlapHigh;
            disease.dMileage = overlapLow;
            disease.dDmi = overlapLow;
            result.append(disease);
        }
    }
    return result;
}
const QStringList& hnLedgerReportPlan::errors() const { return m_errors; }
QString hnLedgerReportPlan::sourcePath() const { return m_sourcePath; }
QString hnLedgerReportPlan::statusFor(int sourceRow) const { return m_rowStatus.value(sourceRow); }
