#include "DashboardPage.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include "Model.h"
#include "Theme.h"

namespace {

// 在两个颜色之间线性插值，用来画插画里的明暗过渡。
QColor blend(const QColor &a, const QColor &b, double t)
{
    const double k = qBound(0.0, t, 1.0);
    return QColor(int(a.red() + (b.red() - a.red()) * k),
                  int(a.green() + (b.green() - a.green()) * k),
                  int(a.blue() + (b.blue() - a.blue()) * k));
}

// A soft "notepad + pencil" illustration, matching the reference card's artwork.
class LedgerIllustration : public QWidget
{
public:
    explicit LedgerIllustration(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(60, 60);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        // 按 90x90 的设计稿绘制，再缩放到当前控件尺寸
        p.scale(width() / 90.0, height() / 90.0);

        // 整块插画跟着背景色调的强调色走，换色调时不会留下一块橘色。
        const QColor soft = Theme::accentSoft();
        const QColor line = Theme::accentLine();
        const QColor accent = Theme::accent();

        const QRectF plate(6, 6, 78, 78);
        QLinearGradient g(plate.topLeft(), plate.bottomRight());
        g.setColorAt(0.0, blend(soft, QColor(Qt::white), 0.35));
        g.setColorAt(1.0, blend(soft, line, 0.45));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(plate, 24, 24);

        // lines on the notepad
        p.setBrush(QColor(255, 255, 255, 235));
        p.drawRoundedRect(QRectF(24, 30, 34, 5), 2.5, 2.5);
        p.drawRoundedRect(QRectF(24, 41, 26, 5), 2.5, 2.5);
        p.drawRoundedRect(QRectF(24, 52, 18, 5), 2.5, 2.5);

        // pencil
        p.save();
        p.translate(66, 20);
        p.rotate(38);
        p.setBrush(accent);
        p.drawRoundedRect(QRectF(-5, -3, 10, 30), 4, 4);
        p.setBrush(Theme::accentDark());
        p.drawRoundedRect(QRectF(-5, 19, 10, 9), 3, 3);
        QPainterPath tip;
        tip.moveTo(-5, 28);
        tip.lineTo(5, 28);
        tip.lineTo(0, 37);
        tip.closeSubpath();
        p.setBrush(blend(soft, QColor(Qt::white), 0.45));
        p.drawPath(tip);
        p.restore();
    }
};

class LegendItem : public QWidget
{
public:
    LegendItem(const QColor &color, const QString &text, QWidget *parent = nullptr)
        : QWidget(parent), color_(color), text_(text)
    {
        QFont f = Theme::uiFont(12);
        setFixedSize(18 + QFontMetrics(f).horizontalAdvance(text) + 6, 20);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(color_);
        p.drawEllipse(QPointF(6, height() / 2.0), 4.5, 4.5);
        p.setPen(QColor(0x8C, 0x85, 0x7B));
        p.setFont(Theme::uiFont(12));
        p.drawText(QRectF(16, 0, width() - 16, height()), Qt::AlignLeft | Qt::AlignVCenter, text_);
    }

private:
    QColor color_;
    QString text_;
};

} // namespace

DashboardPage::DashboardPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    canvas_ = content;
    QPalette pal = content->palette();
    pal.setColor(QPalette::Window, Theme::bgColor());
    content->setPalette(pal);
    content->setAutoFillBackground(true);

    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(22, 18, 22, 20);
    outer->setSpacing(14);

    Store *store = Store::instance();

    // ---------------- header ----------------
    auto *headerRight = new QWidget;
    auto *headerRow = new QHBoxLayout(headerRight);
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->setSpacing(10);

    auto *currency = new QComboBox;
    currency_ = currency;
    currency->setObjectName(QStringLiteral("currencyCombo"));
    currency->setFixedHeight(36);
    currency->setMinimumWidth(104);
    currency->setCursor(Qt::PointingHandCursor);
    currency->setStyleSheet(QString());
    for (const auto &c : store->currencies()) {
        currency->addItem(QStringLiteral("%1  %2").arg(c.code, c.symbol), c.code);
    }
    headerRow->addWidget(currency);

    auto *addButton = makePrimaryButton(QStringLiteral("添加交易"), Icons::Kind::Plus);
    addButton->setFixedHeight(36);
    headerRow->addWidget(addButton);
    connect(addButton, &QPushButton::clicked, this, &DashboardPage::addTransactionRequested);

    auto *header = makePageHeader(QStringLiteral("概览"),
                                  QStringLiteral("掌握你的收支节奏与资产状况"), headerRight);
    outer->addWidget(header);

    // ---------------- top row ----------------
    auto *topRow = new QHBoxLayout;
    topRow->setSpacing(14);

    auto *monthCard = new Card;
    monthCard->setMinimumHeight(158);
    monthCard->setMinimumWidth(238);
    monthCard->setPadding(16, 14, 12, 12);
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(12);

        auto *left = new QVBoxLayout;
        left->setContentsMargins(0, 0, 0, 0);
        left->setSpacing(6);

        auto *titleRow = new QHBoxLayout;
        titleRow->setContentsMargins(0, 0, 0, 0);
        titleRow->setSpacing(6);
        monthTitle_ = makeLabel(QStringLiteral("十一月 · 支出"), 14, Theme::Text, QFont::DemiBold);
        titleRow->addWidget(monthTitle_);
        auto *refresh = makeIconButton(Icons::Kind::Refresh, Theme::TextFaint, 26, 15);
        refresh->setToolTip(QStringLiteral("刷新"));
        titleRow->addWidget(refresh);
        titleRow->addStretch(1);
        left->addLayout(titleRow);

        left->addSpacing(2);

        monthExpense_ = new AmountText;
        monthExpense_->setPixelSize(27);
        monthExpense_->setColor(Theme::Income);
        left->addWidget(monthExpense_);

        auto *incomeRow = new QHBoxLayout;
        incomeRow->setContentsMargins(0, 0, 0, 0);
        incomeRow->setSpacing(8);
        incomeRow->addWidget(makeLabel(QStringLiteral("当月收入"), 12, Theme::TextDim));
        monthIncome_ = new AmountText;
        monthIncome_->setPixelSize(13);
        monthIncome_->setDecimals(2);
        monthIncome_->setColor(Theme::Text);
        incomeRow->addWidget(monthIncome_);
        incomeRow->addStretch(1);
        left->addLayout(incomeRow);

        left->addStretch(1);

        auto *detail = new QPushButton(QStringLiteral("查看详情"));
        detail_ = detail;
        detail->setCursor(Qt::PointingHandCursor);
        detail->setFixedHeight(30);
        connect(detail, &QPushButton::clicked, this, &DashboardPage::viewTransactionsRequested);
        auto *detailRow = new QHBoxLayout;
        detailRow->setContentsMargins(0, 0, 0, 0);
        detailRow->addWidget(detail);
        detailRow->addStretch(1);
        left->addLayout(detailRow);

        row->addLayout(left, 1);
        row->addWidget(new LedgerIllustration, 0, Qt::AlignRight | Qt::AlignVCenter);
        monthCard->body()->addLayout(row);

        connect(refresh, &QToolButton::clicked, this, &DashboardPage::refresh);
    }

    auto *assetsCard = new Card;
    assetsCard->setMinimumHeight(158);
    assetsCard->setPadding(14, 12, 14, 12);
    {
        assetsCard->body()->setSpacing(4);
        assetsCard->body()->addWidget(
            makeLabel(QStringLiteral("资产概要"), 14, Theme::Text, QFont::DemiBold));
        accountsHint_ = makeLabel(QStringLiteral("您已经记录了 0 个账户"), 11, Theme::TextDim);
        assetsCard->body()->addWidget(accountsHint_);
        assetsCard->body()->addSpacing(6);

        auto *stats = new QHBoxLayout;
        stats->setContentsMargins(0, 0, 0, 0);
        stats->setSpacing(8);

        auto addStat = [&](Icons::Kind kind, const QString &label, AmountText **out) {
            auto *w = new QWidget;
            auto *h = new QHBoxLayout(w);
            h->setContentsMargins(0, 0, 0, 0);
            h->setSpacing(8);
            auto *badge = new IconBadge(kind, Theme::iconTint(), QColor(Qt::white), 32, 10);
            statBadges_ << badge;
            h->addWidget(badge, 0, Qt::AlignVCenter);
            auto *v = new QVBoxLayout;
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(2);
            v->addWidget(makeLabel(label, 10, Theme::TextDim));
            auto *amount = new AmountText;
            amount->setPixelSize(15);
            v->addWidget(amount);
            h->addLayout(v);
            h->addStretch(1);
            *out = amount;
            stats->addWidget(w, 1);
        };
        addStat(Icons::Kind::Bank, QStringLiteral("总资产"), &assets_);
        addStat(Icons::Kind::Card, QStringLiteral("总负债"), &liabilities_);
        addStat(Icons::Kind::Coins, QStringLiteral("净资产"), &netWorth_);

        assetsCard->body()->addLayout(stats);
        assetsCard->body()->addStretch(1);
    }

    topRow->addWidget(monthCard, 11);
    topRow->addWidget(assetsCard, 22);
    outer->addLayout(topRow);

    // ---------------- periods + trend ----------------
    grid_ = new QGridLayout;
    grid_->setContentsMargins(0, 0, 0, 0);
    grid_->setHorizontalSpacing(14);
    grid_->setVerticalSpacing(14);

    auto buildPeriod = [&](Icons::Kind icon, const QString &title, int period) {
        PeriodCard pc;
        pc.card = new Card;
        pc.card->setMinimumHeight(154);
        pc.card->setPadding(16, 12, 16, 12);
        pc.card->body()->setSpacing(4);

        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        head->setSpacing(10);
        auto *badge = new IconBadge(icon, Theme::iconTint(), QColor(Qt::white), 38, 11);
        pc.badge = badge;
        head->addWidget(badge);
        pc.title = makeLabel(title, 14, Theme::Text, QFont::DemiBold);
        head->addWidget(pc.title);
        head->addStretch(1);
        auto *more = makeIconButton(Icons::Kind::More, Theme::TextFaint, 28, 16);
        more->setToolTip(QStringLiteral("查看%1的交易").arg(title));
        head->addWidget(more);
        pc.card->body()->addLayout(head);

        pc.card->body()->addSpacing(6);
        pc.income = new AmountText;
        pc.income->setPixelSize(23);
        pc.income->setColor(Theme::Income);
        pc.card->body()->addWidget(pc.income);

        pc.expense = new AmountText;
        pc.expense->setPixelSize(14);
        pc.expense->setColor(Theme::Expense);
        pc.card->body()->addWidget(pc.expense);

        pc.card->body()->addStretch(1);
        pc.range = makeLabel(QString(), 11, Theme::TextFaint);
        pc.card->body()->addWidget(pc.range);

        connect(more, &QToolButton::clicked, this,
                [this, period] { emit periodTransactionsRequested(period); });
        return pc;
    };

    periods_ << buildPeriod(Icons::Kind::Calendar, QStringLiteral("今天"), 0);
    periods_ << buildPeriod(Icons::Kind::CalendarWeek, QStringLiteral("本周"), 1);
    periods_ << buildPeriod(Icons::Kind::CalendarMonth, QStringLiteral("本月"), 2);
    periods_ << buildPeriod(Icons::Kind::CalendarYear, QStringLiteral("今年"), 3);

    grid_->addWidget(periods_[0].card, 0, 0);
    grid_->addWidget(periods_[1].card, 0, 1);
    grid_->addWidget(periods_[2].card, 1, 0);
    grid_->addWidget(periods_[3].card, 1, 1);

    chartCard_ = new Card;
    auto *chartCard = chartCard_;
    chartCard->setMinimumHeight(330);
    chartCard->body()->setSpacing(2);
    chartCard->body()->addWidget(
        makeLabel(QStringLiteral("收入与支出趋势"), 15, Theme::Text, QFont::DemiBold));
    chartCard->body()->addWidget(
        makeLabel(QStringLiteral("最近 12 个月"), 12, Theme::TextDim));
    chart_ = new TrendChart;
    chartCard->body()->addWidget(chart_, 1);

    auto *legend = new QHBoxLayout;
    legend->setContentsMargins(0, 0, 0, 0);
    legend->setSpacing(18);
    legend->addStretch(1);
    legend->addWidget(new LegendItem(Theme::Income, QStringLiteral("收入")));
    legend->addWidget(new LegendItem(Theme::Expense, QStringLiteral("支出")));
    legend->addStretch(1);
    chartCard->body()->addLayout(legend);

    grid_->addWidget(chartCard, 0, 2, 2, 1);
    grid_->setColumnStretch(0, 10);
    grid_->setColumnStretch(1, 10);
    grid_->setColumnStretch(2, 21);
    grid_->setRowStretch(0, 1);
    grid_->setRowStretch(1, 1);
    outer->addLayout(grid_);
    outer->addStretch(1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(store, &Store::changed, this, &DashboardPage::refresh);
    connect(currency, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, currency](int) {
        const QString code = currency->currentData().toString();
        if (!code.isEmpty() && Store::instance()->displayCurrency() != code)
            Store::instance()->setDisplayCurrency(code);
    });

    refresh();
}

void DashboardPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    relayout(width() < 900);
}

void DashboardPage::relayout(bool narrow)
{
    if (!grid_ || !chartCard_ || narrow == narrow_)
        return;
    narrow_ = narrow;
    grid_->removeWidget(chartCard_);
    if (narrow) {
        grid_->addWidget(chartCard_, 2, 0, 1, 2);
    } else {
        grid_->addWidget(chartCard_, 0, 2, 2, 1);
    }
    grid_->invalidate();
}

void DashboardPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void DashboardPage::applyTint()
{
    if (currency_) {
        currency_->setStyleSheet(
            QStringLiteral(
                "QComboBox{background:#FFFFFF;border:1px solid %1;border-radius:11px;"
                "padding:5px 12px;font-size:13px;color:%2;}"
                "QComboBox:hover{border-color:%3;}"
                "QComboBox::drop-down{border:none;width:20px;}"
                "QComboBox QAbstractItemView{background:#FFFFFF;border:1px solid %1;"
                "selection-background-color:%4;selection-color:#34302B;outline:none;"
                "padding:4px;border-radius:8px;}")
                .arg(Theme::divider().name(), Theme::textSoft().name(),
                     Theme::accentLine().name(), Theme::hover().name()));
    }
    if (detail_) {
        detail_->setStyleSheet(
            QStringLiteral("QPushButton{background:%1;color:%2;border:none;border-radius:9px;"
                           "padding:5px 14px;font-size:12px;font-weight:600;}"
                           "QPushButton:hover{background:%3;}")
                .arg(Theme::softBg().name(), Theme::accentDark().name(),
                     Theme::accentSoft().name()));
    }
    const QColor tint = Theme::iconTint();
    for (IconBadge *b : statBadges_)
        b->setColors(tint, QColor(Qt::white));
    for (PeriodCard &pc : periods_) {
        if (pc.badge)
            pc.badge->setColors(tint, QColor(Qt::white));
    }
}

void DashboardPage::refresh()
{
    Store *s = Store::instance();
    const QDate today = QDate::currentDate();

    if (canvas_) {
        QPalette pal = canvas_->palette();
        pal.setColor(QPalette::Window, Theme::bgColor());
        canvas_->setPalette(pal);
    }
    applyTint();

    monthTitle_->setText(QStringLiteral("%1 · 支出").arg(chineseMonth(today.month())));
    monthExpense_->setAmount(s->sum(TxType::Expense, Store::monthRange(today)));
    monthIncome_->setAmount(s->sum(TxType::Income, Store::monthRange(today)));

    accountsHint_->setText(QStringLiteral("您已经记录了 %1 个账户").arg(s->accounts().size()));
    assets_->setAmount(s->totalAssets());
    liabilities_->setAmount(s->totalLiabilities());
    netWorth_->setAmount(s->netWorth());

    const DateRange ranges[4] = {Store::dayRange(today), Store::weekRange(today),
                                 Store::monthRange(today), Store::yearRange(today.year())};
    for (int i = 0; i < periods_.size() && i < 4; ++i) {
        periods_[i].income->setAmount(s->sum(TxType::Income, ranges[i]));
        periods_[i].expense->setAmount(s->sum(TxType::Expense, ranges[i]));
        periods_[i].range->setText(rangeText(ranges[i]));
    }

    QVector<TrendChart::Item> items;
    for (const auto &m : s->lastMonths(12)) {
        TrendChart::Item it;
        it.label = QStringLiteral("%1月").arg(m.month.month());
        it.income = m.income;
        it.expense = m.expense;
        items << it;
    }
    chart_->setItems(items);

    if (auto *combo = findChild<QComboBox *>(QStringLiteral("currencyCombo"))) {
        const int idx = combo->findData(s->displayCurrency());
        if (idx >= 0 && idx != combo->currentIndex()) {
            QSignalBlocker block(combo);
            combo->setCurrentIndex(idx);
        }
    }
}
