#include "IrmActualTimeShow.h"

IrmActualTimeShow::IrmActualTimeShow(QWidget* parent) : QWidget(parent),
    m_review(new hnIrmReview(this)), m_root(), m_diff(0)
{
    // 保留原停靠窗口、用户布局和计算入口。
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->addWidget(m_review);
    m_review->calculate = [this]() { emit requestCalculation(); };
}

IrmActualTimeShow::~IrmActualTimeShow()
{
    // 子窗口由 Qt 释放。
}

void IrmActualTimeShow::reloadProject()
{
    // 仅在工程、人工偏移量或计算结果变化后读取文件。
    auto* manager = hnApp::hnDataManager::getDataManager();
    auto* project = manager && manager->isOpenProject() ? manager->getCurrentProject() : nullptr;
    QString root, iri;
    double diff = 0;
    if (project && project->get2DProject())
    {
        root = project->get2DProPath();
        iri = project->get2DProject()->getIRIPath();
        if (project->get3DProject()) diff = project->get2d3dMileDiff();
    }
    else if (project && project->get3DProject()) root = project->get3DProPath();
    if (m_root == root && m_diff == diff) return;
    m_root = root;
    m_diff = diff;
    m_review->load(root,iri,diff);
}

void IrmActualTimeShow::slot_updateIriFormSlots(double, double dmi)
{
    // 使用工程编码距离，不按下行桩号倒排原始记录。
    reloadProject();
    m_review->track(dmi,dmi-5,10);
}

void IrmActualTimeShow::resetData()
{
    // 关闭工程时立即清掉旧数据，计算完成后由主窗口重新载入。
    m_root.clear();
    m_diff = 0;
    m_review->load(QString(),QString(),0);
}

void IrmActualTimeShow::selectLengthTextChanged(const QString& str)
{
    // 兼容既有按米指定曲线跨度的调用。
    if (str.toInt() > 0) m_review->selectSpan(str.toInt());
}

void IrmActualTimeShow::selectLengthChanged(int index)
{
    // 旧版下拉框序号不再驱动里程。
    Q_UNUSED(index);
}
