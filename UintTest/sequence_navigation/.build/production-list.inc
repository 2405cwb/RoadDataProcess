void hnDiseaseListWidget::publishPrefetchTargets()
{
    auto project = hnApp::hnDataManager::getDataManager()->getCurrentProject();
    if (!project || !m_view || !sortDiseaseTypeModel) return;
    const bool source2d = project->getProjectType() == PROJECT_23D_TYPE
        || project->getProjectType() == PROJECT_2D_TYPE;
    QVector<double> miles;
    const int row = m_view->currentIndex().row();
    // 使用代理模型的顺序，确保筛选、排序和上下键浏览的目标完全一致。
    const int offsets[] = { 1, 2, 3, -1 };
    for (int offset : offsets)
    {
        const int targetRow = row + offset * m_prefetchDirection;
        if (row < 0 || targetRow < 0 || targetRow >= sortDiseaseTypeModel->rowCount()) continue;
        const QModelIndex id = sortDiseaseTypeModel->index(targetRow, m_idColumn);
        const QVariant data = id.data(Qt::UserRole);
        if (!data.canConvert<hnRoadDiseaseInfo>()) continue;
        const double mile = sortDiseaseTypeModel->index(targetRow, m_centerMileColumn).data().toDouble();
        miles.append(source2d ? diseaseJumpEncoderMile(mile, data.value<hnRoadDiseaseInfo>()) : mile);
    }
    emit signal_prefetchDiseaseMiles(miles, source2d);
}
