#pragma once
#include "hnSurfaceData.h"
#include <QWidget>
#include <functional>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>

class hnSurfaceCanvas : public QWidget, protected QOpenGLFunctions
{
public:
    explicit hnSurfaceCanvas(QWidget* parent);
    ~hnSurfaceCanvas() override;
    void setMesh(const hnSurfaceMesh& mesh, bool bFlipX, bool bFlipY);
    void setMode(int nMode);
    void setGain(int nGain);
    void resetCamera();
    // 窗口内原始扫描坐标，负数清除断面线。
    void setSection(int nRow, int nColumn, bool bLong);
    std::function<void(int, int)> picked;
    int reviewMode = -1; // 仅在指标复核时显示辅助测线。

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    // 独立离屏上下文，按物理像素输出；失败时返回空图，不能复用旧路段。
    QImage renderFrame(const QSize& size);
    void initializeGL();
    void drawMesh();
    void invalidateFrame();
    void upload();
    QOpenGLContext m_context;
    QOffscreenSurface m_surface;
    QScopedPointer<QOpenGLFramebufferObject> m_target;
    QImage m_frame;
    hnSurfaceMesh m_mesh;
    QOpenGLBuffer m_vertices;
    QOpenGLBuffer m_indices;
    QOpenGLShaderProgram* m_program;
    void drawSection(QPainter& painter);
    QPointF project(const hnSurfaceVertex& vertex) const;
    QMatrix4x4 m_matrix;
    QPoint m_press;
    int m_row;
    int m_column;
    bool m_long;
    QPoint m_last;
    QPointF m_pan;
    float m_zoom;
    float m_pitch;
    float m_yaw;
    int m_mode;
    int m_gain;
    int m_indexCount;
    bool m_dirty;
    bool m_flipX;
    bool m_flipY;
};
