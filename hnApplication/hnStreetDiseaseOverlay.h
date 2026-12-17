#pragma once

#include "../hnCommon/hnRoadStruct.h"
#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QRect>
#include <QVector>

namespace hnApp
{
namespace hnStreetDiseaseOverlay
{
inline QRect rawBounds(const hnCommon::hnRoadDiseaseInfo& disease)
{
    QRect bounds;
    for (const hnCommon::hn2dRectI& part : disease.vec2dRect)
    {
        const QRect rect(QPoint(part.p0.x, part.p0.y), QPoint(part.p2.x, part.p2.y));
        bounds = bounds.isNull() ? rect.normalized() : bounds.united(rect.normalized());
    }
    return bounds;
}

inline QRect orientedBounds(const QRect& raw, const QSize& rawSize, bool rotated)
{
    if (!rotated) return raw;
    return QRect(QPoint(rawSize.height() - 1 - raw.bottom(), raw.left()),
        QPoint(rawSize.height() - 1 - raw.top(), raw.right())).normalized();
}

// 批量标图时可记录已占用的文字位置；交互显示仍使用默认位置。
inline void drawWithLabels(QPainter& painter, const QSize& imageSize, const QRect& imageRect, const QString& name, QVector<QRect>* occupied)
{
    // 病害框使用原图坐标，并裁切到可显示范围。
    const QRect frame = imageRect.normalized().intersected(QRect(QPoint(0, 0), imageSize));
    if (frame.width() < 2 || frame.height() < 2) return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const int stroke = qBound(2, imageSize.width() / 500, 8);
    painter.setPen(QPen(QColor(230, 35, 35), stroke));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(frame);

    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(qBound(20, imageSize.width() / 75, 64));
    painter.setFont(font);
    const QFontMetrics metrics(font);
    const int padding = qMax(6, font.pixelSize() / 4);
    // 名称与扣分分行布局，边缘避让和引线按整个标签计算。
    QStringList lines = name.split(QLatin1Char('\n'));
    int nTextWidth = 0;
    for (const QString& qstrLine : lines)
    {
        nTextWidth = qMax(nTextWidth, metrics.width(qstrLine));
    }
    const int height = qMin(imageSize.height(), metrics.height() * lines.size() + padding * 2);
    const int width = qMin(imageSize.width(), nTextWidth + padding * 2);
    const int x = qBound(0, frame.left(), qMax(0, imageSize.width() - width));
    int y = frame.top() - height - stroke;
    if (y < 0) y = frame.top() + stroke;
    if (y + height > imageSize.height()) y = qMax(0, frame.bottom() - height);
    QRect label(x, y, width, height);
    if (occupied)
    {
        // 同一照片的相邻框可能共享标签位置，优先在原位附近逐行寻找空位。
        const int step = height + stroke;
        const int maxY = imageSize.height() - height;
        bool placed = false;
        for (int offset = 0; offset <= maxY && !placed; offset += step)
        {
            // 相邻框上方已被占用时先尝试框下方，避免引线穿过已有分值。
            for (int candidateY : {y - offset, frame.bottom() + stroke + offset, y + offset})
            {
                if (candidateY < 0 || candidateY > maxY)
                {
                    continue;
                }
                QRect candidate(x, candidateY, width, height);
                bool blocked = false;
                for (const QRect& previous : *occupied)
                {
                    if (candidate.intersects(previous))
                    {
                        blocked = true;
                        break;
                    }
                }
                if (!blocked)
                {
                    label = candidate;
                    placed = true;
                    break;
                }
            }
        }
        occupied->append(label);
        if (label.y() != y)
        {
            // 标签移位时用引线保持与原有病害框的对应关系。
            int labelY = label.bottom();
            if (label.top() > frame.top())
            {
                labelY = label.top();
            }
            if (label.top() > frame.bottom())
            {
                painter.drawLine(frame.bottomLeft(), QPoint(label.left(), labelY));
            }
            else
            {
                painter.drawLine(frame.topLeft(), QPoint(label.left(), labelY));
            }
        }
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(125, 0, 0, 205));
    painter.drawRect(label);
    painter.setPen(Qt::white);
    QRect lineRect = label.adjusted(padding, padding, -padding, -padding);
    lineRect.setHeight(metrics.height());
    painter.setClipRect(label, Qt::IntersectClip);
    for (const QString& qstrLine : lines)
    {
        painter.drawText(lineRect, Qt::AlignVCenter | Qt::TextSingleLine,
            metrics.elidedText(qstrLine, Qt::ElideRight, qMax(0, lineRect.width())));
        lineRect.translate(0, metrics.height());
    }
    painter.restore();
}

inline void draw(QPainter& painter, const QSize& imageSize, const QRect& imageRect, const QString& name)
{
    // 默认调用只绘制单个标签，保留原交互叠加位置。
    drawWithLabels(painter, imageSize, imageRect, name, nullptr);
}

inline void drawPointLabel(QPainter& painter, const QSize& imageSize, const QString& name)
{
    painter.save();
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(qBound(20, imageSize.width() / 75, 64));
    painter.setFont(font);
    const QFontMetrics metrics(font);
    const int padding = qMax(6, font.pixelSize() / 4);
    // 点选照片在左上角分行显示名称和扣分，名称过长时单独省略。
    QStringList lines = name.split(QLatin1Char('\n'));
    int nWidth = 0;
    for (QString& qstrLine : lines)
    {
        qstrLine = metrics.elidedText(qstrLine, Qt::ElideRight, qMax(0, imageSize.width() - padding * 2));
        nWidth = qMax(nWidth, metrics.width(qstrLine));
    }
    QRect label(0, 0, nWidth + padding * 2, metrics.height() * lines.size() + padding * 2);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(125, 0, 0, 205));
    painter.drawRect(label);
    painter.setPen(Qt::white);
    painter.drawText(label.adjusted(padding, 0, -padding, 0), Qt::AlignVCenter, lines.join(QLatin1Char('\n')));
    painter.restore();
}
}
}
