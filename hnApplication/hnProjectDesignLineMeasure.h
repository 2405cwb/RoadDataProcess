#pragma once

#include "hnDataManager.h"
#include "../hnCommon/hnDesignLineMeasure.h"
#include "../hnProject/hn3DProject.h"

// 新绘、旧工程更新、报表核对共享工程比例及现行大框公式。
class hnProjectDesignLineMeasure
{
public:
    // 报表与迁移可一次读取规则集，按对应病害表的规则计算。
    template <typename Rules>
    hnDesignLineMeasure::Result measure(hnPro::hnProject* pProject, hnCommon::hnRoadDiseaseInfo& disease, const Rules& rules) const
    {
        double dScale2d = pProject->getCurProSetInfo().dRadioX;
        double dScale3d = 0.0;
        if (pProject->get3DProject())
        {
            dScale3d = pProject->get3DProject()->getImageWidthScale();
        }
        return hnDesignLineMeasure().measureMatching(disease, rules, dScale2d, dScale3d, BoxCalculator());
    }

private:
    // 外接框作为设计面状病害副本进入原有大框分支，不改原折线模式。
    class BoxCalculator
    {
    public:
        void operator()(const hnCommon::hnDiseaseSetInfo& rule, hnCommon::hnRoadDiseaseInfo& box) const
        {
            hnApp::hnDataManager::getDataManager()->calculateImportedDiseaseSize(rule, box);
        }
    };
};
