#include "MobileShell.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "Icons.h"
#include "MobileKit.h"
#include "MobilePages.h"
#include "Theme.h"

namespace Mobile {

Shell::Shell(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("LedgerDesk"));
    setMinimumSize(0, 0);

    auto *root = new QWidget;
    root->setObjectName(QStringLiteral("MobileRoot"));
    root->setStyleSheet(QStringLiteral("QWidget#MobileRoot{background:%1;}")
                            .arg(Theme::bgColor().name()));
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    stack_ = new QStackedWidget;
    stack_->setStyleSheet(QStringLiteral("QStackedWidget{background:%1;}")
                              .arg(Theme::bgColor().name()));

    // ---- 5 个主页面 ----
    auto *dashboard = new DashboardPage;
    auto *ledger = new LedgerPage;
    ledger_ = ledger;
    auto *stats = new StatsPage;
    auto *profile = new ProfilePage;

    // 中间的「记一笔」不是页面，点它直接弹交易编辑框，弹完停在原页面。
    auto *placeholder = new QWidget;
    mainHost_ = new QWidget;
    auto *mainLayout = new QVBoxLayout(mainHost_);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    auto *pages = new QStackedWidget;
    pages->addWidget(dashboard);   // 0 概览
    pages->addWidget(ledger);      // 1 明细
    pages->addWidget(stats);       // 2 统计
    pages->addWidget(profile);     // 3 我的
    tabs_ = pages;
    mainLayout->addWidget(pages, 1);
    Q_UNUSED(placeholder);

    nav_ = new BottomNav;
    mainLayout->addWidget(nav_);

    stack_->addWidget(mainHost_);
    layout->addWidget(stack_, 1);
    setCentralWidget(root);

    connect(nav_, &BottomNav::activated, this, [this, ledger](int index) {
        if (index == 2) {
            // 中间按钮：记一笔，不切页。
            ledger->openEditor(nullptr);
            return;
        }
        activateTab(index);
    });
    nav_->setCurrent(0);
    pages->setCurrentIndex(0);

    // ---- 二级页面 ----
    auto *budgets = new BudgetPage;
    auto *goals = new GoalsPage;
    auto *report = new ReportPage;
    auto *accounts = new DataListPage(DataListPage::Accounts);
    auto *categories = new DataListPage(DataListPage::Categories);
    auto *tags = new DataListPage(DataListPage::Tags);
    auto *templates = new DataListPage(DataListPage::Templates);
    auto *scheduled = new DataListPage(DataListPage::ScheduledItems);
    auto *settings = new SettingsPage;
    auto *rates = new RatesPage;
    auto *about = new AboutPage;

    subPageTemplates_ = {budgets, goals, report, accounts, categories, tags,
                         templates, scheduled, settings, rates, about};

    connect(profile, &ProfilePage::openBudgets, this, [this, budgets] {
        pushSubPage(wrapSubPage(QStringLiteral("预算管理"), budgets));
    });
    connect(profile, &ProfilePage::openGoals, this, [this, goals] {
        pushSubPage(wrapSubPage(QStringLiteral("储蓄目标"), goals));
    });
    connect(profile, &ProfilePage::openReport, this, [this, report] {
        pushSubPage(wrapSubPage(QStringLiteral("年度报告"), report));
    });
    connect(profile, &ProfilePage::openAccounts, this, [this, accounts] {
        pushSubPage(wrapSubPage(QStringLiteral("账户"), accounts));
    });
    connect(profile, &ProfilePage::openCategories, this, [this, categories] {
        pushSubPage(wrapSubPage(QStringLiteral("交易分类"), categories));
    });
    connect(profile, &ProfilePage::openTags, this, [this, tags] {
        pushSubPage(wrapSubPage(QStringLiteral("交易标签"), tags));
    });
    connect(profile, &ProfilePage::openTemplates, this, [this, templates] {
        pushSubPage(wrapSubPage(QStringLiteral("交易模板"), templates));
    });
    connect(profile, &ProfilePage::openScheduled, this, [this, scheduled] {
        pushSubPage(wrapSubPage(QStringLiteral("定时交易"), scheduled));
    });
    connect(profile, &ProfilePage::openSettings, this, [this, settings] {
        pushSubPage(wrapSubPage(QStringLiteral("设置"), settings));
    });
    connect(profile, &ProfilePage::openRates, this, [this, rates] {
        pushSubPage(wrapSubPage(QStringLiteral("汇率与货币"), rates));
    });
    connect(profile, &ProfilePage::openAbout, this, [this, about] {
        pushSubPage(wrapSubPage(QStringLiteral("关于"), about));
    });

    // 概览页的「查看明细」：切到明细 tab。
    connect(dashboard, &DashboardPage::ledgerRequested, this, [this] { activateTab(1); });
    // 明细页改动后让概览 / 统计刷新（它们都接了 Store::changed，这里只是保险）。
    connect(ledger, &LedgerPage::changed, this, [] {});

    // 数据变了（改主题色 / 清空交易）：重刷整窗样式表。
    connect(Store::instance(), &Store::changed, this, [this] {
        if (qApp)
            qApp->setStyleSheet(Theme::styleSheet());
        auto *rootWidget = centralWidget();
        if (rootWidget)
            rootWidget->setStyleSheet(QStringLiteral("QWidget#MobileRoot{background:%1;}")
                                          .arg(Theme::bgColor().name()));
        if (stack_)
            stack_->setStyleSheet(QStringLiteral("QStackedWidget{background:%1;}")
                                      .arg(Theme::bgColor().name()));
        update();
    });
}

QWidget *Shell::wrapSubPage(const QString &title, QWidget *page, QWidget *action)
{
    // 每次进入都新建一个外壳（顶栏 + 内容），但内容控件 page 是复用的常驻实例：
    // 退出时只销毁外壳，把 page 取回来交给下一次进入复用。
    auto *host = new QWidget;
    auto *v = new QVBoxLayout(host);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto *bar = new TopBar(title, true);
    if (action)
        bar->setAction(action);
    connect(bar, &TopBar::backRequested, this, &Shell::popSubPage);
    v->addWidget(bar);
    page->setParent(host);
    v->addWidget(page, 1);
    host->setProperty("ldPage", QVariant::fromValue<QObject *>(page));
    return host;
}

void Shell::pushSubPage(QWidget *page)
{
    if (!page)
        return;
    subPages_ << page;
    stack_->addWidget(page);
    stack_->setCurrentWidget(page);
}

void Shell::popSubPage()
{
    if (subPages_.isEmpty())
        return;
    QWidget *page = subPages_.takeLast();
    stack_->setCurrentWidget(mainHost_);
    stack_->removeWidget(page);
    // 先把内容控件从外壳里摘出来（它是 subPageTemplates_ 里的常驻实例，
    // 下次进入还要复用），再销毁外壳本身。
    if (QObject *o = page->property("ldPage").value<QObject *>())
        if (auto *content = qobject_cast<QWidget *>(o))
            content->setParent(nullptr);
    page->deleteLater();
}

void Shell::showTab(int index)
{
    // 自检入口：直接按页面下标切（0 概览 / 1 明细 / 2 统计 / 3 我的），
    // 不经过底部导航的下标映射——那里 2 号位是「记一笔」按钮，没有对应页面。
    if (!tabs_ || index < 0 || index >= tabs_->count())
        return;
    tabs_->setCurrentIndex(index);
    if (nav_)
        nav_->setCurrent(index >= 2 ? index + 1 : index);
}

void Shell::activateTab(int index)
{
    if (!tabs_ || !nav_ || index < 0 || index > 4 || index == 2)
        return;
    // 底部 5 个入口里，中间那个（2）是「记一笔」按钮，不占页面；
    // 其余 4 个依次对应 0 / 1 / 2 / 3 号页面。
    const int target = index > 2 ? index - 1 : index;
    tabs_->setCurrentIndex(target);
    nav_->setCurrent(index);
}

void Shell::openQuickAdd()
{
    if (ledger_)
        ledger_->openEditor(nullptr);
}

void Shell::openSubPageForShot(int index)
{
    if (index < 0 || index >= subPageTemplates_.size())
        return;
    static const char *titles[] = {"预算管理", "储蓄目标", "年度报告", "账户",
                                   "交易分类", "交易标签", "交易模板", "定时交易",
                                   "设置", "汇率与货币", "关于"};
    QWidget *page = subPageTemplates_.at(index);
    pushSubPage(wrapSubPage(QString::fromUtf8(titles[index]), page));
}

void Shell::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Back) {
        if (!subPages_.isEmpty()) {
            popSubPage();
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
