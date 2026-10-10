#pragma once

#include <QString>
#include <QStringList>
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

    Result exportProjects(const std::vector<hnPro::hnProject*>& projects, const QString& outputRoot,
        const std::function<bool(int, int, const QString&)>& progress) const;
};
