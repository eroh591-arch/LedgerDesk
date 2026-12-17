#include "MobileShell.h"

#include <QApplication>
#include <QKeyEvent>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "MobileKit.h"
#include "MobilePages.h"
#include "Model.h"
#include "Theme.h"

namespace Mobile {

Shell::Shell(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("LedgerDesk"));
    setMinimumSize(0, 0);

    auto *root = new QWidget;
    root->setObjectName(QStringLiteral("MobileRoot"));
    applyCanvas(root);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    stack_ = new QStackedWidget;
    stack_->setObjectName(QStringLiteral("MobileStack"));
    applyCanvas(stack_);

    // ---- 4 个主页面 + 底部导航 ----
    mainHost_ = new QWidget;
    auto *mainLayout = new QVBoxLayout(mainHost_);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    tabs_ = new QStackedWidget;
    dashboard_ = new DashboardPage;
    ledger_ = new LedgerPage;
    stats_ = new StatsPage;
    profile_ = new ProfilePage;
    tabs_->addWidget(dashboard_);   // 0 首页
    tabs_->addWidget(ledger_);      // 1 账单
    tabs_->addWidget(stats_);       // 2 统计
    tabs_->addWidget(profile_);     // 3 我的
    mainLayout->addWidget(tabs_, 1);

    nav_ = new BottomNav;
    mainLayout->addWidget(nav_);
    stack_->addWidget(mainHost_);
    layout->addWidget(stack_, 1);
    setCentralWidget(root);

    // ---- 11 个二级页：一次建好，之后只在栈里切 ----
    subs_ = {
        new BudgetPage,
        new GoalsPage,
        new ReportPage,
        new AccountsPage,
        new CategoriesPage,
        new TagsPage,
        new TemplatesPage,
        new ScheduledPage,
        new SettingsPage,
        new RatesPage,
        new AboutPage,
    };
    for (SubPage *page : subs_) {
        connect(page, &SubPage::backRequested, this, &Shell::closeSub);
        stack_->addWidget(page);
    }

    // ---- 底部导航 ----
    connect(nav_, &BottomNav::activated, this, [this](int index) {
        if (index == 2) {
            // 中间圆钮是「记账」，不切页，直接弹编辑框。
            ledger_->openEditor(nullptr);
            return;
        }
        activateTab(index);
    });
    nav_->setCurrent(0);
    tabs_->setCurrentIndex(0);

    // ---- 首页 ----
    connect(dashboard_, &DashboardPage::ledgerRequested, this, [this] {
        ledger_->clearRange();
        activateTab(1);
    });
    connect(dashboard_, &DashboardPage::periodRequested, this, [this](int period) {
        const QDate today = QDate::currentDate();
        static const char *names[] = {"今天", "本周", "本月", "今年"};
        DateRange range;
        switch (period) {
        case 0: range = Store::dayRange(today); break;
        case 1: range = Store::weekRange(today); break;
        case 3: range = Store::yearRange(today.year()); break;
        default: range = Store::monthRange(today); break;
        }
        ledger_->showRange(QString::fromUtf8(names[period]), range);
        activateTab(1);
    });
    connect(dashboard_, &DashboardPage::templateRequested, this, &Shell::useTemplate);
    connect(dashboard_, &DashboardPage::editRequested, this, &Shell::editTransaction);
    connect(dashboard_, &DashboardPage::templatesRequested, this, [this] { openSub(SubTemplates); });

    // ---- 我的 ----
    connect(profile_, &ProfilePage::openSub, this, &Shell::openSub);

    // ---- 模板页的「用」 ----
    if (auto *tpl = qobject_cast<TemplatesPage *>(subs_.value(SubTemplates)))
        connect(tpl, &TemplatesPage::useRequested, this, &Shell::useTemplate);

    // ---- 数据变了（改主题色 / 换货币 / 清空交易）：重刷整窗样式与画布色 ----
    connect(Store::instance(), &Store::changed, this, [this] {
        if (qApp)
            qApp->setStyleSheet(phoneStyleSheet());
        refreshCanvas(this);
    });
}

void Shell::activateTab(int index)
{
    if (!tabs_ || !nav_ || index < 0 || index > 4 || index == 2)
        return;
    // 底部 5 个入口里，中间那个（2）是「记账」按钮，不占页面；
    // 其余 4 个依次对应 0 / 1 / 2 / 3 号页面。
    if (openSub_ >= 0)
        closeSub();
    const int target = index > 2 ? index - 1 : index;
    tabs_->setCurrentIndex(target);
    nav_->setCurrent(index);
}

void Shell::openSub(int index)
{
    if (index < 0 || index >= subs_.size())
        return;
    openSub_ = index;
    stack_->setCurrentWidget(subs_.at(index));
    subs_.at(index)->reload();
}

void Shell::closeSub()
{
    if (openSub_ < 0)
        return;
    openSub_ = -1;
    stack_->setCurrentWidget(mainHost_);
}

void Shell::editTransaction(int id)
{
    ledger_->openEditorById(id);
}

void Shell::useTemplate(int templateId)
{
    Store *s = Store::instance();
    for (const auto &t : s->templates()) {
        if (t.id != templateId)
            continue;
        ledger_->openEditorForTemplate(t);
        return;
    }
}

void Shell::showTab(int index)
{
    // 自检入口：直接按页面下标切（0 首页 / 1 账单 / 2 统计 / 3 我的），
    // 不经过底部导航的下标映射——那里 2 号位是「记账」按钮，没有对应页面。
    if (!tabs_ || index < 0 || index >= tabs_->count())
        return;
    if (openSub_ >= 0)
        closeSub();
    tabs_->setCurrentIndex(index);
    if (nav_)
        nav_->setCurrent(index >= 2 ? index + 1 : index);
}

void Shell::openQuickAdd()
{
    if (ledger_)
        ledger_->openEditor(nullptr);
}

void Shell::openSubPageForShot(int index)
{
    openSub(index);
}

void Shell::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Back) {
        if (openSub_ >= 0) {
            closeSub();
            e->accept();
            return;
        }
        // 已经在主页面：把窗口藏起来（相当于退到后台），别让系统结束进程——
        // 误按一次返回就丢掉整个界面状态是很差的移动端体验。
        hide();
        e->accept();
        return;
    }
    QMainWindow::keyPressEvent(e);
}

} // namespace Mobile
