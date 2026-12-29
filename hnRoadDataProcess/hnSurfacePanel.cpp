#include "hnSurfacePanel.h"
#include "hnSurfaceCanvas.h"
#include "hnSurfaceProfile.h"
#include <QtWidgets>
#include <QtConcurrentRun>

hnSurfacePanel::hnSurfacePanel(Source source, QWidget* parent) : QWidget(parent), m_source(source),
    m_range(new QTabBar(this)), m_mode(new QTabBar(this)), m_follow(new QCheckBox(QStringLiteral("跟随"), this)),
    m_status(new QLabel(this)), m_gain(new QSlider(Qt::Horizontal, this)), m_canvas(nullptr),
    m_busy(false), m_loaded(false), m_fine(false), m_profile(new hnSurfaceProfile(this)),
    m_direction(new QTabBar(this)), m_pick(new QToolButton(this)), m_play(new QToolButton(this)),
    m_export(new QToolButton(this)), m_position(new QLabel(this)), m_metric(new QLabel(this)), m_row(2000), m_column(1280),
    m_pendingRow(-1), m_browseTick(-1), m_exporting(false)
{
    // 工具栏只控制本面板，不接管影像视图的病害绘制工具。
    // 两组互斥选项直接显示，窄面板用短标签，保留完整模式名称。
    for (auto* pTabs : { m_mode, m_direction, m_range })
    {
        pTabs->setDrawBase(false);
        pTabs->setExpanding(false);
        pTabs->setUsesScrollButtons(false);
        pTabs->setStyleSheet(QStringLiteral("QTabBar::tab { padding:5px 8px; color:#284767; background:#e1ebf6; border:1px solid #a4bcd4; }"
            "QTabBar::tab:selected { background:#2063a2; border-color:#2063a2; color:white; }"
            "QTabBar::tab:!selected:hover { background:#c7def3; }"));
    }
    m_mode->setObjectName(QStringLiteral("surfaceMode"));
    m_mode->addTab(QStringLiteral("高程"));
    m_mode->addTab(QStringLiteral("纹理"));
    m_mode->addTab(QStringLiteral("强度"));
    m_mode->addTab(QStringLiteral("点云"));
    m_mode->setTabToolTip(0, QStringLiteral("相对高程"));
    m_mode->setTabToolTip(1, QStringLiteral("路面纹理"));
    m_mode->setTabToolTip(2, QStringLiteral("激光强度"));
    m_follow->setChecked(true);
    connect(m_follow, &QCheckBox::toggled, this, [this](bool checked)
    {
        // 手动恢复跟随时立即回到影像中心，无需再滚动一次。
        if (!checked) return;
        m_browseTick = -1;
        refresh();
    });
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
    m_range->setObjectName(QStringLiteral("surfaceRange"));
    for (int length : { 2, 5, 8, 10, 20, 50 })
    {
        int idx = m_range->addTab(QStringLiteral("%1 m").arg(length));
        m_range->setTabData(idx, length);
    }
    m_range->setCurrentIndex(3);
    pLayout->addWidget(m_range);
    connect(m_range, &QTabBar::currentChanged, this, [this]()
    {
        // 切换范围只重定位当前选点，不改变用户的跟随选择。
        if (!m_scan.blocks.isEmpty())
        {
            m_pendingRow = m_scan.start + m_row;
        }
        refresh();
    });
    pLayout->addLayout(pScale);
    // 色阶两端为饱和色，显示毫米值与放大倍率无关。
    auto* pLegend = new QLabel(QStringLiteral("-6 mm                 0                 +6 mm"), this);
    pLegend->setAlignment(Qt::AlignCenter);
    pLegend->setStyleSheet(QStringLiteral("color:#142331; padding:2px; background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #486ff1,stop:0.33 #14c2de,stop:0.5 #33d6a1,stop:0.67 #ffde64,stop:1 #f24024);"));
    pLayout->addWidget(pLegend);
    connect(m_mode, &QTabBar::currentChanged, this, [this, pLegend]()
    {
        pLegend->setVisible(m_mode->currentIndex() == 0 || m_mode->currentIndex() == 3);
    });
    // 断面与模型共用同一窗口；普通浏览时不接管影像点击。
    auto* pTools = new QHBoxLayout();
    m_direction->setObjectName(QStringLiteral("surfaceDirection"));
    m_direction->addTab(QStringLiteral("横断面"));
    m_direction->addTab(QStringLiteral("纵断面"));
    m_pick->setText(QStringLiteral("拾取"));
    m_pick->setStyleSheet(QStringLiteral("QToolButton:checked { background:#2063a2; color:white; }"));
    m_pick->setObjectName(QStringLiteral("surfacePick"));
    m_pick->setCheckable(true);
    m_pick->setToolTip(QStringLiteral("在路面或点云影像中点击定位"));
    m_play->setText(QStringLiteral("扫描"));
    m_play->setObjectName(QStringLiteral("surfacePlay"));
    m_play->setCheckable(true);
    m_export->setText(QStringLiteral("导出 CSV"));
    pTools->addWidget(m_direction);
    pTools->addWidget(m_pick);
    pTools->addWidget(m_play);
    pTools->addStretch();
    pTools->addWidget(m_export);
    pLayout->addLayout(pTools);
    pLayout->addWidget(m_profile);
    pLayout->addWidget(m_position);
    m_metric->setWordWrap(true);
    m_metric->setToolTip(QStringLiteral("轮迹参考列初始距中心约 0.8 m，弦差为局部复核值，非设备车辙结果"));
    m_metric->setStyleSheet(QStringLiteral("font-family:Microsoft YaHei; font-size:13px; color:#086778; font-weight:bold;"));
    m_metric->hide();
    pLayout->addWidget(m_metric);
    pLayout->addWidget(m_status);
    m_position->setObjectName(QStringLiteral("surfacePosition"));
    m_position->setWordWrap(true);
    m_position->setStyleSheet(QStringLiteral("color:#163959; background:#e2edf8; padding:4px 7px;"));
    m_position->setToolTip(QStringLiteral("传感器局部坐标，Z 为原始标定高程"));
    m_scanTimer.setInterval(80);
    connect(&m_scanTimer, &QTimer::timeout, this, &hnSurfacePanel::scanNext);
    connect(m_export, &QToolButton::clicked, this, &hnSurfacePanel::exportSection);
    connect(m_play, &QToolButton::toggled, this, [this](bool bRun)
    {
        m_play->setText(bRun ? QStringLiteral("暂停") : QStringLiteral("扫描"));
        if (bRun) m_scanTimer.start();
        else m_scanTimer.stop();
        updateLinks();
    });
    connect(m_direction, &QTabBar::currentChanged, this, [this]()
    {
        m_play->setChecked(false);
        pick(m_row, m_column);
    });
    connect(m_pick, &QToolButton::toggled, this, [this]() { updateLinks(); });
    m_profile->setObjectName(QStringLiteral("surfaceProfile"));
    m_profile->selected = [this](int nIndex)
    {
        m_play->setChecked(false);
        if (m_direction->currentIndex()) pick(nIndex, m_column);
        else pick(m_row, nIndex);
    };
    clearSection();
    m_status->setWordWrap(true);
    m_status->setStyleSheet(QStringLiteral("font-family:Microsoft YaHei; font-size:13px; color:#355675;"));
    connect(pReset, &QPushButton::clicked, this, [this]()
    {
        if (m_canvas) m_canvas->resetCamera();
    });
    connect(m_gain, &QSlider::valueChanged, this, [this, pFactor](int nGain)
    {
        pFactor->setText(QStringLiteral("%1×").arg(nGain));
        if (m_canvas) m_canvas->setGain(nGain);
    });
    connect(m_mode, &QTabBar::currentChanged, this, [this]()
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
    for (auto& link : m_links)
    {
        delete link.marker.data();
        delete link.line.data();
    }
    if (m_busy) m_job.waitForFinished();
}

void hnSurfacePanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    // 首次展开时才初始化图形上下文，不改变原有启动路径。
    if (!m_canvas)
    {
        m_canvas = new hnSurfaceCanvas(this);
        m_canvas->picked = [this](int nRow, int nColumn)
        {
            m_play->setChecked(false);
            pick(nRow, nColumn);
        };
        static_cast<QVBoxLayout*>(layout())->insertWidget(1, m_canvas, 1);
    }
    m_poll.start(120);
    refresh();
}

void hnSurfacePanel::reset()
{
    // 切换工程或关闭面板时清空旧位置和缓存，后台结果按读取器代次丢弃。
    m_browseTick = -1;
    m_pick->setChecked(false);
    m_profile->reviewMode = -1;
    if (m_canvas) m_canvas->reviewMode = -1;
    m_pendingRow = -1;
    m_row = 2000;
    m_column = 1280;
    clearSection();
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
    if (!isVisible() || !m_canvas || m_exporting) return;
    hnSurfaceRequest next = m_source();
    if (next.root != m_target.root) reset();
    if (next.root.isEmpty() || next.frames < 1 || !(next.width3d > 0) || !qIsFinite(next.center))
    {
        if (m_reader) reset();
        m_status->setText(QStringLiteral("请打开含三维扫描的工程"));
        return;
    }
    if (!m_reader) m_reader.reset(new hnSurfaceReader());
    // 窗口首尾内移，不跨工程。跳转位置按绝对扫描行定位。
    next.length = qMin(m_range->tabData(m_range->currentIndex()).toInt(), next.frames * 8);
    double half = next.length * 0.5;
    // 临时选点保持到影像中心变化；仅用户手动取消跟随时跨滚动保持锁定。
    int tick = qRound(next.center * 4);
    bool moved = tick != m_browseTick;
    m_browseTick = tick;
    if (!m_target.root.isEmpty() && (!m_follow->isChecked() || !moved)) next.center = m_target.center;
    else next.center = tick / 4.0;
    if (m_pendingRow >= 0) next.center = m_pendingRow / 500.0;
    next.center = qBound(half, next.center, next.frames * 8.0 - half);
    if (m_pendingRow >= 0)
    {
        m_row = m_pendingRow - qRound((next.center - half) * 500);
        m_pendingRow = -1;
    }
    else if (m_target.root.isEmpty() || m_target.length != next.length) m_row = next.length * 250;
    next.outlines = m_target.outlines;
    next.linear = m_target.linear;
    next.texture = m_mode->currentIndex() == 1;
    if (!next.sameWindow(m_target))
    {
        clearSection();
        m_target = next;
        m_idle.restart();
        m_loaded = false;
        m_fine = false;
    }
    updateLinks();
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
    m_scan = mesh.scan;
    m_play->setEnabled(true);
    m_direction->setEnabled(true);
    m_pick->setEnabled(true);
    pick(m_row, m_column);
    QString qstrInfo = QStringLiteral("三维 %1 – %2 m").arg(m_running.center - m_running.length * 0.5, 0, 'f', 2).arg(m_running.center + m_running.length * 0.5, 0, 'f', 2);
    if (mesh.missingTexture) qstrInfo += QStringLiteral(" · 缺图处显示强度");
    if (!m_fine) qstrInfo += QStringLiteral(" · 预览");
    if (!mesh.estimate.isEmpty()) qstrInfo += QStringLiteral("\n") + mesh.estimate;
    m_status->setText(qstrInfo);
}

void hnSurfacePanel::clearSection()
{
    // 断面不可跨工程或窗口复用，加载期间禁用导出。
    m_play->setChecked(false);
    m_play->setEnabled(false);
    m_direction->setEnabled(false);
    m_export->setEnabled(false);
    m_pick->setEnabled(false);
    m_position->clear();
    m_metric->hide();
    m_scan = hnSurfaceScan();
    m_profile->showSection(m_scan, 0, 0, false, false);
    if (m_canvas) m_canvas->setSection(-1, -1, false);
    for (auto& link : m_links)
    {
        if (link.marker) link.marker->hide();
        if (link.line) link.line->hide();
    }
}

void hnSurfacePanel::pick(int nRow, int nColumn)
{
    // 输入为窗口内原始扫描行列，三个视图和曲线共用一个选点。
    if (m_scan.blocks.isEmpty() || nRow < 0 || nRow >= m_scan.lines || nColumn < 0 || nColumn >= 2560) return;
    m_row = nRow;
    m_column = nColumn;
    const bool bLong = m_direction->currentIndex() == 1;
    m_profile->showSection(m_scan, nRow, nColumn, bLong, m_target.flipX);
    m_canvas->setSection(nRow, nColumn, bLong);
    const auto sample = m_scan.sample(nRow, nColumn);
    // 桩号和采集距离含义不同，先按毫米取整再拆分公里，避免出现 Kxxx+1000。
    double dMeters = (m_scan.start + nRow + 0.5) / 500.0;
    double dStation = stationAt ? stationAt(dMeters) : qQNaN();
    QString qstrStation = QStringLiteral("—");
    if (qIsFinite(dStation))
    {
        qint64 nMm = qRound64(qAbs(dStation) * 1000);
        qstrStation = QStringLiteral("K%1+%2.%3").arg(nMm / 1000000, 3, 10, QLatin1Char('0'))
            .arg(nMm / 1000 % 1000, 3, 10, QLatin1Char('0')).arg(nMm % 1000, 3, 10, QLatin1Char('0'));
        if (dStation < 0) qstrStation.prepend(QLatin1Char('-'));
    }
    QString qstrText = QStringLiteral("%1 m    Y 桩号 %2\n").arg(dMeters, 0, 'f', 3).arg(qstrStation);
    if (sample.valid)
    {
        qstrText += QStringLiteral("X %1 mm    Z %2 mm").arg(sample.x, 0, 'f', 1).arg(sample.z, 0, 'f', 1);
    }
    else qstrText += QStringLiteral("无有效回波");
    m_position->setText(qstrText);
    m_export->setEnabled(m_profile->hasData());
    if (report)
    {
        // 只增加一次人工里程差，IRM 与二维均使用工程编码距离。
        m_metric->setText(report(dMeters + m_target.diff, m_scan.start / 500.0 + m_target.diff, m_target.length));
        m_metric->setVisible(!m_metric->text().isEmpty());
    }
    updateLinks();
}

void hnSurfacePanel::refreshMetric(int mode)
{
    // 切换指标时保留用户当前行列，更新参考线与区间读数。
    if (!isVisible() || !m_canvas) return;
    m_canvas->reviewMode = m_profile->reviewMode = mode;
    m_direction->setCurrentIndex(mode == 0 || mode == 5 ? 0 : 1);
    if (!m_scan.blocks.isEmpty()) pick(m_row,m_column);
}

void hnSurfacePanel::selectOutline(const QVector<QPolygon>& shapes, bool linear)
{
    // 仅在分析面板展开时复核所选病害，不改工程标注或数据库面积。
    if (!isVisible()) return;
    refresh();
    if (m_target.root.isEmpty()) return;
    if (m_target.outlines == shapes && m_target.linear == linear) return;
    m_target.outlines = shapes;
    m_target.linear = linear;
    m_fine = m_loaded = false;
    m_idle.restart();
    QRect bounds;
    for (const auto& shape : shapes) bounds |= shape.boundingRect();
    if (bounds.isValid() && bounds.center().y() >= 0 && bounds.center().y() < m_target.frames * 4000)
    {
        m_pick->setChecked(false);
        m_play->setChecked(false);
        m_pendingRow = bounds.center().y();
        m_column = qBound(0,bounds.center().x(),2559);
    }
    refresh();
}

void hnSurfacePanel::seekMetric(double dmi, int mode, int channel)
{
    // 曲线跳转临时定位断面；没有扫描覆盖时不把影像外的记录吸附到边缘。
    if (!isVisible() || !m_canvas) return;
    refresh();
    double meters = dmi - m_target.diff;
    m_play->setChecked(false);
    if (meters < 0 || meters >= m_target.frames * 8.0)
    {
        // 避免关联到上一次有效网格。
        m_pick->setChecked(false);
        m_metric->setText(QStringLiteral("当前指标超出三维覆盖范围"));
        m_metric->show();
        return;
    }
    m_canvas->reviewMode = m_profile->reviewMode = mode;
    m_direction->setCurrentIndex(mode == 0 || mode == 5 ? 0 : 1);
    // 左右轮迹为浏览参考位置，用户仍可在模型上精确重选。
    if (!m_target.outlines.isEmpty())
    {
        m_target.outlines.clear();
        m_fine = m_loaded = false;
        m_idle.restart();
    }
    m_column = 1280;
    if (channel >= 0 && channel < 2 && mode < 4)
    {
        int delta = qRound(0.8 * 2560 / m_target.width3d);
        m_column += (channel == 0) != m_target.flipX ? -delta : delta;
        m_column = qBound(0,m_column,2559);
    }
    m_pendingRow = qFloor(meters * 500);
    refresh();
    m_pick->setChecked(true);
    if (!m_scan.blocks.isEmpty()) pick(m_row,m_column);
}

void hnSurfacePanel::scanNext()
{
    // 横断面沿里程前进，纵断面按显示方向逐列平移。
    if (m_direction->currentIndex() == 0) pick((m_row + 20) % m_scan.lines, m_column);
    else pick(m_row, (m_column + (m_target.flipX ? 2550 : 10)) % 2560);
}

void hnSurfacePanel::exportSection()
{
    // 暂停扫描并固定数据快照，避免文件对话框期间路段被替换。
    m_play->setChecked(false);
    QScopedValueRollback<bool> guard(m_exporting, true);
    QString qstrName = QStringLiteral("%1_%2_%3.csv").arg(m_direction->tabText(m_direction->currentIndex())).arg(m_scan.start + m_row).arg(m_column);
    QString qstrPath = QFileDialog::getSaveFileName(this, QStringLiteral("导出断面"), qstrName, QStringLiteral("CSV (*.csv)"));
    if (!qstrPath.isEmpty() && !m_profile->saveCsv(qstrPath))
    {
        QMessageBox::warning(this, QStringLiteral("导出断面"), QStringLiteral("无法写入文件"));
    }
}

void hnSurfacePanel::bindImage(const hnSurfaceLink& link)
{
    // SDK 视口可能在首次打开工程时才创建，延迟绑定。
    m_links.append(link);
}

void hnSurfacePanel::updateLinks()
{
    // 扫描和拾取共用断面线，只有拾取模式接管左键。
    for (auto& link : m_links)
    {
        if (!link.owner) continue;
        if (!link.viewport)
        {
            auto* pView = qobject_cast<QGraphicsView*>(link.owner.data());
            if (!pView) pView = link.owner->findChild<QGraphicsView*>(QStringLiteral("sdkImageView"));
            if (!pView) continue;
            link.viewport = pView->viewport();
            link.viewport->installEventFilter(this);
            link.line = new QFrame(link.viewport);
            link.line->setObjectName(QStringLiteral("surfaceLine"));
            link.line->setAttribute(Qt::WA_TransparentForMouseEvents);
            link.line->setStyleSheet(QStringLiteral("QFrame#surfaceLine { background:#ffbd28; border:1px solid #302617; }"));
            link.marker = new QLabel(link.viewport);
            link.marker->setAttribute(Qt::WA_TransparentForMouseEvents);
            link.marker->setFixedSize(18, 18);
            link.marker->setStyleSheet(QStringLiteral("background:rgba(255,186,36,110);border:3px solid #ffb820;border-radius:9px;"));
        }
        if ((!m_pick->isChecked() && !m_play->isChecked()) || m_scan.blocks.isEmpty() || !link.viewport->isVisible())
        {
            link.line->hide();
            link.marker->hide();
            continue;
        }
        QPoint pos;
        bool bVisible = link.locate((m_scan.start + m_row + 0.5) / 500.0, m_column, pos);
        updateLine(link, bVisible);
        if (!bVisible || !m_pick->isChecked())
        {
            link.marker->hide();
            continue;
        }
        link.marker->move(pos - QPoint(9, 9));
        link.marker->raise();
        link.marker->show();
    }
}

void hnSurfacePanel::updateLine(const hnSurfaceLink& link, bool bPointVisible)
{
    // 按实际断面范围反投影，复用两幅影像各自的镜像、里程差及宽度裁剪。
    bool bLong = m_direction->currentIndex() == 1;
    int nCount = bLong ? m_scan.lines : 2560;
    int nAnchor = bLong ? m_row : m_column;
    auto locate = [&](int nIndex, QPoint& pos)
    {
        int nRow = bLong ? nIndex : m_row;
        int nColumn = bLong ? m_column : nIndex;
        return link.locate((m_scan.start + nRow + 0.5) / 500.0, nColumn, pos);
    };

    // 拾取点可能位于视口外，此时沿断面寻找仍落在影像内的采样点。
    QPoint pos;
    if (!bPointVisible)
    {
        for (nAnchor = 0; nAnchor < nCount; nAnchor += 32)
        {
            if (locate(nAnchor, pos)) break;
        }
        if (nAnchor >= nCount)
        {
            link.line->hide();
            return;
        }
    }

    // 从可见点向两端二分定位边界，缩放后不把线延伸到影像外的空白处。
    QPoint ends[2];
    for (int i = 0; i < 2; i++)
    {
        int nInside = nAnchor;
        int nOutside = i == 0 ? -1 : nCount;
        while (qAbs(nOutside - nInside) > 1)
        {
            int nMid = (nInside + nOutside) / 2;
            if (locate(nMid, pos)) nInside = nMid;
            else nOutside = nMid;
        }
        locate(nInside, ends[i]);
    }
    QRect rect = QRect(ends[0], ends[1]).normalized();
    if (bLong) rect.adjust(-1, 0, 1, 0);
    else rect.adjust(0, -1, 0, 1);
    link.line->setGeometry(rect);
    link.line->raise();
    link.line->show();
}

bool hnSurfacePanel::eventFilter(QObject* watched, QEvent* event)
{
    // 关闭拾取时所有操作原样传给病害工具，只处理已绑定视口的左键。
    if (!isVisible() || !m_pick->isChecked() || !m_pick->isEnabled()) return false;
    if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonRelease &&
        event->type() != QEvent::MouseButtonDblClick && event->type() != QEvent::MouseMove) return false;
    auto* pMouse = static_cast<QMouseEvent*>(event);
    for (const auto& link : m_links)
    {
        if (link.viewport != watched) continue;
        if (event->type() == QEvent::MouseMove) return pMouse->buttons().testFlag(Qt::LeftButton);
        if (pMouse->button() != Qt::LeftButton) return false;
        if (event->type() != QEvent::MouseButtonPress || !link.owner || m_scan.blocks.isEmpty()) return true;
        double dMeters = 0;
        int nColumn = 0;
        m_play->setChecked(false);
        if (!link.sample(pMouse->pos(), dMeters, nColumn) || dMeters < 0 || dMeters >= m_target.frames * 8.0)
        {
            m_position->setText(QStringLiteral("所选位置超出扫描范围"));
            return true;
        }
        const int nGlobal = qFloor(dMeters * 500);
        if (nGlobal >= m_scan.start && nGlobal < m_scan.start + m_scan.lines) pick(nGlobal - m_scan.start, nColumn);
        else
        {
            m_pendingRow = nGlobal;
            m_column = nColumn;
            refresh();
        }
        return true;
    }
    return false;
}
