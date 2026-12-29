#include "hnSurfaceProfile.h"
#include <QMouseEvent>
#include <QtMath>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

hnSurfaceProfile::hnSurfaceProfile(QWidget* parent) : QWidget(parent), m_other(), m_row(0), m_column(0),
    m_long(false), m_flip(false), m_left(0), m_right(1), m_low(0), m_high(1)
{
    // 保留轴刻度空间，窄停靠区也能显示。
    setMinimumHeight(130);
    setMaximumHeight(195);
    setCursor(Qt::CrossCursor);
}

QRect hnSurfaceProfile::plot() const
{
    // 左侧为毫米刻度，底部为横向坐标或三维采集距离。
    return rect().adjusted(62, 22, -15, -30);
}

double hnSurfaceProfile::axis(int nIndex) const
{
    // 横向使用逐点标定 X，不能用等宽像素代替。
    if (m_long) return (m_scan.start + nIndex + 0.5) / 500.0;
    return m_values.at(nIndex).x / 1000.0;
}

void hnSurfaceProfile::showSection(const hnSurfaceScan& scan, int nRow, int nColumn, bool bLong, bool bFlipX)
{
    // 每次只采样一条断面，不展开整块点云；无效回波不连线。
    m_scan = scan;
    m_row = nRow;
    m_column = nColumn;
    m_long = bLong;
    m_flip = !bLong && bFlipX;
    m_values.clear();
    m_other.clear();
    if (!scan.blocks.isEmpty())
    {
        const int nSize = bLong ? scan.lines : 2560;
        m_values.reserve(nSize);
        m_low = m_left = 1e10;
        m_high = m_right = -1e10;
        for (int i = 0; i < nSize; i++)
        {
            const auto sample = bLong ? scan.sample(i, nColumn) : scan.sample(nRow, i);
            m_values.append(sample);
            // 以当前列的对称列作为比较测线，并非设备实际轮迹坐标。
            if (bLong && reviewMode >= 1 && reviewMode <= 3)
            {
                auto other = scan.sample(i,2559-nColumn);
                m_other.append(other);
                if (other.valid)
                {
                    m_low = qMin(m_low,other.z);
                    m_high = qMax(m_high,other.z);
                }
            }
            if (!sample.valid) continue;
            m_low = qMin(m_low, sample.z);
            m_high = qMax(m_high, sample.z);
            m_left = qMin(m_left, axis(i));
            m_right = qMax(m_right, axis(i));
        }
        if (m_left >= m_right) m_values.clear();
        if (m_flip) qSwap(m_left, m_right);
        m_low = qFloor(m_low - 1);
        m_high = qCeil(m_high + 1);
    }
    update();
}

void hnSurfaceProfile::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(14, 23, 36));
    painter.setPen(QColor(195, 211, 228));
    if (m_values.isEmpty())
    {
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("无有效断面"));
        return;
    }
    // 原始 Z 不随模型高度倍率变化；坐标单位见轴标签。
    const QRect box = plot();
    QFont font = painter.font();
    font.setPixelSize(12);
    painter.setFont(font);
    painter.drawText(QRect(1, 0, 59, 14), Qt::AlignCenter, QStringLiteral("Z (mm)"));
    for (int i = 0; i <= 2; i++)
    {
        const int y = box.top() + box.height() * i / 2;
        painter.setPen(QColor(47, 65, 85));
        painter.drawLine(box.left(), y, box.right(), y);
        painter.setPen(QColor(192, 210, 230));
        painter.drawText(QRect(0, y - 8, 57, 16), Qt::AlignRight | Qt::AlignVCenter,
            QString::number(m_high - (m_high - m_low) * i / 2, 'f', 1));
    }
    const QRect labels(8, height() - 22, width() - 16, 20);
    painter.drawText(labels, Qt::AlignLeft, QString::number(m_left, 'f', 3));
    painter.drawText(labels, Qt::AlignRight, QString::number(m_right, 'f', 3));
    painter.drawText(labels, Qt::AlignHCenter, m_long ? QStringLiteral("采集距离 (m)") : QStringLiteral("X (m)"));
    QPainterPath path;
    QPointF cursor;
    bool bStart = true;
    for (int i = 0; i < m_values.size(); i++)
    {
        const auto& sample = m_values.at(i);
        if (!sample.valid)
        {
            bStart = true;
            continue;
        }
        QPointF pos(box.left() + box.width() * (axis(i) - m_left) / (m_right - m_left),
            box.top() + box.height() * (m_high - sample.z) / (m_high - m_low));
        if (bStart) path.moveTo(pos);
        else path.lineTo(pos);
        if (i == (m_long ? m_row : m_column)) cursor = pos;
        bStart = false;
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(66, 218, 189), 1.2));
    painter.drawPath(path);
    // 双纵断面使用相同坐标轴，避免独立缩放造成幅值错觉。
    if (!m_other.isEmpty())
    {
        QPainterPath compare;
        bool start = true;
        for (int i = 0; i < m_other.size(); i++)
        {
            const auto& sample = m_other[i];
            if (!sample.valid)
            {
                start = true;
                continue;
            }
            QPointF pos(box.left()+box.width()*(axis(i)-m_left)/(m_right-m_left),
                box.top()+box.height()*(m_high-sample.z)/(m_high-m_low));
            if (start) compare.moveTo(pos);
            else compare.lineTo(pos);
            start = false;
        }
        painter.setPen(QPen(QColor("#fa9968"),1));
        painter.drawPath(compare);
        painter.drawText(QRect(65,1,width()-75,19),Qt::AlignRight,QStringLiteral("对称参考列 %1").arg(2559-m_column));
    }
    if (!m_long && reviewMode == 0)
    {
        // 各半幅内取两侧稳定点连弦，标出局部最大弦差，不能替代工程 RUT。
        painter.setPen(QPen(QColor("#ffb567"),1.4,Qt::DashLine));
        for (int side = 0; side < 2; side++)
        {
            int a = 1280*side+160;
            int b = a+960;
            auto median = [&](int index)
            {
                QVector<double> values;
                for (int j = index-15; j <= index+15; j++)
                {
                    if (m_values[j].valid) values.append(m_values[j].z);
                }
                std::sort(values.begin(),values.end());
                return values.size() >= 16 ? values[values.size()/2] : qQNaN();
            };
            double za = median(a), zb = median(b);
            if (!m_values[a].valid || !m_values[b].valid || !qIsFinite(za+zb) || axis(a) == axis(b)) continue;
            auto point = [&](int index,double z)
            {
                return QPointF(box.left()+box.width()*(axis(index)-m_left)/(m_right-m_left),
                    box.top()+box.height()*(m_high-z)/(m_high-m_low));
            };
            painter.drawLine(point(a,za),point(b,zb));
            double depth = 0, ref = 0;
            int best = a;
            for (int j = a+1; j < b; j++)
            {
                if (!m_values[j].valid) continue;
                double z = za+(zb-za)*(axis(j)-axis(a))/(axis(b)-axis(a));
                // 采用局部中位数，避免单个激光飞点成为峰值。
                if ((j-a)%5 != 0) continue;
                double local = median(j);
                if (!qIsFinite(local) || z-local <= depth) continue;
                depth = z-local;
                best = j;
                ref = z;
            }
            if (depth > 0) painter.drawLine(point(best,ref),point(best,ref-depth));
            int x = int((point(a,za).x()+point(b,zb).x())/2);
            painter.drawText(QRect(x-62,1,124,19),Qt::AlignCenter,QStringLiteral("弦差 %1 mm").arg(depth,0,'f',1));
        }
    }
    if (cursor.isNull()) return;
    painter.setPen(QColor(255, 189, 47));
    painter.drawLine(QPointF(cursor.x(), box.top()), QPointF(cursor.x(), box.bottom()));
    painter.setBrush(painter.pen().color());
    painter.drawEllipse(cursor, 4, 4);
}

int hnSurfaceProfile::indexAt(int nPixel) const
{
    // 非等距采样下按实际轴值回查最近有效点。
    const QRect box = plot();
    const double target = m_left + (m_right - m_left) * (nPixel - box.left()) / box.width();
    double dBest = 1e10;
    int nBest = -1;
    for (int i = 0; i < m_values.size(); i++)
    {
        if (!m_values.at(i).valid) continue;
        const double dError = qAbs(axis(i) - target);
        if (dError < dBest)
        {
            dBest = dError;
            nBest = i;
        }
    }
    return nBest;
}

void hnSurfaceProfile::mousePressEvent(QMouseEvent* event)
{
    // 点击曲线反向定位到原始行列。
    if (!selected || event->button() != Qt::LeftButton || !plot().contains(event->pos())) return;
    const int nIndex = indexAt(event->pos().x());
    if (nIndex >= 0) selected(nIndex);
}

bool hnSurfaceProfile::saveCsv(const QString& qstrFile) const
{
    // 固定小数点和零基行列。保留缺测行，避免后续采样位置错位。
    if (m_values.isEmpty()) return false;
    QSaveFile file(qstrFile);
    if (!file.open(QIODevice::WriteOnly)) return false;
    QTextStream out(&file);
    out.setLocale(QLocale::c());
    out << "distance_3d_m,dat_index,row,column,x_mm,sensor_z_mm,intensity,valid\r\n";
    for (int i = 0; i < m_values.size(); i++)
    {
        const auto& v = m_values.at(i);
        const int nRow = m_scan.start + (m_long ? i : m_row);
        out << QString::number((nRow + 0.5) / 500.0, 'f', 3) << ',' << nRow / 4000 << ','
            << nRow % 4000 << ',' << (m_long ? m_column : i) << ',';
        if (v.valid) out << QString::number(v.x, 'f', 4) << ',' << QString::number(v.z, 'f', 4) << ',' << v.intensity << ",1";
        else out << ",,,0";
        out << "\r\n";
    }
    out.flush();
    return out.status() == QTextStream::Ok && file.commit();
}
