#pragma once

#include "hnLedgerTable.h"
#include "../hnProject/hnProject.h"
#include <QMap>

// 每个导出窗口持有自己的台账快照，不写回工程或全局配置。
class hnLedgerReportPlan
{
public:
    bool read(const QString& path);
    bool validate(const std::vector<hnPro::hnProject*>& projects);
    const QVector<hnLedgerRow>& rows() const;
    QVector<hnLedgerRow> rowsFor(hnPro::hnProject* project) const;
    bool directedBounds(hnPro::hnProject* project, double& start, double& end) const;
    QString attributeSummary(hnPro::hnProject* project, bool grade) const;
    double surfaceLength(hnPro::hnProject* project, int surface) const;
    QVector<hnCommon::hnRoadDiseaseInfo> areaDiseases(hnPro::hnProject* project,
        const QVector<hnCommon::hnRoadDiseaseInfo>& diseases) const;
    const QStringList& errors() const;
    QString sourcePath() const;
    QString statusFor(int sourceRow) const;
    QVector<hnCommon::hnRoadDiseaseInfo> filterDiseases(hnPro::hnProject* project,
        const hnLedgerRow& row, const QVector<hnCommon::hnRoadDiseaseInfo>& diseases, int* rejected = nullptr) const;
    bool readDiseases(hnPro::hnProject* project, QVector<hnCommon::hnRoadDiseaseInfo>& diseases, QString& error) const;
private:
    QString m_sourcePath;
    QVector<hnLedgerRow> m_rows;
    QStringList m_readErrors;
    QStringList m_errors;
    QMap<hnPro::hnProject*, QVector<hnLedgerRow>> m_projectRows;
    QMap<int, QString> m_rowStatus;
};
