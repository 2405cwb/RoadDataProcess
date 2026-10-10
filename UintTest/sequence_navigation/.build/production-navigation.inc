void hnDiseaseListWidget::scheduleListNavigation(const QModelIndex& index)
{
    if (!index.isValid()) return;
    if (!m_listNavigationClock.isValid() || m_listNavigationClock.elapsed() >= 150)
    {
        slot_itemDoubleClicked(index);
        return;
    }
    // 连续按键只保留最新行，不让过期跳转占住界面线程。
    m_pendingNavigationIndex = index;
    if (!m_listNavigationTimer->isActive()) m_listNavigationTimer->start(60);
}

