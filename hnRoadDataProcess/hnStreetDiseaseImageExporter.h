#pragma once

#include <QString>
#include <QStringList>
#include <QPair>
#include <QVector>
#include <functional>
#include <vector>

namespace hnPro { class hnProject; }

class hnStreetDiseaseImageExporter
{
public:
    struct Result
    {
        bool success = false;
        int exported = 0;
        int skipped = 0;
        QString outputPath;
        QString error;
        QStringList details;
    };

    // 景观报表选择中的逐条明细项，不按固定区间汇总。
    enum { DetailReportKey = 4 };
    // 按实际桩号范围输出合并明细及分侧照片；多个范围取并集。
    Result exportDetailReport(hnPro::hnProject* project, const QString& outputRoot, const QVector<QPair<double, double>>& ranges) const;

    Result exportProjects(const std::vector<hnPro::hnProject*>& projects, const QString& outputRoot,
        const std::function<bool(int, int, const QString&)>& progress) const;
};
