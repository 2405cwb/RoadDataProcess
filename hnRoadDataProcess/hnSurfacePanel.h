#pragma once
#include "hnSurfaceData.h"
#include <QWidget>
#include <functional>

class QTabBar;
class QCheckBox;
class QLabel;
class QFrame;
class QSlider;
class hnSurfaceCanvas;
class hnSurfaceProfile;
class QToolButton;

// 通过视口和双向转换回调隔离主窗口、SDK 与试验面板。
struct hnSurfaceLink
{
    QPointer<QWidget> owner;
    QPointer<QWidget> viewport;
    QPointer<QLabel> marker;
    QPointer<QFrame> line; // 独立于点标记，允许只扫描不接管鼠标。
    std::function<bool(const QPoint&, double&, int&)> sample;
    std::function<bool(double, int, QPoint&)> locate;
};

class hnSurfacePanel : public QWidget
{
public:
    typedef std::function<hnSurfaceRequest()> Source;
    explicit hnSurfacePanel(Source source, QWidget* parent);
    ~hnSurfacePanel() override;
    // 绑定连续影像视图，只有开启拾取时才截取左键。
    void bindImage(const hnSurfaceLink& link);
    // 仅由界面线程查询当前校桩结果，后台解码不持有工程对象。
    std::function<double(double)> stationAt;
    std::function<QString(double,double,double)> report;
    void refreshMetric(int mode);
    void seekMetric(double dmi, int mode, int channel);
    void selectOutline(const QVector<QPolygon>& shapes, bool linear);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void refresh();
    void finished();
    void reset();
    void updateLinks();
    void updateLine(const hnSurfaceLink& link, bool bPointVisible);
    void clearSection();
    void pick(int nRow, int nColumn);
    void scanNext();
    void exportSection();
    Source m_source;
    QTabBar* m_range;
    QTabBar* m_mode;
    QCheckBox* m_follow;
    QLabel* m_status;
    QSlider* m_gain;
    hnSurfaceCanvas* m_canvas;
    QTimer m_poll;
    QElapsedTimer m_idle;
    QFutureWatcher<hnSurfaceMesh> m_job;
    QSharedPointer<hnSurfaceReader> m_reader;
    hnSurfaceRequest m_target;
    hnSurfaceRequest m_running;
    // 面板重新打开时不能接收上次隐藏前的在途任务。
    QWeakPointer<hnSurfaceReader> m_activeReader;
    bool m_busy;
    bool m_loaded;
    bool m_fine;
    hnSurfaceProfile* m_profile;
    QTabBar* m_direction;
    QToolButton* m_pick;
    QToolButton* m_play;
    QToolButton* m_export;
    QLabel* m_position;
    QLabel* m_metric;
    QVector<hnSurfaceLink> m_links;
    QTimer m_scanTimer;
    hnSurfaceScan m_scan;
    int m_row;
    int m_column;
    int m_pendingRow;
    int m_browseTick; // 上一次影像中心所在的四分之一米档，与临时分析位置分离。
    bool m_exporting;
};
