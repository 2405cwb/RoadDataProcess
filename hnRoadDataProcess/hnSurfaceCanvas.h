#pragma once
#include "hnSurfaceData.h"
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>

class hnSurfaceCanvas : public QOpenGLWidget, protected QOpenGLFunctions
{
public:
    explicit hnSurfaceCanvas(QWidget* parent);
    ~hnSurfaceCanvas() override;
    void setMesh(const hnSurfaceMesh& mesh, bool bFlipX, bool bFlipY);
    void setMode(int nMode);
    void setGain(int nGain);
    void resetCamera();

protected:
    void initializeGL() override;
    void paintGL() override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    void releaseResources();
    void upload();
    hnSurfaceMesh m_mesh;
    QOpenGLBuffer m_vertices;
    QOpenGLBuffer m_indices;
    QOpenGLShaderProgram* m_program;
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
