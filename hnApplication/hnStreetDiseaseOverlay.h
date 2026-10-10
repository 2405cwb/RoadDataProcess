#pragma once

#include "../hnCommon/hnRoadStruct.h"
#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QRect>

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

inline void draw(QPainter& painter, const QSize& imageSize, const QRect& imageRect, const QString& name)
{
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
    const int height = qMin(imageSize.height(), metrics.height() + padding * 2);
    const int width = qMin(imageSize.width(), metrics.width(name) + padding * 2);
    const int x = qBound(0, frame.left(), qMax(0, imageSize.width() - width));
    int y = frame.top() - height - stroke;
    if (y < 0) y = frame.top() + stroke;
    if (y + height > imageSize.height()) y = qMax(0, frame.bottom() - height);
    const QRect label(x, y, width, height);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(125, 0, 0, 205));
    painter.drawRect(label);
    painter.setPen(Qt::white);
    painter.drawText(label.adjusted(padding, 0, -padding, 0), Qt::AlignVCenter | Qt::TextSingleLine,
        metrics.elidedText(name, Qt::ElideRight, qMax(0, width - padding * 2)));
    painter.restore();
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
    const QRect label(0, 0, qMin(imageSize.width(), metrics.width(name) + padding * 2),
        qMin(imageSize.height(), metrics.height() + padding * 2));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(125, 0, 0, 205));
    painter.drawRect(label);
    painter.setPen(Qt::white);
    painter.drawText(label.adjusted(padding, 0, -padding, 0), Qt::AlignVCenter | Qt::TextSingleLine,
        metrics.elidedText(name, Qt::ElideRight, qMax(0, label.width() - padding * 2)));
    painter.restore();
}
}
}
