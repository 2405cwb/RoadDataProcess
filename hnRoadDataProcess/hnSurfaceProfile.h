#pragma once
#include "hnSurfaceData.h"
#include <QWidget>
#include <functional>

class hnSurfaceProfile : public QWidget
{
public:
    explicit hnSurfaceProfile(QWidget* parent);
    // 横断面固定行，纵断面固定列；CSV 包含原始高程及采集距离。
    void showSection(const hnSurfaceScan& scan, int nRow, int nColumn, bool bLong, bool bFlipX);
    bool hasData() const { return !m_values.isEmpty(); }
    bool saveCsv(const QString& qstrFile) const;
    std::function<void(int)> selected;
    int reviewMode = -1; // 指标复核仅叠加参考线，导出仍取原始断面。

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    QRect plot() const;
    int indexAt(int nPixel) const;
    double axis(int nIndex) const;
    hnSurfaceScan m_scan;
    QVector<hnSurfaceSample> m_values;
    QVector<hnSurfaceSample> m_other;
    int m_row;
    int m_column;
    bool m_long;
    bool m_flip;
    double m_left;
    double m_right;
    double m_low;
    double m_high;
};
