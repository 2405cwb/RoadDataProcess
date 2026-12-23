#pragma once

#include "../hnCommon/hnRoadStruct.h"
#include <QString>
#include <vector>

class hnLineImportRepair
{
public:
    bool check(std::vector<hnCommon::hnProjectDataInfo>& projects, QString& qstrError) const;
};
