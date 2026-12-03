#include "../hnCommon/hnDesignLineMeasure.h"
#include "../hnRoadDataProcess/DrPciCalculator.h"
#include <cassert>
#include <vector>

struct Disease
{
    std::vector<int> vec2dRect = { 1, 2 };
    std::vector<int> vec3dRect;
    int nRSurfaceType = 0;
    int nLevel = 1;
    double dLength = 5.0;
    double dDmiStart = 12.0;
    double dDmiEnd = 10.0;
    double dRealLen = 0.0;
    double dReaWidth = 0.0;
    double dArea = 0.0;
};

struct Rule
{
    int nDrawType = 0;
    int nDiseaseType = 0;
    int nRoadSurfaceType = 0;
    int nLevel = 1;
    int nAreaFormula = 1;
    double fEffectWid = 0.2;
    double fValidLen = 5.0;
};

int main()
{
    // 同材质同程度的大框规则恰好达到门槛，取折线长度而不是纵向桩距。
    hnDesignLineMeasure calculator;
    Disease disease;
    Rule rule;
    Rule other = rule;
    other.nLevel = 2;
    other.fEffectWid = 1.0;
    assert(calculator.measureMatching(disease, std::vector<Rule>{other, rule}) == hnDesignLineMeasure::Measured);
    assert(disease.dArea == 1.0 && disease.dRealLen == 5.0 && disease.dReaWidth == 0.2);
    assert(disease.dLength == 5.0 && disease.dDmiStart == 12.0 && disease.vec2dRect.size() == 2);

    // 跨段裁切只累计一次，正反方向的桩号都使用同样的分摊比例。
    double dFirst = 0.0;
    double dSecond = 0.0;
    assert(hnDrPci::clippedWeightedArea(disease.dDmiStart, disease.dDmiEnd, disease.dArea, 1.0, 10.0, 11.0, dFirst));
    assert(hnDrPci::clippedWeightedArea(disease.dDmiStart, disease.dDmiEnd, disease.dArea, 1.0, 11.0, 12.0, dSecond));
    assert(dFirst == 0.5 && dFirst + dSecond == disease.dArea);

    // 短裂缝不计入；沿路规则用桩距；面状规则及缺坐标均不生成面积。
    rule.fValidLen = 5.1;
    assert(calculator.measure(disease, rule) == hnDesignLineMeasure::BelowThreshold);
    assert(disease.dArea == 0.0 && disease.dRealLen == 0.0 && disease.dReaWidth == 0.0);
    rule.nAreaFormula = 4;
    assert(calculator.measure(disease, rule) == hnDesignLineMeasure::Measured);
    assert(disease.dArea == 0.4 && disease.dRealLen == 2.0);
    rule.nAreaFormula = 0;
    assert(calculator.measure(disease, rule) == hnDesignLineMeasure::Unsupported);
    rule.nAreaFormula = 1;
    disease.vec2dRect.clear();
    assert(calculator.measure(disease, rule) == hnDesignLineMeasure::Invalid);
}
