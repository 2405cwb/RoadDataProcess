#include "hnSurfaceCanvas.h"
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

hnSurfaceCanvas::hnSurfaceCanvas(QWidget* parent) : QOpenGLWidget(parent),
    m_indices(QOpenGLBuffer::IndexBuffer), m_program(nullptr), m_zoom(1), m_pitch(53), m_yaw(-57),
    m_mode(0), m_gain(20), m_indexCount(0), m_dirty(true), m_flipX(false), m_flipY(false)
{
    // 与主程序的 OpenGL ES 上下文兼容，深度缓冲用于陡峭路面遮挡。
    QSurfaceFormat fmt = format();
    fmt.setDepthBufferSize(24);
    setFormat(fmt);
    setMinimumSize(240, 180);
}

hnSurfaceCanvas::~hnSurfaceCanvas()
{
    // 在 Qt 回收窗口上下文之前释放 GPU 对象。
    if (context()) disconnect(context(), nullptr, this, nullptr);
    releaseResources();
}

void hnSurfaceCanvas::releaseResources()
{
    // 浮动、重新停靠时上下文可能重建；保留 CPU 网格。
    if (!m_program) return;
    makeCurrent();
    m_indices.destroy();
    m_vertices.destroy();
    delete m_program;
    m_program = nullptr;
    doneCurrent();
}

void hnSurfaceCanvas::initializeGL()
{
    initializeOpenGLFunctions();
    connect(context(), &QOpenGLContext::aboutToBeDestroyed, this, &hnSurfaceCanvas::releaseResources, Qt::DirectConnection);
    m_vertices.create();
    m_indices.create();
    m_program = new QOpenGLShaderProgram();
    // Z 以毫米保存，放大仅在着色器生效，切换颜色无需读取文件。
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex, R"(
        attribute highp vec4 sampleData;
        attribute highp vec4 rgb;
        uniform highp mat4 transform;
        uniform highp float gain;
        uniform int mode;
        varying lowp vec3 shade;
        varying mediump float coverage;
        void main() {
            highp float z = sampleData.z;
            gl_Position = transform * vec4(sampleData.xy, z * gain * 0.001, 1.0);
            gl_PointSize = 2.0;
            lowp vec3 cold = mix(vec3(0.14,0.26,0.86),vec3(0.08,0.76,0.87),smoothstep(-6.0,-2.0,z));
            lowp vec3 warm = mix(vec3(1.0,0.87,0.39),vec3(0.95,0.25,0.14),smoothstep(2.0,6.0,z));
            shade = mix(cold,vec3(0.2,0.84,0.63),smoothstep(-2.0,0.0,z));
            shade = mix(shade,warm,smoothstep(0.0,2.0,z));
            if (mode == 1) shade = rgb.xyz;
            if (mode == 2) shade = vec3(sampleData.w);
            coverage = rgb.w;
        })");
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment, R"(
        varying lowp vec3 shade;
        varying mediump float coverage;
        void main() { if (coverage < 0.9999) discard; gl_FragColor = vec4(shade, 1.0); })");
    m_program->bindAttributeLocation("sampleData", 0);
    m_program->bindAttributeLocation("rgb", 1);
    m_program->link();
    m_dirty = true;
}

void hnSurfaceCanvas::setMesh(const hnSurfaceMesh& mesh, bool bFlipX, bool bFlipY)
{
    // 更新路段只更换网格，保留旋转、缩放和平移。
    m_mesh = mesh;
    if (mesh.vertices.isEmpty() && m_program && m_vertices.isCreated())
    {
        // 关闭面板后释放大网格显存，浮动重开时按需重建。
        makeCurrent();
        m_vertices.bind();
        m_vertices.allocate(0);
        m_vertices.release();
        doneCurrent();
    }
    m_flipX = bFlipX;
    m_flipY = bFlipY;
    m_dirty = true;
    update();
}

void hnSurfaceCanvas::upload()
{
    // 以双行三角带绘制，使用 16 位索引兼容 ES 2；无效点在断带处隔离。
    m_vertices.bind();
    m_vertices.allocate(m_mesh.vertices.constData(), m_mesh.vertices.size() * sizeof(hnSurfaceVertex));
    m_vertices.release();
    QVector<quint16> indices;
    const int nColumns = m_mesh.columns;
    const int nRows = qMin(m_mesh.rows, 65535 / nColumns);
    for (int r = 0; r < nRows - 1; r++)
    {
        const int nFirst = r * nColumns;
        if (r) indices << quint16(nFirst + nColumns - 1) << quint16(nFirst);
        for (int c = 0; c < nColumns; c++)
        {
            indices << quint16(nFirst + c) << quint16(nFirst + nColumns + c);
        }
    }
    m_indexCount = indices.size();
    m_indices.bind();
    m_indices.allocate(indices.constData(), m_indexCount * sizeof(quint16));
    m_indices.release();
    m_dirty = false;
}

void hnSurfaceCanvas::paintGL()
{
    glClearColor(0.055f, 0.092f, 0.14f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (m_mesh.vertices.isEmpty()) return;
    if (!m_program || !m_program->isLinked())
    {
        QPainter painter(this);
        painter.setPen(Qt::white);
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("当前显卡不支持路面渲染"));
        return;
    }
    if (m_dirty) upload();
    // 正交投影让跨里程浏览保持相同的画面比例与观察方向。
    const float fAspect = float(width()) / qMax(1, height());
    const float fHalf = qMax(2.65f, 4.65f / fAspect) / m_zoom;
    QMatrix4x4 matrix;
    matrix.ortho(-fHalf * fAspect, fHalf * fAspect, -fHalf, fHalf, -100.f, 100.f);
    matrix.translate(float(m_pan.x()) * 2 * fHalf / height(), -float(m_pan.y()) * 2 * fHalf / height(), 0);
    matrix.rotate(-m_pitch, 1, 0, 0);
    matrix.rotate(m_yaw, 0, 0, 1);
    matrix.scale(m_flipX ? -1.f : 1.f, m_flipY ? -1.f : 1.f, 1.f);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    m_program->bind();
    m_program->setUniformValue("transform", matrix);
    m_program->setUniformValue("gain", float(m_gain));
    m_program->setUniformValue("mode", m_mode);
    m_vertices.bind();
    m_indices.bind();
    m_program->enableAttributeArray(0);
    m_program->enableAttributeArray(1);
    const int nBand = (m_indexCount + 2) / (2 * (m_mesh.columns + 1));
    for (int r = 0; r < m_mesh.rows - 1; r += nBand)
    {
        const int nOffset = r * m_mesh.columns * sizeof(hnSurfaceVertex);
        m_program->setAttributeBuffer(0, GL_FLOAT, nOffset, 4, sizeof(hnSurfaceVertex));
        m_program->setAttributeBuffer(1, GL_FLOAT, nOffset + 4 * sizeof(float), 4, sizeof(hnSurfaceVertex));
        const int nPairs = qMin(nBand, m_mesh.rows - r - 1);
        if (m_mode == 3) glDrawArrays(GL_POINTS, 0, (nPairs + 1) * m_mesh.columns);
        else glDrawElements(GL_TRIANGLE_STRIP, nPairs * (2 * m_mesh.columns + 2) - 2, GL_UNSIGNED_SHORT, nullptr);
    }
    m_program->disableAttributeArray(0);
    m_program->disableAttributeArray(1);
    m_indices.release();
    m_vertices.release();
    m_program->release();
    glDisable(GL_DEPTH_TEST);
}

void hnSurfaceCanvas::setMode(int nMode)
{
    // 颜色与点云模式共用同一网格。
    m_mode = nMode;
    update();
}

void hnSurfaceCanvas::setGain(int nGain)
{
    // 不修改原始高度值。
    m_gain = nGain;
    update();
}

void hnSurfaceCanvas::resetCamera()
{
    // 恢复默认斜俯视。
    m_pitch = 53;
    m_yaw = -57;
    m_zoom = 1;
    m_pan = QPointF();
    update();
}

void hnSurfaceCanvas::wheelEvent(QWheelEvent* event)
{
    // 缩放仅作用于当前分析视图。
    m_zoom = qBound(0.4f, m_zoom * float(qPow(1.15, event->angleDelta().y() / 120.0)), 24.f);
    update();
    event->accept();
}

void hnSurfaceCanvas::mousePressEvent(QMouseEvent* event)
{
    // 记录拖动起点。
    m_last = event->pos();
}

void hnSurfaceCanvas::mouseMoveEvent(QMouseEvent* event)
{
    // 左键旋转，中键平移，限制俯角以免翻到底面。
    const QPoint delta = event->pos() - m_last;
    m_last = event->pos();
    if (event->buttons() & Qt::LeftButton)
    {
        m_yaw += delta.x() * 0.5f;
        m_pitch = qBound(0.f, m_pitch + delta.y() * 0.5f, 88.f);
    }
    if (event->buttons() & Qt::MiddleButton) m_pan += delta;
    update();
}

void hnSurfaceCanvas::mouseDoubleClickEvent(QMouseEvent*)
{
    // 双击恢复全景。
    resetCamera();
}
