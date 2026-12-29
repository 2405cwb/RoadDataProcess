#include "hnSurfaceCanvas.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

hnSurfaceCanvas::hnSurfaceCanvas(QWidget* parent) : QWidget(parent),
    m_indices(QOpenGLBuffer::IndexBuffer), m_program(nullptr), m_row(-1), m_column(-1), m_long(false), m_zoom(1), m_pitch(59), m_yaw(0),
    m_mode(0), m_gain(20), m_indexCount(0), m_dirty(true), m_flipX(false), m_flipY(false)
{
    // 停靠区只参与 QWidget 光栅绘制，不让 Qt 5.8 合成相邻面板的共享纹理。
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(240, 180);
}

hnSurfaceCanvas::~hnSurfaceCanvas()
{
    // 所有显存对象都归属独立上下文，在销毁离屏表面之前释放。
    if (!m_program) return;
    bool bCurrent = m_context.makeCurrent(&m_surface);
    m_target.reset();
    m_indices.destroy();
    m_vertices.destroy();
    delete m_program;
    if (bCurrent) m_context.doneCurrent();
}

void hnSurfaceCanvas::invalidateFrame()
{
    // 参数改变时才重新渲染；遮挡恢复时只重绘已有图像。
    m_frame = QImage();
    update();
}

QImage hnSurfaceCanvas::renderFrame(const QSize& size)
{
    // 与主窗体和其他视图区隔离，浮动、切换标签时无需替换原生窗口。
    if (!m_context.isValid())
    {
        if (!m_context.create()) return QImage();
        m_surface.setFormat(m_context.format());
        m_surface.create();
    }
    if (!m_surface.isValid() || !m_context.makeCurrent(&m_surface)) return QImage();
    if (!m_program) initializeGL();
    if (!m_target || m_target->size() != size)
    {
        m_target.reset(new QOpenGLFramebufferObject(size, QOpenGLFramebufferObject::Depth));
    }
    QImage image;
    if (m_program->isLinked() && m_target->isValid() && m_target->bind())
    {
        glViewport(0, 0, size.width(), size.height());
        drawMesh();
        image = m_target->toImage();
        m_target->release();
    }
    m_context.doneCurrent();
    return image;
}

void hnSurfaceCanvas::paintEvent(QPaintEvent*)
{
    // 每次完整覆盖脏区，空工程、窗口切换和渲染失败时也不露出旧的底图。
    const QSize pixels = size() * devicePixelRatioF();
    if (!m_mesh.vertices.isEmpty() && m_frame.size() != pixels) m_frame = renderFrame(pixels);
    QPainter painter(this);
    painter.fillRect(rect(), QColor(14, 23, 36));
    if (!m_frame.isNull())
    {
        painter.drawImage(rect(), m_frame);
        drawSection(painter);
        // 沿原始列与绝对扫描行投影病害轮廓，跨缺测或窗口外的部分断开。
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(255,108,154),2));
        for (const auto& polygon : m_mesh.outlines)
        {
            QPainterPath path;
            bool begin = true;
            for (int i = 1; i < polygon.size(); i++)
            {
                QLineF edge(polygon[i-1],polygon[i]);
                int steps = qBound(2,int(edge.length()/5),6000);
                for (int j = 0; j <= steps; j++)
                {
                    QPoint point = edge.pointAt(double(j)/steps).toPoint();
                    int row = point.y() - m_mesh.scan.start;
                    if (row < 0 || row >= m_mesh.scan.lines || point.x() < 0 || point.x() >= 2560)
                    {
                        begin = true;
                        continue;
                    }
                    int index = row*m_mesh.rows/m_mesh.scan.lines*m_mesh.columns + point.x()*m_mesh.columns/2560;
                    const auto& v = m_mesh.vertices.at(index);
                    if (v.valid)
                    {
                        if (begin) path.moveTo(project(v));
                        else path.lineTo(project(v));
                    }
                    begin = !v.valid;
                }
            }
            painter.drawPath(path);
        }

        // 以采集里程递增方向为前进方向，随相机转动和点云纵向镜像一起变化。
        QVector3D axis = m_matrix.mapVector(QVector3D(0, 1, 0));
        QPointF dir(axis.x() * width(), -axis.y() * height());
        dir /= QLineF(QPointF(), dir).length();
        QPointF center(31, 25);
        QPointF side(-dir.y(), dir.x());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(12, 27, 44, 205));
        painter.drawRoundedRect(QRectF(6, 6, 50, 63), 6, 6);
        painter.setPen(QPen(QColor(104, 231, 213), 2.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(center - dir * 11, center + dir * 11);
        painter.drawLine(center + dir * 11, center + dir * 3 + side * 6);
        painter.drawLine(center + dir * 11, center + dir * 3 - side * 6);
        painter.setPen(Qt::white);
        painter.drawText(QRect(6, 40, 50, 26), Qt::AlignCenter, QStringLiteral("前进"));
    }
    else if (!m_mesh.vertices.isEmpty())
    {
        painter.setPen(Qt::white);
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("当前显卡不支持路面渲染"));
    }
}

void hnSurfaceCanvas::initializeGL()
{
    // 首次加载有效路段后才分配 GPU 缓冲。
    initializeOpenGLFunctions();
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
    if (mesh.vertices.isEmpty() && m_program && m_context.makeCurrent(&m_surface))
    {
        // 关闭面板后释放大网格显存，浮动重开时按需重建。
        m_target.reset();
        m_vertices.bind();
        m_vertices.allocate(0);
        m_vertices.release();
        m_context.doneCurrent();
    }
    m_flipX = bFlipX;
    m_flipY = bFlipY;
    m_dirty = true;
    invalidateFrame();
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

void hnSurfaceCanvas::drawMesh()
{
    glClearColor(0.055f, 0.092f, 0.14f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (m_dirty) upload();
    // 正交投影让跨里程浏览保持相同的画面比例与观察方向。
    const float fAspect = float(width()) / qMax(1, height());
    // 纵向视角按八米路段的投影高度留边，窄面板仍显示完整路宽。
    const float fHalf = qMax(qMax(1.1f, m_mesh.scan.lines * 0.00057f), 2.35f / fAspect) / m_zoom;
    QMatrix4x4 matrix;
    matrix.ortho(-fHalf * fAspect, fHalf * fAspect, -fHalf, fHalf, -100.f, 100.f);
    matrix.translate(float(m_pan.x()) * 2 * fHalf / height(), -float(m_pan.y()) * 2 * fHalf / height(), 0);
    matrix.rotate(-m_pitch, 1, 0, 0);
    matrix.rotate(m_yaw, 0, 0, 1);
    matrix.scale(m_flipX ? -1.f : 1.f, m_flipY ? -1.f : 1.f, 1.f);

    m_matrix = matrix;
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
    invalidateFrame();
}

void hnSurfaceCanvas::setGain(int nGain)
{
    // 不修改原始高度值。
    m_gain = nGain;
    invalidateFrame();
}

void hnSurfaceCanvas::resetCamera()
{
    // 复位时让点云影像上方对应模型远端，不再把横向偏移投到纵轴。
    m_pitch = 59;
    m_yaw = 0;
    m_zoom = 1;
    m_pan = QPointF();
    invalidateFrame();
}

void hnSurfaceCanvas::wheelEvent(QWheelEvent* event)
{
    // 缩放仅作用于当前分析视图。
    m_zoom = qBound(0.4f, m_zoom * float(qPow(1.15, event->angleDelta().y() / 120.0)), 24.f);
    invalidateFrame();
    event->accept();
}

void hnSurfaceCanvas::mousePressEvent(QMouseEvent* event)
{
    // 记录拖动起点。
    m_press = event->pos();
    m_last = event->pos();
}

void hnSurfaceCanvas::setSection(int nRow, int nColumn, bool bLong)
{
    // 断面游标单独重绘，不触发 GPU 网格回读。
    m_row = nRow;
    m_column = nColumn;
    m_long = bLong;
    update();
}

QPointF hnSurfaceCanvas::project(const hnSurfaceVertex& vertex) const
{
    // 与着色器使用相同的镜像、旋转、平移和高程倍率。
    const QVector3D pos = m_matrix.map(QVector3D(vertex.x, vertex.y, vertex.height * m_gain * 0.001f));
    return QPointF((1 + pos.x()) * width() / 2, (1 - pos.y()) * height() / 2);
}

void hnSurfaceCanvas::drawSection(QPainter& painter)
{
    // 游标按原始行列定位至最近显示网格，断面读数始终取原始数据。
    if (m_row < 0 || m_column < 0 || m_mesh.vertices.isEmpty()) return;
    int r = m_row * m_mesh.rows / m_mesh.scan.lines;
    int c = m_column * m_mesh.columns / 2560;
    const int nSelected = r * m_mesh.columns + c;
    // 对比测线与断面图同列，参考带不修改原始传感器坐标。
    if (reviewMode >= 0 && reviewMode <= 3)
    {
        painter.setPen(QPen(QColor("#fa9968"),1.5,Qt::DashLine));
        for (int col : { c, m_mesh.columns-1-c })
        {
            if (m_long && col == c) continue;
            bool start = true;
            QPainterPath track;
            for (int i = 0; i < m_mesh.rows; i++)
            {
                const auto& v = m_mesh.vertices.at(i*m_mesh.columns+col);
                if (v.valid)
                {
                    if (start) track.moveTo(project(v));
                    else track.lineTo(project(v));
                }
                start = !v.valid;
            }
            painter.drawPath(track);
        }
    }
    QPainterPath line;
    bool bStart = true;
    const int nCount = m_long ? m_mesh.rows : m_mesh.columns;
    for (int i = 0; i < nCount; i++)
    {
        const auto& v = m_mesh.vertices.at(m_long ? i * m_mesh.columns + c : r * m_mesh.columns + i);
        if (!v.valid)
        {
            bStart = true;
            continue;
        }
        if (bStart) line.moveTo(project(v));
        else line.lineTo(project(v));
        bStart = false;
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(10, 28, 48, 190), 4));
    painter.drawPath(line);
    painter.setPen(QPen(Qt::white, 1.5));
    painter.drawPath(line);
    const auto& selected = m_mesh.vertices.at(nSelected);
    if (!selected.valid) return;
    painter.setPen(QPen(QColor(12, 32, 50), 2));
    painter.setBrush(QColor(255, 189, 47));
    painter.drawEllipse(project(selected), 6, 6);
}

void hnSurfaceCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    // 仅点击拾取，旋转和平移结束时不更改选点。
    if (!picked || event->button() != Qt::LeftButton || m_frame.isNull() ||
        (event->pos() - m_press).manhattanLength() > 3) return;
    double dNearest = 64;
    int nBest = -1;
    for (int i = 0; i < m_mesh.vertices.size(); i++)
    {
        const auto& v = m_mesh.vertices.at(i);
        if (!v.valid) continue;
        const QPointF delta = project(v) - event->pos();
        const double dDistance = QPointF::dotProduct(delta, delta);
        if (dDistance >= dNearest) continue;
        dNearest = dDistance;
        nBest = i;
    }
    if (nBest < 0) return;
    const int r = nBest / m_mesh.columns;
    const int c = nBest % m_mesh.columns;
    picked((2 * r + 1) * m_mesh.scan.lines / (2 * m_mesh.rows), (2 * c + 1) * 2560 / (2 * m_mesh.columns));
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
    invalidateFrame();
}

void hnSurfaceCanvas::mouseDoubleClickEvent(QMouseEvent*)
{
    // 双击恢复全景。
    resetCamera();
}
