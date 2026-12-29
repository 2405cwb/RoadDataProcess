#pragma once
#include "hnSurfaceData.h"
#include <QWidget>
#include <functional>

class QComboBox;
class QCheckBox;
class QLabel;
class QSlider;
class hnSurfaceCanvas;

class hnSurfacePanel : public QWidget
{
public:
    typedef std::function<hnSurfaceRequest()> Source;
    explicit hnSurfacePanel(Source source, QWidget* parent);
    ~hnSurfacePanel() override;

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void refresh();
    void finished();
    void reset();
    Source m_source;
    QComboBox* m_mode;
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
};
