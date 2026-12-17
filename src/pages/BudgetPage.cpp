#include "BudgetPage.h"

#include "Dialogs.h"
#include "Icons.h"
#include "Theme.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// 状态胶囊的配色：正常跟随强调色，预警琥珀、超支红、未设限额灰。
QLabel *statusChip(BudgetStatus s)
{
    QColor fg = Theme::accentDark();
    switch (s) {
    case BudgetStatus::Warning: fg = QColor(0xB2, 0x6E, 0x14); break;
    case BudgetStatus::Over:    fg = QColor(0xB0, 0x3A, 0x3E); break;
    case BudgetStatus::Idle:    fg = Theme::TextDim; break;
    default: break;
    }
    return makeChip(budgetStatusLabel(s), fg, fg);
}

// 一张预算卡：名称 + 范围 + 状态胶囊 + 三个数字 + 进度条 + 预测 + 操作按钮。
// 只读 BudgetProgress，不做任何业务计算。
QWidget *budgetCard(const BudgetProgress &p, double threshold,
                    const std::function<void(int)> &onEdit,
                    const std::function<void(int)> &onRemove)
{
    auto *card = new Card;
    card->setPadding(20, 16, 20, 16);
    auto *v = card->body();
    v->setSpacing(8);

    auto *head = new QHBoxLayout;
    head->setSpacing(10);
    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(2);
    titleBox->addWidget(makeLabel(p.budget.name, 15, Theme::Text, QFont::DemiBold));
    const QString scope = p.budget.categoryId == 0
        ? QStringLiteral("全部支出")
        : QStringLiteral("分类 · ") + Store::instance()->categoryName(p.budget.categoryId);
    titleBox->addWidget(makeLabel(scope, 11, Theme::TextDim));
    head->addLayout(titleBox);
    head->addStretch(1);
    head->addWidget(statusChip(p.status), 0, Qt::AlignTop);
    auto *edit = makeIconButton(Icons::Kind::Edit, Theme::TextDim, 28, 15);
    edit->setToolTip(QStringLiteral("编辑预算"));
    auto *del = makeIconButton(Icons::Kind::Trash, Theme::TextDim, 28, 15);
    del->setToolTip(QStringLiteral("删除预算"));
    // 按值捕获回调：onEdit / onRemove 是调用方传进来的临时 std::function，
    // 按引用捕获会在函数返回后悬空，点击时崩溃。
    QObject::connect(edit, &QToolButton::clicked, card, [onEdit, id = p.budget.id] { onEdit(id); });
    QObject::connect(del, &QToolButton::clicked, card, [onRemove, id = p.budget.id] { onRemove(id); });
    head->addWidget(edit, 0, Qt::AlignTop);
    head->addWidget(del, 0, Qt::AlignTop);
    v->addLayout(head);

    // 三个数字：已花 / 限额 / 剩余（超支时剩余为负、标红）。
    auto *nums = new QHBoxLayout;
    nums->setSpacing(26);
    auto numBlock = [](const QString &cap, double base, const QColor &color) {
        auto *box = new QWidget;
        auto *bv = new QVBoxLayout(box);
        bv->setContentsMargins(0, 0, 0, 0);
        bv->setSpacing(3);
        bv->addWidget(makeLabel(cap, 11, Theme::TextDim));
        auto *amount = new AmountText;
        amount->setPixelSize(18);
        amount->setColor(color);
        amount->setAmount(base);
        bv->addWidget(amount);
        return box;
    };
    nums->addWidget(numBlock(QStringLiteral("已花"), p.spent, Theme::Text));
    nums->addWidget(numBlock(QStringLiteral("限额"), p.budget.limit, Theme::TextDim));
    // 剩余是好消息，用正文色；超支才标红（收入红是语义色，不借用）。
    const QColor remainColor = p.remaining < 0 ? QColor(0xB0, 0x3A, 0x3E) : Theme::Text;
    nums->addWidget(numBlock(p.remaining < 0 ? QStringLiteral("超支") : QStringLiteral("剩余"),
                             qAbs(p.remaining), remainColor));
    nums->addStretch(1);
    v->addLayout(nums);

    auto *bar = new BudgetBar;
    bar->setProgress(p.ratio, threshold, p.status);
    v->addWidget(bar);

    // 底行：使用率 + 时间进度 + 月末线性预测。
    QString foot = QStringLiteral("已用 %1%　·　本月已过 %2/%3 天")
                       .arg(QString::number(p.ratio * 100.0, 'f', 1))
                       .arg(p.daysElapsed)
                       .arg(p.daysTotal);
    if (p.status != BudgetStatus::Idle && p.daysElapsed > 0) {
        foot += QStringLiteral("　·　按当前节奏月末约 %1%2")
                    .arg(Theme::symbol(), Theme::money(p.projected));
        if (p.projected > p.budget.limit)
            foot += QStringLiteral("（预计超支）");
    }
    v->addWidget(makeLabel(foot, 11, Theme::TextDim));
    return card;
}

} // namespace

BudgetPage::BudgetPage(QWidget *parent) : QWidget(parent)
{
    month_ = QDate::currentDate().addDays(-QDate::currentDate().day() + 1);

    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加预算"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, &BudgetPage::addBudget);
    outer->addWidget(makePageHeader(QStringLiteral("预算管理"),
                                    QStringLiteral("给支出设限额，实时跟踪执行进度与超支预警"), add));

    // 工具卡：月份切换 + 预警阈值 + 汇总一行。
    auto *toolCard = new Card;
    toolCard->setPadding(16, 12, 16, 12);
    auto *toolRow = new QHBoxLayout;
    toolRow->setSpacing(10);

    auto *prev = makeIconButton(Icons::Kind::ChevronRight, Theme::TextDim, 28, 15);
    // ChevronRight 只有向右的形状：用变换镜像出向左箭头，避免新增图标。
    prev->setIcon(QIcon(Icons::pixmap(Icons::Kind::ChevronRight, Theme::TextDim, 30)
                            .transformed(QTransform().scale(-1, 1))));
    prev->setToolTip(QStringLiteral("上一月"));
    auto *next = makeIconButton(Icons::Kind::ChevronRight, Theme::TextDim, 28, 15);
    next->setToolTip(QStringLiteral("下一月"));
    connect(prev, &QToolButton::clicked, this, [this] { shiftMonth(-1); });
    connect(next, &QToolButton::clicked, this, [this] { shiftMonth(+1); });
    monthLabel_ = makeLabel(QString(), 15, Theme::Text, QFont::DemiBold);
    monthLabel_->setMinimumWidth(110);
    monthLabel_->setAlignment(Qt::AlignCenter);
    toolRow->addWidget(prev);
    toolRow->addWidget(monthLabel_);
    toolRow->addWidget(next);

    toolRow->addSpacing(18);
    toolRow->addWidget(makeLabel(QStringLiteral("预警阈值"), 12, Theme::TextDim));
    threshold_ = new QComboBox;
    threshold_->addItem(QStringLiteral("70%"), 0.70);
    threshold_->addItem(QStringLiteral("80%"), 0.80);
    threshold_->addItem(QStringLiteral("90%"), 0.90);
    threshold_->setCurrentIndex(1);
    threshold_->setMinimumHeight(32);
    connect(threshold_, &QComboBox::currentIndexChanged, this, &BudgetPage::applyThreshold);
    toolRow->addWidget(threshold_);

    toolRow->addStretch(1);
    summaryLabel_ = makeLabel(QString(), 12, Theme::TextDim);
    toolRow->addWidget(summaryLabel_);
    toolCard->body()->addLayout(toolRow);
    outer->addWidget(toolCard);

    // 预算卡片区。
    auto *cardsWrap = new QWidget;
    cardsBox_ = new QVBoxLayout(cardsWrap);
    cardsBox_->setContentsMargins(0, 0, 0, 0);
    cardsBox_->setSpacing(14);
    outer->addWidget(cardsWrap);

    emptyHint_ = makeLabel(QStringLiteral("还没有预算。点右上角「添加预算」，"
                                          "给总支出或某个分类设一个月度限额。"),
                           13, Theme::TextDim);
    outer->addWidget(emptyHint_);
    outer->addStretch(1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &BudgetPage::refresh);
}

void BudgetPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void BudgetPage::shiftMonth(int delta)
{
    month_ = month_.addMonths(delta);
    refresh();
}

void BudgetPage::applyThreshold(int index)
{
    const double t = threshold_->itemData(index).toDouble();
    Store::instance()->budgets().setWarnThreshold(t);
    Store::instance()->budgets().save();
    refresh();
}

void BudgetPage::addBudget()
{
    if (Dialogs::budget(this))
        refresh();
}

void BudgetPage::editBudget(int id)
{
    const Budget *b = Store::instance()->budgets().find(id);
    if (!b)
        return;
    const Budget copy = *b;   // refresh 可能重建容器，先拷贝再进对话框
    if (Dialogs::budget(this, &copy))
        refresh();
}

void BudgetPage::removeBudget(int id)
{
    const Budget *b = Store::instance()->budgets().find(id);
    if (!b)
        return;
    if (Dialogs::confirm(this, QStringLiteral("删除这条预算？"),
                         QStringLiteral("「%1」将被删除，历史交易不受影响。").arg(b->name)))
        Store::instance()->removeBudget(id);
}

void BudgetPage::refresh()
{
    // 阈值下拉与 Manager 内的值保持同步（首次进入时以 Manager 为准）。
    const double t = Store::instance()->budgets().warnThreshold();
    const int idx = threshold_->findData(t);
    if (idx >= 0 && idx != threshold_->currentIndex()) {
        const QSignalBlocker blocker(threshold_);
        threshold_->setCurrentIndex(idx);
    }
    monthLabel_->setText(QStringLiteral("%1年%2月").arg(month_.year()).arg(month_.month()));
    rebuildCards();
}

void BudgetPage::rebuildCards()
{
    clearLayout(cardsBox_);
    Store *s = Store::instance();
    const QVector<BudgetProgress> items = s->budgets().evaluateAll(month_);
    emptyHint_->setVisible(items.isEmpty());

    const BudgetManager::Summary sum = s->budgets().summarize(month_);
    if (sum.active > 0) {
        if (Theme::isPhone()) {
            // 手机横屏一行放不下长句：去掉全角空格与「条」，汇总行收紧省出约 60dp。
            summaryLabel_->setText(QStringLiteral("启用%1·限额%2%3·已花%4%5·预警%6·超支%7")
                                       .arg(sum.active)
                                       .arg(Theme::symbol(), Theme::money(sum.totalLimit))
                                       .arg(Theme::symbol(), Theme::money(sum.totalSpent))
                                       .arg(sum.warning)
                                       .arg(sum.over));
        } else {
            summaryLabel_->setText(QStringLiteral("%1 条启用　·　限额 %2%3　·　已花 %4%5　·　"
                                                  "预警 %6　·　超支 %7")
                                       .arg(sum.active)
                                       .arg(Theme::symbol(), Theme::money(sum.totalLimit))
                                       .arg(Theme::symbol(), Theme::money(sum.totalSpent))
                                       .arg(sum.warning)
                                       .arg(sum.over));
        }
    } else {
        summaryLabel_->setText(QStringLiteral("暂无启用中的预算"));
    }

    const double threshold = s->budgets().warnThreshold();
    for (const BudgetProgress &p : items) {
        cardsBox_->addWidget(budgetCard(p, threshold,
                                        [this](int id) { editBudget(id); },
                                        [this](int id) { removeBudget(id); }));
    }
}
