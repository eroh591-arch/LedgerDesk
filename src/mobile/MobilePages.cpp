#include "MobilePages.h"

#include <QHash>
#include <QDateEdit>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QScreen>
#include <QStandardPaths>
#include <QTimeEdit>
#include <QVBoxLayout>

#include "Budget.h"
#include "Dialogs.h"
#include "Export.h"
#include "Goal.h"
#include "Report.h"
#include "Widgets.h"

#include <algorithm>

namespace Mobile {

namespace {

QLabel *textLabel(const QString &text, int px, const QColor &color,
                  int weight = QFont::Normal)
{
    auto *l = new QLabel(text);
    l->setFont(fontOf(px, weight));
    l->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(color.name()));
    return l;
}

// 一个「标题 + 数值」小卡：三个数字并排时用它。
QWidget *statBlock(const QString &title, QLabel **value, const QColor &color, int px = 18)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    v->addWidget(textLabel(title, 11, Theme::TextDim));
    auto *val = textLabel(QStringLiteral("—"), px, color, QFont::DemiBold);
    val->setFont(Theme::numberFont(px, QFont::DemiBold));
    v->addWidget(val);
    if (value)
        *value = val;
    return w;
}

QColor statusColor(BudgetStatus s)
{
    switch (s) {
    case BudgetStatus::Over:
        return QColor(0xB0, 0x3A, 0x3E);
    case BudgetStatus::Warning:
        return QColor(0xD9, 0x8E, 0x2B);
    case BudgetStatus::Idle:
        return Theme::TextFaint;
    default:
        return Theme::Expense;
    }
}

QColor goalColor(GoalStatus s)
{
    switch (s) {
    case GoalStatus::Overdue:
        return QColor(0xB0, 0x3A, 0x3E);
    case GoalStatus::Behind:
        return QColor(0xD9, 0x8E, 0x2B);
    case GoalStatus::Done:
        return QColor(0x2F, 0x8F, 0x6F);
    case GoalStatus::Paused:
        return Theme::TextFaint;
    default:
        return Theme::accent();
    }
}

// 分类 / 账户图标的稳定映射：同名分类每次都拿到同一个图标，不随列表顺序变化。
Icons::Kind iconForCategory(const QString &name)
{
    static const QHash<QString, Icons::Kind> map = {
        {QStringLiteral("餐饮"), Icons::Kind::Coins},
        {QStringLiteral("交通"), Icons::Kind::Repeat},
        {QStringLiteral("购物"), Icons::Kind::Wallet},
        {QStringLiteral("住房"), Icons::Kind::Home},
        {QStringLiteral("居住"), Icons::Kind::Home},
        {QStringLiteral("娱乐"), Icons::Kind::Pie},
        {QStringLiteral("医疗"), Icons::Kind::Plus},
        {QStringLiteral("教育"), Icons::Kind::Layers},
        {QStringLiteral("学习"), Icons::Kind::Layers},
        {QStringLiteral("通讯"), Icons::Kind::Phone},
        {QStringLiteral("工资"), Icons::Kind::Bank},
        {QStringLiteral("奖金"), Icons::Kind::Coins},
        {QStringLiteral("理财收益"), Icons::Kind::BarChart},
        {QStringLiteral("投资"), Icons::Kind::BarChart},
        {QStringLiteral("转账"), Icons::Kind::Exchange},
    };
    return map.value(name, Icons::Kind::Grid);
}

QColor colorOf(const QString &hex, const QColor &fallback = Theme::accent())
{
    const QColor c(hex);
    return c.isValid() ? c : fallback;
}

QString percent(double ratio)
{
    return QStringLiteral("%1%").arg(QString::number(ratio * 100.0, 'f', 1));
}

// 可点的小方块：图标底 + 标题 + 数值 + 副标题。
// 首页的「快捷记账」与四个周期都用它，整块可点，最小高度 64dp。
class Tile : public QAbstractButton
{
public:
    explicit Tile(const QString &title, QWidget *parent = nullptr) : QAbstractButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setMinimumHeight(66);

        row_ = new QHBoxLayout(this);
        row_->setContentsMargins(10, 8, 10, 8);
        row_->setSpacing(8);
        badge_ = new Badge(Icons::Kind::Grid, Theme::accent(), 32, 11);
        badge_->hide();
        row_->addWidget(badge_, 0, Qt::AlignVCenter);

        col_ = new QVBoxLayout;
        col_->setContentsMargins(0, 0, 0, 0);
        col_->setSpacing(1);
        title_ = new ElidedLabel(12, QFont::Normal, Theme::TextDim);
        title_->setFullText(title);
        col_->addWidget(title_);
        value_ = new ElidedLabel(15, QFont::DemiBold, Theme::Text);
        value_->setFullText(QString());
        col_->addWidget(value_);
        sub_ = new ElidedLabel(11, QFont::Normal, Theme::TextFaint);
        sub_->setFullText(QString());
        sub_->hide();
        col_->addWidget(sub_);
        row_->addLayout(col_, 1);

        connect(this, &QAbstractButton::pressed, this, [this] { pressed_ = true; update(); });
        connect(this, &QAbstractButton::released, this, [this] { pressed_ = false; update(); });
    }

    // 竖排模式：图标放到文字上方，金额独占整行宽度。
    // 三列并排的小方块里，图标和金额抢同一行会把金额挤成「¥12…」。
    void setStacked(bool on)
    {
        if (on == stacked_)
            return;
        stacked_ = on;
        if (on) {
            row_->removeWidget(badge_);
            col_->insertWidget(0, badge_, 0, Qt::AlignLeft);
            row_->setContentsMargins(10, 10, 10, 10);
            setMinimumHeight(96);
        } else {
            col_->removeWidget(badge_);
            row_->insertWidget(0, badge_, 0, Qt::AlignVCenter);
            row_->setContentsMargins(10, 8, 10, 8);
            setMinimumHeight(66);
        }
    }

    void setBadge(Icons::Kind kind, const QColor &color)
    {
        badge_->setKind(kind);
        badge_->setColor(color);
        badge_->show();
    }
    void setTitle(const QString &t) { title_->setFullText(t); }
    void setValue(const QString &t, const QColor &c = Theme::Text)
    {
        value_->setFullText(t);
        value_->setColor(c);
    }
    void setSub(const QString &t)
    {
        sub_->setFullText(t);
        sub_->setVisible(!t.isEmpty());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        p.setPen(QPen(QColor(0x34, 0x30, 0x2B, 18), 1));
        p.setBrush(pressed_ ? Theme::hover() : QColor(Qt::white));
        p.drawRoundedRect(r, 14, 14);
    }

private:
    Badge *badge_ = nullptr;
    QHBoxLayout *row_ = nullptr;
    QVBoxLayout *col_ = nullptr;
    ElidedLabel *title_ = nullptr;
    ElidedLabel *value_ = nullptr;
    ElidedLabel *sub_ = nullptr;
    bool pressed_ = false;
    bool stacked_ = false;
};

// 把交易填进列表项（明细页与首页最近记录共用同一套角色）。
QListWidgetItem *ledgerItem(const Transaction &t, Store *s)
{
    const bool transfer = t.type == TxType::Transfer;
    const QString cat = transfer ? QStringLiteral("转账") : s->categoryName(t.categoryId);
    auto *item = new QListWidgetItem;
    item->setData(RoleKind, 1);
    item->setData(RoleTitle, cat);
    QString sub = s->accountName(t.accountId);
    if (transfer)
        sub = QStringLiteral("%1 → %2").arg(s->accountName(t.accountId),
                                            s->accountName(t.toAccountId));
    if (!t.note.isEmpty())
        sub += QStringLiteral(" · ") + t.note;
    item->setData(RoleSubtitle, sub);
    item->setData(RoleValue, (t.type == TxType::Income ? QStringLiteral("+")
                                                       : QStringLiteral("-")) + money(t.amount));
    item->setData(RoleColor,
                  transfer ? Theme::TextDim
                           : (t.type == TxType::Income ? Theme::Income : Theme::Expense));
    item->setData(RoleIcon, int(iconForCategory(cat)));
    item->setData(RoleSign, t.type == TxType::Income ? 1 : (t.type == TxType::Expense ? -1 : 0));
    item->setData(Qt::UserRole + 20, t.id);
    return item;
}

QListWidgetItem *headerItem(const QDate &d)
{
    auto *head = new QListWidgetItem;
    head->setData(RoleKind, 0);
    head->setData(RoleTitle,
                  d == QDate::currentDate()
                      ? QStringLiteral("今天")
                      : QStringLiteral("%1月%2日  周%3")
                            .arg(d.month())
                            .arg(d.day())
                            .arg(QStringLiteral("一二三四五六日").mid(d.dayOfWeek() - 1, 1)));
    head->setFlags(Qt::NoItemFlags);
    return head;
}

void setupList(QListWidget *list)
{
    list->setFrameShape(QFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setStyleSheet(QStringLiteral("QListWidget{background:transparent;border:none;}"));
    list->setItemDelegate(new LedgerDelegate(list));
    list->setSelectionMode(QAbstractItemView::NoSelection);
}

// 行内的小图标按钮（编辑 / 删除），44dp 见方，手指能点中。
IconButton *rowAction(Icons::Kind kind, const QString &tip)
{
    auto *b = new IconButton(kind, Theme::TextDim);
    b->setToolTip(tip);
    return b;
}

} // namespace

// ===========================================================================
// SubPage
// ===========================================================================
SubPage::SubPage(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    bar_ = new TopBar(QString(), true);
    connect(bar_, &TopBar::backRequested, this, &SubPage::backRequested);
    root->addWidget(bar_);

    auto *content = new QWidget;
    applyCanvas(content);
    contentLayout_ = new QVBoxLayout(content);
    contentLayout_->setContentsMargins(PagePad, 10, PagePad, 18);
    contentLayout_->setSpacing(Gap);
    root->addWidget(scrollHost(content), 1);
}

void SubPage::setTitle(const QString &text)
{
    bar_->setTitle(text);
}

void SubPage::setAction(const QString &text, const std::function<void()> &fn)
{
    if (text.isEmpty())
        return;
    auto *b = new Pill(text, PillKind::Accent);
    b->setCapsule(true);
    b->setMinimumHeight(TouchMin);
    if (fn)
        connect(b, &QPushButton::clicked, this, [fn] { fn(); });
    bar_->setAction(b);
}

// ===========================================================================
// 首页
// ===========================================================================
DashboardPage::DashboardPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 18);
    v->setSpacing(Gap);

    // ---- 品牌行：图标 + 名称 + 一句话；右侧是显示货币切换 ----
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(2, 0, 0, 0);
        row->setSpacing(10);
        row->addWidget(new Badge(Icons::Kind::Wallet, Theme::accent(), 44, 14));
        auto *col = new QVBoxLayout;
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(0);
        col->addWidget(textLabel(QStringLiteral("LedgerDesk"), 18, Theme::Text, QFont::DemiBold));
        col->addWidget(textLabel(QStringLiteral("把每一笔，记成生活"), 11, Theme::TextDim));
        row->addLayout(col, 1);

        auto *cur = new Pill(QStringLiteral("¥ CNY"), PillKind::Outline);
        cur->setCapsule(true);
        cur->setMinimumHeight(TouchMin);   // 货币切换按钮：38dp 点不准，抬到 44dp
        connect(cur, &QPushButton::clicked, this, [this, cur] {
            Store *s = Store::instance();
            QStringList labels;
            QVector<QVariant> values;
            for (const auto &c : s->currencies()) {
                labels << QStringLiteral("%1 · %2").arg(c.code, c.name);
                values << c.code;
            }
            const QVariant picked = pickOne(window(), QStringLiteral("显示货币"), labels, values,
                                            s->displayCurrency());
            if (picked.isValid())
                s->setDisplayCurrency(picked.toString());
        });
        // 货币名要跟着数据走：每次刷新时更新按钮文字。
        connect(Store::instance(), &Store::changed, this, [cur] {
            Store *s = Store::instance();
            cur->setText(QStringLiteral("%1 %2").arg(Theme::symbol(), s->displayCurrency()));
        });
        cur->setText(QStringLiteral("%1 %2").arg(Theme::symbol(),
                                                 Store::instance()->displayCurrency()));
        row->addWidget(cur, 0, Qt::AlignVCenter);
        v->addLayout(row);
    }

    // ---- 本月大卡 ----
    {
        auto *hero = new Card(nullptr, true);
        hero->setPadding(18, 16, 18, 16);
        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        monthLabel_ = textLabel(QStringLiteral("本月支出"), 13, Theme::textSoft());
        head->addWidget(monthLabel_);
        head->addStretch(1);
        auto *link = new Pill(QStringLiteral("查看明细 ›"), PillKind::Ghost);
        link->setMinimumHeight(TouchMin);
        link->setStyleSheet(QStringLiteral("QPushButton{background:transparent;border:none;"
                                           "color:%1;font-size:13px;padding:0 8px;}")
                                .arg(Theme::accentDark().name()));
        connect(link, &QPushButton::clicked, this, &DashboardPage::ledgerRequested);
        head->addWidget(link);
        hero->body()->addLayout(head);

        monthExpense_ = textLabel(QStringLiteral("—"), 34, Theme::accentDark(), QFont::DemiBold);
        monthExpense_->setFont(Theme::numberFont(34, QFont::DemiBold));
        hero->body()->addWidget(monthExpense_);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 6, 0, 0);
        row->setSpacing(28);
        row->addWidget(statBlock(QStringLiteral("本月收入"), &monthIncome_, Theme::Income, 17));
        row->addWidget(statBlock(QStringLiteral("本月结余"), &monthNet_, Theme::Expense, 17));
        row->addStretch(1);
        hero->body()->addLayout(row);
        v->addWidget(hero);
    }

    // ---- 净资产概览 ----
    {
        auto *card = new Card;
        card->setPadding(16, 14, 16, 14);
        card->body()->addWidget(textLabel(QStringLiteral("净资产概览"), 14, Theme::Text,
                                          QFont::DemiBold));
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(8);
        row->addWidget(statBlock(QStringLiteral("账户余额"), &assetValue_[0], Theme::Text, 15), 1);
        row->addWidget(statBlock(QStringLiteral("负债"), &assetValue_[1], Theme::Income, 15), 1);
        row->addWidget(statBlock(QStringLiteral("净资产"), &assetValue_[2], Theme::Text, 15), 1);
        card->body()->addLayout(row);
        v->addWidget(card);
    }

    // ---- 四个周期：整块可点，点了去看该周期的账单 ----
    {
        auto *card = new Card;
        card->setPadding(12, 12, 12, 12);
        card->body()->addWidget(textLabel(QStringLiteral("收支周期"), 14, Theme::Text,
                                          QFont::DemiBold));
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 4, 0, 0);
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(8);
        const QStringList titles = {QStringLiteral("今天"), QStringLiteral("本周"),
                                    QStringLiteral("本月"), QStringLiteral("今年")};
        for (int i = 0; i < 4; ++i) {
            auto *tile = new Tile(titles.at(i));
            connect(tile, &Tile::clicked, this, [this, i] { emit periodRequested(i); });
            grid->addWidget(tile, i / 2, i % 2);
            periodTile_[i] = tile;
        }
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(1, 1);
        card->body()->addLayout(grid);
        v->addWidget(card);
    }

    // ---- 快捷记账：模板一键带出 ----
    {
        auto *head = new SectionHeader(QStringLiteral("快捷记账"));
        head->setLink(QStringLiteral("管理 ›"), [this] { emit templatesRequested(); });
        v->addWidget(head);
        auto *card = new Card;
        card->setPadding(12, 12, 12, 12);
        quickGrid_ = new QGridLayout;
        quickGrid_->setContentsMargins(0, 0, 0, 0);
        quickGrid_->setHorizontalSpacing(8);
        quickGrid_->setVerticalSpacing(8);
        quickGrid_->setColumnStretch(0, 1);
        quickGrid_->setColumnStretch(1, 1);
        quickGrid_->setColumnStretch(2, 1);
        card->body()->addLayout(quickGrid_);
        v->addWidget(card);
    }

    // ---- 最近账单 ----
    {
        auto *head = new SectionHeader(QStringLiteral("最近账单"));
        head->setLink(QStringLiteral("查看全部 ›"), [this] { emit ledgerRequested(); });
        v->addWidget(head);
        auto *card = new Card;
        card->setPadding(0, 4, 0, 6);
        recent_ = new QListWidget;
        setupList(recent_);
        connect(recent_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            if (item->data(RoleKind).toInt() != 1)
                return;
            emit editRequested(item->data(Qt::UserRole + 20).toInt());
        });
        card->body()->addWidget(recent_);
        recentEmpty_ = emptyHint(QStringLiteral("还没有记录，点下方的「记账」记第一笔"));
        card->body()->addWidget(recentEmpty_);
        v->addWidget(card);
    }

    // ---- 12 个月趋势 ----
    {
        auto *card = new Card;
        card->setPadding(12, 12, 12, 10);
        card->body()->addWidget(textLabel(QStringLiteral("最近 12 个月"), 14, Theme::Text,
                                          QFont::DemiBold));
        trend_ = new TrendChart;
        trend_->setMinimumHeight(180);
        card->body()->addWidget(trend_);
        v->addWidget(card);
    }
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &DashboardPage::refresh);
    refresh();
}

void DashboardPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void DashboardPage::refresh()
{
    Store *s = Store::instance();
    const QDate today = QDate::currentDate();
    const DateRange month = Store::monthRange(today);
    const double exp = s->sum(TxType::Expense, month);
    const double inc = s->sum(TxType::Income, month);

    monthLabel_->setText(QStringLiteral("%1月 · 本月支出").arg(today.month()));
    monthExpense_->setText(money(exp));
    monthIncome_->setText(money(inc));
    const double net = inc - exp;
    monthNet_->setText(money(net));
    monthNet_->setStyleSheet(QStringLiteral("color:%1; background:transparent;")
                                 .arg((net >= 0 ? Theme::Expense : Theme::Income).name()));

    assetValue_[0]->setText(money(s->totalAssets()));
    assetValue_[1]->setText(money(s->totalLiabilities()));
    assetValue_[2]->setText(money(s->netWorth()));

    // 四个周期卡：数值在这里填。
    const DateRange ranges[4] = {Store::dayRange(today), Store::weekRange(today),
                                 Store::monthRange(today), Store::yearRange(today.year())};
    for (int i = 0; i < 4; ++i) {
        auto *tile = static_cast<Tile *>(periodTile_[i]);
        if (!tile)
            continue;
        tile->setValue(money(s->sum(TxType::Expense, ranges[i])), Theme::Text);
        tile->setSub(QStringLiteral("收 %1").arg(money(s->sum(TxType::Income, ranges[i]))));
    }

    // 快捷记账：最多 6 个模板，3 列。
    clearLayout(quickGrid_);
    const auto tpls = s->templates();
    int shown = 0;
    for (const auto &t : tpls) {
        if (shown >= 6)
            break;
        auto *tile = new Tile(t.name);
        tile->setStacked(true);
        tile->setBadge(iconForCategory(s->categoryName(t.categoryId)),
                       t.type == TxType::Income ? Theme::Income : Theme::accent());
        tile->setValue(money(t.amount), t.type == TxType::Income ? Theme::Income : Theme::Text);
        const int id = t.id;
        connect(tile, &Tile::clicked, this, [this, id] { emit templateRequested(id); });
        quickGrid_->addWidget(tile, shown / 3, shown % 3);
        ++shown;
    }
    if (shown == 0) {
        auto *hint = emptyHint(QStringLiteral("还没有模板，去「我的 → 交易模板」添加"));
        quickGrid_->addWidget(hint, 0, 0, 1, 3);
    }

    // 最近账单：最多 6 条。
    recent_->clear();
    int count = 0;
    for (const auto &t : s->transactionsSorted()) {
        if (count >= 6)
            break;
        recent_->addItem(ledgerItem(t, s));
        ++count;
    }
    fitList(recent_);
    recentEmpty_->setVisible(count == 0);
    recent_->setVisible(count > 0);

    QVector<TrendChart::Item> items;
    for (const auto &m : s->lastMonths(12)) {
        TrendChart::Item it;
        it.label = QStringLiteral("%1月").arg(m.month.month());
        it.income = m.income;
        it.expense = m.expense;
        items << it;
    }
    trend_->setItems(items);
}

// ===========================================================================
// 账单
// ===========================================================================
LedgerPage::LedgerPage(QWidget *parent) : QWidget(parent), month_(QDate::currentDate())
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 18);
    v->setSpacing(Gap);

    v->addWidget(new StepBar(&monthLabel_, [this](int step) {
        month_ = month_.addMonths(step);
        refresh();
    }));

    // ---- 汇总 ----
    {
        auto *card = new Card;
        card->setPadding(16, 14, 16, 14);
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        row->addWidget(statBlock(QStringLiteral("收入"), &incomeLabel_, Theme::Income, 16), 1);
        row->addWidget(statBlock(QStringLiteral("支出"), &expenseLabel_, Theme::Expense, 16), 1);
        row->addWidget(statBlock(QStringLiteral("结余"), &netLabel_, Theme::Text, 16), 1);
        card->body()->addLayout(row);
        countLabel_ = textLabel(QString(), 11, Theme::TextFaint);
        card->body()->addWidget(countLabel_);
        v->addWidget(card);
    }

    // ---- 搜索 + 筛选 + 导出 ----
    {
        auto *card = new Card;
        card->setPadding(12, 12, 12, 12);
        search_ = new QLineEdit;
        search_->setPlaceholderText(QStringLiteral("搜索备注、分类或账户"));
        search_->setClearButtonEnabled(true);
        search_->setMinimumHeight(46);
        connect(search_, &QLineEdit::textChanged, this, &LedgerPage::rebuildList);
        card->body()->addWidget(search_);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 2, 0, 0);
        row->setSpacing(8);
        typeBtn_ = new Pill(QStringLiteral("类型"), PillKind::Outline);
        typeBtn_->setCapsule(true);
        connect(typeBtn_, &QPushButton::clicked, this, &LedgerPage::pickType);
        accountBtn_ = new Pill(QStringLiteral("账户"), PillKind::Outline);
        accountBtn_->setCapsule(true);
        connect(accountBtn_, &QPushButton::clicked, this, &LedgerPage::pickAccount);
        categoryBtn_ = new Pill(QStringLiteral("分类"), PillKind::Outline);
        categoryBtn_->setCapsule(true);
        connect(categoryBtn_, &QPushButton::clicked, this, &LedgerPage::pickCategory);
        row->addWidget(typeBtn_, 1);
        row->addWidget(accountBtn_, 1);
        row->addWidget(categoryBtn_, 1);
        card->body()->addLayout(row);

        auto *row2 = new QHBoxLayout;
        row2->setContentsMargins(0, 2, 0, 0);
        row2->setSpacing(8);
        auto *reset = new Pill(QStringLiteral("重置筛选"), PillKind::Soft);
        connect(reset, &QPushButton::clicked, this, [this] {
            typeWanted_ = accountWanted_ = categoryWanted_ = -1;
            search_->clear();
            clearRange();
            refresh();
        });
        auto *exp = new Pill(QStringLiteral("导出"), PillKind::Accent);
        connect(exp, &QPushButton::clicked, this, [this] {
            const QVariant kind = pickOne(window(), QStringLiteral("导出当前筛选结果"),
                                          {QStringLiteral("CSV 表格（Excel 直接打开）"),
                                           QStringLiteral("JSON 快照（含汇总统计）"),
                                           QStringLiteral("HTML 报表（可打印）")},
                                          {0, 1, 2}, 0);
            if (!kind.isValid())
                return;
            const ExportFilter f = exportFilter();
            // 导出器要按引用传给 runExport（基类引用，运行时多态），
            // 所以得先落成具名对象，不能直接传临时量。
            if (kind.toInt() == 0) {
                CsvExporter e(f);
                runExport(e);
            } else if (kind.toInt() == 1) {
                JsonExporter e(f);
                runExport(e);
            } else {
                HtmlExporter e(f);
                runExport(e);
            }
        });
        row2->addWidget(reset, 1);
        row2->addWidget(exp, 1);
        card->body()->addLayout(row2);

        // 从首页周期卡跳进来时显示的范围胶囊。
        rangeBox_ = new QWidget;
        auto *rangeRow = new QHBoxLayout(rangeBox_);
        rangeRow->setContentsMargins(0, 2, 0, 0);
        rangeRow->setSpacing(6);
        rangeChip_ = textLabel(QString(), 12, Theme::accentDark(), QFont::Medium);
        rangeChip_->setWordWrap(true);
        rangeRow->addWidget(rangeChip_, 1);
        auto *clearBtn = new IconButton(Icons::Kind::Close, Theme::TextDim, TouchMin);
        connect(clearBtn, &IconButton::clicked, this, &LedgerPage::clearRange);
        rangeRow->addWidget(clearBtn);
        rangeBox_->setVisible(false);
        card->body()->addWidget(rangeBox_);
        v->addWidget(card);
    }

    // ---- 列表 ----
    {
        auto *card = new Card;
        card->setPadding(0, 4, 0, 6);
        list_ = new QListWidget;
        setupList(list_);
        connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            if (item->data(RoleKind).toInt() != 1)
                return;
            openEditorById(item->data(Qt::UserRole + 20).toInt());
        });
        card->body()->addWidget(list_);
        empty_ = emptyHint(QStringLiteral("这个条件下没有记录"));
        card->body()->addWidget(empty_);
        v->addWidget(card);
    }
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &LedgerPage::refresh);
    refresh();
}

void LedgerPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void LedgerPage::openEditor(const Transaction *edit)
{
    TxnDialog dlg(window(), edit, edit ? edit->type : TxType::Expense);
    if (dlg.exec() == QDialog::Accepted) {
        refresh();
        emit changed();
    }
}

void LedgerPage::openEditorById(int id)
{
    Store *s = Store::instance();
    for (const auto &t : s->transactions()) {
        if (t.id != id)
            continue;
        Transaction copy = t;
        openEditor(&copy);
        return;
    }
}

void LedgerPage::openEditorForTemplate(const Template &tpl)
{
    Transaction tx;
    tx.type = tpl.type;
    tx.amount = tpl.amount;
    tx.accountId = tpl.accountId;
    tx.categoryId = tpl.categoryId;
    tx.note = tpl.note;
    tx.time = QDateTime::currentDateTime();
    TxnDialog dlg(window(), &tx, tx.type);
    if (dlg.exec() == QDialog::Accepted) {
        refresh();
        emit changed();
    }
}

void LedgerPage::showRange(const QString &label, const DateRange &range)
{
    rangeLabel_ = label;
    range_ = range;
    hasRange_ = true;
    rangeChip_->setText(QStringLiteral("%1 · %2").arg(label, rangeText(range)));
    rangeBox_->setVisible(true);
    refresh();
}

void LedgerPage::clearRange()
{
    if (!hasRange_)
        return;
    hasRange_ = false;
    rangeLabel_.clear();
    rangeBox_->setVisible(false);
    refresh();
}

void LedgerPage::updateFilterButtons()
{
    Store *s = Store::instance();
    typeBtn_->setText(typeWanted_ < 0 ? QStringLiteral("类型")
                                     : typeLabel(TxType(typeWanted_)));
    accountBtn_->setText(accountWanted_ < 0 ? QStringLiteral("账户")
                                            : s->accountName(accountWanted_));
    categoryBtn_->setText(categoryWanted_ < 0 ? QStringLiteral("分类")
                                              : s->categoryName(categoryWanted_));
}

void LedgerPage::pickType()
{
    const QVariant v = pickOne(window(), QStringLiteral("类型"),
                               {QStringLiteral("全部类型"), QStringLiteral("支出"),
                                QStringLiteral("收入"), QStringLiteral("转账")},
                               {-1, 0, 1, 2}, typeWanted_);
    if (!v.isValid())
        return;
    typeWanted_ = v.toInt();
    refresh();
}

void LedgerPage::pickAccount()
{
    Store *s = Store::instance();
    QStringList labels{QStringLiteral("全部账户")};
    QVector<QVariant> values{-1};
    for (const auto &a : s->accounts()) {
        labels << a.name;
        values << a.id;
    }
    const QVariant v = pickOne(window(), QStringLiteral("账户"), labels, values, accountWanted_);
    if (!v.isValid())
        return;
    accountWanted_ = v.toInt();
    refresh();
}

void LedgerPage::pickCategory()
{
    Store *s = Store::instance();
    QStringList labels{QStringLiteral("全部分类")};
    QVector<QVariant> values{-1};
    for (const auto &c : s->categories()) {
        labels << QStringLiteral("%1 · %2").arg(typeLabel(c.type), c.name);
        values << c.id;
    }
    const QVariant v = pickOne(window(), QStringLiteral("分类"), labels, values, categoryWanted_);
    if (!v.isValid())
        return;
    categoryWanted_ = v.toInt();
    refresh();
}

void LedgerPage::refresh()
{
    monthLabel_->setText(QStringLiteral("%1年%2月").arg(month_.year()).arg(month_.month()));
    updateFilterButtons();
    rebuildList();
}

void LedgerPage::rebuildList()
{
    Store *s = Store::instance();
    const QString needle = search_->text().trimmed();

    rows_.clear();
    double income = 0.0;
    double expense = 0.0;
    for (const auto &t : s->transactionsSorted()) {
        if (typeWanted_ >= 0 && int(t.type) != typeWanted_)
            continue;
        if (accountWanted_ >= 0 && t.accountId != accountWanted_ && t.toAccountId != accountWanted_)
            continue;
        if (categoryWanted_ >= 0 && t.categoryId != categoryWanted_)
            continue;
        if (hasRange_) {
            // 来自首页周期卡的时间范围优先于月份。
            if (t.time < range_.first || t.time > range_.second)
                continue;
        } else if (t.time.date().year() != month_.year() || t.time.date().month() != month_.month()) {
            continue;
        }
        if (!needle.isEmpty()) {
            const QString hay = t.note + QLatin1Char(' ') + s->categoryName(t.categoryId)
                + QLatin1Char(' ') + s->accountName(t.accountId) + QLatin1Char(' ')
                + s->tagNames(t.tagIds);
            if (!hay.contains(needle, Qt::CaseInsensitive))
                continue;
        }
        rows_ << t;
        if (t.type == TxType::Income)
            income += t.amount;
        else if (t.type == TxType::Expense)
            expense += t.amount;
    }

    incomeLabel_->setText(money(income));
    expenseLabel_->setText(money(expense));
    netLabel_->setText(money(income - expense));
    netLabel_->setStyleSheet(QStringLiteral("color:%1; background:transparent;")
                                 .arg((income - expense >= 0 ? Theme::Expense : Theme::Income)
                                          .name()));
    countLabel_->setText(QStringLiteral("共 %1 笔").arg(rows_.size()));

    list_->clear();
    QDate lastDate;
    for (const auto &t : rows_) {
        const QDate d = t.time.date();
        if (d != lastDate) {
            lastDate = d;
            list_->addItem(headerItem(d));
        }
        list_->addItem(ledgerItem(t, s));
    }
    fitList(list_);
    empty_->setVisible(rows_.isEmpty());
    list_->setVisible(!rows_.isEmpty());
}

ExportFilter LedgerPage::exportFilter() const
{
    // 与列表同一套筛选口径：范围胶囊 > 月份 > 不限时间。
    ExportFilter f;
    f.type = typeWanted_;
    f.accountId = accountWanted_;
    f.categoryId = categoryWanted_;
    if (hasRange_) {
        f.hasRange = true;
        f.range = range_;
    } else {
        f.hasRange = true;
        f.range = Store::monthRange(month_);
    }
    return f;
}

void LedgerPage::runExport(DataExporter &exporter)
{
    const QString suggested = QStringLiteral("LedgerDesk-%1.%2")
                                  .arg(QDate::currentDate().toString(QStringLiteral("yyyyMMdd")),
                                       exporter.fileSuffix());
    QString path;
#ifdef Q_OS_ANDROID
    // 安卓上没有桌面文件对话框：直接写进应用自己的 Documents 目录，
    // 相对路径会落到不可写的当前目录。
    path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
           + QLatin1Char('/') + suggested;
#else
    path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出为%1").arg(exporter.formatName()), suggested,
        QStringLiteral("%1 (*.%2)").arg(exporter.formatName(), exporter.fileSuffix()));
#endif
    if (path.isEmpty())
        return;
    const ExportResult r = exporter.exportToFile(path);
    if (r.ok)
        notice(window(), QStringLiteral("导出完成"),
               QStringLiteral("已导出 %1 条记录到\n%2").arg(r.rows).arg(path));
    else
        notice(window(), QStringLiteral("导出失败"), r.error);
}

// ===========================================================================
// 统计
// ===========================================================================
StatsPage::StatsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 18);
    v->setSpacing(Gap);

    kind_ = new Segmented({QStringLiteral("支出"), QStringLiteral("收入")});
    connect(kind_, &Segmented::currentChanged, this, [this] { refresh(); });
    v->addWidget(kind_);

    // ---- 环形图 ----
    {
        auto *card = new Card;
        card->setPadding(14, 14, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("本月构成"), 14, Theme::Text,
                                          QFont::DemiBold));
        totalLabel_ = textLabel(QString(), 12, Theme::TextDim);
        card->body()->addWidget(totalLabel_);
        donut_ = new DonutChart;
        donut_->setMinimumSize(190, 190);
        donut_->setMaximumSize(240, 240);
        card->body()->addWidget(donut_, 0, Qt::AlignHCenter);
        v->addWidget(card);
    }

    // ---- 分类排行 ----
    {
        auto *card = new Card;
        card->setPadding(14, 14, 14, 14);
        card->body()->addWidget(textLabel(QStringLiteral("分类排行"), 14, Theme::Text,
                                          QFont::DemiBold));
        ranking_ = new QVBoxLayout;
        ranking_->setSpacing(10);
        card->body()->addLayout(ranking_);
        v->addWidget(card);
    }

    // ---- 12 个月趋势 ----
    {
        auto *card = new Card;
        card->setPadding(12, 12, 12, 10);
        card->body()->addWidget(textLabel(QStringLiteral("收入与支出趋势"), 14, Theme::Text,
                                          QFont::DemiBold));
        trend_ = new TrendChart;
        trend_->setMinimumHeight(180);
        card->body()->addWidget(trend_);
        v->addWidget(card);
    }
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &StatsPage::refresh);
    refresh();
}

void StatsPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void StatsPage::refresh()
{
    Store *s = Store::instance();
    const bool incomeMode = kind_->currentIndex() == 1;
    const DateRange month = Store::monthRange(QDate::currentDate());

    QHash<int, double> totals;
    double grand = 0.0;
    for (const Transaction &t : s->transactions()) {
        if (t.time < month.first || t.time > month.second)
            continue;
        if (incomeMode ? t.type != TxType::Income : t.type != TxType::Expense)
            continue;
        totals[t.categoryId] += t.amount;
        grand += t.amount;
    }

    QVector<QPair<int, double>> ranked;
    ranked.reserve(totals.size());
    for (auto it = totals.constBegin(); it != totals.constEnd(); ++it)
        ranked.append({it.key(), it.value()});
    std::sort(ranked.begin(), ranked.end(),
              [](const QPair<int, double> &a, const QPair<int, double> &b) {
                  return a.second > b.second;
              });

    const QString caption = QStringLiteral("本月%1合计 %2")
                                .arg(incomeMode ? QStringLiteral("收入") : QStringLiteral("支出"),
                                     money(grand));
    totalLabel_->setText(caption);

    QVector<DonutChart::Slice> slices;
    double others = 0.0;
    for (int i = 0; i < ranked.size(); ++i) {
        const Category *c = s->category(ranked[i].first);
        if (i < 6) {
            DonutChart::Slice sl;
            sl.label = c ? c->name : QStringLiteral("未分类");
            sl.value = ranked[i].second;
            sl.color = c ? colorOf(c->color) : Theme::TextFaint;
            slices << sl;
        } else {
            others += ranked[i].second;
        }
    }
    if (others > 0.0) {
        DonutChart::Slice sl;
        sl.label = QStringLiteral("其他");
        sl.value = others;
        sl.color = Theme::TextFaint;
        slices << sl;
    }
    donut_->setSlices(slices, incomeMode ? QStringLiteral("收入") : QStringLiteral("支出"),
                      moneyPlain(grand));

    clearLayout(ranking_);
    if (ranked.isEmpty()) {
        ranking_->addWidget(emptyHint(QStringLiteral("本月还没有记录")));
    } else {
        for (int i = 0; i < ranked.size(); ++i) {
            const Category *c = s->category(ranked[i].first);
            const QString name = c ? c->name : QStringLiteral("未分类");
            const QColor color = c ? colorOf(c->color) : Theme::TextFaint;
            const double share = grand > 0.0 ? ranked[i].second / grand : 0.0;

            auto *row = new QWidget;
            auto *rv = new QVBoxLayout(row);
            rv->setContentsMargins(0, 0, 0, 0);
            rv->setSpacing(4);
            auto *top = new QHBoxLayout;
            top->setContentsMargins(0, 0, 0, 0);
            top->addWidget(textLabel(name, 14, Theme::Text, QFont::Medium));
            top->addStretch(1);
            top->addWidget(textLabel(QStringLiteral("%1 · %2").arg(money(ranked[i].second),
                                                                   percent(share)),
                                     12, Theme::TextDim));
            rv->addLayout(top);
            auto *bar = new Bar;
            bar->setProgress(share, color);
            rv->addWidget(bar);
            ranking_->addWidget(row);
        }
    }

    QVector<TrendChart::Item> items;
    for (const auto &m : s->lastMonths(12)) {
        TrendChart::Item it;
        it.label = QStringLiteral("%1月").arg(m.month.month());
        it.income = m.income;
        it.expense = m.expense;
        items << it;
    }
    trend_->setItems(items);
}

// ===========================================================================
// 我的
// ===========================================================================
ProfilePage::ProfilePage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 18);
    v->setSpacing(Gap);

    {
        auto *card = new Card;
        card->setPadding(16, 14, 16, 14);
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(12);
        row->addWidget(new Badge(Icons::Kind::Wallet, Theme::accent(), 48, 15));
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(textLabel(QStringLiteral("LedgerDesk"), 17, Theme::Text, QFont::DemiBold));
        summary_ = textLabel(QString(), 12, Theme::TextDim);
        summary_->setWordWrap(true);
        col->addWidget(summary_);
        row->addLayout(col, 1);
        card->body()->addLayout(row);
        v->addWidget(card);
    }

    struct Item {
        Icons::Kind kind;
        const char *title;
        const char *sub;
        int index;
    };
    auto addGroup = [&](const QString &title, const QVector<Item> &items) {
        v->addWidget(new SectionHeader(title));
        auto *card = new Card;
        card->setPadding(4, 4, 4, 4);
        card->body()->setSpacing(0);
        for (const Item &it : items) {
            auto *r = new Row(it.kind, QString::fromUtf8(it.title));
            r->setSubtitle(QString::fromUtf8(it.sub));
            const int index = it.index;
            connect(r, &Row::clicked, this, [this, index] { emit openSub(index); });
            card->body()->addWidget(r);
        }
        v->addWidget(card);
    };

    addGroup(QStringLiteral("记账"), {
        {Icons::Kind::BarChart, "预算管理", "月度限额 · 预警 · 月末预测", SubBudgets},
        {Icons::Kind::Coins, "储蓄目标", "目标进度 · 达成外推", SubGoals},
        {Icons::Kind::CalendarYear, "年度报告", "全年体检 · 自动洞察 · 导出报表", SubReport},
    });
    addGroup(QStringLiteral("基础数据"), {
        {Icons::Kind::Wallet, "账户", "余额随交易自动更新", SubAccounts},
        {Icons::Kind::Grid, "交易分类", "支出与收入分开管理", SubCategories},
        {Icons::Kind::Tag, "交易标签", "给交易打多个角标", SubTags},
        {Icons::Kind::Layers, "交易模板", "常用记账一键带出", SubTemplates},
        {Icons::Kind::Clock, "定时交易", "按日 / 周 / 月自动记账", SubScheduled},
    });
    addGroup(QStringLiteral("设置"), {
        {Icons::Kind::Palette, "主题与外观", "背景色调 · 数据管理", SubSettings},
        {Icons::Kind::Exchange, "汇率与货币", "显示货币 · 汇率调整", SubRates},
        {Icons::Kind::Info, "关于", "版本与数据文件位置", SubAbout},
    });

    auto *ver = textLabel(QStringLiteral("本地数据 · 版本 4.0.0"), 11, Theme::TextFaint);
    ver->setAlignment(Qt::AlignCenter);
    v->addWidget(ver);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &ProfilePage::refresh);
    refresh();
}

void ProfilePage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void ProfilePage::refresh()
{
    Store *s = Store::instance();
    summary_->setText(QStringLiteral("%1 笔记录 · %2 个账户 · 净资产 %3")
                          .arg(s->transactions().size())
                          .arg(s->accounts().size())
                          .arg(money(s->netWorth())));
}

// ===========================================================================
// 预算管理
// ===========================================================================
BudgetPage::BudgetPage(QWidget *parent) : SubPage(parent), month_(QDate::currentDate())
{
    setTitle(QStringLiteral("预算管理"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::budget(window()))
            refresh();
    });

    auto *v = contentLayout();
    v->addWidget(new StepBar(&monthLabel_, [this](int step) {
        month_ = month_.addMonths(step);
        refresh();
    }));

    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("预警阈值"), 12, Theme::TextDim));
        threshold_ = new ChipGroup({QStringLiteral("70%"), QStringLiteral("80%"),
                                    QStringLiteral("90%")},
                                   {0.70, 0.80, 0.90}, 3);
        connect(threshold_, &ChipGroup::changed, this, [this] {
            Store::instance()->budgets().setWarnThreshold(threshold_->currentValue().toDouble());
            Store::instance()->budgets().save();
            refresh();
        });
        card->body()->addWidget(threshold_);
        summaryLabel_ = textLabel(QString(), 12, Theme::TextDim);
        summaryLabel_->setWordWrap(true);
        card->body()->addWidget(summaryLabel_);
        v->addWidget(card);
    }

    cards_ = new QVBoxLayout;
    cards_->setSpacing(Gap);
    v->addLayout(cards_);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &BudgetPage::refresh);
    refresh();
}

void BudgetPage::reload()
{
    refresh();
}

void BudgetPage::editBudget(int id)
{
    const Budget *b = Store::instance()->budgets().find(id);
    if (!b)
        return;
    const Budget copy = *b;   // refresh 可能重建容器，先拷贝再进对话框
    if (Dialogs::budget(window(), &copy))
        refresh();
}

void BudgetPage::removeBudget(int id)
{
    const Budget *b = Store::instance()->budgets().find(id);
    if (!b)
        return;
    if (confirm(window(), QStringLiteral("删除这条预算？"),
                QStringLiteral("「%1」将被删除，历史交易不受影响。").arg(b->name)))
        Store::instance()->removeBudget(id);
}

void BudgetPage::refresh()
{
    Store *s = Store::instance();
    monthLabel_->setText(QStringLiteral("%1年%2月").arg(month_.year()).arg(month_.month()));
    threshold_->setCurrentValue(s->budgets().warnThreshold());

    const auto sum = s->budgets().summarize(month_);
    if (sum.active > 0) {
        summaryLabel_->setText(QStringLiteral("启用 %1 条 · 限额 %2 · 已花 %3 · 预警 %4 · 超支 %5")
                                   .arg(sum.active)
                                   .arg(money(sum.totalLimit), money(sum.totalSpent))
                                   .arg(sum.warning)
                                   .arg(sum.over));
    } else {
        summaryLabel_->setText(QStringLiteral("还没有启用中的预算，点右上角「添加」"));
    }

    clearLayout(cards_);
    const auto items = s->budgets().evaluateAll(month_);
    if (items.isEmpty()) {
        cards_->addWidget(emptyHint(QStringLiteral("给总支出或某个分类设一个月度限额，\n"
                                                   "这里会实时显示执行进度与月末预测")));
        return;
    }

    for (const auto &p : items) {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);

        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        head->setSpacing(6);
        auto *titleCol = new QVBoxLayout;
        titleCol->setContentsMargins(0, 0, 0, 0);
        titleCol->setSpacing(1);
        auto *name = new ElidedLabel(15, QFont::DemiBold, Theme::Text);
        name->setFullText(p.budget.name);
        titleCol->addWidget(name);
        const QString scope = p.budget.categoryId == 0
                                  ? QStringLiteral("全部支出")
                                  : QStringLiteral("分类 · ")
                                        + s->categoryName(p.budget.categoryId);
        titleCol->addWidget(textLabel(scope, 11, Theme::TextDim));
        head->addLayout(titleCol, 1);
        head->addWidget(makeChip(budgetStatusLabel(p.status), statusColor(p.status),
                                 statusColor(p.status)), 0, Qt::AlignTop);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑预算"));
        auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除预算"));
        const int id = p.budget.id;
        connect(edit, &IconButton::clicked, this, [this, id] { editBudget(id); });
        connect(del, &IconButton::clicked, this, [this, id] { removeBudget(id); });
        head->addWidget(edit, 0, Qt::AlignTop);
        head->addWidget(del, 0, Qt::AlignTop);
        card->body()->addLayout(head);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(8);
        QLabel *spentLbl = nullptr;
        QLabel *limitLbl = nullptr;
        QLabel *leftLbl = nullptr;
        row->addWidget(statBlock(QStringLiteral("已花"), &spentLbl, statusColor(p.status), 16), 1);
        row->addWidget(statBlock(QStringLiteral("限额"), &limitLbl, Theme::TextDim, 16), 1);
        row->addWidget(statBlock(p.remaining >= 0 ? QStringLiteral("剩余") : QStringLiteral("超支"),
                                 &leftLbl,
                                 p.remaining >= 0 ? Theme::Expense : QColor(0xB0, 0x3A, 0x3E), 16), 1);
        card->body()->addLayout(row);
        spentLbl->setText(money(p.spent));
        limitLbl->setText(money(p.budget.limit));
        leftLbl->setText(money(qAbs(p.remaining)));

        auto *bar = new Bar;
        bar->setProgress(p.ratio, statusColor(p.status));
        card->body()->addWidget(bar);

        QString foot = QStringLiteral("已用 %1 · 本月已过 %2/%3 天")
                           .arg(percent(p.ratio))
                           .arg(p.daysElapsed)
                           .arg(p.daysTotal);
        if (p.status != BudgetStatus::Idle && p.daysElapsed > 0) {
            foot += QStringLiteral(" · 按当前节奏月末约 %1").arg(money(p.projected));
            if (p.projected > p.budget.limit)
                foot += QStringLiteral("（预计超支）");
        }
        auto *footLabel = textLabel(foot, 11, Theme::TextDim);
        footLabel->setWordWrap(true);
        card->body()->addWidget(footLabel);

        cards_->addWidget(card);
    }
}

// ===========================================================================
// 储蓄目标
// ===========================================================================
GoalsPage::GoalsPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("储蓄目标"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::goal(window()))
            refresh();
    });

    auto *v = contentLayout();
    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        summaryLabel_ = textLabel(QString(), 13, Theme::Text);
        summaryLabel_->setWordWrap(true);
        card->body()->addWidget(summaryLabel_);
        capacityLabel_ = textLabel(QString(), 11, Theme::TextDim);
        capacityLabel_->setWordWrap(true);
        card->body()->addWidget(capacityLabel_);
        v->addWidget(card);
    }

    cards_ = new QVBoxLayout;
    cards_->setSpacing(Gap);
    v->addLayout(cards_);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &GoalsPage::refresh);
    refresh();
}

void GoalsPage::reload()
{
    refresh();
}

void GoalsPage::editGoal(int id)
{
    const SavingsGoal *g = Store::instance()->goals().find(id);
    if (!g)
        return;
    const SavingsGoal copy = *g;   // refresh 可能重建容器，先拷贝再进对话框
    if (Dialogs::goal(window(), &copy))
        refresh();
}

void GoalsPage::removeGoal(int id)
{
    const SavingsGoal *g = Store::instance()->goals().find(id);
    if (!g)
        return;
    if (confirm(window(), QStringLiteral("删除这个目标？"),
                QStringLiteral("「%1」将被删除，已存入的金额不会回到任何账户。").arg(g->name)))
        Store::instance()->removeGoal(id);
}

void GoalsPage::contribute(int id)
{
    Store *s = Store::instance();
    const SavingsGoal *g = s->goals().find(id);
    if (!g)
        return;
    const GoalProgress p = s->goals().evaluate(*g, QDate::currentDate(), s->averageMonthlyNet(3));
    if (p.remaining <= 1e-9)
        return;
    const double maxDisplay = Theme::toDisplay(p.remaining);
    const double suggested = qBound(0.0, Theme::toDisplay(p.requiredMonthly), maxDisplay);
    const double v = askAmount(window(), QStringLiteral("存入 · %1").arg(g->name),
                               QStringLiteral("还差 %1").arg(money(p.remaining)), suggested,
                               maxDisplay);
    if (v > 0.0)
        s->contributeGoal(id, v / Theme::displayRate());
}

void GoalsPage::withdraw(int id)
{
    Store *s = Store::instance();
    const SavingsGoal *g = s->goals().find(id);
    if (!g || g->saved <= 1e-9)
        return;
    const double maxDisplay = Theme::toDisplay(g->saved);
    const double v = askAmount(window(), QStringLiteral("取出 · %1").arg(g->name),
                               QStringLiteral("已存 %1").arg(money(g->saved)), 0.0, maxDisplay);
    if (v > 0.0)
        s->withdrawGoal(id, v / Theme::displayRate());
}

void GoalsPage::refresh()
{
    Store *s = Store::instance();
    const QDate today = QDate::currentDate();
    const double capacity = s->averageMonthlyNet(3);

    const auto sum = s->goals().summarize(today, capacity);
    if (sum.total > 0) {
        summaryLabel_->setText(QStringLiteral("目标总额 %1 · 已存 %2 · 还差 %3")
                                   .arg(money(sum.totalTarget), money(sum.totalSaved),
                                        money(qMax(0.0, sum.totalTarget - sum.totalSaved))));
        QString cap = QStringLiteral("进行中 %1 · 需加把劲 %2 · 已逾期 %3 · 已达成 %4")
                          .arg(sum.active)
                          .arg(sum.behind)
                          .arg(sum.overdue)
                          .arg(sum.done);
        if (capacity > 1e-9)
            cap += QStringLiteral(" · 月结余能力 %1").arg(money(capacity));
        capacityLabel_->setText(cap);
    } else {
        summaryLabel_->setText(QStringLiteral("还没有储蓄目标，点右上角「添加」"));
        capacityLabel_->clear();
    }

    clearLayout(cards_);
    const auto items = s->goals().evaluateAll(today, capacity);
    if (items.isEmpty()) {
        cards_->addWidget(emptyHint(QStringLiteral("给旅行、换电脑这类目标定个金额和期限，\n"
                                                   "存钱进度会跟着实时更新")));
        return;
    }

    for (const auto &p : items) {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);

        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        head->setSpacing(6);
        auto *titleCol = new QVBoxLayout;
        titleCol->setContentsMargins(0, 0, 0, 0);
        titleCol->setSpacing(1);
        auto *name = new ElidedLabel(15, QFont::DemiBold, Theme::Text);
        name->setFullText(p.goal.name);
        titleCol->addWidget(name);
        QString sub = QStringLiteral("截止 %1").arg(p.goal.deadline.toString(QStringLiteral("yyyy-MM-dd")));
        if (p.daysLeft > 0)
            sub += QStringLiteral(" · 还剩 %1 天").arg(p.daysLeft);
        else if (p.daysLeft < 0)
            sub += QStringLiteral(" · 已逾期 %1 天").arg(-p.daysLeft);
        else
            sub += QStringLiteral(" · 今天到期");
        auto *subLabel = textLabel(sub, 11, Theme::TextDim);
        subLabel->setWordWrap(true);
        titleCol->addWidget(subLabel);
        head->addLayout(titleCol, 1);
        head->addWidget(makeChip(goalStatusLabel(p.status), goalColor(p.status),
                                 goalColor(p.status)), 0, Qt::AlignTop);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑目标"));
        auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除目标"));
        const int id = p.goal.id;
        connect(edit, &IconButton::clicked, this, [this, id] { editGoal(id); });
        connect(del, &IconButton::clicked, this, [this, id] { removeGoal(id); });
        head->addWidget(edit, 0, Qt::AlignTop);
        head->addWidget(del, 0, Qt::AlignTop);
        card->body()->addLayout(head);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(8);
        QLabel *savedLbl = nullptr;
        QLabel *targetLbl = nullptr;
        QLabel *leftLbl = nullptr;
        row->addWidget(statBlock(QStringLiteral("已存"), &savedLbl, QColor(0x2F, 0x8F, 0x6F), 16), 1);
        row->addWidget(statBlock(QStringLiteral("目标"), &targetLbl, Theme::TextDim, 16), 1);
        row->addWidget(statBlock(QStringLiteral("还差"), &leftLbl, Theme::Text, 16), 1);
        card->body()->addLayout(row);
        savedLbl->setText(money(p.saved));
        targetLbl->setText(money(p.goal.target));
        leftLbl->setText(money(p.remaining));

        auto *bar = new Bar;
        bar->setProgress(p.ratio, goalColor(p.status));
        card->body()->addWidget(bar);

        QString foot = QStringLiteral("进度 %1").arg(percent(p.ratio));
        if (p.status == GoalStatus::Done)
            foot += QStringLiteral(" · 已达成目标");
        else if (p.status == GoalStatus::Paused)
            foot += QStringLiteral(" · 已停用，不参与预警与汇总");
        else if (p.status == GoalStatus::Overdue)
            foot += QStringLiteral(" · 已逾期，还差 %1 才能完成").arg(money(p.remaining));
        else
            foot += QStringLiteral(" · 每月还需存入 %1").arg(money(p.requiredMonthly));
        if (p.canProject) {
            foot += QStringLiteral(" · 按当前节奏预计 %1 达成")
                        .arg(p.projectedDate.toString(QStringLiteral("yyyy-MM-dd")));
            if (p.goal.deadline.isValid() && p.projectedDate > p.goal.deadline)
                foot += QStringLiteral("（晚于截止日期）");
        } else if (p.status != GoalStatus::Done && p.status != GoalStatus::Paused) {
            foot += QStringLiteral(" · 暂无存入记录，无法预测达成时间");
        }
        auto *footLabel = textLabel(foot, 11, Theme::TextDim);
        footLabel->setWordWrap(true);
        card->body()->addWidget(footLabel);

        if (p.status != GoalStatus::Done && p.status != GoalStatus::Paused) {
            auto *actions = new QHBoxLayout;
            actions->setContentsMargins(0, 4, 0, 0);
            actions->setSpacing(8);
            auto *inBtn = new Pill(QStringLiteral("存入"), PillKind::Accent);
            auto *outBtn = new Pill(QStringLiteral("取出"), PillKind::Soft);
            outBtn->setEnabled(p.saved > 1e-9);
            connect(inBtn, &QPushButton::clicked, this, [this, id] { contribute(id); });
            connect(outBtn, &QPushButton::clicked, this, [this, id] { withdraw(id); });
            actions->addWidget(inBtn, 1);
            actions->addWidget(outBtn, 1);
            card->body()->addLayout(actions);
        }

        cards_->addWidget(card);
    }
}

// ===========================================================================
// 年度报告
// ===========================================================================
ReportPage::ReportPage(QWidget *parent)
    : SubPage(parent), year_(QDate::currentDate().year())
{
    setTitle(QStringLiteral("年度报告"));
    setAction(QStringLiteral("导出"), [this] { exportHtml(); });

    auto *v = contentLayout();
    v->addWidget(new StepBar(&yearLabel_, [this](int step) {
        year_ += step;
        refresh();
    }));
    content_ = new QVBoxLayout;
    content_->setSpacing(Gap);
    v->addLayout(content_);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &ReportPage::refresh);
    refresh();
}

void ReportPage::reload()
{
    refresh();
}

void ReportPage::exportHtml()
{
    ExportFilter f;
    f.hasRange = true;
    f.range = Store::yearRange(year_);   // 只导出当前年份的全部流水
    HtmlExporter exporter(f);

    const QString suggested = QStringLiteral("LedgerDesk-%1年度报告.html").arg(year_);
    QString path;
#ifdef Q_OS_ANDROID
    path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
           + QLatin1Char('/') + suggested;
#else
    path = QFileDialog::getSaveFileName(this, QStringLiteral("导出 HTML 报表"), suggested,
                                        QStringLiteral("HTML 报表 (*.html)"));
#endif
    if (path.isEmpty())
        return;
    const ExportResult r = exporter.exportToFile(path);
    if (r.ok)
        notice(window(), QStringLiteral("导出完成"),
               QStringLiteral("已导出 %1 条记录到\n%2").arg(r.rows).arg(path));
    else
        notice(window(), QStringLiteral("导出失败"), r.error);
}

void ReportPage::refresh()
{
    yearLabel_->setText(QStringLiteral("%1 年").arg(year_));
    clearLayout(content_);

    Store *s = Store::instance();
    const YearReport r = ReportService::build(*s, year_);

    // ---- 全年汇总 ----
    {
        auto *hero = new Card(nullptr, true);
        hero->setPadding(18, 16, 18, 16);
        hero->body()->addWidget(textLabel(QStringLiteral("全年支出"), 13, Theme::textSoft()));
        auto *big = textLabel(money(r.expense), 30, Theme::accentDark(), QFont::DemiBold);
        big->setFont(Theme::numberFont(30, QFont::DemiBold));
        hero->body()->addWidget(big);
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 6, 0, 0);
        row->setSpacing(8);
        QLabel *inc = nullptr;
        QLabel *net = nullptr;
        QLabel *rate = nullptr;
        row->addWidget(statBlock(QStringLiteral("收入"), &inc, Theme::Income, 15), 1);
        row->addWidget(statBlock(QStringLiteral("结余"), &net,
                                 r.net >= 0 ? Theme::Expense : Theme::Income, 15), 1);
        row->addWidget(statBlock(QStringLiteral("储蓄率"), &rate, Theme::Text, 15), 1);
        hero->body()->addLayout(row);
        inc->setText(money(r.income));
        net->setText(money(r.net));
        rate->setText(percent(r.savingsRate));
        content_->addWidget(hero);
    }

    // ---- 六项指标 ----
    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        auto *g = new QGridLayout;
        g->setContentsMargins(0, 0, 0, 0);
        g->setHorizontalSpacing(10);
        g->setVerticalSpacing(12);
        struct Cell {
            QString title;
            QString value;
        };
        const QVector<Cell> cells = {
            {QStringLiteral("交易笔数"), QStringLiteral("%1 笔").arg(r.txCount)},
            {QStringLiteral("日均支出"), money(r.avgDailyExpense)},
            {QStringLiteral("无支出天数"), QStringLiteral("%1 天").arg(r.noSpendDays)},
            {QStringLiteral("最大单笔"), money(r.biggestExpense)},
            {QStringLiteral("收入同比"), percent(r.incomeYoY)},
            {QStringLiteral("支出同比"), percent(r.expenseYoY)},
        };
        for (int i = 0; i < cells.size(); ++i) {
            auto *cell = new QWidget;
            auto *cv = new QVBoxLayout(cell);
            cv->setContentsMargins(0, 0, 0, 0);
            cv->setSpacing(1);
            cv->addWidget(textLabel(cells[i].title, 11, Theme::TextDim));
            auto *val = textLabel(cells[i].value, 15, Theme::Text, QFont::DemiBold);
            val->setFont(Theme::numberFont(15, QFont::DemiBold));
            cv->addWidget(val);
            g->addWidget(cell, i / 3, i % 3);
        }
        for (int c = 0; c < 3; ++c)
            g->setColumnStretch(c, 1);
        card->body()->addLayout(g);
        content_->addWidget(card);
    }

    // ---- 洞察 ----
    if (!r.insights.isEmpty()) {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("洞察"), 14, Theme::Text, QFont::DemiBold));
        for (const QString &line : r.insights) {
            auto *l = textLabel(QStringLiteral("·  ") + line, 13, Theme::TextDim);
            l->setWordWrap(true);
            card->body()->addWidget(l);
        }
        content_->addWidget(card);
    }

    // ---- 支出分类 Top 5 ----
    if (!r.topCategories.isEmpty()) {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("支出分类 Top 5"), 14, Theme::Text,
                                          QFont::DemiBold));
        for (const auto &c : r.topCategories) {
            auto *row = new QWidget;
            auto *rv = new QVBoxLayout(row);
            rv->setContentsMargins(0, 4, 0, 0);
            rv->setSpacing(4);
            auto *top = new QHBoxLayout;
            top->setContentsMargins(0, 0, 0, 0);
            top->addWidget(textLabel(c.name, 13, Theme::Text));
            top->addStretch(1);
            top->addWidget(textLabel(QStringLiteral("%1 · %2").arg(money(c.amount),
                                                                   percent(c.share)),
                                     12, Theme::TextDim));
            rv->addLayout(top);
            auto *bar = new Bar;
            bar->setProgress(c.share, Theme::accent());
            rv->addWidget(bar);
            card->body()->addWidget(row);
        }
        content_->addWidget(card);
    }

    // ---- 12 个月收支 ----
    {
        auto *card = new Card;
        card->setPadding(12, 12, 12, 10);
        card->body()->addWidget(textLabel(QStringLiteral("12 个月收支"), 14, Theme::Text,
                                          QFont::DemiBold));
        auto *tc = new TrendChart;
        tc->setMinimumHeight(180);
        QVector<TrendChart::Item> items;
        for (const auto &m : r.months) {
            TrendChart::Item it;
            it.label = QStringLiteral("%1月").arg(m.month.month());
            it.income = m.income;
            it.expense = m.expense;
            items << it;
        }
        tc->setItems(items);
        card->body()->addWidget(tc);
        content_->addWidget(card);
    }
}

// ===========================================================================
// 账户
// ===========================================================================
AccountsPage::AccountsPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("账户"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::account(window()))
            refresh();
    });

    auto *v = contentLayout();
    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        row->addWidget(statBlock(QStringLiteral("账户余额"), &assetValue_[0], Theme::Text, 15), 1);
        row->addWidget(statBlock(QStringLiteral("负债"), &assetValue_[1], Theme::Income, 15), 1);
        row->addWidget(statBlock(QStringLiteral("净资产"), &assetValue_[2], Theme::Text, 15), 1);
        card->body()->addLayout(row);
        v->addWidget(card);
    }
    {
        auto *card = new Card;
        card->setPadding(4, 4, 4, 4);
        card->body()->setSpacing(0);
        rows_ = new QVBoxLayout;
        rows_->setSpacing(0);
        card->body()->addLayout(rows_);
        v->addWidget(card);
    }
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &AccountsPage::refresh);
    refresh();
}

void AccountsPage::reload()
{
    refresh();
}

void AccountsPage::refresh()
{
    Store *s = Store::instance();
    assetValue_[0]->setText(money(s->totalAssets()));
    assetValue_[1]->setText(money(s->totalLiabilities()));
    assetValue_[2]->setText(money(s->netWorth()));

    clearLayout(rows_);
    if (s->accounts().isEmpty()) {
        rows_->addWidget(emptyHint(QStringLiteral("还没有账户，点右上角「添加」")));
        return;
    }
    for (const auto &a : s->accounts()) {
        auto *r = new Row(a.isLiability() ? Icons::Kind::Card : Icons::Kind::Wallet, a.name);
        r->setSubtitle(a.type);
        r->setValue(money(a.balance), a.isLiability() ? Theme::Income : Theme::Text);
        r->setBadgeColor(colorOf(a.color));
        r->setShowChevron(false);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑账户"));
        auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除账户"));
        r->addAction(edit);
        r->addAction(del);
        const Account copy = a;
        connect(edit, &IconButton::clicked, this, [this, copy] {
            if (Dialogs::account(window(), &copy))
                refresh();
        });
        connect(del, &IconButton::clicked, this, [this, copy] {
            const int used = Store::instance()->transactionCountForAccount(copy.id);
            if (used > 0) {
                notice(window(), QStringLiteral("无法删除"),
                       QStringLiteral("该账户下还有 %1 笔交易，先清理这些记录再删除账户。")
                           .arg(used));
                return;
            }
            if (confirm(window(), QStringLiteral("删除账户？"),
                        QStringLiteral("「%1」及其余额记录将被移除。").arg(copy.name)))
                Store::instance()->removeAccount(copy.id);
        });
        connect(r, &Row::clicked, this, [this, copy] {
            if (Dialogs::account(window(), &copy))
                refresh();
        });
        rows_->addWidget(r);
    }
}

// ===========================================================================
// 交易分类
// ===========================================================================
CategoriesPage::CategoriesPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("交易分类"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::category(window()))
            refresh();
    });

    auto *v = contentLayout();
    auto *card = new Card;
    card->setPadding(4, 4, 4, 4);
    card->body()->setSpacing(0);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(0);
    card->body()->addLayout(rows_);
    v->addWidget(card);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &CategoriesPage::refresh);
    refresh();
}

void CategoriesPage::reload()
{
    refresh();
}

void CategoriesPage::refresh()
{
    Store *s = Store::instance();
    clearLayout(rows_);
    if (s->categories().isEmpty()) {
        rows_->addWidget(emptyHint(QStringLiteral("还没有分类，点右上角「添加」")));
        return;
    }
    for (TxType type : {TxType::Expense, TxType::Income}) {
        const auto cats = s->categoriesOf(type);
        if (cats.isEmpty())
            continue;
        rows_->addWidget(sectionLabel(type == TxType::Expense ? QStringLiteral("支出分类")
                                                              : QStringLiteral("收入分类")));
        for (const auto &c : cats) {
            auto *r = new Row(iconForCategory(c.name), c.name);
            r->setSubtitle(QStringLiteral("%1 笔交易").arg(s->transactionCountForCategory(c.id)));
            r->setBadgeColor(colorOf(c.color));
            r->setShowChevron(false);
            auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑分类"));
            auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除分类"));
            r->addAction(edit);
            r->addAction(del);
            const Category copy = c;
            connect(edit, &IconButton::clicked, this, [this, copy] {
                if (Dialogs::category(window(), &copy, copy.type))
                    refresh();
            });
            connect(del, &IconButton::clicked, this, [this, copy] {
                const int used = Store::instance()->transactionCountForCategory(copy.id);
                if (used > 0) {
                    notice(window(), QStringLiteral("无法删除"),
                           QStringLiteral("该分类下还有 %1 笔交易，先改掉这些记录的分类再删除。")
                               .arg(used));
                    return;
                }
                if (confirm(window(), QStringLiteral("删除分类？"),
                            QStringLiteral("「%1」将被移除。").arg(copy.name)))
                    Store::instance()->removeCategory(copy.id);
            });
            connect(r, &Row::clicked, this, [this, copy] {
                if (Dialogs::category(window(), &copy, copy.type))
                    refresh();
            });
            rows_->addWidget(r);
        }
    }
}

// ===========================================================================
// 交易标签
// ===========================================================================
TagsPage::TagsPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("交易标签"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::tag(window()))
            refresh();
    });

    auto *v = contentLayout();
    v->addWidget(textLabel(QStringLiteral("标签用于给交易打多个角标，记账时在编辑框里勾选。"),
                           12, Theme::TextDim));
    auto *card = new Card;
    card->setPadding(4, 4, 4, 4);
    card->body()->setSpacing(0);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(0);
    card->body()->addLayout(rows_);
    v->addWidget(card);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &TagsPage::refresh);
    refresh();
}

void TagsPage::reload()
{
    refresh();
}

void TagsPage::refresh()
{
    Store *s = Store::instance();
    clearLayout(rows_);
    if (s->tags().isEmpty()) {
        rows_->addWidget(emptyHint(QStringLiteral("还没有标签，点右上角「添加」")));
        return;
    }
    for (const auto &t : s->tags()) {
        auto *r = new Row(Icons::Kind::Tag, t.name);
        r->setBadgeColor(colorOf(t.color));
        r->setShowChevron(false);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑标签"));
        auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除标签"));
        r->addAction(edit);
        r->addAction(del);
        const Tag copy = t;
        connect(edit, &IconButton::clicked, this, [this, copy] {
            if (Dialogs::tag(window(), &copy))
                refresh();
        });
        connect(del, &IconButton::clicked, this, [this, copy] {
            if (confirm(window(), QStringLiteral("删除标签？"),
                        QStringLiteral("「%1」会从所有交易上移除。").arg(copy.name)))
                Store::instance()->removeTag(copy.id);
        });
        connect(r, &Row::clicked, this, [this, copy] {
            if (Dialogs::tag(window(), &copy))
                refresh();
        });
        rows_->addWidget(r);
    }
}

// ===========================================================================
// 交易模板
// ===========================================================================
TemplatesPage::TemplatesPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("交易模板"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::templateEdit(window()))
            refresh();
    });

    auto *v = contentLayout();
    v->addWidget(textLabel(QStringLiteral("把常用的记账内容存成模板，点「用」一键带出。"),
                           12, Theme::TextDim));
    auto *card = new Card;
    card->setPadding(4, 4, 4, 4);
    card->body()->setSpacing(0);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(0);
    card->body()->addLayout(rows_);
    v->addWidget(card);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &TemplatesPage::refresh);
    refresh();
}

void TemplatesPage::reload()
{
    refresh();
}

void TemplatesPage::refresh()
{
    Store *s = Store::instance();
    clearLayout(rows_);
    if (s->templates().isEmpty()) {
        rows_->addWidget(emptyHint(QStringLiteral("还没有模板，点右上角「添加」")));
        return;
    }
    for (const auto &t : s->templates()) {
        auto *r = new Row(Icons::Kind::Layers, t.name);
        r->setSubtitle(QStringLiteral("%1 · %2").arg(typeLabel(t.type),
                                                     s->categoryName(t.categoryId)));
        r->setValue(money(t.amount), t.type == TxType::Income ? Theme::Income : Theme::Text);
        r->setShowChevron(false);
        auto *use = new Pill(QStringLiteral("用"), PillKind::Accent);
        use->setCapsule(true);
        use->setMinimumWidth(52);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑模板"));
        auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除模板"));
        r->addAction(use);
        r->addAction(edit);
        r->addAction(del);
        const Template copy = t;
        connect(use, &QPushButton::clicked, this, [this, id = t.id] { emit useRequested(id); });
        connect(edit, &IconButton::clicked, this, [this, copy] {
            if (Dialogs::templateEdit(window(), &copy))
                refresh();
        });
        connect(del, &IconButton::clicked, this, [this, copy] {
            if (confirm(window(), QStringLiteral("删除模板？"),
                        QStringLiteral("「%1」将被移除，已记的账不受影响。").arg(copy.name)))
                Store::instance()->removeTemplate(copy.id);
        });
        rows_->addWidget(r);
    }
}

// ===========================================================================
// 定时交易
// ===========================================================================
ScheduledPage::ScheduledPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("定时交易"));
    setAction(QStringLiteral("添加"), [this] {
        if (Dialogs::scheduled(window()))
            refresh();
    });

    auto *v = contentLayout();
    v->addWidget(textLabel(QStringLiteral("按日 / 周 / 月自动记账，点「记一笔」立即执行一次。"),
                           12, Theme::TextDim));
    auto *card = new Card;
    card->setPadding(4, 4, 4, 4);
    card->body()->setSpacing(0);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(0);
    card->body()->addLayout(rows_);
    v->addWidget(card);
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &ScheduledPage::refresh);
    refresh();
}

void ScheduledPage::reload()
{
    refresh();
}

void ScheduledPage::refresh()
{
    Store *s = Store::instance();
    clearLayout(rows_);
    if (s->scheduled().isEmpty()) {
        rows_->addWidget(emptyHint(QStringLiteral("还没有定时交易，点右上角「添加」")));
        return;
    }
    for (const auto &t : s->scheduled()) {
        auto *r = new Row(Icons::Kind::Clock, t.name);
        r->setSubtitle(QStringLiteral("%1 · 下次 %2")
                           .arg(t.frequency, t.nextDate.toString(QStringLiteral("yyyy-MM-dd"))));
        r->setValue(money(t.amount), t.enabled ? Theme::Text : Theme::TextFaint);
        r->setShowChevron(false);
        auto *run = new Pill(QStringLiteral("记一笔"), PillKind::Accent);
        run->setCapsule(true);
        run->setEnabled(t.enabled);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("编辑定时交易"));
        auto *del = rowAction(Icons::Kind::Trash, QStringLiteral("删除定时交易"));
        r->addAction(run);
        r->addAction(edit);
        r->addAction(del);
        const Scheduled copy = t;
        connect(run, &QPushButton::clicked, this, [this, id = t.id] {
            if (Store::instance()->runScheduled(id))
                notice(window(), QStringLiteral("已记入账本"),
                       QStringLiteral("下一次执行日期已顺延。"));
        });
        connect(edit, &IconButton::clicked, this, [this, copy] {
            if (Dialogs::scheduled(window(), &copy))
                refresh();
        });
        connect(del, &IconButton::clicked, this, [this, copy] {
            if (confirm(window(), QStringLiteral("删除定时交易？"),
                        QStringLiteral("「%1」将被移除，已记的账不受影响。").arg(copy.name)))
                Store::instance()->removeScheduled(copy.id);
        });
        rows_->addWidget(r);
    }
}

// ===========================================================================
// 设置
// ===========================================================================
SettingsPage::SettingsPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("主题与外观"));
    auto *v = contentLayout();

    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 14);
        card->body()->addWidget(textLabel(QStringLiteral("背景色调"), 14, Theme::Text,
                                          QFont::DemiBold));
        bgName_ = textLabel(QString(), 12, Theme::TextDim);
        card->body()->addWidget(bgName_);
        swatches_ = new QGridLayout;
        swatches_->setContentsMargins(0, 6, 0, 0);
        swatches_->setHorizontalSpacing(10);
        swatches_->setVerticalSpacing(10);
        card->body()->addLayout(swatches_);
        auto *reset = new Pill(QStringLiteral("恢复默认"), PillKind::Soft);
        connect(reset, &QPushButton::clicked, this, [] {
            Store::instance()->resetBackgroundColor();
        });
        card->body()->addWidget(reset);
        v->addWidget(card);
    }

    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("数据管理"), 14, Theme::Text,
                                          QFont::DemiBold));
        auto *note = textLabel(QStringLiteral("清空只删除交易流水，账户、分类、标签、模板与"
                                              "定时交易都会保留。"),
                               12, Theme::TextDim);
        note->setWordWrap(true);
        card->body()->addWidget(note);
        countLabel_ = textLabel(QString(), 13, Theme::Text);
        card->body()->addWidget(countLabel_);

        auto *clear = new Pill(QStringLiteral("一键清空交易数据"), PillKind::Danger);
        connect(clear, &QPushButton::clicked, this, [this] {
            Store *s = Store::instance();
            const int n = s->transactions().size();
            if (n == 0) {
                notice(window(), QStringLiteral("没有可清空的交易"),
                       QStringLiteral("当前账本里还没有任何交易记录。"));
                return;
            }
            if (confirm(window(), QStringLiteral("清空全部交易数据？"),
                        QStringLiteral("将删除 %1 笔交易记录，各账户余额同时归零。"
                                       "此操作不可撤销。").arg(n),
                        QStringLiteral("清空")))
                s->clearTransactions();
        });
        card->body()->addWidget(clear);

        auto *demo = new Pill(QStringLiteral("重置为示例数据"), PillKind::Soft);
        connect(demo, &QPushButton::clicked, this, [this] {
            if (confirm(window(), QStringLiteral("重置为示例数据？"),
                        QStringLiteral("当前全部交易、账户与分类会被示例数据覆盖，"
                                       "此操作不可撤销。"),
                        QStringLiteral("重置")))
                Store::instance()->resetDemo();
        });
        card->body()->addWidget(demo);

        pathLabel_ = textLabel(QString(), 11, Theme::TextFaint);
        pathLabel_->setWordWrap(true);
        pathLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        card->body()->addWidget(pathLabel_);
        v->addWidget(card);
    }
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &SettingsPage::refresh);
    refresh();
}

void SettingsPage::reload()
{
    refresh();
}

void SettingsPage::refresh()
{
    Store *s = Store::instance();
    bgName_->setText(QStringLiteral("当前：%1。按钮、图标与图表会跟着换色。")
                         .arg(Theme::bgPresetName(Theme::bgColor())));
    countLabel_->setText(QStringLiteral("共 %1 笔交易 · %2 个账户")
                             .arg(s->transactions().size())
                             .arg(s->accounts().size()));
    pathLabel_->setText(QStringLiteral("数据文件：%1").arg(s->dataPath()));

    clearLayout(swatches_);
    const QList<QColor> presets = Theme::bgPresets();
    for (int i = 0; i < presets.size(); ++i) {
        const QColor c = presets.at(i);
        auto *b = new QPushButton;
        b->setFixedSize(TouchMin + 8, TouchMin + 8);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(Theme::bgPresetName(c));
        const bool on = (c.name() == Theme::bgColor().name());
        b->setStyleSheet(QStringLiteral("QPushButton{background:%1;border:%2;border-radius:14px;}")
                             .arg(c.name(),
                                  on ? QStringLiteral("3px solid ") + Theme::accent().name()
                                     : QStringLiteral("1px solid rgba(0,0,0,0.12)")));
        connect(b, &QPushButton::clicked, this, [c] { Store::instance()->setBackgroundColor(c); });
        swatches_->addWidget(b, i / 4, i % 4);
    }
    for (int c = 0; c < 4; ++c)
        swatches_->setColumnStretch(c, 1);
}

// ===========================================================================
// 汇率与货币
// ===========================================================================
RatesPage::RatesPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("汇率与货币"));
    auto *v = contentLayout();

    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("显示货币"), 14, Theme::Text,
                                          QFont::DemiBold));
        auto *note = textLabel(QStringLiteral("金额以美元为基准存储，显示时按下面的汇率换算，"
                                              "切换货币不会改动任何历史数据。"),
                               12, Theme::TextDim);
        note->setWordWrap(true);
        card->body()->addWidget(note);
        v->addWidget(card);
    }

    {
        auto *card = new Card;
        card->setPadding(4, 4, 4, 4);
        card->body()->setSpacing(0);
        rows_ = new QVBoxLayout;
        rows_->setSpacing(0);
        card->body()->addLayout(rows_);
        v->addWidget(card);
    }
    v->addStretch(1);

    connect(Store::instance(), &Store::changed, this, &RatesPage::refresh);
    refresh();
}

void RatesPage::reload()
{
    refresh();
}

void RatesPage::refresh()
{
    Store *s = Store::instance();
    clearLayout(rows_);
    for (const auto &c : s->currencies()) {
        const bool current = (c.code == s->displayCurrency());
        auto *r = new Row(Icons::Kind::Exchange, QStringLiteral("%1 · %2").arg(c.code, c.name));
        // 副标题只留「当前显示货币」：这一行右边已经有汇率、按钮和编辑图标，
        // 再多一句说明只会把副标题挤成省略号。
        r->setSubtitle(current ? QStringLiteral("当前显示货币") : QString());
        r->setValue(QStringLiteral("%1%2").arg(c.symbol,
                                              QString::number(c.rate, 'f',
                                                               c.code == QStringLiteral("JPY") ? 2 : 4)),
                    current ? Theme::accent() : Theme::TextDim);
        r->setShowChevron(false);
        auto *use = new Pill(current ? QStringLiteral("使用中") : QStringLiteral("设为显示"),
                             current ? PillKind::Soft : PillKind::Accent);
        use->setCapsule(true);
        use->setEnabled(!current);
        auto *edit = rowAction(Icons::Kind::Edit, QStringLiteral("调整汇率"));
        r->addAction(use);
        r->addAction(edit);
        const QString code = c.code;
        connect(use, &QPushButton::clicked, this, [code] {
            Store::instance()->setDisplayCurrency(code);
        });
        connect(edit, &IconButton::clicked, this, [this, code] {
            if (Dialogs::rate(window(), code))
                refresh();
        });
        rows_->addWidget(r);
    }
}

// ===========================================================================
// 关于
// ===========================================================================
AboutPage::AboutPage(QWidget *parent) : SubPage(parent)
{
    setTitle(QStringLiteral("关于"));
    auto *v = contentLayout();

    {
        auto *card = new Card;
        card->setPadding(16, 16, 16, 16);
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(12);
        row->addWidget(new Badge(Icons::Kind::Wallet, Theme::accent(), 52, 15));
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(textLabel(QStringLiteral("LedgerDesk"), 19, Theme::Text, QFont::Bold));
        col->addWidget(textLabel(QStringLiteral("版本 4.0.0 · Qt 6 / C++17"), 12, Theme::TextDim));
        row->addLayout(col, 1);
        card->body()->addLayout(row);
        v->addWidget(card);
    }

    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("功能"), 14, Theme::Text, QFont::DemiBold));
        const QStringList features = {
            QStringLiteral("首页：本月收支、净资产、四个周期、快捷记账与最近账单。"),
            QStringLiteral("账单：按月浏览，搜索 + 类型 / 账户 / 分类筛选，点任意一笔编辑，"
                           "可导出 CSV / JSON / HTML。"),
            QStringLiteral("统计：分类环形图、分类排行与 12 个月趋势。"),
            QStringLiteral("预算：总支出或分类月度限额，超支标红、月末预测。"),
            QStringLiteral("储蓄目标：定金额与期限，存入 / 取出实时更新进度。"),
            QStringLiteral("年度报告：全年体检、同比、洞察与分类 Top 5，可导出报表。"),
            QStringLiteral("基础数据：账户、分类、标签、模板、定时交易全部可增删改。"),
            QStringLiteral("设置：背景色调一键切换、显示货币与汇率调整、数据管理。"),
        };
        for (const QString &f : features) {
            auto *l = textLabel(QStringLiteral("·  ") + f, 13, Theme::TextDim);
            l->setWordWrap(true);
            card->body()->addWidget(l);
        }
        v->addWidget(card);
    }

    {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        card->body()->addWidget(textLabel(QStringLiteral("数据文件"), 12, Theme::TextDim));
        auto *p = textLabel(Store::instance()->dataPath(), 11, Theme::Text);
        p->setWordWrap(true);
        p->setTextInteractionFlags(Qt::TextSelectableByMouse);
        card->body()->addWidget(p);
        v->addWidget(card);
    }
    v->addStretch(1);
}

// ===========================================================================
// 记账 / 编辑对话框
// ===========================================================================
TxnDialog::TxnDialog(QWidget *parent, const Transaction *edit, TxType preset)
    : QDialog(parent)
{
    setWindowTitle(edit ? QStringLiteral("编辑记录") : QStringLiteral("记一笔"));
    setModal(true);
    setStyleSheet(QStringLiteral("QDialog{background:#FFFFFF;}"));

    Store *store = Store::instance();
    isEdit_ = edit && edit->id > 0;
    if (edit) {
        base_ = *edit;
        type_ = edit->type;
        amount_ = Theme::toDisplay(edit->amount);   // USD 基准 → 显示货币，只在这里换算一次
        categoryId_ = edit->categoryId;
        accountId_ = edit->accountId;
        toAccountId_ = edit->toAccountId;
        tagIds_ = QVector<int>(edit->tagIds.begin(), edit->tagIds.end());
    } else {
        type_ = preset;
        if (edit) {
            // 来自模板：带出类型 / 金额 / 账户 / 分类 / 备注，但还没存进账本。
            base_ = *edit;
            amount_ = Theme::toDisplay(edit->amount);
            categoryId_ = edit->categoryId;
            accountId_ = edit->accountId;
        }
    }

    // 弹层按可用区域铺开：内容进滚动区、底栏钉在最下面，表单再长按钮也不会被挤出屏幕。
    const QSize avail = sheetSize(parent);
    // 整屏表单：四周留白会露出底下的页面（顶栏的「添加」按钮会从缝里探出来）。
    setFixedSize(avail);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // 背景色：外层与滚动内容都铺上画布色（QDialog 默认底色在安卓上是深色）。
    applyCanvas(this);

    auto *bar = new QWidget;
    bar->setFixedHeight(54);
    QPalette bp = bar->palette();
    bp.setColor(QPalette::Window, QColor(Qt::white));
    bar->setPalette(bp);
    bar->setAutoFillBackground(true);
    auto *barRow = new QHBoxLayout(bar);
    barRow->setContentsMargins(16, 0, 8, 0);
    barRow->addWidget(textLabel(edit ? QStringLiteral("编辑记录") : QStringLiteral("记一笔"),
                                17, Theme::Text, QFont::DemiBold));
    barRow->addStretch(1);
    auto *close = new IconButton(Icons::Kind::Close, Theme::TextDim);
    connect(close, &IconButton::clicked, this, &QDialog::reject);
    barRow->addWidget(close);
    outer->addWidget(bar);

    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(16, 4, 16, 12);
    v->setSpacing(12);

    // ---- 类型 ----
    typeSeg_ = new Segmented({QStringLiteral("支出"), QStringLiteral("收入"),
                              QStringLiteral("转账")});
    typeSeg_->setCurrentIndex(int(type_));
    connect(typeSeg_, &Segmented::currentChanged, this, [this](int idx) {
        type_ = TxType(idx);
        categoryId_ = 0;
        rebuildCategories();
        updateSegments();
    });
    v->addWidget(typeSeg_);

    // ---- 金额 ----
    {
        auto *card = new Card;
        card->setPadding(16, 12, 16, 12);
        card->body()->addWidget(textLabel(QStringLiteral("金额"), 12, Theme::TextDim));
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        row->addWidget(textLabel(Theme::symbol(), 20, Theme::Text, QFont::DemiBold), 0,
                       Qt::AlignBottom);
        amountValue_ = textLabel(QString(), 32, Theme::Text, QFont::DemiBold);
        amountValue_->setFont(Theme::numberFont(32, QFont::DemiBold));
        row->addWidget(amountValue_, 1);
        auto *pick = new Pill(QStringLiteral("输入"), PillKind::Accent);
        connect(pick, &QPushButton::clicked, this, [this] {
            const double val = askAmount(this, QStringLiteral("输入金额"),
                                         QStringLiteral("最多两位小数"), amount_);
            if (val >= 0.0) {
                amount_ = val;
                updateAmount();
            }
        });
        row->addWidget(pick, 0, Qt::AlignBottom);
        card->body()->addLayout(row);
        v->addWidget(card);
    }

    // ---- 分类 ----
    categoryTitle_ = textLabel(QStringLiteral("分类"), 12, Theme::TextDim);
    v->addWidget(categoryTitle_);
    categorySlot_ = new QVBoxLayout;
    categorySlot_->setContentsMargins(0, 0, 0, 0);
    v->addLayout(categorySlot_);

    // ---- 账户 ----
    accountTitle_ = textLabel(QStringLiteral("账户"), 12, Theme::TextDim);
    v->addWidget(accountTitle_);
    accountSlot_ = new QVBoxLayout;
    accountSlot_->setContentsMargins(0, 0, 0, 0);
    v->addLayout(accountSlot_);

    // ---- 转入账户 ----
    toAccountTitle_ = textLabel(QStringLiteral("转入账户"), 12, Theme::TextDim);
    v->addWidget(toAccountTitle_);
    toAccountSlot_ = new QVBoxLayout;
    toAccountSlot_->setContentsMargins(0, 0, 0, 0);
    v->addLayout(toAccountSlot_);

    // ---- 标签 ----
    tagTitle_ = textLabel(QStringLiteral("标签"), 12, Theme::TextDim);
    v->addWidget(tagTitle_);
    {
        QStringList labels;
        QVector<QVariant> values;
        for (const auto &t : store->tags()) {
            labels << t.name;
            values << t.id;
        }
        tagChips_ = new ChipGroup(labels, values, 3);
        tagChips_->setMulti(true);
        QVector<QVariant> current;
        for (int id : tagIds_)
            current << id;
        tagChips_->setCurrentValues(current);
        connect(tagChips_, &ChipGroup::changed, this, [this] {
            tagIds_.clear();
            for (const QVariant &val : tagChips_->selectedValues())
                tagIds_ << val.toInt();
        });
        v->addWidget(tagChips_);
    }

    // ---- 日期与时间 ----
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        auto *dCol = new QVBoxLayout;
        dCol->setSpacing(4);
        dCol->addWidget(textLabel(QStringLiteral("日期"), 12, Theme::TextDim));
        date_ = new QDateEdit;
        date_->setCalendarPopup(true);
        date_->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        date_->setMinimumHeight(46);
        date_->setDate(base_.time.isValid() ? base_.time.date() : QDate::currentDate());
        dCol->addWidget(date_);
        auto *tCol = new QVBoxLayout;
        tCol->setSpacing(4);
        tCol->addWidget(textLabel(QStringLiteral("时间"), 12, Theme::TextDim));
        time_ = new QTimeEdit;
        time_->setDisplayFormat(QStringLiteral("HH:mm"));
        time_->setMinimumHeight(46);
        time_->setTime(base_.time.isValid() ? base_.time.time() : QTime::currentTime());
        tCol->addWidget(time_);
        row->addLayout(dCol, 3);
        row->addLayout(tCol, 2);
        v->addLayout(row);
    }

    // ---- 备注 ----
    v->addWidget(textLabel(QStringLiteral("备注"), 12, Theme::TextDim));
    note_ = new QLineEdit;
    note_->setPlaceholderText(QStringLiteral("写点什么（可不填）"));
    note_->setMinimumHeight(46);
    note_->setText(base_.note);
    v->addWidget(note_);

    error_ = textLabel(QString(), 13, QColor(0xB0, 0x3A, 0x3E));
    error_->setWordWrap(true);
    error_->hide();
    v->addWidget(error_);
    v->addStretch(1);

    outer->addWidget(scrollHost(content), 1);

    // ---- 固定底栏：取消 / 删除 / 保存 ----
    {
        auto *footer = new QWidget;
        QPalette fp = footer->palette();
        fp.setColor(QPalette::Window, QColor(Qt::white));
        footer->setPalette(fp);
        footer->setAutoFillBackground(true);
        auto *fRow = new QHBoxLayout(footer);
        fRow->setContentsMargins(16, 8, 16, 12);
        fRow->setSpacing(10);
        auto *cancel = new Pill(QStringLiteral("取消"), PillKind::Soft);
        cancel->setMinimumHeight(48);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        fRow->addWidget(cancel, 1);
        if (isEdit_) {
            remove_ = new Pill(QStringLiteral("删除"), PillKind::Danger);
            remove_->setMinimumHeight(48);
            connect(remove_, &QPushButton::clicked, this, &TxnDialog::removeCurrent);
            fRow->addWidget(remove_, 1);
        }
        auto *save = new Pill(QStringLiteral("保存"), PillKind::Accent);
        save->setMinimumHeight(48);
        connect(save, &QPushButton::clicked, this, &TxnDialog::save);
        fRow->addWidget(save, 2);
        outer->addWidget(footer);
    }

    updateAmount();
    rebuildCategories();
    rebuildAccounts();
    updateSegments();
}

void TxnDialog::updateAmount()
{
    amountValue_->setText(fmtDisplay(amount_));   // amount_ 已经是显示货币，不能再换算
    amountValue_->setStyleSheet(QStringLiteral("color:%1; background:transparent;")
                                    .arg((amount_ > 0.0 ? Theme::Text : Theme::TextFaint).name()));
}

void TxnDialog::updateSegments()
{
    const bool transfer = (type_ == TxType::Transfer);
    categoryTitle_->setVisible(!transfer);
    if (categoryChips_)
        categoryChips_->setVisible(!transfer);
    toAccountTitle_->setVisible(transfer);
    if (toAccountChips_)
        toAccountChips_->setVisible(transfer);
    accountTitle_->setText(transfer ? QStringLiteral("转出账户") : QStringLiteral("账户"));
    tagTitle_->setVisible(!transfer);
    if (tagChips_)
        tagChips_->setVisible(!transfer);
}

void TxnDialog::rebuildCategories()
{
    clearLayout(categorySlot_);
    categoryChips_ = nullptr;
    if (type_ == TxType::Transfer)
        return;
    Store *s = Store::instance();
    const auto cats = s->categoriesOf(type_);
    QStringList labels;
    QVector<QVariant> values;
    for (const auto &c : cats) {
        labels << c.name;
        values << c.id;
    }
    categoryChips_ = new ChipGroup(labels, values, 3);
    if (categoryId_ > 0)
        categoryChips_->setCurrentValue(categoryId_);
    else if (!cats.isEmpty())
        categoryId_ = cats.first().id;
    connect(categoryChips_, &ChipGroup::changed, this,
            [this] { categoryId_ = categoryChips_->currentValue().toInt(); });
    categorySlot_->addWidget(categoryChips_);
}

void TxnDialog::rebuildAccounts()
{
    Store *s = Store::instance();
    QStringList labels;
    QVector<QVariant> values;
    for (const auto &a : s->accounts()) {
        labels << a.name;
        values << a.id;
    }
    if (accountId_ <= 0 && !s->accounts().isEmpty())
        accountId_ = s->accounts().first().id;
    if (toAccountId_ <= 0 && s->accounts().size() > 1)
        toAccountId_ = s->accounts().at(1).id;

    clearLayout(accountSlot_);
    accountChips_ = new ChipGroup(labels, values, 2);
    accountChips_->setCurrentValue(accountId_);
    connect(accountChips_, &ChipGroup::changed, this,
            [this] { accountId_ = accountChips_->currentValue().toInt(); });
    accountSlot_->addWidget(accountChips_);

    clearLayout(toAccountSlot_);
    toAccountChips_ = new ChipGroup(labels, values, 2);
    toAccountChips_->setCurrentValue(toAccountId_);
    connect(toAccountChips_, &ChipGroup::changed, this,
            [this] { toAccountId_ = toAccountChips_->currentValue().toInt(); });
    toAccountSlot_->addWidget(toAccountChips_);
}

QString TxnDialog::validate() const
{
    if (amount_ <= 0.0)
        return QStringLiteral("请输入金额");
    if (accountId_ <= 0)
        return QStringLiteral("请选择账户");
    if (type_ == TxType::Transfer) {
        if (toAccountId_ <= 0)
            return QStringLiteral("请选择转入账户");
        if (toAccountId_ == accountId_)
            return QStringLiteral("转出与转入不能是同一个账户");
    } else if (categoryId_ <= 0) {
        return QStringLiteral("请选择分类");
    }
    return QString();
}

void TxnDialog::save()
{
    const QString err = validate();
    if (!err.isEmpty()) {
        error_->setText(err);
        error_->show();
        return;
    }
    Store *s = Store::instance();
    Transaction t = base_;
    t.type = type_;
    t.amount = amount_ / Theme::displayRate();   // 显示货币 → USD 基准
    t.accountId = accountId_;
    t.toAccountId = type_ == TxType::Transfer ? toAccountId_ : 0;
    t.categoryId = type_ == TxType::Transfer ? 0 : categoryId_;
    t.note = note_->text().trimmed();
    t.tagIds = QList<int>(tagIds_.begin(), tagIds_.end());
    t.time = QDateTime(date_->date(), time_->time());
    if (isEdit_) {
        if (!s->updateTransaction(t))
            return;
    } else {
        t.id = 0;
        if (s->addTransaction(t) <= 0)
            return;
    }
    accept();
}

void TxnDialog::removeCurrent()
{
    if (!isEdit_)
        return;
    if (!confirm(this, QStringLiteral("删除这笔记录？"),
                 QStringLiteral("%1 %2 将从账户余额中一并回滚。")
                     .arg(typeLabel(base_.type), money(base_.amount))))
        return;
    Store::instance()->removeTransaction(base_.id);
    accept();
}

} // namespace Mobile
