#include "Icons.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <cmath>

namespace {

void drawBase(QPainter *p, const QRectF &rect, const QColor &color, qreal stroke,
              qreal *scaleOut)
{
    const qreal s = qMin(rect.width(), rect.height()) / 24.0;
    *scaleOut = s;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(rect.center() - QPointF(12 * s, 12 * s));
    p->scale(s, s);
    QPen pen(color, s > 0.01 ? stroke / s : stroke);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
}

} // namespace

namespace Icons {

void paint(QPainter *p, Kind kind, const QRectF &rect, const QColor &color,
           qreal stroke)
{
    qreal s = 1.0;
    drawBase(p, rect, color, stroke, &s);

    auto L = [p](qreal x1, qreal y1, qreal x2, qreal y2) {
        p->drawLine(QPointF(x1, y1), QPointF(x2, y2));
    };
    auto R = [p](qreal x, qreal y, qreal w, qreal h, qreal r) {
        p->drawRoundedRect(QRectF(x, y, w, h), r, r);
    };

    switch (kind) {
    case Kind::Home: {
        QPainterPath roof;
        roof.moveTo(3.4, 10.7);
        roof.lineTo(12, 3.8);
        roof.lineTo(20.6, 10.7);
        p->drawPath(roof);
        R(5.9, 9.9, 12.2, 10.3, 2.2);
        QPainterPath door;
        door.moveTo(10.2, 20.2);
        door.lineTo(10.2, 16.2);
        door.quadTo(10.2, 14.9, 11.5, 14.9);
        door.lineTo(12.5, 14.9);
        door.quadTo(13.8, 14.9, 13.8, 16.2);
        door.lineTo(13.8, 20.2);
        p->drawPath(door);
        break;
    }
    case Kind::List: {
        R(4.6, 3.5, 14.8, 17.0, 3.0);
        L(8.4, 8.6, 15.6, 8.6);
        L(8.4, 12.2, 15.6, 12.2);
        L(8.4, 15.8, 12.4, 15.8);
        break;
    }
    case Kind::Pie: {
        p->drawEllipse(QPointF(12, 12), 8.1, 8.1);
        L(12, 12, 12, 3.9);
        L(12, 12, 20.1, 12);
        break;
    }
    case Kind::Wallet: {
        R(3.4, 6.4, 17.2, 12.2, 3.0);
        QPainterPath slot;
        slot.addRoundedRect(QRectF(14.7, 11.4, 6.6, 4.2), 1.8, 1.8);
        p->drawPath(slot);
        p->setBrush(color);
        p->drawEllipse(QPointF(17.7, 13.5), 0.85, 0.85);
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Grid: {
        R(4.3, 4.3, 6.5, 6.5, 1.8);
        R(13.2, 4.3, 6.5, 6.5, 1.8);
        R(4.3, 13.2, 6.5, 6.5, 1.8);
        R(13.2, 13.2, 6.5, 6.5, 1.8);
        break;
    }
    case Kind::Tag: {
        QPainterPath path;
        path.moveTo(4.0, 11.2);
        path.lineTo(11.2, 4.0);
        path.lineTo(19.6, 4.0);
        path.lineTo(19.6, 12.4);
        path.lineTo(12.4, 19.6);
        path.closeSubpath();
        p->drawPath(path);
        p->drawEllipse(QPointF(16.1, 7.5), 1.5, 1.5);
        break;
    }
    case Kind::Layers: {
        QPainterPath top;
        top.moveTo(12, 3.4);
        top.lineTo(20.6, 7.9);
        top.lineTo(12, 12.4);
        top.lineTo(3.4, 7.9);
        top.closeSubpath();
        p->drawPath(top);
        QPainterPath mid;
        mid.moveTo(3.4, 12.1);
        mid.lineTo(12, 16.6);
        mid.lineTo(20.6, 12.1);
        p->drawPath(mid);
        QPainterPath bot;
        bot.moveTo(3.4, 16.1);
        bot.lineTo(12, 20.6);
        bot.lineTo(20.6, 16.1);
        p->drawPath(bot);
        break;
    }
    case Kind::Clock: {
        p->drawEllipse(QPointF(12, 12), 8.2, 8.2);
        L(12, 11.8, 12, 7.2);
        L(12, 11.8, 15.5, 13.8);
        break;
    }
    case Kind::Exchange: {
        L(3.2, 8.4, 17.0, 8.4);
        L(13.8, 5.2, 17.0, 8.4);
        L(13.8, 11.6, 17.0, 8.4);
        L(20.8, 15.6, 7.0, 15.6);
        L(10.2, 12.4, 7.0, 15.6);
        L(10.2, 18.8, 7.0, 15.6);
        break;
    }
    case Kind::Phone: {
        R(6.6, 2.6, 10.8, 18.8, 2.8);
        L(10.4, 18.4, 13.6, 18.4);
        break;
    }
    case Kind::Info: {
        p->drawEllipse(QPointF(12, 12), 8.4, 8.4);
        L(12, 11.2, 12, 16.4);
        p->setBrush(color);
        p->drawEllipse(QPointF(12, 7.9), 0.95, 0.95);
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Plus: {
        L(12, 4.8, 12, 19.2);
        L(4.8, 12, 19.2, 12);
        break;
    }
    case Kind::Refresh: {
        p->drawArc(QRectF(4.6, 4.6, 14.8, 14.8), 50 * 16, 290 * 16);
        QPainterPath head;
        head.moveTo(13.6, 2.6);
        head.lineTo(18.4, 2.6);
        head.lineTo(16.0, 6.8);
        head.closeSubpath();
        p->setBrush(color);
        p->drawPath(head);
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Eye: {
        QPainterPath eye;
        eye.moveTo(2.4, 12);
        eye.quadTo(6.8, 5.4, 12, 5.4);
        eye.quadTo(17.2, 5.4, 21.6, 12);
        eye.quadTo(17.2, 18.6, 12, 18.6);
        eye.quadTo(6.8, 18.6, 2.4, 12);
        eye.closeSubpath();
        p->drawPath(eye);
        p->drawEllipse(QPointF(12, 12), 3.0, 3.0);
        break;
    }
    case Kind::Search: {
        p->drawEllipse(QPointF(10.6, 10.6), 6.2, 6.2);
        L(15.2, 15.2, 20.4, 20.4);
        break;
    }
    case Kind::Edit: {
        QPainterPath pencil;
        pencil.moveTo(4.0, 20.0);
        pencil.lineTo(4.9, 15.6);
        pencil.lineTo(15.7, 4.8);
        pencil.lineTo(19.2, 8.3);
        pencil.lineTo(8.4, 19.0);
        pencil.closeSubpath();
        p->drawPath(pencil);
        L(13.6, 6.9, 17.1, 10.4);
        break;
    }
    case Kind::Trash: {
        L(3.8, 6.8, 20.2, 6.8);
        QPainterPath lid;
        lid.moveTo(9.0, 6.8);
        lid.lineTo(9.0, 4.6);
        lid.lineTo(15.0, 4.6);
        lid.lineTo(15.0, 6.8);
        p->drawPath(lid);
        QPainterPath body;
        body.moveTo(6.1, 6.8);
        body.lineTo(7.2, 20.2);
        body.lineTo(16.8, 20.2);
        body.lineTo(17.9, 6.8);
        p->drawPath(body);
        L(10.5, 10.6, 10.5, 17.0);
        L(13.5, 10.6, 13.5, 17.0);
        break;
    }
    case Kind::More: {
        p->setBrush(color);
        p->drawEllipse(QPointF(12, 5.6), 1.15, 1.15);
        p->drawEllipse(QPointF(12, 12), 1.15, 1.15);
        p->drawEllipse(QPointF(12, 18.4), 1.15, 1.15);
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Check: {
        QPainterPath path;
        path.moveTo(4.8, 12.6);
        path.lineTo(9.8, 17.6);
        path.lineTo(19.4, 6.6);
        p->drawPath(path);
        break;
    }
    case Kind::ChevronRight: {
        QPainterPath path;
        path.moveTo(9.4, 5.2);
        path.lineTo(16.2, 12);
        path.lineTo(9.4, 18.8);
        p->drawPath(path);
        break;
    }
    case Kind::Bank: {
        QPainterPath roof;
        roof.moveTo(2.8, 9.0);
        roof.lineTo(12, 3.6);
        roof.lineTo(21.2, 9.0);
        roof.closeSubpath();
        p->drawPath(roof);
        L(5.8, 10.8, 5.8, 17.4);
        L(10.2, 10.8, 10.2, 17.4);
        L(13.8, 10.8, 13.8, 17.4);
        L(18.2, 10.8, 18.2, 17.4);
        L(3.4, 19.6, 20.6, 19.6);
        break;
    }
    case Kind::Card: {
        R(2.6, 5.4, 18.8, 13.2, 2.6);
        L(3.0, 10.0, 21.0, 10.0);
        L(6.4, 15.2, 10.0, 15.2);
        break;
    }
    case Kind::Coins: {
        p->drawEllipse(QPointF(8.8, 8.8), 5.4, 5.4);
        p->drawEllipse(QPointF(15.2, 15.2), 5.4, 5.4);
        L(6.6, 8.8, 8.8, 8.8);
        L(8.8, 6.6, 8.8, 11.0);
        break;
    }
    case Kind::Calendar:
    case Kind::CalendarWeek:
    case Kind::CalendarMonth:
    case Kind::CalendarYear: {
        R(3.4, 5.0, 17.2, 15.2, 2.6);
        L(3.4, 9.6, 20.6, 9.6);
        L(8.2, 2.9, 8.2, 6.6);
        L(15.8, 2.9, 15.8, 6.6);
        if (kind == Kind::Calendar) {
            p->setBrush(color);
            p->drawEllipse(QPointF(12, 14.6), 1.1, 1.1);
            p->setBrush(Qt::NoBrush);
        } else if (kind == Kind::CalendarWeek) {
            L(7.4, 13.6, 16.6, 13.6);
            L(7.4, 17.2, 13.2, 17.2);
        } else if (kind == Kind::CalendarMonth) {
            p->setBrush(color);
            for (int r = 0; r < 2; ++r)
                for (int c = 0; c < 3; ++c)
                    p->drawEllipse(QPointF(8.4 + c * 3.6, 13.8 + r * 3.6), 0.8, 0.8);
            p->setBrush(Qt::NoBrush);
        } else {
            QPainterPath top;
            top.moveTo(12, 10.8);
            top.lineTo(17.0, 13.2);
            top.lineTo(12, 15.6);
            top.lineTo(7.0, 13.2);
            top.closeSubpath();
            p->drawPath(top);
        }
        break;
    }
    case Kind::Close: {
        L(6.0, 6.0, 18.0, 18.0);
        L(18.0, 6.0, 6.0, 18.0);
        break;
    }
    case Kind::ArrowDown: {
        QPainterPath path;
        path.moveTo(5.6, 9.6);
        path.lineTo(12, 16.0);
        path.lineTo(18.4, 9.6);
        p->drawPath(path);
        break;
    }
    case Kind::Filter: {
        QPainterPath path;
        path.moveTo(3.6, 5.0);
        path.lineTo(20.4, 5.0);
        path.lineTo(13.9, 12.8);
        path.lineTo(13.9, 19.6);
        path.lineTo(10.1, 17.2);
        path.lineTo(10.1, 12.8);
        path.closeSubpath();
        p->drawPath(path);
        break;
    }
    case Kind::BarChart: {
        R(4.2, 12.6, 3.4, 7.4, 1.1);
        R(10.3, 7.2, 3.4, 12.8, 1.1);
        R(16.4, 10.2, 3.4, 9.8, 1.1);
        break;
    }
    case Kind::Folder: {
        QPainterPath f;
        f.moveTo(3.4, 18.6);
        f.lineTo(3.4, 6.4);
        f.lineTo(9.6, 6.4);
        f.lineTo(11.6, 8.9);
        f.lineTo(20.6, 8.9);
        f.lineTo(20.6, 18.6);
        f.closeSubpath();
        p->drawPath(f);
        break;
    }
    case Kind::Repeat: {
        p->drawArc(QRectF(4.4, 4.4, 15.2, 15.2), 20 * 16, 140 * 16);
        p->drawArc(QRectF(4.4, 4.4, 15.2, 15.2), 200 * 16, 140 * 16);
        QPainterPath a1;
        a1.moveTo(15.8, 3.0);
        a1.lineTo(19.9, 5.2);
        a1.lineTo(15.6, 7.8);
        a1.closeSubpath();
        p->setBrush(color);
        p->drawPath(a1);
        QPainterPath a2;
        a2.moveTo(8.2, 21.0);
        a2.lineTo(4.1, 18.8);
        a2.lineTo(8.4, 16.2);
        a2.closeSubpath();
        p->drawPath(a2);
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Settings: {
        // 齿轮：外圈八齿 + 中心圆
        const QPointF c(12, 12);
        QPainterPath gear;
        const int teeth = 8;
        for (int i = 0; i < teeth * 2; ++i) {
            const qreal a = M_PI * i / teeth - M_PI / 2;
            const qreal r = (i % 2 == 0) ? 9.4 : 7.0;
            const QPointF pt(c.x() + r * std::cos(a), c.y() + r * std::sin(a));
            if (i == 0)
                gear.moveTo(pt);
            else
                gear.lineTo(pt);
        }
        gear.closeSubpath();
        p->drawPath(gear);
        p->drawEllipse(c, 3.1, 3.1);
        break;
    }
    case Kind::Palette: {
        QPainterPath d;
        d.moveTo(12.0, 3.2);
        d.cubicTo(6.6, 3.2, 3.2, 7.0, 3.2, 11.8);
        d.cubicTo(3.2, 16.6, 6.8, 20.2, 11.4, 20.2);
        d.cubicTo(13.4, 20.2, 14.2, 19.0, 14.2, 17.7);
        d.cubicTo(14.2, 16.3, 13.2, 15.6, 13.2, 14.4);
        d.cubicTo(13.2, 13.1, 14.2, 12.4, 15.7, 12.4);
        d.lineTo(18.4, 12.4);
        d.cubicTo(20.2, 12.4, 21.0, 11.2, 21.0, 9.6);
        d.cubicTo(21.0, 5.9, 17.1, 3.2, 12.0, 3.2);
        d.closeSubpath();
        p->drawPath(d);
        p->setBrush(color);
        p->drawEllipse(QPointF(7.9, 9.0), 1.15, 1.15);
        p->drawEllipse(QPointF(12.0, 7.2), 1.15, 1.15);
        p->drawEllipse(QPointF(16.0, 9.0), 1.15, 1.15);
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Backspace: {
        // 退格：左尖五边形 + 中间一个叉。
        QPainterPath body;
        body.moveTo(2.6, 12);
        body.lineTo(8.2, 5.6);
        body.lineTo(21.0, 5.6);
        body.lineTo(21.0, 18.4);
        body.lineTo(8.2, 18.4);
        body.closeSubpath();
        p->drawPath(body);
        L(11.6, 9.4, 16.6, 14.6);
        L(16.6, 9.4, 11.6, 14.6);
        break;
    }
    }

    p->restore();
}

QPixmap pixmap(Kind kind, const QColor &color, int size)
{
    const qreal dpr = 2.0;
    QPixmap pm(qRound(size * dpr), qRound(size * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paint(&p, kind, QRectF(0, 0, size, size), color, 1.7);
    return pm;
}

QIcon icon(Kind kind, const QColor &color, int size)
{
    return QIcon(pixmap(kind, color, size));
}

} // namespace Icons
