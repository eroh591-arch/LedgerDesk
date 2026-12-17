#include "Widgets.h"

#include <QApplication>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QtMath>
#include <cmath>

// ---------------------------------------------------------------------------
// Card
// ---------------------------------------------------------------------------
Card::Card(QWidget *parent) : QWidget(parent)
{
    body_ = new QVBoxLayout(this);
    body_->setContentsMargins(22, 20, 22, 20);
    body_->setSpacing(10);
    Theme::applyShadow(this, 32, 9, 26);
}

void Card::setPadding(int l, int t, int r, int b)
{
    body_->setContentsMargins(l, t, r, b);
}

void Card::setRadius(int r)
{
    radius_ = r;
    update();
}

void Card::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(0, 0, 0, 10), 1));
    p.setBrush(Theme::Card);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius_, radius_);
}

// ---------------------------------------------------------------------------
// IconBadge
// ---------------------------------------------------------------------------
IconBadge::IconBadge(Icons::Kind kind, const QColor &bg, const QColor &fg, int size,
                     int radius, QWidget *parent)
    : QWidget(parent), kind_(kind), bg_(bg), fg_(fg), size_(size), radius_(radius)
{
    setFixedSize(size_, size_);
}

void IconBadge::setKind(Icons::Kind kind)
{
    kind_ = kind;
    update();
}

void IconBadge::setColors(const QColor &bg, const QColor &fg)
{
    bg_ = bg;
    fg_ = fg;
    update();
}

void IconBadge::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(bg_);
    p.drawRoundedRect(QRectF(rect()), radius_, radius_);
    const qreal inset = size_ * 0.28;
    Icons::paint(&p, kind_, QRectF(inset, inset, size_ - 2 * inset, size_ - 2 * inset), fg_, 1.7);
}

// ---------------------------------------------------------------------------
// AmountText
// ---------------------------------------------------------------------------
AmountText::AmountText(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void AmountText::setAmount(double v) { amount_ = v; updateGeometry(); update(); }
void AmountText::setColor(const QColor &c) { color_ = c; update(); }
void AmountText::setPixelSize(int px) { px_ = px; updateGeometry(); update(); }
void AmountText::setShowSymbol(bool on) { showSymbol_ = on; updateGeometry(); update(); }
void AmountText::setDecimals(int d) { decimals_ = d; updateGeometry(); update(); }

QSize AmountText::sizeHint() const
{
    QFont f = Theme::numberFont(px_, QFont::DemiBold);
    QFontMetrics fm(f);
    QFont sf = Theme::numberFont(qRound(px_ * 0.58), QFont::DemiBold);
    QFontMetrics sfm(sf);
    int w = fm.horizontalAdvance(Theme::money(amount_, decimals_));
    if (showSymbol_)
        w += sfm.horizontalAdvance(Theme::symbol()) + 4;
    return {w + 2, fm.height() + 2};
}

void AmountText::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    const QString text = Theme::money(amount_, decimals_);
    QFont f = Theme::numberFont(px_, QFont::DemiBold);
    QFont sf = Theme::numberFont(qRound(px_ * 0.58), QFont::DemiBold);
    QFontMetrics fm(f);
    QFontMetrics sfm(sf);

    const int baseline = (height() + fm.ascent() - fm.descent()) / 2 + 1;
    int x = 0;
    if (showSymbol_) {
        p.setFont(sf);
        QColor sc = color_;
        sc.setAlpha(175);
        p.setPen(sc);
        p.drawText(QPointF(x, baseline), Theme::symbol());
        x += sfm.horizontalAdvance(Theme::symbol()) + 4;
    }
    p.setFont(f);
    p.setPen(color_);
    p.drawText(QPointF(x, baseline), text);
}

// ---------------------------------------------------------------------------
// SidebarButton
// ---------------------------------------------------------------------------
SidebarButton::SidebarButton(Icons::Kind kind, const QString &text, QWidget *parent)
    : QAbstractButton(parent), kind_(kind)
{
    setText(text);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void SidebarButton::setActive(bool active)
{
    active_ = active;
    update();
}

QSize SidebarButton::sizeHint() const { return {200, 46}; }

void SidebarButton::enterEvent(QEnterEvent *e)
{
    hover_ = true;
    update();
    QAbstractButton::enterEvent(e);
}

void SidebarButton::leaveEvent(QEvent *e)
{
    hover_ = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void SidebarButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(2, 1, -8, -1);

    if (active_) {
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0.0, Theme::accent());
        g.setColorAt(1.0, Theme::accentLine());
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
    } else if (hover_) {
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::hover());
        p.drawRoundedRect(r, 12, 12);
    }

    const QColor fg = active_ ? QColor(255, 255, 255) : Theme::iconTint();
    const qreal iconSize = 19;
    const qreal iconX = 20;
    Icons::paint(&p, kind_, QRectF(iconX, (height() - iconSize) / 2, iconSize, iconSize), fg, 1.65);

    QFont f = Theme::uiFont(14, active_ ? QFont::DemiBold : QFont::Medium);
    p.setFont(f);
    p.setPen(fg);
    p.drawText(QRectF(iconX + iconSize + 14, 0, width() - iconX - iconSize - 20, height()),
               Qt::AlignLeft | Qt::AlignVCenter, text());
}

// ---------------------------------------------------------------------------
// SectionTitle
// ---------------------------------------------------------------------------
SectionTitle::SectionTitle(const QString &text, QWidget *parent) : QWidget(parent), text_(text)
{
    setFixedHeight(26);
}

void SectionTitle::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = Theme::uiFont(12, QFont::Medium);
    p.setFont(f);
    p.setPen(Theme::TextFaint);
    const QFontMetrics fm(f);
    const int tw = fm.horizontalAdvance(text_);
    p.drawText(QRectF(6, 0, tw + 4, height()), Qt::AlignLeft | Qt::AlignVCenter, text_);
    const int y = height() / 2;
    p.setPen(QPen(Theme::divider(), 1));
    p.drawLine(QPointF(6 + tw + 14, y), QPointF(width() - 12, y));
}

// ---------------------------------------------------------------------------
// TrendChart
// ---------------------------------------------------------------------------
static double niceCeil(double v)
{
    if (v <= 0)
        return 1.0;
    const double exp = std::floor(std::log10(v));
    const double base = std::pow(10.0, exp);
    const double f = v / base;
    double nice = 10.0;
    if (f <= 1.0)
        nice = 1.0;
    else if (f <= 2.0)
        nice = 2.0;
    else if (f <= 2.5)
        nice = 2.5;
    else if (f <= 5.0)
        nice = 5.0;
    return nice * base;
}

TrendChart::TrendChart(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumHeight(230);
}

void TrendChart::setItems(const QVector<Item> &items)
{
    items_ = items;
    update();
}

void TrendChart::leaveEvent(QEvent *e)
{
    hover_ = -1;
    QToolTip::hideText();
    update();
    QWidget::leaveEvent(e);
}

void TrendChart::mouseMoveEvent(QMouseEvent *e)
{
    const int left = 54, right = 12, top = 12, bottom = 38;
    const QRectF plot(left, top, width() - left - right, height() - top - bottom);
    int idx = -1;
    if (!items_.isEmpty() && plot.width() > 1 && plot.contains(e->position())) {
        const double slot = plot.width() / items_.size();
        idx = int((e->position().x() - plot.left()) / slot);
        idx = qBound(0, idx, items_.size() - 1);
    }
    if (idx != hover_) {
        hover_ = idx;
        update();
    }
    if (idx >= 0) {
        const Item &it = items_[idx];
        QToolTip::showText(e->globalPosition().toPoint(),
                           QStringLiteral("%1\n收入  %2%3\n支出  %4%5")
                               .arg(it.label, Theme::symbol(), Theme::money(it.income),
                                    Theme::symbol(), Theme::money(it.expense)),
                           this);
    } else {
        QToolTip::hideText();
    }
    QWidget::mouseMoveEvent(e);
}

void TrendChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    if (items_.isEmpty()) {
        p.setPen(Theme::TextFaint);
        p.setFont(Theme::uiFont(13));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无数据"));
        return;
    }

    const int left = 54, right = 12, top = 12, bottom = 38;
    const QRectF plot(left, top, width() - left - right, height() - top - bottom);
    if (plot.width() <= 20 || plot.height() <= 20)
        return;

    double maxV = 1.0;
    for (const auto &it : items_)
        maxV = qMax(maxV, qMax(it.income, it.expense));
    const double top_ = niceCeil(maxV * 1.04);

    QFont axisFont = Theme::uiFont(11);
    p.setFont(axisFont);
    const int gridLines = 4;
    for (int i = 0; i <= gridLines; ++i) {
        const double y = plot.bottom() - plot.height() * i / gridLines;
        p.setPen(QPen(i == 0 ? Theme::dividerStrong() : Theme::divider(), 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        const double v = top_ * i / gridLines;
        QString label;
        const double shown = Theme::toDisplay(v);
        if (shown >= 100000)
            label = QString::number(shown / 1000, 'f', 0) + QStringLiteral("k");
        else if (shown >= 10000)
            label = QString::number(shown / 1000, 'f', 0) + QStringLiteral("k");
        else if (shown >= 1000)
            label = QString::number(shown / 1000, 'f', 1) + QStringLiteral("k");
        else
            label = QString::number(shown, 'f', 0);
        p.setPen(Theme::TextFaint);
        p.drawText(QRectF(0, y - 9, plot.left() - 10, 18), Qt::AlignRight | Qt::AlignVCenter,
                   label);
    }

    const int n = items_.size();
    const double slot = plot.width() / n;
    const double barW = qBound(6.0, slot * 0.19, 20.0);

    for (int i = 0; i < n; ++i) {
        const double cx = plot.left() + slot * (i + 0.5);
        if (i == hover_) {
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::hover());
            p.drawRoundedRect(QRectF(cx - slot / 2 + 2, plot.top() - 2, slot - 4,
                                     plot.height() + 8),
                              9, 9);
        }
        const auto &it = items_[i];
        auto drawBar = [&](double value, bool income) {
            if (value <= 0.0001)
                return;
            const double h = plot.height() * value / top_;
            const double w = barW;
            const double x = income ? cx - w - 1.5 : cx + 1.5;
            const double y = plot.bottom() - h;
            const double r = qMin(w / 2.0, 6.0);
            QPainterPath path;
            path.moveTo(x, plot.bottom());
            path.lineTo(x, y + r);
            path.quadTo(x, y, x + r, y);
            path.lineTo(x + w - r, y);
            path.quadTo(x + w, y, x + w, y + r);
            path.lineTo(x + w, plot.bottom());
            path.closeSubpath();
            p.setPen(Qt::NoPen);
            QLinearGradient g(QPointF(0, y), QPointF(0, plot.bottom()));
            const QColor base = income ? Theme::Income : Theme::Expense;
            QColor topColor = base.lighter(112);
            QColor bottomColor = base.darker(104);
            g.setColorAt(0, topColor);
            g.setColorAt(1, bottomColor);
            p.setBrush(g);
            p.drawPath(path);
        };
        drawBar(it.income, true);
        drawBar(it.expense, false);

        QFont lf = Theme::uiFont(12, i == hover_ ? QFont::DemiBold : QFont::Normal);
        p.setFont(lf);
        p.setPen(i == hover_ ? Theme::Text : Theme::TextFaint);
        p.drawText(QRectF(cx - slot / 2, plot.bottom() + 10, slot, 20), Qt::AlignHCenter,
                   it.label);
    }
}

// ---------------------------------------------------------------------------
// DonutChart
// ---------------------------------------------------------------------------
DonutChart::DonutChart(QWidget *parent) : QWidget(parent) { setMinimumSize(210, 210); }

void DonutChart::setSlices(const QVector<Slice> &slices, const QString &centerTitle,
                           const QString &centerSub)
{
    slices_ = slices;
    title_ = centerTitle;
    sub_ = centerSub;
    update();
}

void DonutChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    const qreal side = qMin(width(), height()) - 24;
    const QRectF box((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    const qreal thickness = qMax(16.0, side * 0.13);
    const QRectF ring = box.adjusted(thickness / 2, thickness / 2, -thickness / 2, -thickness / 2);

    double total = 0;
    for (const auto &s : slices_)
        total += s.value;

    if (slices_.isEmpty() || total <= 0.0001) {
        p.setPen(QPen(Theme::divider(), thickness, Qt::SolidLine, Qt::FlatCap));
        p.drawEllipse(ring);
    } else {
        qreal start = 90.0;
        for (const auto &s : slices_) {
            const qreal span = -360.0 * (s.value / total);
            const qreal gap = qMin<qreal>(2.2, qAbs(span) * 0.18);
            QPen pen(s.color, thickness, Qt::SolidLine, Qt::FlatCap);
            p.setPen(pen);
            p.drawArc(ring, int(start * 16), int((span + (span < 0 ? gap : -gap)) * 16));
            start += span;
        }
    }

    QFont tf = Theme::numberFont(qMax(18, int(side * 0.115)), QFont::DemiBold);
    QFont sf = Theme::uiFont(qMax(11, int(side * 0.052)));
    p.setFont(sf);
    p.setPen(Theme::TextDim);
    const int subH = QFontMetrics(sf).height();
    p.drawText(QRectF(box.left(), box.center().y() + 4, box.width(), subH + 4),
               Qt::AlignHCenter | Qt::AlignTop, sub_);
    p.setFont(tf);
    p.setPen(Theme::Text);
    p.drawText(QRectF(box.left(), box.center().y() - QFontMetrics(tf).height() - 2,
                      box.width(), QFontMetrics(tf).height()),
               Qt::AlignHCenter | Qt::AlignBottom, title_);
}

// ---------------------------------------------------------------------------
// SegmentedControl
// ---------------------------------------------------------------------------
SegmentedControl::SegmentedControl(const QStringList &items, QWidget *parent)
    : QWidget(parent), items_(items)
{
    setCursor(Qt::PointingHandCursor);
    // 34dp 是给鼠标的；手机上抬到 44dp（触摸下限），否则手指很难点中分段。
    setFixedHeight(Theme::isPhone() ? 44 : 34);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void SegmentedControl::setCurrentIndex(int index)
{
    if (index < 0 || index >= items_.size() || index == current_)
        return;
    current_ = index;
    update();
    emit currentChanged(current_);
}

int SegmentedControl::indexAt(const QPoint &pos) const
{
    if (items_.isEmpty())
        return -1;
    const int w = width() / items_.size();
    int idx = pos.x() / qMax(1, w);
    return qBound(0, idx, items_.size() - 1);
}

void SegmentedControl::mousePressEvent(QMouseEvent *e)
{
    const int idx = indexAt(e->pos());
    if (idx >= 0 && idx != current_) {
        current_ = idx;
        update();
        emit currentChanged(current_);
    }
    QWidget::mousePressEvent(e);
}

void SegmentedControl::mouseMoveEvent(QMouseEvent *e)
{
    const int idx = indexAt(e->pos());
    if (idx != hover_) {
        hover_ = idx;
        update();
    }
    QWidget::mouseMoveEvent(e);
}

void SegmentedControl::leaveEvent(QEvent *e)
{
    hover_ = -1;
    update();
    QWidget::leaveEvent(e);
}

void SegmentedControl::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::chipBg());
    p.drawRoundedRect(QRectF(rect()), height() / 2.0, height() / 2.0);

    if (items_.isEmpty())
        return;
    const qreal segW = width() / qreal(items_.size());
    const QRectF sel(segW * current_ + 3, 3, segW - 6, height() - 6);
    p.setBrush(QColor(255, 255, 255));
    p.setPen(QPen(Theme::divider(), 1));
    p.drawRoundedRect(sel, sel.height() / 2.0, sel.height() / 2.0);

    for (int i = 0; i < items_.size(); ++i) {
        QFont f = Theme::uiFont(13, i == current_ ? QFont::DemiBold : QFont::Normal);
        p.setFont(f);
        p.setPen(i == current_ ? Theme::Text
                               : (i == hover_ ? Theme::TextDim : Theme::TextFaint));
        p.drawText(QRectF(segW * i, 0, segW, height()), Qt::AlignCenter, items_[i]);
    }
}

// ---------------------------------------------------------------------------
// ColorPicker
// ---------------------------------------------------------------------------
ColorPicker::ColorPicker(QWidget *parent) : QWidget(parent)
{
    palette_ = {QColor("#B6763C"), QColor("#AF3A3E"), QColor("#14A393"), QColor("#5B8FA8"),
                QColor("#8B7BA8"), QColor("#8FA85B"), QColor("#C0803F"), QColor("#8C6B5D"),
                QColor("#6E8FA6"), QColor("#A78A6E"), QColor("#9C9C7C"), QColor("#A9A196")};
    current_ = colorAt(0);
    setCursor(Qt::PointingHandCursor);
    // 桌面一行 12 个 30dp 的小圆点；手机上 30dp 的色点手指点不准，
    // 改成 6 列 × 2 行、每格 48dp 的方块。
    if (Theme::isPhone()) {
        cell_ = 48;
        perRow_ = 6;
    }
    setFixedHeight(rows() * cell_);
}

void ColorPicker::setColor(const QColor &c)
{
    current_ = c;
    update();
}

QSize ColorPicker::sizeHint() const { return {perRow_ * cell_, rows() * cell_}; }

int ColorPicker::indexAt(const QPoint &pos) const
{
    const int col = pos.x() / cell_;
    const int row = pos.y() / cell_;
    if (col < 0 || col >= perRow_ || row < 0)
        return -1;
    const int idx = row * perRow_ + col;
    if (idx < 0 || idx >= palette_.size())
        return -1;
    return idx;
}

void ColorPicker::mousePressEvent(QMouseEvent *e)
{
    const int idx = indexAt(e->pos());
    if (idx >= 0) {
        current_ = colorAt(idx);
        update();
        emit colorChanged(current_);
    }
    QWidget::mousePressEvent(e);
}

// 第一格跟着强调色走：换背景色调后，新建账户/分类的默认色也一起变。
QColor ColorPicker::colorAt(int i) const
{
    if (i == 0)
        return Theme::accent();
    return palette_.at(i);
}

void ColorPicker::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < palette_.size(); ++i) {
        const int col = i % perRow_;
        const int row = i / perRow_;
        const qreal inset = Theme::isPhone() ? 9 : 4;
        const QRectF r(col * cell_ + inset, row * cell_ + inset,
                       cell_ - 2 * inset, cell_ - 2 * inset);
        p.setPen(Qt::NoPen);
        p.setBrush(colorAt(i));
        p.drawEllipse(r);
        if (colorAt(i) == current_) {
            p.setPen(QPen(QColor(255, 255, 255), 2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(r.adjusted(4, 4, -4, -4));
            p.setPen(QPen(QColor(0x34, 0x30, 0x2B, 60), 1));
            p.drawEllipse(r.adjusted(-1.5, -1.5, 1.5, 1.5));
        }
    }
}

// ---------------------------------------------------------------------------
// BudgetBar —— 预算执行进度条（v2.0）
// ---------------------------------------------------------------------------
BudgetBar::BudgetBar(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(18);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BudgetBar::setProgress(double ratio, double threshold, BudgetStatus status)
{
    ratio_ = ratio;
    threshold_ = threshold;
    status_ = status;
    update();
}

QSize BudgetBar::sizeHint() const { return QSize(200, 18); }

void BudgetBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF track(0, 5, width(), 8);
    const qreal radius = track.height() / 2.0;

    // 轨道底色。
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x34, 0x30, 0x2B, 22));
    p.drawRoundedRect(track, radius, radius);

    // 填充色由业务状态决定，控件本身不做判断——状态在 BudgetManager 算好。
    QColor fill = Theme::accent();
    switch (status_) {
    case BudgetStatus::Warning: fill = QColor(0xD9, 0x8E, 0x2B); break;
    case BudgetStatus::Over:    fill = QColor(0xB0, 0x3A, 0x3E); break;
    case BudgetStatus::Idle:    fill = QColor(0x34, 0x30, 0x2B, 40); break;
    default: break;
    }
    const qreal frac = qBound(0.0, ratio_, 1.0);   // 超支封顶铺满，数值另行表达
    if (frac > 0.001) {
        QRectF filled = track;
        filled.setWidth(qMax(track.height(), track.width() * frac));
        p.setBrush(fill);
        p.drawRoundedRect(filled, radius, radius);
    }

    // 预警阈值刻度线：让用户直观看到「离预警还有多远」。
    if (status_ != BudgetStatus::Idle && threshold_ > 0.0 && threshold_ < 1.0) {
        const qreal x = track.left() + track.width() * threshold_;
        p.setPen(QPen(QColor(0x34, 0x30, 0x2B, 90), 1.4));
        p.drawLine(QPointF(x, track.top() - 3), QPointF(x, track.bottom() + 3));
    }
}

// ---------------------------------------------------------------------------
// GoalBar —— 储蓄目标进度条（v3.0）
// ---------------------------------------------------------------------------
GoalBar::GoalBar(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(20);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void GoalBar::setProgress(double ratio, GoalStatus status)
{
    ratio_ = ratio;
    status_ = status;
    update();
}

QSize GoalBar::sizeHint() const { return QSize(200, 20); }

void GoalBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF track(0, 6, width(), 8);
    const qreal radius = track.height() / 2.0;

    // 轨道底色。
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x34, 0x30, 0x2B, 22));
    p.drawRoundedRect(track, radius, radius);

    // 颜色由目标状态决定：达成=绿、需加把劲=琥珀、逾期=红、停用=灰、其余用主题强调色。
    QColor fill = Theme::accent();
    switch (status_) {
    case GoalStatus::Done:    fill = QColor(0x2F, 0x8F, 0x6F); break;
    case GoalStatus::Behind:  fill = QColor(0xD9, 0x8E, 0x2B); break;
    case GoalStatus::Overdue: fill = QColor(0xB0, 0x3A, 0x3E); break;
    case GoalStatus::Paused:  fill = QColor(0x34, 0x30, 0x2B, 60); break;
    default: break;
    }
    const qreal frac = qBound(0.0, ratio_, 1.0);
    if (frac > 0.001) {
        QRectF filled = track;
        filled.setWidth(qMax(track.height(), track.width() * frac));
        p.setBrush(fill);
        p.drawRoundedRect(filled, radius, radius);
    }
}

// ---------------------------------------------------------------------------
// Factory helpers
// ---------------------------------------------------------------------------
QLabel *makeLabel(const QString &text, int px, const QColor &color, int weight)
{
    auto *l = new QLabel(text);
    l->setFont(Theme::uiFont(px, weight));
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(color.name()));
    return l;
}

QWidget *makePageHeader(const QString &title, const QString &subtitle, QWidget *right)
{
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(2, 0, 2, 0);
    h->setSpacing(16);

    auto *v = new QVBoxLayout;
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    v->addWidget(makeLabel(title, 24, Theme::Text, QFont::Bold));
    if (!subtitle.isEmpty())
        v->addWidget(makeLabel(subtitle, 13, Theme::TextDim));
    h->addLayout(v);
    h->addStretch(1);
    if (right)
        h->addWidget(right, 0, Qt::AlignVCenter);
    return w;
}

QPushButton *makePrimaryButton(const QString &text, Icons::Kind icon)
{
    auto *b = new QPushButton(text);
    b->setObjectName(QStringLiteral("primary"));
    b->setIcon(Icons::icon(icon, QColor(Qt::white), 16));
    b->setIconSize(QSize(16, 16));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton *makeOutlineButton(const QString &text, Icons::Kind icon)
{
    auto *b = new QPushButton(text);
    b->setObjectName(QStringLiteral("outline"));
    b->setIcon(Icons::icon(icon, Theme::TextDim, 16));
    b->setIconSize(QSize(16, 16));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QToolButton *makeIconButton(Icons::Kind kind, const QColor &color, int buttonSize, int iconSize)
{
    auto *b = new QToolButton;
    b->setIcon(Icons::icon(kind, color, iconSize));
    b->setIconSize(QSize(iconSize, iconSize));
    b->setFixedSize(buttonSize, buttonSize);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoRaise(true);
    return b;
}

QLabel *makeChip(const QString &text, const QColor &fg, const QColor &bg)
{
    auto *l = new QLabel(text);
    l->setFont(Theme::uiFont(11, QFont::Medium));
    l->setStyleSheet(QStringLiteral(
                         "color:%1; background:rgba(%2,%3,%4,0.13); border-radius:9px;"
                         "padding:2px 8px;")
                         .arg(fg.name())
                         .arg(bg.red())
                         .arg(bg.green())
                         .arg(bg.blue()));
    l->setAlignment(Qt::AlignCenter);
    return l;
}

QWidget *makeScrollPage(QWidget *content)
{
    auto *area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setWidget(content);
    area->viewport()->setAutoFillBackground(false);
    if (Theme::isPhone()) {
        // 手机横屏宽度有限：不强制 620dp，放不下时允许横向滚动兜底。
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        content->setMinimumWidth(0);
    } else {
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        content->setMinimumWidth(620);
    }
#ifdef Q_OS_ANDROID
    // 安卓：桌面端靠滚轮 / 拖动滚动条，手机上没有滚轮，交给 QScroller
    // 把手指拖动转成滚动位移（横向 / 纵向都生效）。
    QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
#endif
    return area;
}

void clearLayout(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->setParent(nullptr);
            w->deleteLater();
        } else if (QLayout *child = item->layout()) {
            // 子布局本身也是一个 QLayoutItem：递归清空后 delete child 就等价于
            // delete item，不能再 delete 一次 item，否则二次释放直接崩溃。
            clearLayout(child);
            delete child;
            continue;
        }
        delete item;
    }
}

QString monthDayText(const QDate &d) { return QStringLiteral("%1月%2日").arg(d.month()).arg(d.day()); }

QString rangeText(const DateRange &r)
{
    const QDate a = r.first.date();
    const QDate b = r.second.date();
    if (a == b)
        return QStringLiteral("%1年%2").arg(a.year()).arg(monthDayText(a));
    if (a.year() == b.year() && a.month() == b.month())
        return QStringLiteral("%1月%2日 - %3日").arg(a.month()).arg(a.day()).arg(b.day());
    return QStringLiteral("%1月%2日 - %3月%4日").arg(a.month()).arg(a.day()).arg(b.month()).arg(b.day());
}
