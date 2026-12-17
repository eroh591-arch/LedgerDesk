#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>

class QPainter;
class QRectF;

namespace Icons {

enum class Kind {
    Home,
    List,
    Pie,
    Wallet,
    Grid,
    Tag,
    Layers,
    Clock,
    Exchange,
    Phone,
    Info,
    Plus,
    Refresh,
    Eye,
    Search,
    Edit,
    Trash,
    More,
    Check,
    ChevronRight,
    Bank,
    Card,
    Coins,
    Calendar,
    CalendarWeek,
    CalendarMonth,
    CalendarYear,
    Close,
    ArrowDown,
    Filter,
    BarChart,
    Repeat,
    Folder,
    Settings,
    Palette,
    Backspace
};

// Draws a 1.8px line icon scaled into `rect`.
void paint(QPainter *p, Kind kind, const QRectF &rect, const QColor &color,
           qreal stroke = 1.7);

QPixmap pixmap(Kind kind, const QColor &color, int size = 32);
QIcon icon(Kind kind, const QColor &color, int size = 32);

} // namespace Icons
