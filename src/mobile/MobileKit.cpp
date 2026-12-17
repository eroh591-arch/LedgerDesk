#include "MobileKit.h"

#include <QApplication>
#include <QDialog>
#include <QFontMetrics>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QScroller>
#include <QScrollerProperties>
#include <QVBoxLayout>
#include <QtMath>

namespace Mobile {

namespace {

// 描边色：白卡片在浅色画布上靠这一圈淡线分层，比阴影便宜得多。
QColor hairline()
{
    return QColor(0x34, 0x30, 0x2B, 18);
}

QColor pressTint()
{
    return QColor(0x34, 0x30, 0x2B, 16);
}

QColor danger()
{
    return QColor(0xB0, 0x3A, 0x3E);
}

QString styleColor(const QColor &c)
{
    return c.name();
}

} // namespace

QFont fontOf(int px, int weight)
{
    return Theme::uiFont(px, weight);
}

QString money(double base)
{
    return Theme::symbol() + Theme::money(base);
}

QString moneyPlain(double base)
{
    return Theme::money(base);
}

QString fmtDisplay(double display)
{
    if (Theme::masked())
        return QStringLiteral("••••••");
    QLocale loc(QLocale::English, QLocale::UnitedStates);
    return loc.toString(display, 'f', 2);
}

QColor tintOf(const QColor &c, double towardWhite)
{
    const double k = qBound(0.0, towardWhite, 1.0);
    return QColor(int(c.red() + (255 - c.red()) * k + 0.5),
                  int(c.green() + (255 - c.green()) * k + 0.5),
                  int(c.blue() + (255 - c.blue()) * k + 0.5));
}

QSize sheetSize(QWidget *parent)
{
    return Theme::sheetSize(parent);
}

// ---------------------------------------------------------------------------
// Badge
// ---------------------------------------------------------------------------
Badge::Badge(Icons::Kind kind, const QColor &color, int size, int radius, QWidget *parent)
    : QWidget(parent), kind_(kind), color_(color), size_(size), radius_(radius)
{
    setFixedSize(size_, size_);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void Badge::setKind(Icons::Kind kind)
{
    kind_ = kind;
    update();
}

void Badge::setColor(const QColor &color)
{
    color_ = color;
    update();
}

void Badge::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(tintOf(color_, 0.86));
    p.drawRoundedRect(QRectF(rect()), radius_, radius_);
    const qreal inset = size_ * 0.26;
    Icons::paint(&p, kind_, QRectF(inset, inset, size_ - 2 * inset, size_ - 2 * inset),
                 color_, 1.8);
}

// ---------------------------------------------------------------------------
// ElidedLabel
// ---------------------------------------------------------------------------
ElidedLabel::ElidedLabel(int px, int weight, const QColor &color, QWidget *parent)
    : QLabel(parent), color_(color)
{
    setFont(fontOf(px, weight));
    // 宽度可以压到 0：剩下的交给 elide，而不是把整行撑宽。
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void ElidedLabel::setFullText(const QString &text)
{
    full_ = text;
    setText(text);   // 只为让 sizeHint() / 布局拿到真实宽度，绘制由 paintEvent 负责
    update();
}

void ElidedLabel::setColor(const QColor &c)
{
    color_ = c;
    update();
}

void ElidedLabel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setFont(font());
    // 颜色自己存：样式表里的 color 不一定会同步到 palette，依赖它会画出黑字。
    p.setPen(color_);
    const QFontMetrics fm(font());
    const int avail = qMax(0, width() - 2);
    const QString shown = fm.elidedText(full_, Qt::ElideRight, avail);
    p.drawText(QRect(0, 0, width(), height()), align_, shown);
}

// ---------------------------------------------------------------------------
// IconButton
// ---------------------------------------------------------------------------
IconButton::IconButton(Icons::Kind kind, const QColor &fg, int size, QWidget *parent)
    : QAbstractButton(parent), kind_(kind), fg_(fg), size_(size)
{
    setFixedSize(size_, size_);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QAbstractButton::pressed, this, [this] { pressed_ = true; update(); });
    connect(this, &QAbstractButton::released, this, [this] { pressed_ = false; update(); });
}

void IconButton::setKind(Icons::Kind kind)
{
    kind_ = kind;
    update();
}

void IconButton::setColor(const QColor &c)
{
    fg_ = c;
    update();
}

void IconButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (pressed_) {
        p.setPen(Qt::NoPen);
        p.setBrush(pressTint());
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 12, 12);
    } else if (filled_) {
        p.setPen(Qt::NoPen);
        p.setBrush(tintOf(fg_, 0.88));
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 12, 12);
    }
    const qreal inset = size_ * 0.28;
    const QRectF r(inset, inset, size_ - 2 * inset, size_ - 2 * inset);
    p.save();
    if (mirrored_) {
        p.translate(r.center());
        p.scale(-1, 1);
        p.translate(-r.center());
    }
    Icons::paint(&p, kind_, r, fg_, 2.0);
    p.restore();
}

// ---------------------------------------------------------------------------
// Card
// ---------------------------------------------------------------------------
Card::Card(QWidget *parent, bool hero) : QWidget(parent), hero_(hero)
{
    body_ = new QVBoxLayout(this);
    body_->setContentsMargins(PagePad, 14, PagePad, 14);
    body_->setSpacing(8);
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
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    if (hero_) {
        // 大数字卡：从强调色淡底过渡到画布色，和参考图的暖色插画卡一个调子。
        // 用不透明渐变而不是图片或阴影，绘制成本几乎为零。
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0.0, tintOf(Theme::accent(), 0.82));
        g.setColorAt(0.55, tintOf(Theme::accent(), 0.90));
        g.setColorAt(1.0, tintOf(Theme::accent(), 0.96));
        p.setPen(QPen(tintOf(Theme::accent(), 0.70), 1));
        p.setBrush(g);
        p.drawRoundedRect(r, radius_, radius_);
        return;
    }
    p.setPen(QPen(hairline(), 1));
    p.setBrush(QColor(Qt::white));
    p.drawRoundedRect(r, radius_, radius_);
}

// ---------------------------------------------------------------------------
// Pill
// ---------------------------------------------------------------------------
Pill::Pill(const QString &text, PillKind kind, QWidget *parent)
    : QPushButton(text, parent), kind_(kind)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setMinimumHeight(TouchMin);
    setFont(fontOf(14, QFont::Medium));
    restyle();
}

void Pill::setKind(PillKind kind)
{
    kind_ = kind;
    restyle();
}

void Pill::restyle()
{
    const int radius = capsule_ ? TouchMin / 2 : 13;
    QString bg, fg, border;
    switch (kind_) {
    case PillKind::Accent:
        bg = styleColor(Theme::accent());
        fg = QStringLiteral("#FFFFFF");
        border = QStringLiteral("none");
        break;
    case PillKind::Outline:
        bg = QStringLiteral("#FFFFFF");
        fg = styleColor(Theme::TextDim);
        border = QStringLiteral("1px solid ") + styleColor(Theme::dividerStrong());
        break;
    case PillKind::Danger:
        bg = styleColor(tintOf(danger(), 0.90));
        fg = styleColor(danger());
        border = QStringLiteral("none");
        break;
    case PillKind::Ghost:
        bg = QStringLiteral("transparent");
        fg = styleColor(Theme::TextDim);
        border = QStringLiteral("none");
        break;
    case PillKind::Soft:
    default:
        bg = styleColor(Theme::softBg());
        fg = styleColor(Theme::Text);
        border = QStringLiteral("none");
        break;
    }
    setStyleSheet(QStringLiteral("QPushButton{background:%1;border:%2;border-radius:%3px;"
                                 "color:%4;padding:0 16px;font-size:14px;font-weight:500;}"
                                 "QPushButton:pressed{background:%5;}")
                      .arg(bg, border)
                      .arg(radius)
                      .arg(fg, styleColor(Theme::hoverStrong())));
}

// ---------------------------------------------------------------------------
// SectionHeader
// ---------------------------------------------------------------------------
SectionHeader::SectionHeader(const QString &title, QWidget *parent) : QWidget(parent)
{
    row_ = new QHBoxLayout(this);
    row_->setContentsMargins(4, 4, 2, 0);
    row_->setSpacing(8);
    auto *l = new QLabel(title);
    l->setFont(fontOf(15, QFont::DemiBold));
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(Theme::Text.name()));
    row_->addWidget(l);
    row_->addStretch(1);
}

void SectionHeader::setLink(const QString &text, const std::function<void()> &onClick)
{
    auto *b = new Pill(text, PillKind::Ghost);
    b->setCapsule(true);
    b->setMinimumHeight(TouchMin);
    b->setStyleSheet(QStringLiteral("QPushButton{background:transparent;border:none;"
                                    "color:%1;font-size:13px;padding:0 10px;}")
                         .arg(Theme::accentDark().name()));
    // 链接按钮本身要够大能点中（≥44dp），只是看起来轻。
    b->setMinimumWidth(TouchMin);
    if (onClick)
        connect(b, &QPushButton::clicked, this, [onClick] { onClick(); });
    row_->addWidget(b);
}

// ---------------------------------------------------------------------------
// Segmented
// ---------------------------------------------------------------------------
Segmented::Segmented(const QStringList &items, QWidget *parent)
    : QWidget(parent), items_(items)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(4, 4, 4, 4);
    h->setSpacing(4);
    for (int i = 0; i < items_.size(); ++i) {
        auto *b = new Pill(items_.at(i), PillKind::Ghost);
        b->setCapsule(true);
        b->setMinimumHeight(TouchMin);
        buttons_ << b;
        h->addWidget(b, 1);
        connect(b, &QPushButton::clicked, this, [this, i] {
            setCurrentIndex(i);
            emit currentChanged(current_);
        });
    }
    restyle();
}

void Segmented::setCurrentIndex(int index)
{
    if (index < 0 || index >= buttons_.size())
        return;
    current_ = index;
    restyle();
}

void Segmented::restyle()
{
    for (int i = 0; i < buttons_.size(); ++i) {
        const bool on = (i == current_);
        buttons_[i]->setStyleSheet(
            QStringLiteral("QPushButton{background:%1;border:none;border-radius:18px;"
                           "color:%2;font-size:14px;font-weight:%3;padding:0 8px;}")
                .arg(on ? Theme::accent().name() : QStringLiteral("transparent"),
                     on ? QStringLiteral("#FFFFFF") : Theme::TextDim.name(),
                     on ? QStringLiteral("600") : QStringLiteral("500")));
    }
}

// ---------------------------------------------------------------------------
// ChipGroup
// ---------------------------------------------------------------------------
ChipGroup::ChipGroup(const QStringList &labels, const QVector<QVariant> &values, int columns,
                     QWidget *parent)
    : QWidget(parent), labels_(labels), values_(values)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *g = new QGridLayout(this);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(8);
    g->setVerticalSpacing(8);
    const int cols = qMax(1, columns);
    checked_.resize(labels_.size());
    checked_.fill(false);
    for (int i = 0; i < labels_.size(); ++i) {
        auto *b = new Pill(labels_.at(i), PillKind::Outline);
        b->setCapsule(true);
        buttons_ << b;
        g->addWidget(b, i / cols, i % cols);
        connect(b, &QPushButton::clicked, this, [this, i] {
            if (multi_) {
                checked_[i] = !checked_.at(i);
            } else {
                for (int k = 0; k < checked_.size(); ++k)
                    checked_[k] = (k == i);
            }
            restyle();
            emit changed();
        });
    }
    // 每列等宽：胶囊按内容取最小宽度，多余宽度平分，按钮不会挤成一小条。
    for (int c = 0; c < cols; ++c)
        g->setColumnStretch(c, 1);
    if (!buttons_.isEmpty())
        checked_[0] = true;
    restyle();
}

void ChipGroup::setCurrentValue(const QVariant &value)
{
    for (int i = 0; i < values_.size(); ++i)
        if (values_.at(i) == value) {
            for (int k = 0; k < checked_.size(); ++k)
                checked_[k] = (k == i);
            restyle();
            return;
        }
}

void ChipGroup::setCurrentValues(const QVector<QVariant> &values)
{
    for (int i = 0; i < values_.size(); ++i)
        checked_[i] = values.contains(values_.at(i));
    restyle();
}

QVariant ChipGroup::currentValue() const
{
    for (int i = 0; i < checked_.size(); ++i)
        if (checked_.at(i))
            return values_.value(i);
    return QVariant();
}

QVector<QVariant> ChipGroup::selectedValues() const
{
    QVector<QVariant> out;
    for (int i = 0; i < checked_.size(); ++i)
        if (checked_.at(i))
            out << values_.value(i);
    return out;
}

void ChipGroup::restyle()
{
    for (int i = 0; i < buttons_.size(); ++i) {
        const bool on = checked_.at(i);
        buttons_[i]->setStyleSheet(
            QStringLiteral("QPushButton{background:%1;border:1px solid %2;border-radius:22px;"
                           "color:%3;font-size:14px;font-weight:%4;padding:0 6px;}")
                .arg(on ? Theme::accent().name() : QStringLiteral("#FFFFFF"),
                     on ? Theme::accent().name() : Theme::dividerStrong().name(),
                     on ? QStringLiteral("#FFFFFF") : Theme::TextDim.name(),
                     on ? QStringLiteral("600") : QStringLiteral("500")));
    }
}

// ---------------------------------------------------------------------------
// Row
// ---------------------------------------------------------------------------
Row::Row(Icons::Kind kind, const QString &title, QWidget *parent) : QAbstractButton(parent)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(RowHeight);

    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(6, 6, 4, 6);
    h->setSpacing(10);

    badge_ = new Badge(kind, Theme::accent(), 40, 13);
    h->addWidget(badge_, 0, Qt::AlignVCenter);

    auto *col = new QVBoxLayout;
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(1);
    title_ = new ElidedLabel(15, QFont::Medium, Theme::Text);
    title_->setFullText(title);
    col->addWidget(title_);
    sub_ = new ElidedLabel(12, QFont::Normal, Theme::TextDim);
    sub_->setFullText(QString());
    sub_->hide();
    col->addWidget(sub_);
    h->addLayout(col, 1);

    // 金额用普通 QLabel：它按 sizeHint 拿宽度，标题列拿剩下的宽度（最小 0）。
    // 之前金额也是可省略的标签，两列都是 Ignored，结果金额被压成「¥17,097…」。
    value_ = new QLabel;
    value_->setFont(Theme::numberFont(14, QFont::DemiBold));
    value_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    value_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    value_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    value_->hide();
    h->addWidget(value_, 0, Qt::AlignVCenter);

    actions_ = new QHBoxLayout;
    actions_->setContentsMargins(0, 0, 0, 0);
    actions_->setSpacing(0);
    h->addLayout(actions_);

    auto *chev = new IconButton(Icons::Kind::ChevronRight, Theme::TextFaint, 26);
    chev->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    chev->setEnabled(false);
    chevron_ = chev;
    h->addWidget(chevron_, 0, Qt::AlignVCenter);

    connect(this, &QAbstractButton::pressed, this, [this] { pressed_ = true; update(); });
    connect(this, &QAbstractButton::released, this, [this] { pressed_ = false; update(); });
}

void Row::setTitle(const QString &text)
{
    title_->setFullText(text);
}

void Row::setSubtitle(const QString &text)
{
    sub_->setFullText(text);
    sub_->setVisible(!text.isEmpty());
    setMinimumHeight(text.isEmpty() ? RowHeight : RowHeight + 6);
}

void Row::setValue(const QString &text, const QColor &color)
{
    value_->setText(text);
    value_->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(color.name()));
    value_->setVisible(!text.isEmpty());
}

void Row::setBadgeColor(const QColor &color)
{
    badge_->setColor(color);
}

void Row::setShowChevron(bool on)
{
    chevron_->setVisible(on);
}

void Row::setShowBadge(bool on)
{
    badge_->setVisible(on);
}

void Row::addAction(QWidget *w)
{
    if (!w)
        return;
    w->setParent(this);
    actions_->addWidget(w, 0, Qt::AlignVCenter);
}

void Row::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (pressed_) {
        p.setPen(Qt::NoPen);
        p.setBrush(pressTint());
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 12, 12);
    }
}

// ---------------------------------------------------------------------------
// StepBar
// ---------------------------------------------------------------------------
StepBar::StepBar(QLabel **label, const std::function<void(int)> &onStep, QWidget *parent)
    : QWidget(parent)
{
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *prev = new IconButton(Icons::Kind::ChevronRight, Theme::TextDim);
    prev->setMirrored(true);
    prev->setFilled(true);
    auto *next = new IconButton(Icons::Kind::ChevronRight, Theme::TextDim);
    next->setFilled(true);
    connect(prev, &IconButton::clicked, this, [onStep] { onStep(-1); });
    connect(next, &IconButton::clicked, this, [onStep] { onStep(1); });

    auto *l = new QLabel;
    l->setFont(fontOf(16, QFont::DemiBold));
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(Theme::Text.name()));
    if (label)
        *label = l;

    h->addWidget(prev);
    h->addWidget(l, 1);
    h->addWidget(next);
}

// ---------------------------------------------------------------------------
// BottomNav
// ---------------------------------------------------------------------------
namespace {
struct NavItem {
    Icons::Kind kind;
    const char *title;
};
const NavItem kNav[5] = {
    {Icons::Kind::Home, "首页"},
    {Icons::Kind::List, "账单"},
    {Icons::Kind::Plus, "记账"},
    {Icons::Kind::Pie, "统计"},
    {Icons::Kind::Settings, "我的"},
};
} // namespace

BottomNav::BottomNav(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(64);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
}

void BottomNav::setCurrent(int index)
{
    if (index == current_)
        return;
    current_ = index;
    update();
}

QRectF BottomNav::itemRect(int i) const
{
    const qreal w = width() / 5.0;
    return QRectF(i * w, 0, w, height());
}

int BottomNav::indexAt(const QPoint &pos) const
{
    if (pos.y() < 0 || pos.y() > height())
        return -1;
    for (int i = 0; i < 5; ++i)
        if (itemRect(i).contains(pos))
            return i;
    return -1;
}

void BottomNav::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xFF, 0xFF, 0xFF, 246));
    p.drawRect(rect());
    p.setPen(QPen(hairline(), 1));
    p.drawLine(0, 0, width(), 0);

    for (int i = 0; i < 5; ++i) {
        const QRectF r = itemRect(i);
        const bool active = (i == current_);

        if (i == 2) {
            // 中间圆钮：强调色实心 + 一圈同色淡环，是这一屏的主操作。
            const qreal d = 46;
            const QPointF c(r.center().x(), 26);
            p.setPen(Qt::NoPen);
            p.setBrush(tintOf(Theme::accent(), 0.84));
            p.drawEllipse(c, d / 2 + 5, d / 2 + 5);
            QColor fill = Theme::accent();
            if (pressed_ == 2)
                fill = Theme::accentPressed();
            p.setBrush(fill);
            p.drawEllipse(c, d / 2, d / 2);
            Icons::paint(&p, Icons::Kind::Plus, QRectF(c.x() - 11, c.y() - 11, 22, 22),
                         QColor(Qt::white), 2.4);
            p.setPen(active ? Theme::accent() : Theme::TextDim);
            p.setFont(fontOf(11, QFont::DemiBold));
            // 文字画在圆钮下沿到导航底边之间：圆心 26 + 半径 23 = 49，下面还剩 15dp，
            // 正好一行 11px 的字。画到 52 就会被导航条下沿裁掉半行。
            p.drawText(QRectF(r.left(), 48, r.width(), 15), Qt::AlignCenter,
                       QString::fromUtf8(kNav[i].title));
            continue;
        }

        if (pressed_ == i) {
            p.setPen(Qt::NoPen);
            p.setBrush(pressTint());
            p.drawRoundedRect(r.adjusted(8, 6, -8, -8), 14, 14);
        }

        const QColor fg = active ? Theme::accent() : Theme::TextDim;
        const QRectF iconRect(r.center().x() - 11, 10, 22, 22);
        Icons::paint(&p, kNav[i].kind, iconRect, fg, active ? 2.1 : 1.7);
        p.setPen(fg);
        p.setFont(fontOf(11, active ? QFont::DemiBold : QFont::Normal));
        p.drawText(QRectF(r.left(), 37, r.width(), 16), Qt::AlignCenter,
                   QString::fromUtf8(kNav[i].title));
    }
}

void BottomNav::mousePressEvent(QMouseEvent *e)
{
    pressed_ = indexAt(e->pos());
    update();
}

void BottomNav::mouseReleaseEvent(QMouseEvent *e)
{
    const int idx = indexAt(e->pos());
    if (idx >= 0 && idx == pressed_)
        emit activated(idx);
    pressed_ = -1;
    update();
}

// ---------------------------------------------------------------------------
// TopBar
// ---------------------------------------------------------------------------
TopBar::TopBar(const QString &title, bool showBack, QWidget *parent) : QWidget(parent)
{
    setFixedHeight(54);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(6, 0, 8, 0);
    h->setSpacing(4);

    if (showBack) {
        auto *back = new IconButton(Icons::Kind::ChevronRight, Theme::Text);
        back->setMirrored(true);
        connect(back, &IconButton::clicked, this, &TopBar::backRequested);
        h->addWidget(back);
    } else {
        h->addSpacing(8);
    }

    title_ = new ElidedLabel(17, QFont::DemiBold, Theme::Text);
    title_->setFullText(title);
    h->addWidget(title_, 1);

    actions_ = new QHBoxLayout;
    actions_->setContentsMargins(0, 0, 0, 0);
    actions_->setSpacing(4);
    h->addLayout(actions_);
}

void TopBar::setTitle(const QString &text)
{
    title_->setFullText(text);
}

void TopBar::setAction(QWidget *w)
{
    if (!w)
        return;
    w->setParent(this);
    actions_->addWidget(w, 0, Qt::AlignVCenter);
}

// ---------------------------------------------------------------------------
// Bar
// ---------------------------------------------------------------------------
Bar::Bar(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(8);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void Bar::setProgress(double ratio, const QColor &fill)
{
    ratio_ = qBound(0.0, ratio, 1.0);
    fill_ = fill;
    update();
}

void Bar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF track(0, 1, width(), height() - 2);
    const qreal rad = track.height() / 2.0;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x34, 0x30, 0x2B, 18));
    p.drawRoundedRect(track, rad, rad);
    if (ratio_ > 0.001) {
        QRectF filled = track;
        filled.setWidth(qMax(track.height(), track.width() * ratio_));
        p.setBrush(fill_);
        p.drawRoundedRect(filled, rad, rad);
    }
}

// ---------------------------------------------------------------------------
// Sheet：整屏半透明遮罩 + 居中白卡片
//
// 手机上的表单、确认框、提示框、数字键盘、单选弹层都建在它上面。
// 遮罩自己画（不靠样式表），卡片用现成的 Card（已经有圆角和描边）。
// 没有它，这些弹层就是一块块浮在整屏表单上的白板，和底下的表单混成一片。
// ---------------------------------------------------------------------------
namespace {

class Sheet : public QDialog
{
public:
    explicit Sheet(QWidget *parent) : QDialog(parent)
    {
        setModal(true);
        // 无边框、整屏铺满：这样遮罩能盖住下面的整屏表单。
        setWindowFlag(Qt::FramelessWindowHint, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFixedSize(sheetSize(parent));

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(24, 0, 24, 0);
        outer->addStretch(1);
        card_ = new Card;
        card_->setPadding(22, 22, 22, 18);
        card_->body()->setSpacing(12);
        outer->addWidget(card_);
        outer->addStretch(1);
    }

    QVBoxLayout *body() const { return card_->body(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(0x20, 0x1C, 0x18, 120));   // 约 47% 黑
    }

private:
    Card *card_ = nullptr;
};

} // namespace

// ---------------------------------------------------------------------------
// 数字键盘
// ---------------------------------------------------------------------------
double askAmount(QWidget *parent, const QString &title, const QString &subtitle,
                 double initialDisplay, double maxDisplay)
{
    // 数字键盘也用带遮罩的 Sheet：否则它是一块浮在整屏表单上的白板，
    // 底下表单的「取消 / 保存」还露着，屏幕上同时出现两套「取消」，很容易点错。
    Sheet dlg(parent);
    dlg.setWindowTitle(title);

    // 按可用高度决定紧凑还是宽松：手机横屏只有 ~390dp，四个键行 + 底栏必须放得下，
    // 否则对话框会被系统裁掉一半。
    const QSize avail = sheetSize(parent);
    const bool compact = avail.height() < 520;
    const int keyH = compact ? 46 : 54;
    const int actH = compact ? 46 : 50;

    auto *v = dlg.body();
    v->setSpacing(compact ? 6 : 10);
    // 键盘弹层的左右留白由卡片自己给（Sheet 的 24dp + Card 的 22dp），
    // 原来那份 16dp 的 margins 去掉，否则按键会被挤得比别的弹层窄一圈。

    // 标题与金额同排：省下一整行高度，按键才够大。
    auto *head = new QHBoxLayout;
    head->setContentsMargins(0, 0, 0, 0);
    head->setSpacing(8);
    auto *titleCol = new QVBoxLayout;
    titleCol->setContentsMargins(0, 0, 0, 0);
    titleCol->setSpacing(1);
    auto *titleLabel = new QLabel(title);
    titleLabel->setFont(fontOf(compact ? 14 : 16, QFont::DemiBold));
    titleLabel->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    titleCol->addWidget(titleLabel);
    if (!compact && !subtitle.isEmpty()) {
        auto *sub = new QLabel(subtitle);
        sub->setFont(fontOf(12));
        sub->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        titleCol->addWidget(sub);
    }
    head->addLayout(titleCol, 1);

    auto *valueLabel = new QLabel;
    valueLabel->setFont(Theme::numberFont(compact ? 26 : 30, QFont::DemiBold));
    valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    valueLabel->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    head->addWidget(valueLabel, 0, Qt::AlignVCenter);
    v->addLayout(head);

    QString typed = initialDisplay > 0.0
                        ? QString::number(initialDisplay, 'f', 2)
                        : QString();
    if (typed == QLatin1String("0.00"))
        typed.clear();
    auto refreshValue = [&] {
        valueLabel->setText(Theme::symbol()
                            + (typed.isEmpty() ? QStringLiteral("0") : typed));
    };
    refreshValue();

    auto *grid = new QGridLayout;
    grid->setSpacing(compact ? 6 : 8);
    // 退格键按下标识别，不靠比较字符：原来拿按键文字和 QLatin1String 里的
    // 退格符比较，而 QLatin1String 把 UTF-8 源文件里的三个字节当成三个
    // Latin-1 字符，和 QString 里的 U+232B 永远不相等——结果退格键从一开始
    // 就没生效，点它反而把那个方框字符追加进金额。
    enum Key { KeyDot = 9, KeyBack = 11 };
    const QStringList keys = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"),
                              QStringLiteral("4"), QStringLiteral("5"), QStringLiteral("6"),
                              QStringLiteral("7"), QStringLiteral("8"), QStringLiteral("9"),
                              QStringLiteral("."), QStringLiteral("0"), QString()};
    for (int i = 0; i < keys.size(); ++i) {
        const bool isBack = (i == KeyBack);
        auto *b = new QPushButton(keys.at(i));
        b->setMinimumHeight(keyH);
        b->setFont(fontOf(compact ? 18 : 21, QFont::Medium));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        if (isBack) {
            // 「⌫」这个字符在安卓自带字体里没有字形，会画成一个方框；
            // 改用自绘图标，两端一致。
            b->setText(QString());
            b->setIcon(Icons::icon(Icons::Kind::Backspace, Theme::Text, 24));
            b->setIconSize(QSize(24, 24));
        }
        b->setStyleSheet(QStringLiteral(
                             "QPushButton{background:%1;border:none;border-radius:12px;"
                             "color:%2;} QPushButton:pressed{background:%3;}")
                             .arg(Theme::softBg().name(), Theme::Text.name(),
                                  Theme::hoverStrong().name()));
        QObject::connect(b, &QPushButton::clicked, &dlg, [&, i] {
            if (i == KeyBack) {
                typed.chop(1);
            } else if (i == KeyDot) {
                if (!typed.contains(QLatin1Char('.')))
                    typed += (typed.isEmpty() ? QStringLiteral("0.") : QStringLiteral("."));
            } else {
                const int dot = typed.indexOf(QLatin1Char('.'));
                if (dot >= 0 && typed.length() - dot > 2)
                    return;   // 最多两位小数
                if (typed == QLatin1String("0"))
                    typed.clear();
                if (typed.length() >= 10)
                    return;
                typed += keys.at(i);
            }
            refreshValue();
        });
        grid->addWidget(b, i / 3, i % 3);
    }
    v->addLayout(grid);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(10);
    auto *cancel = new Pill(QStringLiteral("取消"), PillKind::Soft);
    cancel->setMinimumHeight(actH);
    auto *ok = new Pill(QStringLiteral("确定"), PillKind::Accent);
    ok->setMinimumHeight(actH);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    actions->addWidget(cancel, 1);
    actions->addWidget(ok, 2);
    v->addLayout(actions);

    if (dlg.exec() != QDialog::Accepted)
        return -1.0;
    bool okNum = false;
    const double value = typed.toDouble(&okNum);
    if (!okNum || value <= 0.0)
        return -1.0;
    return qMin(value, maxDisplay);
}

bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText)
{
    Sheet dlg(parent);
    const int cardW = sheetSize(parent).width() - 48 - 44;
    auto *v = dlg.body();

    auto *t = new QLabel(title);
    t->setFont(fontOf(17, QFont::DemiBold));
    t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    v->addWidget(t);
    v->addWidget(wrappedLabel(text, 14, Theme::TextDim, cardW));

    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    auto *cancel = new Pill(QStringLiteral("取消"), PillKind::Soft);
    cancel->setMinimumHeight(48);
    auto *ok = new Pill(acceptText, PillKind::Danger);
    ok->setMinimumHeight(48);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    row->addWidget(cancel, 1);
    row->addWidget(ok, 1);
    v->addLayout(row);
    return dlg.exec() == QDialog::Accepted;
}

void notice(QWidget *parent, const QString &title, const QString &text)
{
    Sheet dlg(parent);
    const int cardW = sheetSize(parent).width() - 48 - 44;
    auto *v = dlg.body();

    auto *t = new QLabel(title);
    t->setFont(fontOf(17, QFont::DemiBold));
    t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    v->addWidget(t);
    v->addWidget(wrappedLabel(text, 14, Theme::TextDim, cardW));
    auto *ok = new Pill(QStringLiteral("知道了"), PillKind::Accent);
    ok->setMinimumHeight(48);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    v->addWidget(ok);
    dlg.exec();
}

// ---------------------------------------------------------------------------
// pickOne：单选弹层
// ---------------------------------------------------------------------------
QVariant pickOne(QWidget *parent, const QString &title, const QStringList &labels,
                 const QVector<QVariant> &values, const QVariant &current)
{
    if (labels.isEmpty())
        return QVariant();
    Sheet dlg(parent);
    dlg.setWindowTitle(title);

    // 标题栏 + 列表放在白卡片里（Sheet 已经把卡片居中并铺好遮罩）。
    auto *outer = new QVBoxLayout;
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    dlg.body()->addLayout(outer);

    auto *bar = new QWidget;
    bar->setFixedHeight(56);
    auto *barRow = new QHBoxLayout(bar);
    barRow->setContentsMargins(16, 0, 6, 0);
    auto *t = new QLabel(title);
    t->setFont(fontOf(17, QFont::DemiBold));
    t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    barRow->addWidget(t, 1);
    auto *close = new IconButton(Icons::Kind::Close, Theme::TextDim);
    QObject::connect(close, &IconButton::clicked, &dlg, &QDialog::reject);
    barRow->addWidget(close);
    outer->addWidget(bar);

    auto *content = new QWidget;
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(8, 0, 8, 12);
    v->setSpacing(2);
    QVariant chosen;
    bool picked = false;
    for (int i = 0; i < labels.size(); ++i) {
        auto *row = new Row(Icons::Kind::Grid, labels.at(i));
        row->setShowBadge(false);
        row->setShowChevron(false);
        if (values.value(i) == current) {
            auto *check = new IconButton(Icons::Kind::Check, Theme::accent(), 32);
            check->setAttribute(Qt::WA_TransparentForMouseEvents, true);
            check->setEnabled(false);
            row->addAction(check);
        }
        const QVariant value = values.value(i);
        QObject::connect(row, &Row::clicked, &dlg, [&dlg, value, &chosen, &picked] {
            chosen = value;
            picked = true;
            dlg.accept();
        });
        v->addWidget(row);
    }
    v->addStretch(1);
    // 弹层高度封顶：选项再多也只占屏幕的七成，剩下的交给滚动。
    auto *area = scrollHost(content);
    area->setMaximumHeight(qMax(240, int(sheetSize(parent).height() * 0.6)));
    outer->addWidget(area, 1);

    if (dlg.exec() != QDialog::Accepted || !picked)
        return QVariant();
    return chosen;
}

QLabel *sectionLabel(const QString &text)
{
    auto *l = new QLabel(text);
    l->setFont(fontOf(12, QFont::Medium));
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent; padding:8px 4px 2px 4px;")
                         .arg(Theme::TextDim.name()));
    return l;
}

QLabel *emptyHint(const QString &text)
{
    auto *l = new QLabel(text);
    l->setFont(fontOf(13));
    l->setAlignment(Qt::AlignCenter);
    l->setWordWrap(true);
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent; padding:26px 8px;")
                         .arg(Theme::TextFaint.name()));
    return l;
}

QLabel *wrappedLabel(const QString &text, int px, const QColor &color, int contentWidth)
{
    auto *l = new QLabel(text);
    l->setFont(fontOf(px));
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(color.name()));
    l->setWordWrap(true);
    // 高度按「已知宽度」重算一遍，而不是让布局用「宽度未知时」的 sizeHint。
    const QFontMetrics fm(l->font());
    const QRect r = fm.boundingRect(QRect(0, 0, qMax(40, contentWidth), 10000),
                                    Qt::TextWordWrap, text);
    l->setFixedHeight(r.height() + 2);
    return l;
}

void applyCanvas(QWidget *w)
{
    if (!w)
        return;
    QPalette pal = w->palette();
    pal.setColor(QPalette::Window, Theme::bgColor());
    w->setPalette(pal);
    w->setAutoFillBackground(true);
    w->setProperty("ldCanvas", true);
}

void refreshCanvas(QWidget *root)
{
    if (!root)
        return;
    QList<QWidget *> all = root->findChildren<QWidget *>();
    all.prepend(root);
    for (QWidget *w : all) {
        if (w->property("ldCanvas").toBool()) {
            QPalette pal = w->palette();
            pal.setColor(QPalette::Window, Theme::bgColor());
            w->setPalette(pal);
        }
        // 卡片、图标、进度条都在 paintEvent 里现取 Theme 的颜色，
        // 重画一遍就能跟上新色调（这一步只在换色调时跑，不在滚动路径上）。
        w->update();
    }
}

// ---------------------------------------------------------------------------
// 滚动容器
// ---------------------------------------------------------------------------
QWidget *scrollHost(QWidget *content)
{
    auto *area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setWidget(content);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->viewport()->setAutoFillBackground(false);
    content->setMinimumWidth(0);
#ifdef Q_OS_ANDROID
    QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
#else
    // 桌面自检：鼠标左键拖动也能滚，方便在 PC 上验证「滑得动」。
    QScroller::grabGesture(area->viewport(), QScroller::LeftMouseButtonGesture);
#endif
    if (QScroller *sc = QScroller::scroller(area->viewport())) {
        QScrollerProperties prop = sc->scrollerProperties();
        // 拇指滑动应该「跟手后立刻减速」，默认参数偏滑。
        prop.setScrollMetric(QScrollerProperties::DecelerationFactor, 0.35);
        prop.setScrollMetric(QScrollerProperties::MaximumVelocity, 0.9);
        prop.setScrollMetric(QScrollerProperties::OvershootDragResistanceFactor, 0.3);
        prop.setScrollMetric(QScrollerProperties::OvershootScrollDistanceFactor, 0.15);
        sc->setScrollerProperties(prop);
    }
    return area;
}

void fitList(QListWidget *list)
{
    if (!list)
        return;
    list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // 列表嵌在页面滚动区里：它自己不能再滚，否则手指在列表上拖时滚的是列表，
    // 滚到头就卡住（嵌套滚动互相抢手势）。
    QScroller::ungrabGesture(list->viewport());
    int h = list->frameWidth() * 2;
    for (int i = 0; i < list->count(); ++i)
        h += list->sizeHintForRow(i) + list->spacing();
    list->setFixedHeight(qMax(h, 1));
}

// ---------------------------------------------------------------------------
// 追加样式
// ---------------------------------------------------------------------------
QString mobileStyleSheet()
{
    // 桌面样式表里的下拉项 / 菜单项 / 滚动条都是给鼠标设计的（26dp 高），
    // 这里统一放大到手指能点中的尺寸，并让滚动条只剩一条细线（触屏不需要拖它）。
    return QStringLiteral(R"(
QComboBox { min-height: 46px; font-size: 15px; padding: 8px 12px; border-radius: 12px; }
QComboBox::drop-down { width: 30px; }
QComboBox QAbstractItemView { padding: 6px; border-radius: 12px; }
QComboBox QAbstractItemView::item { min-height: 46px; padding: 6px 12px; font-size: 15px; }
QMenu::item { min-height: 46px; padding: 8px 20px; font-size: 15px; }
QScrollBar:vertical { width: 3px; margin: 0; }
QScrollBar::handle:vertical { min-height: 36px; border-radius: 2px; }
QScrollBar:horizontal { height: 0; margin: 0; }
QScrollBar::handle:horizontal { min-height: 0; }
QCheckBox { spacing: 10px; font-size: 15px; min-height: 46px; }
QCheckBox::indicator { width: 22px; height: 22px; border-radius: 7px; }
QCalendarWidget QToolButton { min-height: 46px; min-width: 46px; }
QCalendarWidget QAbstractItemView::item { min-height: 46px; }
QDateTimeEdit, QDateEdit, QTimeEdit, QLineEdit { font-size: 15px; min-height: 46px;
                                                 padding: 8px 12px; border-radius: 12px; }
QDateEdit::drop-down, QDateTimeEdit::drop-down { border: none; width: 30px; }
QTimeEdit::up-button, QTimeEdit::down-button,
QDateEdit::up-button, QDateEdit::down-button,
QDateTimeEdit::up-button, QDateTimeEdit::down-button { width: 0; border: none; }
QDialog QLabel { font-size: 14px; }
QMessageBox QPushButton { min-height: 46px; min-width: 96px; }
)");
}

QString phoneStyleSheet()
{
    return Theme::styleSheet() + mobileStyleSheet();
}

// ---------------------------------------------------------------------------
// LedgerDelegate
// ---------------------------------------------------------------------------
LedgerDelegate::LedgerDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

QSize LedgerDelegate::sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    Q_UNUSED(opt);
    const bool header = index.data(RoleKind).toInt() == 0;
    return QSize(200, header ? 38 : 68);
}

void LedgerDelegate::paint(QPainter *p, const QStyleOptionViewItem &opt,
                           const QModelIndex &index) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);

    const QRect r = opt.rect;
    const bool header = index.data(RoleKind).toInt() == 0;

    if (header) {
        p->setPen(Theme::TextDim);
        p->setFont(fontOf(12, QFont::Medium));
        p->drawText(r.adjusted(14, 14, -14, -4), Qt::AlignLeft | Qt::AlignVCenter,
                    index.data(RoleTitle).toString());
        p->restore();
        return;
    }

    if (opt.state & QStyle::State_Selected) {
        p->setPen(Qt::NoPen);
        p->setBrush(pressTint());
        p->drawRect(r);
    }

    QColor tint = index.data(RoleColor).value<QColor>();
    if (!tint.isValid())
        tint = Theme::accent();

    const qreal d = 40;
    const QRectF badge(r.left() + 14, r.center().y() - d / 2, d, d);
    p->setPen(Qt::NoPen);
    p->setBrush(tintOf(tint, 0.86));
    p->drawRoundedRect(badge, 13, 13);
    const Icons::Kind kind = static_cast<Icons::Kind>(index.data(RoleIcon).toInt());
    Icons::paint(p, kind, badge.adjusted(10, 10, -10, -10), tint, 1.8);

    const int textLeft = int(badge.right()) + 12;
    const QString value = index.data(RoleValue).toString();
    const int valueW = value.isEmpty()
                           ? 0
                           : QFontMetrics(Theme::numberFont(15, QFont::DemiBold))
                                     .horizontalAdvance(value) + 10;
    const int textRight = r.right() - 14 - valueW;

    p->setPen(Theme::Text);
    p->setFont(fontOf(15, QFont::Medium));
    const QRect titleRect(textLeft, r.top() + 11, qMax(0, textRight - textLeft), 22);
    p->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(fontOf(15)).elidedText(index.data(RoleTitle).toString(),
                                                    Qt::ElideRight, titleRect.width()));
    p->setPen(Theme::TextDim);
    p->setFont(fontOf(12));
    const QRect subRect(textLeft, r.top() + 34, qMax(0, textRight - textLeft), 18);
    p->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(fontOf(12)).elidedText(index.data(RoleSubtitle).toString(),
                                                    Qt::ElideRight, subRect.width()));

    if (!value.isEmpty()) {
        p->setPen(index.data(RoleColor).value<QColor>());
        p->setFont(Theme::numberFont(15, QFont::DemiBold));
        p->drawText(QRect(r.right() - 14 - valueW, r.top(), valueW, r.height()),
                    Qt::AlignRight | Qt::AlignVCenter, value);
    }

    p->setPen(QPen(hairline(), 1));
    p->drawLine(textLeft, r.bottom(), r.right() - 14, r.bottom());
    p->restore();
}

} // namespace Mobile
