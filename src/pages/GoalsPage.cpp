#include "GoalsPage.h"

#include "Dialogs.h"
#include "Icons.h"
#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// 状态胶囊的配色：进行中跟随强调色，需加把劲琥珀、逾期红、达成绿、停用灰。
QLabel *goalChip(GoalStatus s)
{
    QColor fg = Theme::accentDark();
    switch (s) {
    case GoalStatus::Behind:  fg = QColor(0xB2, 0x6E, 0x14); break;
    case GoalStatus::Overdue: fg = QColor(0xB0, 0x3A, 0x3E); break;
    case GoalStatus::Done:    fg = QColor(0x2F, 0x8F, 0x6F); break;
    case GoalStatus::Paused:  fg = Theme::TextDim; break;
    default: break;
    }
    return makeChip(goalStatusLabel(s), fg, fg);
}

// 一张目标卡：名称 + 状态 + 三个数字 + 进度条 + 节奏说明 + 存入 / 取出按钮。
// 只读 GoalProgress，不做任何业务计算。
QWidget *goalCard(const GoalProgress &p,
                  const std::function<void(int)> &onEdit,
                  const std::function<void(int)> &onRemove,
                  const std::function<void(int)> &onContribute,
                  const std::function<void(int)> &onWithdraw)
{
    auto *card = new Card;
    card->setPadding(20, 16, 20, 16);
    auto *v = card->body();
    v->setSpacing(8);

    // 头部：名称 + 截止日期 + 状态胶囊 + 编辑 / 删除。
    auto *head = new QHBoxLayout;
    head->setSpacing(10);
    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(2);
    titleBox->addWidget(makeLabel(p.goal.name, 15, Theme::Text, QFont::DemiBold));
    QString sub = QStringLiteral("截止 %1").arg(p.goal.deadline.toString(QStringLiteral("yyyy-MM-dd")));
    if (p.daysLeft > 0)
        sub += QStringLiteral("　·　还剩 %1 天").arg(p.daysLeft);
    else if (p.daysLeft < 0)
        sub += QStringLiteral("　·　已逾期 %1 天").arg(-p.daysLeft);
    else
        sub += QStringLiteral("　·　今天到期");
    if (!p.goal.note.isEmpty())
        sub += QStringLiteral("　·　") + p.goal.note;
    titleBox->addWidget(makeLabel(sub, 11, Theme::TextDim));
    head->addLayout(titleBox);
    head->addStretch(1);
    head->addWidget(goalChip(p.status), 0, Qt::AlignTop);
    auto *edit = makeIconButton(Icons::Kind::Edit, Theme::TextDim, 28, 15);
    edit->setToolTip(QStringLiteral("编辑目标"));
    auto *del = makeIconButton(Icons::Kind::Trash, Theme::TextDim, 28, 15);
    del->setToolTip(QStringLiteral("删除目标"));
    // 按值捕获回调：onEdit / onRemove 是调用方传进来的临时 std::function，
    // 按引用捕获会在函数返回后悬空，点击时崩溃。
    QObject::connect(edit, &QToolButton::clicked, card, [onEdit, id = p.goal.id] { onEdit(id); });
    QObject::connect(del, &QToolButton::clicked, card, [onRemove, id = p.goal.id] { onRemove(id); });
    head->addWidget(edit, 0, Qt::AlignTop);
    head->addWidget(del, 0, Qt::AlignTop);
    v->addLayout(head);

    // 三个数字：已存 / 目标 / 还差。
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
    const QColor savedColor = p.status == GoalStatus::Done ? QColor(0x2F, 0x8F, 0x6F) : Theme::Text;
    nums->addWidget(numBlock(QStringLiteral("已存"), p.saved, savedColor));
    nums->addWidget(numBlock(QStringLiteral("目标"), p.goal.target, Theme::TextDim));
    nums->addWidget(numBlock(QStringLiteral("还差"), p.remaining, Theme::Text));
    nums->addStretch(1);
    v->addLayout(nums);

    auto *bar = new GoalBar;
    bar->setProgress(p.ratio, p.status);
    v->addWidget(bar);

    // 节奏说明：按状态给出不同的句子。
    QString foot = QStringLiteral("进度 %1%").arg(QString::number(p.ratio * 100.0, 'f', 1));
    if (p.status == GoalStatus::Done) {
        foot += QStringLiteral("　·　已达成目标");
    } else if (p.status == GoalStatus::Paused) {
        foot += QStringLiteral("　·　已停用，不参与预警与汇总");
    } else if (p.status == GoalStatus::Overdue) {
        foot += QStringLiteral("　·　已逾期，还差 %1%2 才能完成").arg(Theme::symbol(), Theme::money(p.remaining));
    } else {
        foot += QStringLiteral("　·　每月还需存入 %1%2").arg(Theme::symbol(), Theme::money(p.requiredMonthly));
    }
    if (p.canProject) {
        foot += QStringLiteral("　·　按当前节奏预计 %1 达成")
                    .arg(p.projectedDate.toString(QStringLiteral("yyyy-MM-dd")));
        if (p.goal.deadline.isValid() && p.projectedDate > p.goal.deadline)
            foot += QStringLiteral("（晚于截止日期）");
    } else if (p.status != GoalStatus::Done && p.status != GoalStatus::Paused) {
        foot += QStringLiteral("　·　暂无存入记录，无法预测达成时间");
    }
    v->addWidget(makeLabel(foot, 11, Theme::TextDim));

    // 操作行：存入 / 取出。
    auto *actions = new QHBoxLayout;
    actions->setSpacing(8);
    auto *deposit = makeOutlineButton(QStringLiteral("存入"), Icons::Kind::Plus);
    deposit->setEnabled(p.status != GoalStatus::Done && p.status != GoalStatus::Paused);
    deposit->setToolTip(QStringLiteral("往这个目标里存一笔钱"));
    auto *take = makeOutlineButton(QStringLiteral("取出"), Icons::Kind::ArrowDown);
    take->setEnabled(p.saved > 1e-9);
    take->setToolTip(QStringLiteral("从这个目标里取出一笔钱"));
    QObject::connect(deposit, &QPushButton::clicked, card, [onContribute, id = p.goal.id] { onContribute(id); });
    QObject::connect(take, &QPushButton::clicked, card, [onWithdraw, id = p.goal.id] { onWithdraw(id); });
    actions->addWidget(deposit);
    actions->addWidget(take);
    actions->addStretch(1);
    v->addLayout(actions);

    return card;
}

} // namespace

GoalsPage::GoalsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加目标"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, &GoalsPage::addGoal);
    outer->addWidget(makePageHeader(QStringLiteral("储蓄目标"),
                                    QStringLiteral("为每个目标定金额和期限，按节奏存入，进度一目了然"), add));

    // 汇总卡：三个总额 + 状态计数 + 参考月结余能力。
    auto *sumCard = new Card;
    sumCard->setPadding(20, 16, 20, 16);
    auto *sumRow = new QHBoxLayout;
    sumRow->setSpacing(26);
    auto statBlock = [](const QString &title, const QColor &color, AmountText **out) {
        auto *box = new QWidget;
        auto *bv = new QVBoxLayout(box);
        bv->setContentsMargins(0, 0, 0, 0);
        bv->setSpacing(3);
        bv->addWidget(makeLabel(title, 12, Theme::TextDim));
        auto *amount = new AmountText;
        amount->setPixelSize(22);
        amount->setColor(color);
        bv->addWidget(amount);
        *out = amount;
        return box;
    };
    sumRow->addWidget(statBlock(Theme::isPhone() ? QStringLiteral("目标总额")
                                                : QStringLiteral("目标总额（启用）"),
                               Theme::Text, &targetAmount_));
    sumRow->addWidget(statBlock(QStringLiteral("已存总额"), QColor(0x2F, 0x8F, 0x6F), &savedAmount_));
    sumRow->addWidget(statBlock(QStringLiteral("还差"), Theme::Text, &remainAmount_));
    auto *rightBox = new QVBoxLayout;
    rightBox->setSpacing(4);
    summaryLabel_ = makeLabel(QString(), 12, Theme::TextDim);
    summaryLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    capacityLabel_ = makeLabel(QString(), 12, Theme::TextDim);
    capacityLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    rightBox->addWidget(summaryLabel_);
    rightBox->addWidget(capacityLabel_);
    sumRow->addStretch(1);
    sumRow->addLayout(rightBox);
    sumCard->body()->addLayout(sumRow);
    outer->addWidget(sumCard);

    // 目标卡片区。
    auto *cardsWrap = new QWidget;
    cardsBox_ = new QVBoxLayout(cardsWrap);
    cardsBox_->setContentsMargins(0, 0, 0, 0);
    cardsBox_->setSpacing(14);
    outer->addWidget(cardsWrap);

    emptyHint_ = makeLabel(QStringLiteral("还没有储蓄目标。点右上角「添加目标」，"
                                          "为旅行、换电脑或应急储备金定一个计划。"),
                           13, Theme::TextDim);
    outer->addWidget(emptyHint_);
    outer->addStretch(1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &GoalsPage::refresh);
}

void GoalsPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void GoalsPage::addGoal()
{
    if (Dialogs::goal(this))
        refresh();
}

void GoalsPage::editGoal(int id)
{
    const SavingsGoal *g = Store::instance()->goals().find(id);
    if (!g)
        return;
    const SavingsGoal copy = *g;   // refresh 可能重建容器，先拷贝再进对话框
    if (Dialogs::goal(this, &copy))
        refresh();
}

void GoalsPage::removeGoal(int id)
{
    const SavingsGoal *g = Store::instance()->goals().find(id);
    if (!g)
        return;
    if (Dialogs::confirm(this, QStringLiteral("删除这个目标？"),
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
    // 默认填入「每月还需」金额，方便按计划一笔存入。
    const double suggested = qBound(0.0, Theme::toDisplay(p.requiredMonthly),
                                    Theme::toDisplay(p.remaining));
    const double amount = Dialogs::goalAmount(
        this, QStringLiteral("存入 · ") + g->name,
        QStringLiteral("还差 %1%2，本次存入会立即更新进度").arg(Theme::symbol(), Theme::money(p.remaining)),
        Theme::toDisplay(p.remaining), suggested);
    if (amount > 0.0)
        s->contributeGoal(id, amount);
}

void GoalsPage::withdraw(int id)
{
    Store *s = Store::instance();
    const SavingsGoal *g = s->goals().find(id);
    if (!g || g->saved <= 1e-9)
        return;
    const double amount = Dialogs::goalAmount(
        this, QStringLiteral("取出 · ") + g->name,
        QStringLiteral("已存 %1%2，本次取出会减少进度").arg(Theme::symbol(), Theme::money(g->saved)),
        Theme::toDisplay(g->saved), 0.0);
    if (amount > 0.0)
        s->withdrawGoal(id, amount);
}

void GoalsPage::refresh()
{
    rebuildCards();
}

void GoalsPage::rebuildCards()
{
    clearLayout(cardsBox_);
    Store *s = Store::instance();
    const QDate today = QDate::currentDate();
    // 参考月结余能力：最近 3 个完整自然月的平均净结余。<= 0 时只按进度 / 期限分级。
    const double capacity = s->averageMonthlyNet(3);

    const QVector<GoalProgress> items = s->goals().evaluateAll(today, capacity);
    emptyHint_->setVisible(items.isEmpty());

    const double totalTarget = s->goals().totalTarget();
    const double totalSaved = s->goals().totalSaved();
    targetAmount_->setAmount(totalTarget);
    savedAmount_->setAmount(totalSaved);
    remainAmount_->setAmount(qMax(0.0, totalTarget - totalSaved));

    const GoalManager::Summary sum = s->goals().summarize(today, capacity);
    if (sum.total > 0) {
        if (Theme::isPhone()) {
            // 手机横屏一行放不下长句：换紧凑版并省掉全角空格。
            summaryLabel_->setText(QStringLiteral("共%1个·进行中%2·需加把劲%3·已逾期%4·已达成%5")
                                       .arg(sum.total)
                                       .arg(sum.active)
                                       .arg(sum.behind)
                                       .arg(sum.overdue)
                                       .arg(sum.done));
        } else {
            summaryLabel_->setText(QStringLiteral("共 %1 个目标　·　进行中 %2　·　需加把劲 %3　·　"
                                                  "已逾期 %4　·　已达成 %5")
                                       .arg(sum.total)
                                       .arg(sum.active)
                                       .arg(sum.behind)
                                       .arg(sum.overdue)
                                       .arg(sum.done));
        }
    } else {
        summaryLabel_->setText(QStringLiteral("暂无目标"));
    }
    if (capacity > 1e-9) {
        capacityLabel_->setText(Theme::isPhone()
                                    ? QStringLiteral("月结余能力（近3月）：%1%2/月")
                                          .arg(Theme::symbol(), Theme::money(capacity))
                                    : QStringLiteral("参考月结余能力（近 3 月平均）：%1%2 / 月")
                                          .arg(Theme::symbol(), Theme::money(capacity)));
    } else {
        capacityLabel_->setText(QStringLiteral("近 3 月没有正结余，暂不按能力分级"));
    }

    for (const GoalProgress &p : items) {
        cardsBox_->addWidget(goalCard(p,
                                      [this](int id) { editGoal(id); },
                                      [this](int id) { removeGoal(id); },
                                      [this](int id) { contribute(id); },
                                      [this](int id) { withdraw(id); }));
    }
}
