#include "../hnCommon/hnDesignLineMeasure.h"
#include "../hnRoadDataProcess/DrPciCalculator.h"
#include <cassert>
#include <vector>

struct Vertex
{
    struct Point { int x; } p0;
};

struct Disease
{
    std::vector<Vertex> vec2dRect = { { { 20 } }, { { 70 } }, { { 30 } } };
    std::vector<Vertex> vec3dRect;
    int nDrawType = 3;
    int nRSurfaceType = 0;
    int nLevel = 1;
    double dLength = 5.0;
    double dWidth = 9.0;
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
    int nAreaFormula = 4;
    double fEffectWid = 0.2;
    double fValidLen = 5.0;
    double fValidArea = 0.0;
};

// 捕获交给大框公式的真实尺寸与绘制类型；公式本身由现有计算入口负责。
class BoxProbe
{
public:
    int* pCallCount;
    void operator()(const Rule& rule, Disease& box) const
    {
        (*pCallCount)++;
        assert(box.nDrawType == 2);
        assert(box.dLength == 2.0 && box.dWidth == 1.0);
        if (rule.nAreaFormula == 0)
        {
            box.dRealLen = box.dLength;
            box.dReaWidth = box.dWidth;
            box.dArea = box.dLength * box.dWidth;
        }
        if (rule.nAreaFormula == 5)
        {
            box.dRealLen = 4.0;
            box.dReaWidth = 3.0;
            box.dArea = 12.0;
        }
    }
};

int main()
{
    // 正宽度不进入大框分支，公式 4 仍使用折线总长而非纵向桩距。
    hnDesignLineMeasure calculator;
    Disease disease;
    Rule rule;
    Rule other = rule;
    other.nLevel = 2;
    other.fEffectWid = 1.0;
    int nBoxCalls = 0;
    BoxProbe box = { &nBoxCalls };
    assert(calculator.measureMatching(disease, std::vector<Rule>{other, rule}, 0.02, 0.0, box) == hnDesignLineMeasure::Measured);
    assert(disease.dArea == 1.0 && disease.dRealLen == 5.0 && disease.dReaWidth == 0.2 && nBoxCalls == 0);
    assert(disease.dLength == 5.0 && disease.dWidth == 9.0 && disease.vec2dRect.size() == 3);

    // 非零旧结果参与变更比较；跨段面积按桩距分摊，反向记录不重复累计。
    double dFirst = 0.0;
    double dSecond = 0.0;
    assert(hnDrPci::clippedWeightedArea(disease.dDmiStart, disease.dDmiEnd, disease.dArea, 1.0, 10.0, 11.0, dFirst));
    assert(hnDrPci::clippedWeightedArea(disease.dDmiStart, disease.dDmiEnd, disease.dArea, 1.0, 11.0, 12.0, dSecond));
    assert(dFirst == 0.5 && dFirst + dSecond == disease.dArea);
    Disease old = disease;

    // 折返线横向极值在中间点；无影响宽度时，面积与板块公式分别接收外接矩形。
    rule.fEffectWid = 0.0;
    rule.nAreaFormula = 0;
    assert(calculator.measure(disease, rule, 0.02, 0.0, box) == hnDesignLineMeasure::Measured);
    assert(disease.dArea == 2.0 && disease.dRealLen == 2.0 && disease.dReaWidth == 1.0 && nBoxCalls == 1);
    assert(!calculator.sameMeasurements(old, disease));
    old = disease;
    assert(calculator.measure(disease, rule, 0.02, 0.0, box) == hnDesignLineMeasure::Measured);
    assert(calculator.sameMeasurements(old, disease));
    rule.nAreaFormula = 5;
    disease.vec3dRect = disease.vec2dRect;
    disease.vec2dRect.clear();
    assert(calculator.measure(disease, rule, 0.0, 0.02, box) == hnDesignLineMeasure::Measured);
    assert(disease.dArea == 12.0 && disease.dRealLen == 4.0 && disease.dReaWidth == 3.0 && disease.nDrawType == 3);

    // 有效长度门槛仍适用；无可用影像比例时不伪造外接框。
    rule.fEffectWid = 0.2;
    rule.fValidLen = 5.1;
    assert(calculator.measure(disease, rule, 0.0, 0.02, box) == hnDesignLineMeasure::BelowThreshold);
    assert(disease.dArea == 0.0 && disease.dRealLen == 0.0 && disease.dReaWidth == 0.0);
    rule.fEffectWid = 0.0;
    assert(calculator.measure(disease, rule, 0.0, 0.0, box) == hnDesignLineMeasure::Invalid);
}
