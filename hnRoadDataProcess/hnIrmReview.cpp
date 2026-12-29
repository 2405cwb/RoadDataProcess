#include "hnIrmReview.h"
#include <cmath>

int hnIrmSeries::key(double dmi) const
{
    // 区间左闭右开；车辙是每十厘米一个实测断面。
    int mm = qFloor(dmi * 1000+0.000001);
    if (step == 100) return qRound(dmi * 10) * 100;
    return qFloor(mm / 10000.0) * 10000;
}

double hnIrmSeries::score(int index) const
{
    // 构造深度筛低值，坡度和曲率筛绝对值，其余比较大值。
    double best = -qInf();
    for (double value : records.value(index))
    {
        if (!qIsFinite(value)) continue;
        best = qMax(best, lower ? -value : qAbs(value));
    }
    return best;
}

int hnIrmSeries::extreme(int begin, int end) const
{
    // 不在缺测区间内插峰值。
    int result = -1;
    double best = -qInf();
    for (auto it = records.lowerBound(begin); it != records.end() && it.key() < end; it++)
    {
        double value = score(it.key());
        if (value <= best) continue;
        result = it.key();
        best = value;
    }
    return result;
}

hnIrmReview::hnIrmReview(QWidget* parent) : QWidget(parent),
    m_data(), m_tabs(new QTabBar(this)), m_spans(new QTabBar(this)), m_value(new QLabel(this)),
    m_count(new QLabel(this)), m_limit(new QDoubleSpinBox(this)), m_chart(new QWidget(this)),
    m_prev(new QToolButton(this)), m_next(new QToolButton(this)), m_peak(new QToolButton(this)),
    m_ranges(), m_dmi(0), m_start(0), m_length(10), m_diff(0)
{
    // 阈值仅用于筛选，不修改评价参数。
    m_data = {
        { QStringLiteral("车辙"), QStringLiteral("mm"), 100, 15, false, {} },
        { QStringLiteral("平整度"), QStringLiteral("m/km"), 10000, 4, false, {} },
        { QStringLiteral("构造"), QStringLiteral("mm"), 10000, 0.5, true, {} },
        { QStringLiteral("磨耗 MPD"), QStringLiteral("mm"), 10000, 0.5, true, {} },
        { QStringLiteral("纵坡"), QStringLiteral("%"), 10000, 5, false, {} },
        { QStringLiteral("横坡"), QStringLiteral("%"), 10000, 4, false, {} },
        { QStringLiteral("曲率"), QStringLiteral("1/km"), 10000, 2, false, {} }
    };
    setObjectName(QStringLiteral("irmReview"));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(QStringLiteral("QWidget#irmReview{background:#f5f8fc;} QWidget{font-family:Microsoft YaHei; font-size:13px;} QTabBar::tab{padding:6px 8px;color:#374e69;background:#e4edf6;}"
        "QTabBar::tab:selected{background:#135c89;color:white;} QToolButton{background:white;border:1px solid #bacdde;border-radius:4px;padding:4px;color:#16486b;}"
        "QToolButton:hover{background:#def2fa;} QToolButton:disabled{color:#96aabd;} QLabel{color:#193957;}"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8,6,8,6);
    layout->setSpacing(5);
    m_tabs->setExpanding(false);
    m_tabs->setDrawBase(false);
    for (const auto& series : m_data) m_tabs->addTab(series.name);
    layout->addWidget(m_tabs);
    auto* row = new QHBoxLayout();
    m_spans->setExpanding(false);
    m_spans->setDrawBase(false);
    for (int meters : { 50, 100, 500, 1000 }) m_spans->addTab(QStringLiteral("%1 m").arg(meters));
    m_spans->setCurrentIndex(1);
    row->addWidget(m_spans,1);
    auto* calc = new QToolButton(this);
    calc->setText(QStringLiteral("IRM 计算"));
    auto* save = new QToolButton(this);
    save->setText(QStringLiteral("导出"));
    auto* marks = new QToolButton(this);
    marks->setText(QStringLiteral("标记管理"));
    connect(marks,&QToolButton::clicked,this,[this]() { if (mark) mark(); });
    row->addWidget(marks);
    row->addWidget(save);
    row->addWidget(calc);
    layout->addLayout(row);
    m_value->setWordWrap(true);
    m_value->setStyleSheet(QStringLiteral("font-size:14px; padding:4px 0;"));
    layout->addWidget(m_value);
    m_chart->setObjectName(QStringLiteral("irmPlot"));
    m_chart->setMinimumSize(240,128);
    m_chart->installEventFilter(this);
    m_chart->setCursor(Qt::CrossCursor);
    layout->addWidget(m_chart,1);
    auto* tools = new QHBoxLayout();
    m_limit->setToolTip(QStringLiteral("巡检筛选值，非评定标准"));
    m_limit->setRange(0,999);
    m_limit->setDecimals(2);
    m_limit->setSingleStep(0.1);
    m_prev->setText(QStringLiteral("上一处"));
    m_next->setText(QStringLiteral("下一处"));
    m_peak->setText(QStringLiteral("窗内峰值"));
    tools->addWidget(m_limit);
    tools->addWidget(m_count);
    tools->addStretch();
    tools->addWidget(m_prev);
    tools->addWidget(m_next);
    tools->addWidget(m_peak);
    layout->addLayout(tools);
    connect(m_tabs,&QTabBar::currentChanged,this,[this]()
    {
        rebuild();
        if (changed) changed(m_tabs->currentIndex());
    });
    connect(m_spans,&QTabBar::currentChanged,this,[this]() { m_chart->update(); });
    connect(m_limit, QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this](double value)
    {
        m_data[m_tabs->currentIndex()].threshold = value;
        rebuild();
    });
    connect(m_prev,&QToolButton::clicked,this,[this]() { navigate(-1); });
    connect(m_next,&QToolButton::clicked,this,[this]() { navigate(1); });
    connect(m_peak,&QToolButton::clicked,this,[this]()
    {
        const auto& series = m_data.at(m_tabs->currentIndex());
        double offset = m_tabs->currentIndex() >= 4 ? m_diff : 0;
        int begin = qRound((m_start-offset) * 1000);
        int end = qRound((m_start-offset + m_length) * 1000);
        if (series.step > 100) begin = series.key(m_start-offset);
        seek(series.extreme(begin,end));
    });
    connect(calc,&QToolButton::clicked,this,[this]() { if (calculate) calculate(); });
    connect(save,&QToolButton::clicked,this,&hnIrmReview::exportRows);
    rebuild();
}

void hnIrmReview::load(const QString& root, const QString& iri, double diff)
{
    // 工程切换或重算后重建索引，不复用上一个工程的游标。
    for (auto& series : m_data) series.records.clear();
    m_diff = diff;
    m_dmi = m_start = 0;
    if (!root.isEmpty())
    {
        for (int mode = 1; mode <= 3 && !iri.isEmpty(); mode++)
        {
            QStringList names = { QString(), QStringLiteral("IRI"), QStringLiteral("MTD"), QStringLiteral("MPD") };
            for (int side = 0; side < (mode == 1 ? 2 : 3); side++)
            {
                QString folder = mode == 1 ? QStringLiteral("DAQ") : QStringLiteral("Laser");
                QFile file(QDir(iri).filePath(folder + QString::number(side) + "/" + names[mode] + "_10m.txt"));
                if (!file.open(QIODevice::ReadOnly)) continue;
                while (!file.atEnd())
                {
                    auto fields = file.readLine().simplified().split(' ');
                    bool ok = false;
                    int id = fields.value(0).toInt(&ok);
                    if (!ok || id < 1 || id > 214748) continue;
                    double value = fields.value(1).toDouble(&ok);
                    if (!ok || !qIsFinite(value) || value < 0) continue;
                    auto& values = m_data[mode].records[(id - 1) * 10000];
                    if (values.isEmpty()) values.fill(qQNaN(),3);
                    values[side] = value;
                }
            }
        }
        // 首列厘米；四列依次是距离、左、综合、右。单通道文件按相机分侧。
        for (int side = 0; side < 2; side++)
        {
            QFile rut(QDir(root).filePath(QStringLiteral("RUT/camera%1/orirut.txt").arg(side)));
            if (!rut.open(QIODevice::ReadOnly)) continue;
            while (!rut.atEnd())
            {
                auto fields = rut.readLine().trimmed().split(',');
                if (fields.size() != 2 && fields.size() != 4) continue;
                bool ok = false;
                int cm = fields[0].toInt(&ok);
                if (!ok || cm < 0 || cm > 214748364) continue;
                for (int i = 1; i < fields.size(); i += 2)
                {
                    double value = fields[i].toDouble(&ok);
                    if (!ok || !qIsFinite(value) || value < 0) continue;
                    auto& values = m_data[0].records[cm * 10];
                    if (values.isEmpty()) values.fill(qQNaN(),2);
                    int channel = fields.size() == 2 ? side : i / 2;
                    if (!qIsFinite(values[channel])) values[channel] = value;
                }
            }
        }
        // 几何结果使用扫描里程，按各自质量位屏蔽无效结果。
        QMap<int,QList<QByteArray>> quality;
        QFile flags(QDir(root).filePath(QStringLiteral("Geoalig_10m.quality.csv")));
        if (flags.open(QIODevice::ReadOnly))
        {
            while (!flags.atEnd())
            {
                auto f = flags.readLine().trimmed().split(',');
                bool ok = false;
                int key = qRound(f.value(0).toDouble(&ok) * 1000);
                if (ok) quality.insert(key,f);
            }
        }
        QFile geo(QDir(root).filePath(QStringLiteral("Geoalig_10m.txt")));
        if (geo.open(QIODevice::ReadOnly))
        {
            while (!geo.atEnd())
            {
                auto f = geo.readLine().trimmed().split(',');
                bool ok = false;
                int key = qRound(f.value(0).toDouble(&ok) * 1000);
                if (!ok || key < 0) continue;
                for (int i = 1; i <= 3; i++)
                {
                    if (flags.exists() && quality.value(key).value(i) != "1") continue;
                    double value = f.value(i).toDouble(&ok);
                    if (ok && qIsFinite(value)) m_data[i == 1 ? 6 : i + 2].records[key] = QVector<double>{value * (i == 1 ? 1000 : 100)};
                }
            }
        }
    }
    rebuild();
}

void hnIrmReview::track(double dmi, double start, double length)
{
    // 影像和三维仅刷新游标，不回发跳转。
    m_dmi = dmi;
    m_start = start;
    m_length = length;
    refresh();
}

void hnIrmReview::selectSpan(int meters)
{
    // 保留旧窗口按米指定趋势跨度的入口。
    m_spans->setTabText(m_spans->currentIndex(),QStringLiteral("%1 m").arg(qBound(10,meters,10000)));
    m_chart->update();
}

int hnIrmReview::span() const
{
    // 趋势图以米显示，内部按毫米寻址。
    return m_spans->tabText(m_spans->currentIndex()).section(' ',0,0).toInt() * 1000;
}

int hnIrmReview::left() const
{
    // 工程开头不留负里程。
    return qMax(0,qRound(m_dmi * 1000) - span()/2);
}

QRect hnIrmReview::plot() const
{
    // 预留刻度和单位。
    return m_chart->rect().adjusted(52,12,-18,-28);
}

QString hnIrmReview::summary(double dmi) const
{
    // 点测仅显示最近原始断面，区间值明确标出范围。
    const auto& s = m_data.at(m_tabs->currentIndex());
    double offset = m_tabs->currentIndex() >= 4 ? m_diff : 0;
    int key = s.key(dmi - offset);
    QString text = QStringLiteral("%1  %2").arg(s.name).arg(key/1000.0 + offset,0,'f',1);
    if (s.step > 100) text += QStringLiteral("–%1").arg(key/1000.0 + offset + 10,0,'f',1);
    text += QStringLiteral(" m   ");
    auto values = s.records.value(key);
    if (values.isEmpty()) return text + QStringLiteral("无数据");
    QStringList labels = { QStringLiteral("左"), QStringLiteral("右"), QStringLiteral("中") };
    for (int i = 0; i < values.size(); i++)
    {
        if (!qIsFinite(values[i])) continue;
        if (values.size() > 1) text += labels[i];
        text += QString::number(values[i],'f',2) + "  ";
    }
    return text + s.unit;
}

void hnIrmReview::refresh()
{
    // 三个通道颜色与曲线保持一致。
    const auto& s = m_data.at(m_tabs->currentIndex());
    QString text = summary(m_dmi);
    QStringList colors = { "#00788b", "#bc5320", "#7253ad" };
    QStringList names = { QStringLiteral("左"),QStringLiteral("右"),QStringLiteral("中") };
    for (int i = 0; i < 3; i++) text.replace(names[i],QStringLiteral("<b style='color:%1'> ● %2</b>").arg(colors[i],names[i]));
    m_value->setText(text + QStringLiteral("　 ·　DMI %1 m").arg(m_dmi,0,'f',2));
    int key = s.key(m_dmi - (m_tabs->currentIndex() >= 4 ? m_diff : 0));
    int current = 0;
    for (int i = 0; i < m_ranges.size(); i++)
    {
        if (key >= m_ranges[i].first && key <= m_ranges[i].second) current = i + 1;
    }
    QString count = QStringLiteral("%1 处").arg(m_ranges.size());
    // 区间未覆盖的首尾位置仍保留原始 DMI。
    if (current)
    {
        count.prepend(QStringLiteral("%1 / ").arg(current));
        auto range = m_ranges[current-1];
        double offset = m_tabs->currentIndex() >= 4 ? m_diff : 0;
        m_count->setToolTip(QStringLiteral("DMI %1 – %2 m").arg(range.first/1000.0+offset,0,'f',2)
            .arg(range.second/1000.0+offset+(s.step==100 ? 0 : 10),0,'f',2));
    }
    else m_count->setToolTip(QString());
    m_count->setMinimumWidth(m_count->fontMetrics().width(count)+8);
    m_count->setText(count);
    m_chart->update();
}

void hnIrmReview::rebuild()
{
    // 合并连续超阈值记录，缺失里程打断异常段。
    const auto& s = m_data.at(m_tabs->currentIndex());
    QSignalBlocker guard(m_limit);
    m_limit->setPrefix(s.lower ? QStringLiteral("≤ ") : m_tabs->currentIndex() >= 4 ? QStringLiteral("|值| ≥ ") : QStringLiteral("≥ "));
    m_limit->setValue(s.threshold);
    m_limit->setSuffix(" " + s.unit);
    m_ranges.clear();
    for (auto it = s.records.begin(); it != s.records.end(); it++)
    {
        if (s.score(it.key()) < (s.lower ? -s.threshold : s.threshold)) continue;
        if (m_ranges.isEmpty() || m_ranges.last().second + s.step != it.key()) m_ranges.append(qMakePair(it.key(),it.key()));
        else m_ranges.last().second = it.key();
    }
    m_prev->setEnabled(!m_ranges.isEmpty());
    m_next->setEnabled(!m_ranges.isEmpty());
    m_peak->setEnabled(!s.records.isEmpty());
    m_peak->setText(s.lower ? QStringLiteral("窗内最低") : QStringLiteral("窗内峰值"));
    refresh();
}

void hnIrmReview::navigate(int delta)
{
    // 逐段循环巡检，直接定位该段最不利值。
    if (m_ranges.isEmpty()) return;
    const auto& s = m_data.at(m_tabs->currentIndex());
    int key = s.key(m_dmi - (m_tabs->currentIndex() >= 4 ? m_diff : 0));
    int idx = delta > 0 ? 0 : m_ranges.size() - 1;
    for (int i = 0; i < m_ranges.size(); i++)
    {
        if (delta > 0 && m_ranges[i].first > key)
        {
            idx = i;
            break;
        }
        if (delta < 0 && m_ranges[i].second < key) idx = i;
    }
    seek(s.extreme(m_ranges[idx].first,m_ranges[idx].second+1));
}

void hnIrmReview::seek(int key)
{
    // 点测跳断面，十米指标跳区间中心。通道只标识来源，不推算测头位置。
    const auto& s = m_data.at(m_tabs->currentIndex());
    if (!s.records.contains(key))
    {
        m_value->setText(QStringLiteral("所选范围无有效记录"));
        return;
    }
    int channel = -1;
    auto values = s.records.value(key);
    for (int i = 0; i < values.size(); i++)
    {
        if ((s.lower ? -values[i] : qAbs(values[i])) == s.score(key)) channel = i;
    }
    double pos = key/1000.0 + (s.step > 100 ? 5 : 0) + (m_tabs->currentIndex() >= 4 ? m_diff : 0);
    track(pos,pos-m_length/2,m_length);
    if (jump) jump(pos,m_tabs->currentIndex(),channel);
}

bool hnIrmReview::eventFilter(QObject* watched, QEvent* event)
{
    // 高密度车辙数据按点击像素覆盖的里程优先命中峰值。
    if (watched != m_chart) return false;
    if (event->type() == QEvent::Paint)
    {
        QPainter painter(m_chart);
        paintChart(painter);
        return true;
    }
    if (event->type() != QEvent::MouseButtonPress) return false;
    auto* mouse = static_cast<QMouseEvent*>(event);
    QRect box = plot();
    if (mouse->button() != Qt::LeftButton || !box.contains(mouse->pos())) return false;
    int mm = left() + qRound((mouse->x()-box.x()) * double(span()) / box.width());
    if (m_tabs->currentIndex() >= 4) mm -= qRound(m_diff*1000);
    const auto& s = m_data.at(m_tabs->currentIndex());
    int radius = qMax(50,span()/box.width()/2);
    if (s.step == 100) seek(s.extreme(mm-radius,mm+radius+1));
    else seek(s.key(mm/1000.0));
    return true;
}

void hnIrmReview::paintChart(QPainter& p)
{
    // 可见窗口内绘制原始记录，十米值用阶梯线，缺测不跨接。
    QRect box = plot();
    p.fillRect(m_chart->rect(), Qt::white);
    const auto& s = m_data.at(m_tabs->currentIndex());
    int offset = m_tabs->currentIndex() >= 4 ? qRound(m_diff * 1000) : 0;
    auto first = s.records.lowerBound(left()-offset-s.step);
    auto last = s.records.upperBound(left()+span()-offset);
    double low = 0, high = 0;
    for (auto i = first; i != last; i++)
    {
        for (double v : i.value()) if (qIsFinite(v))
        {
            high = qMax(high,v);
            low = qMin(low,v);
        }
    }
    high += qMax(0.01,(high-low)*0.1);
    auto x = [&](double mm) { return box.left() + (mm-left()) * box.width()/span(); };
    auto y = [&](double v) { return box.top() + (high-v)*box.height()/(high-low); };
    QFont font = p.font();
    font.setPixelSize(13);
    p.setFont(font);
    for (int i = 0; i <= 4; i++)
    {
        double val = low + (high-low)*i/4;
        int px = box.left() + box.width()*i/4;
        p.setPen(QColor("#dfebf1"));
        p.drawLine(box.left(),int(y(val)),box.right(),int(y(val)));
        p.setPen(QColor("#4a6479"));
        p.drawText(QRect(0,int(y(val))-10,47,20),Qt::AlignRight|Qt::AlignVCenter,QString::number(val,'f',high-low < 2 ? 2 : 1));
        p.drawText(QRect(qMin(px-32,m_chart->width()-68),box.bottom()+4,68,22),Qt::AlignCenter,QString::number((left()+span()*i/4)/1000.0,'f',1));
    }
    if (first != last && first.key() + s.step <= left()-offset) first++;
    if (first == last)
    {
        p.drawText(box,Qt::AlignCenter,QStringLiteral("当前范围无%1数据").arg(s.name));
        return;
    }
    p.setClipRect(box);
    p.fillRect(QRectF(x(m_start*1000),box.top(),m_length*1000*box.width()/span(),box.height()),QColor("#d8edf9"));
    p.setRenderHint(QPainter::Antialiasing);
    QColor colors[] = { QColor("#00788b"), QColor("#bc5320"), QColor("#7253ad") };
    for (int side = 0; side < 3; side++)
    {
        QPainterPath path;
        int previous = -100000;
        for (auto i = first; i != last; i++)
        {
            double val = i.value().value(side,qQNaN());
            if (!qIsFinite(val)) continue;
            QPointF pos(x(i.key()+offset),y(val));
            if (previous + s.step == i.key()) path.lineTo(pos);
            else path.moveTo(pos);
            if (s.step > 100) path.lineTo(x(i.key()+offset+s.step),pos.y());
            previous = i.key();
        }
        p.setPen(QPen(colors[side],1.7));
        p.drawPath(path);
    }
    p.setPen(QPen(QColor("#c14549"),1,Qt::DashLine));
    p.drawLine(QPointF(box.left(),y(s.threshold)),QPointF(box.right(),y(s.threshold)));
    if (m_tabs->currentIndex() >= 4)
        p.drawLine(QPointF(box.left(),y(-s.threshold)),QPointF(box.right(),y(-s.threshold)));
    p.setPen(QPen(QColor("#153858"),2));
    p.drawLine(QPointF(x(m_dmi*1000),box.top()),QPointF(x(m_dmi*1000),box.bottom()));
}

void hnIrmReview::exportRows()
{
    // 导出筛选后的异常段和实际峰值位置，保留左右原始读数。
    QString path = QFileDialog::getSaveFileName(this,QStringLiteral("导出异常区间"),QStringLiteral("IRM.csv"),QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly))
    {
        QTextStream out(&file);
        out.setCodec("UTF-8");
        out.setGenerateByteOrderMark(true);
        out.setRealNumberPrecision(12);
        out << "metric,unit,start_m,end_m,peak_m,left_or_value,right,center\n";
        const auto& s = m_data.at(m_tabs->currentIndex());
        double offset = m_tabs->currentIndex() >= 4 ? m_diff : 0;
        for (auto range : m_ranges)
        {
            int key = s.extreme(range.first,range.second+1);
            out << s.name << ',' << s.unit << ',' << range.first/1000.0+offset << ',' << range.second/1000.0+offset+(s.step>100 ? 10 : 0)
                << ',' << key/1000.0+offset+(s.step>100 ? 5 : 0);
            for (int i = 0; i < 3; i++)
            {
                double v = s.records.value(key).value(i,qQNaN());
                out << ',';
                if (qIsFinite(v)) out << v;
            }
            out << '\n';
        }
        out.flush();
        if (file.commit()) return;
    }
    QMessageBox::warning(this,QStringLiteral("导出异常区间"),QStringLiteral("文件写入失败"));
}
