#include "MobileKit.h"

#include <QDialog>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QVBoxLayout>
#include <QtMath>

namespace Mobile {

namespace {

// 描边色：白卡片在浅色画布上靠这一圈淡线分层，比阴影便宜得多。
QColor hairline()
{
    return QColor(0x34, 0x30, 0x2B, 16);
}

QColor pressTint()
{
    return QColor(0x34, 0x30, 0x2B, 14);
}

void paintIcon(QPainter *p, Icons::Kind kind, const QRectF &r, const QColor &color,
               qreal stroke = 1.7)
{
    Icons::paint(p, kind, r, color, stroke);
}

} // namespace

QFont fontOf(int px, int weight)
{
    return Theme::uiFont(px, weight);
}

// ---------------------------------------------------------------------------
// Card
// ---------------------------------------------------------------------------
Card::Card(QWidget *parent) : QWidget(parent)
{
    body_ = new QVBoxLayout(this);
    body_->setContentsMargins(PagePad, 12, PagePad, 12);
    body_->setSpacing(6);
    setAttribute(Qt::WA_StyledBackground, false);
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
    p.setPen(QPen(hairline(), 1));
    p.setBrush(QColor(Qt::white));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius_, radius_);
}

// ---------------------------------------------------------------------------
// Row
// ---------------------------------------------------------------------------
Row::Row(Icons::Kind kind, const QString &title, QWidget *parent)
    : QAbstractButton(parent), kind_(kind), title_(title)
{
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(RowMinHeight);
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QAbstractButton::pressed, this, [this] { pressed_ = true; update(); });
    connect(this, &QAbstractButton::released, this, [this] { pressed_ = false; update(); });
}

void Row::setTitle(const QString &text) { title_ = text; update(); }
void Row::setSubtitle(const QString &text) { subtitle_ = text; update(); }
void Row::setBadgeColor(const QColor &bg) { badge_ = bg; update(); }
void Row::setShowChevron(bool on) { chevron_ = on; update(); }
void Row::setDanger(bool on) { danger_ = on; update(); }

void Row::setValue(const QString &text, const QColor &color)
{
    value_ = text;
    valueColor_ = color;
    update();
}

QSize Row::sizeHint() const
{
    return QSize(300, subtitle_.isEmpty() ? RowMinHeight : RowMinHeight + 6);
}

void Row::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    if (pressed_ || underMouse()) {
        p.setPen(Qt::NoPen);
        p.setBrush(pressed_ ? pressTint() : QColor(0x34, 0x30, 0x2B, 7));
        p.drawRoundedRect(rect(), 10, 10);
    }

    const qreal badgeSize = 36;
    const QRectF badgeRect(4, (height() - badgeSize) / 2.0, badgeSize, badgeSize);
    p.setPen(Qt::NoPen);
    QColor bg = badge_;
    bg.setAlpha(danger_ ? 30 : 34);
    p.setBrush(bg);
    p.drawRoundedRect(badgeRect, 11, 11);
    paintIcon(&p, kind_, badgeRect.adjusted(9, 9, -9, -9),
              danger_ ? QColor(0xB0, 0x3A, 0x3E) : badge_, 1.8);

    const int textLeft = int(badgeRect.right()) + 12;
    const int chevronW = chevron_ ? 22 : 0;
    const int valueW = value_.isEmpty()
                           ? 0
                           : QFontMetrics(fontOf(14, QFont::DemiBold)).horizontalAdvance(value_) + 8;
    const int textRight = width() - valueW - chevronW - 10;

    const bool twoLine = !subtitle_.isEmpty();
    p.setPen(danger_ ? QColor(0xB0, 0x3A, 0x3E) : Theme::Text);
    p.setFont(fontOf(15, QFont::Medium));
    const QRect titleRect(textLeft, twoLine ? 9 : 0, textRight - textLeft,
                          twoLine ? 24 : height());
    p.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(fontOf(15)).elidedText(title_, Qt::ElideRight,
                                                 titleRect.width()));
    if (twoLine) {
        p.setPen(Theme::TextDim);
        p.setFont(fontOf(12));
        const QRect subRect(textLeft, 30, textRight - textLeft, 18);
        p.drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(fontOf(12)).elidedText(subtitle_, Qt::ElideRight,
                                                     subRect.width()));
    }

    if (!value_.isEmpty()) {
        p.setPen(valueColor_);
        p.setFont(fontOf(15, QFont::DemiBold));
        p.drawText(QRect(width() - valueW - chevronW - 4, 0, valueW, height()),
                   Qt::AlignRight | Qt::AlignVCenter, value_);
    }

    if (chevron_) {
        const QRectF cr(width() - 20, height() / 2.0 - 6, 12, 12);
        paintIcon(&p, Icons::Kind::ChevronRight, cr, Theme::TextFaint, 1.9);
    }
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
    {Icons::Kind::Home, "概览"},
    {Icons::Kind::List, "明细"},
    {Icons::Kind::Plus, ""},          // 中间的记一笔按钮
    {Icons::Kind::Pie, "统计"},
    {Icons::Kind::Settings, "我的"},
};
} // namespace

BottomNav::BottomNav(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(NavHeight);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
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
    p.setBrush(QColor(Qt::white));
    p.drawRect(rect());
    p.setPen(QPen(hairline(), 1));
    p.drawLine(0, 1, width(), 1);

    for (int i = 0; i < 5; ++i) {
        const QRectF r = itemRect(i);
        const bool active = (i == current_);

        if (i == 2) {
            // 中间圆钮：强调色实心，比两侧图标更醒目，是这一屏的主操作。
            const qreal d = 46;
            const QRectF circle(r.center().x() - d / 2, 4, d, d);
            QColor c = Theme::accent();
            if (pressed_ == 2)
                c = Theme::accentPressed();
            else if (hover_ == 2)
                c = Theme::accentHover();
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawEllipse(circle);
            paintIcon(&p, Icons::Kind::Plus, circle.adjusted(13, 13, -13, -13), QColor(Qt::white), 2.2);
            continue;
        }

        if (hover_ == i && !active) {
            p.setPen(Qt::NoPen);
            p.setBrush(pressTint());
            p.drawRoundedRect(r.adjusted(6, 6, -6, -6), 12, 12);
        }

        const QColor fg = active ? Theme::accent() : Theme::TextDim;
        const QRectF iconRect(r.center().x() - 11, 10, 22, 22);
        paintIcon(&p, kNav[i].kind, iconRect, fg, active ? 2.0 : 1.7);
        p.setPen(fg);
        p.setFont(fontOf(11, active ? QFont::DemiBold : QFont::Normal));
        p.drawText(QRectF(r.left(), 36, r.width(), 18), Qt::AlignCenter,
                   QString::fromUtf8(kNav[i].title));
    }
}

void BottomNav::mousePressEvent(QMouseEvent *e)
{
    pressed_ = indexAt(e->pos());
    update();
}

void BottomNav::mouseMoveEvent(QMouseEvent *e)
{
    const int idx = indexAt(e->pos());
    if (idx != hover_) {
        hover_ = idx;
        update();
    }
}

void BottomNav::mouseReleaseEvent(QMouseEvent *e)
{
    const int idx = indexAt(e->pos());
    if (idx >= 0 && idx == pressed_)
        emit activated(idx);
    pressed_ = -1;
    update();
}

void BottomNav::leaveEvent(QEvent *)
{
    hover_ = -1;
    update();
}

// ---------------------------------------------------------------------------
// TopBar
// ---------------------------------------------------------------------------
TopBar::TopBar(const QString &title, bool showBack, QWidget *parent)
    : QWidget(parent), title_(title), back_(showBack)
{
    setFixedHeight(52);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void TopBar::setTitle(const QString &text)
{
    title_ = text;
    update();
}

void TopBar::setAction(QWidget *w)
{
    if (!w)
        return;
    w->setParent(this);
    const int ww = w->sizeHint().width();
    w->setGeometry(width() - ww - 12, (height() - w->height()) / 2, ww, w->height());
    w->show();
    update();
}

void TopBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(Qt::white));
    p.drawRect(rect());
    p.setPen(QPen(hairline(), 1));
    p.drawLine(0, height() - 1, width(), height() - 1);

    int left = 16;
    if (back_) {
        const QRectF ar(12, height() / 2.0 - 11, 22, 22);
        // 用旋转过的箭头画「返回」：ChevronRight 转 180°。
        p.save();
        p.translate(ar.center());
        p.rotate(180);
        p.translate(-ar.center());
        paintIcon(&p, Icons::Kind::ChevronRight, ar, Theme::Text, 2.0);
        p.restore();
        left = 44;
    }
    p.setPen(Theme::Text);
    p.setFont(fontOf(17, QFont::DemiBold));
    p.drawText(QRect(left, 0, width() - left - 90, height()),
               Qt::AlignLeft | Qt::AlignVCenter, title_);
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
// 数字键盘
// ---------------------------------------------------------------------------
double askAmount(QWidget *parent, const QString &title, const QString &subtitle,
                 double initialDisplay, double maxDisplay)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setModal(true);
    dlg.setStyleSheet(QStringLiteral("QDialog{background:#FFFFFF;}"));

    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(18, 14, 18, 14);
    v->setSpacing(8);

    auto *titleLabel = new QLabel(title);
    titleLabel->setFont(fontOf(16, QFont::DemiBold));
    titleLabel->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    v->addWidget(titleLabel);
    if (!subtitle.isEmpty()) {
        auto *sub = new QLabel(subtitle);
        sub->setFont(fontOf(12));
        sub->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        v->addWidget(sub);
    }

    auto *valueLabel = new QLabel;
    valueLabel->setFont(Theme::numberFont(30, QFont::DemiBold));
    valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    valueLabel->setStyleSheet(QStringLiteral("color:%1; padding:2px 4px;")
                                  .arg(Theme::Text.name()));
    v->addWidget(valueLabel);

    QString typed = QString::number(initialDisplay, 'f', initialDisplay > 0.0 ? 2 : 0);
    if (typed == QLatin1String("0"))
        typed.clear();
    auto refreshValue = [&] {
        valueLabel->setText(QStringLiteral("%1%2").arg(Theme::symbol(),
                                                       typed.isEmpty() ? QStringLiteral("0") : typed));
    };
    refreshValue();

    auto *grid = new QGridLayout;
    grid->setSpacing(8);
    const QStringList keys = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"),
                              QStringLiteral("4"), QStringLiteral("5"), QStringLiteral("6"),
                              QStringLiteral("7"), QStringLiteral("8"), QStringLiteral("9"),
                              QStringLiteral("."), QStringLiteral("0"), QStringLiteral("⌫")};
    for (int i = 0; i < keys.size(); ++i) {
        const QString k = keys.at(i);
        auto *b = new QPushButton(k);
        b->setMinimumHeight(52);
        b->setFont(fontOf(20, QFont::Medium));
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QStringLiteral(
                             "QPushButton{background:%1;border:none;border-radius:12px;"
                             "color:%2;} QPushButton:pressed{background:%3;}")
                             .arg(Theme::softBg().name(), Theme::Text.name(),
                                  Theme::hover().name()));
        QObject::connect(b, &QPushButton::clicked, &dlg, [&, k] {
            if (k == QLatin1String("⌫")) {
                typed.chop(1);
            } else if (k == QLatin1String(".")) {
                if (!typed.contains(QLatin1Char('.')))
                    typed += (typed.isEmpty() ? QStringLiteral("0.") : QStringLiteral("."));
            } else {
                if (typed.contains(QLatin1Char('.'))) {
                    const int dot = typed.indexOf(QLatin1Char('.'));
                    if (typed.length() - dot > 2)
                        return;   // 最多两位小数
                }
                if (typed == QLatin1String("0"))
                    typed.clear();
                if (typed.length() >= 10)
                    return;
                typed += k;
            }
            refreshValue();
        });
        grid->addWidget(b, i / 3, i % 3);
    }
    v->addLayout(grid);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(10);
    auto *cancel = new QPushButton(QStringLiteral("取消"));
    cancel->setMinimumHeight(48);
    cancel->setFont(fontOf(15, QFont::Medium));
    cancel->setStyleSheet(QStringLiteral(
                              "QPushButton{background:%1;border:none;border-radius:12px;color:%2;}")
                              .arg(Theme::softBg().name(), Theme::TextDim.name()));
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    auto *ok = new QPushButton(QStringLiteral("确定"));
    ok->setMinimumHeight(48);
    ok->setFont(fontOf(15, QFont::DemiBold));
    ok->setStyleSheet(QStringLiteral(
                          "QPushButton{background:%1;border:none;border-radius:12px;color:#FFFFFF;}")
                          .arg(Theme::accent().name()));
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    actions->addWidget(cancel, 1);
    actions->addWidget(ok, 2);
    v->addLayout(actions);

    if (dlg.exec() != QDialog::Accepted)
        return -1.0;
    bool okNum = false;
    double value = typed.toDouble(&okNum);
    if (!okNum || value <= 0.0)
        return -1.0;
    return qMin(value, maxDisplay);
}

bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText)
{
    QDialog dlg(parent);
    dlg.setModal(true);
    dlg.setStyleSheet(QStringLiteral("QDialog{background:#FFFFFF;}"));
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 18, 20, 16);
    v->setSpacing(10);

    auto *t = new QLabel(title);
    t->setFont(fontOf(16, QFont::DemiBold));
    t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    v->addWidget(t);
    auto *m = new QLabel(text);
    m->setWordWrap(true);
    m->setFont(fontOf(13));
    m->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
    v->addWidget(m);

    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    auto *cancel = new QPushButton(QStringLiteral("取消"));
    cancel->setMinimumHeight(46);
    cancel->setFont(fontOf(15, QFont::Medium));
    cancel->setStyleSheet(QStringLiteral(
                              "QPushButton{background:%1;border:none;border-radius:12px;color:%2;}")
                              .arg(Theme::softBg().name(), Theme::TextDim.name()));
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    auto *ok = new QPushButton(acceptText);
    ok->setMinimumHeight(46);
    ok->setFont(fontOf(15, QFont::DemiBold));
    ok->setStyleSheet(QStringLiteral(
                          "QPushButton{background:#B03A3E;border:none;border-radius:12px;color:#FFFFFF;}")
                          .arg(QString()));
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    row->addWidget(cancel, 1);
    row->addWidget(ok, 1);
    v->addLayout(row);
    return dlg.exec() == QDialog::Accepted;
}

QLabel *sectionLabel(const QString &text)
{
    auto *l = new QLabel(text);
    l->setFont(fontOf(12, QFont::Medium));
    l->setStyleSheet(QStringLiteral("color:%1; padding:10px 4px 4px 4px;")
                         .arg(Theme::TextDim.name()));
    return l;
}

QLabel *emptyHint(const QString &text)
{
    auto *l = new QLabel(text);
    l->setFont(fontOf(13));
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QStringLiteral("color:%1; padding:26px 8px;")
                         .arg(Theme::TextFaint.name()));
    return l;
}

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
#endif
    return area;
}

// ---------------------------------------------------------------------------
// LedgerDelegate
// ---------------------------------------------------------------------------
LedgerDelegate::LedgerDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

QSize LedgerDelegate::sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    Q_UNUSED(opt);
    const bool header = index.data(RoleKind).toInt() == 0;
    return QSize(200, header ? 34 : 62);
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
        p->drawText(r.adjusted(14, 10, -14, -4), Qt::AlignLeft | Qt::AlignVCenter,
                    index.data(RoleTitle).toString());
        p->restore();
        return;
    }

    if (opt.state & QStyle::State_Selected) {
        p->setPen(Qt::NoPen);
        p->setBrush(pressTint());
        p->drawRect(r);
    }

    // 左侧圆形图标底
    const qreal d = 36;
    const QRectF badge(r.left() + 14, r.center().y() - d / 2 + 1, d, d);
    QColor tint = index.data(RoleColor).value<QColor>();
    if (!tint.isValid())
        tint = Theme::accent();
    QColor bg = tint;
    bg.setAlpha(30);
    p->setPen(Qt::NoPen);
    p->setBrush(bg);
    p->drawRoundedRect(badge, 11, 11);
    const Icons::Kind kind = static_cast<Icons::Kind>(index.data(RoleIcon).toInt());
    paintIcon(p, kind, badge.adjusted(9, 9, -9, -9), tint, 1.8);

    const int textLeft = int(badge.right()) + 12;
    p->setPen(Theme::Text);
    p->setFont(fontOf(15, QFont::Medium));
    const QRect titleRect(textLeft, r.top() + 9, r.width() - textLeft - 100, 22);
    p->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(fontOf(15)).elidedText(index.data(RoleTitle).toString(),
                                                  Qt::ElideRight, titleRect.width()));
    p->setPen(Theme::TextDim);
    p->setFont(fontOf(12));
    const QRect subRect(textLeft, r.top() + 31, r.width() - textLeft - 100, 18);
    p->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(fontOf(12)).elidedText(index.data(RoleSubtitle).toString(),
                                                  Qt::ElideRight, subRect.width()));

    const QString value = index.data(RoleValue).toString();
    if (!value.isEmpty()) {
        p->setPen(index.data(RoleColor).value<QColor>());
        p->setFont(Theme::numberFont(15, QFont::DemiBold));
        p->drawText(QRect(r.right() - 138, r.top(), 124, r.height()),
                    Qt::AlignRight | Qt::AlignVCenter, value);
    }

    // 底部细分隔线，从文字起始处开始，视觉上像原生列表。
    p->setPen(QPen(hairline(), 1));
    p->drawLine(textLeft, r.bottom(), r.right() - 14, r.bottom());
    p->restore();
}

} // namespace Mobile
