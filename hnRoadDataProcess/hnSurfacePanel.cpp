#include "hnSurfacePanel.h"
#include "hnSurfaceCanvas.h"
#include <QtWidgets>
#include <QtConcurrentRun>

hnSurfacePanel::hnSurfacePanel(Source source, QWidget* parent) : QWidget(parent), m_source(source),
    m_mode(new QComboBox(this)), m_follow(new QCheckBox(QStringLiteral("跟随"), this)),
    m_status(new QLabel(this)), m_gain(new QSlider(Qt::Horizontal, this)), m_canvas(nullptr),
    m_busy(false), m_loaded(false), m_fine(false)
{
    // 工具栏只控制本面板，不接管影像视图的病害绘制工具。
    m_mode->addItems(QStringList() << QStringLiteral("相对高程") << QStringLiteral("路面纹理")
        << QStringLiteral("激光强度") << QStringLiteral("点云"));
    m_follow->setChecked(true);
    m_gain->setRange(1, 30);
    m_gain->setValue(20);
    m_gain->setMinimumWidth(55);
    QLabel* pFactor = new QLabel(QStringLiteral("20×"), this);
    QPushButton* pReset = new QPushButton(QStringLiteral("复位"), this);
    pReset->setMaximumWidth(56);
    QHBoxLayout* pBar = new QHBoxLayout();
    pBar->addWidget(m_mode);
    pBar->addWidget(m_follow);
    pBar->addStretch();
    pBar->addWidget(pReset);
    QHBoxLayout* pScale = new QHBoxLayout();
    pScale->addWidget(new QLabel(QStringLiteral("高程放大"), this));
    pScale->addWidget(m_gain, 1);
    pScale->addWidget(pFactor);
    QVBoxLayout* pLayout = new QVBoxLayout(this);
    pLayout->setContentsMargins(6, 5, 6, 5);
    pLayout->addLayout(pBar);
    pLayout->addLayout(pScale);
    // 色阶两端为饱和色，显示毫米值与放大倍率无关。
    auto* pLegend = new QLabel(QStringLiteral("-6 mm                 0                 +6 mm"), this);
    pLegend->setAlignment(Qt::AlignCenter);
    pLegend->setStyleSheet(QStringLiteral("color:#142331; padding:2px; background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #486ff1,stop:0.33 #14c2de,stop:0.5 #33d6a1,stop:0.67 #ffde64,stop:1 #f24024);"));
    pLayout->addWidget(pLegend);
    connect(m_mode, &QComboBox::currentTextChanged, this, [this, pLegend]()
    {
        pLegend->setVisible(m_mode->currentIndex() == 0 || m_mode->currentIndex() == 3);
    });
    pLayout->addWidget(m_status);
    m_status->setWordWrap(true);
    connect(pReset, &QPushButton::clicked, this, [this]()
    {
        if (m_canvas) m_canvas->resetCamera();
    });
    connect(m_gain, &QSlider::valueChanged, this, [this, pFactor](int nGain)
    {
        pFactor->setText(QStringLiteral("%1×").arg(nGain));
        if (m_canvas) m_canvas->setGain(nGain);
    });
    connect(m_mode, &QComboBox::currentTextChanged, this, [this]()
    {
        if (m_canvas) m_canvas->setMode(m_mode->currentIndex());
        refresh();
    });
    connect(&m_poll, &QTimer::timeout, this, &hnSurfacePanel::refresh);
    connect(&m_job, &QFutureWatcher<hnSurfaceMesh>::finished, this, &hnSurfacePanel::finished);
}

hnSurfacePanel::~hnSurfacePanel()
{
    // 任务只持有参数快照和读取缓存，退出前等待本次解码结束。
    m_poll.stop();
    if (m_busy) m_job.waitForFinished();
}

void hnSurfacePanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    // 首次展开时才初始化图形上下文，不改变原有启动路径。
    if (!m_canvas)
    {
        m_canvas = new hnSurfaceCanvas(this);
        static_cast<QVBoxLayout*>(layout())->insertWidget(1, m_canvas, 1);
    }
    m_poll.start(120);
    refresh();
}

void hnSurfacePanel::reset()
{
    // 切换工程或关闭面板时清空旧位置和缓存，后台结果按读取器代次丢弃。
    m_reader.clear();
    m_target = hnSurfaceRequest();
    m_loaded = false;
    m_fine = false;
    if (m_canvas) m_canvas->setMesh(hnSurfaceMesh(), false, false);
}

void hnSurfacePanel::hideEvent(QHideEvent* event)
{
    m_poll.stop();
    reset();
    QWidget::hideEvent(event);
}

void hnSurfacePanel::refresh()
{
    if (!isVisible() || !m_canvas) return;
    hnSurfaceRequest next = m_source();
    if (next.root != m_target.root) reset();
    if (next.root.isEmpty() || next.frames < 1 || !(next.width3d > 0) || !qIsFinite(next.center))
    {
        if (m_reader) reset();
        m_status->setText(QStringLiteral("请打开含三维扫描的工程"));
        return;
    }
    if (!m_reader) m_reader.reset(new hnSurfaceReader());
    // 锁定时保留中心；首尾不足半窗时向内平移，始终显示完整 8 米。
    next.center = qBound(4.0, qRound(next.center * 4) / 4.0, next.frames * 8.0 - 4.0);
    if (!m_follow->isChecked() && !m_target.root.isEmpty()) next.center = m_target.center;
    next.texture = m_mode->currentIndex() == 1;
    if (!next.sameWindow(m_target))
    {
        m_target = next;
        m_idle.restart();
        m_loaded = false;
        m_fine = false;
    }
    // 最多一个在途任务；浏览中仅取最新窗口，停稳后再提交高分辨率网格。
    if (m_busy || m_fine || (m_loaded && m_idle.elapsed() < 330)) return;
    m_running = m_target;
    m_running.fine = m_idle.elapsed() >= 330;
    m_busy = true;
    m_activeReader = m_reader;
    if (!m_loaded) m_status->setText(QStringLiteral("加载中…"));
    const QSharedPointer<hnSurfaceReader> reader = m_reader;
    const hnSurfaceRequest request = m_running;
    m_job.setFuture(QtConcurrent::run([reader, request]() -> hnSurfaceMesh
    {
        return reader->read(request);
    }));
}

void hnSurfacePanel::finished()
{
    m_busy = false;
    // 只接收当前工程、位置、显示模式仍匹配的结果。
    if (!isVisible() || !m_reader || m_activeReader.toStrongRef() != m_reader || !m_target.sameWindow(m_running)) return;
    const hnSurfaceMesh mesh = m_job.result();
    m_fine = m_running.fine || !mesh.error.isEmpty();
    m_loaded = true;
    if (!mesh.error.isEmpty())
    {
        m_canvas->setMesh(hnSurfaceMesh(), false, false);
        m_status->setText(mesh.error);
        return;
    }
    m_canvas->setMesh(mesh, m_running.flipX, m_running.flipY);
    QString qstrInfo = QStringLiteral("三维 %1 – %2 m").arg(m_running.center - 4, 0, 'f', 2).arg(m_running.center + 4, 0, 'f', 2);
    if (mesh.missingTexture) qstrInfo += QStringLiteral(" · 缺图处显示强度");
    if (!m_fine) qstrInfo += QStringLiteral(" · 预览");
    m_status->setText(qstrInfo);
}
