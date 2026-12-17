#include "MainWindow.h"

#include "BudgetPage.h"
#include "DashboardPage.h"
#include "GoalsPage.h"
#include "Icons.h"
#include "Pages.h"
#include "ReportPage.h"
#include "Theme.h"
#include "Widgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScreen>
#include <QScroller>
#include <QStackedWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("LedgerDesk · 个人记账"));
    setWindowIcon(Icons::icon(Icons::Kind::Wallet, Theme::accent(), 64));
    const bool phone = Theme::isPhone();
    if (phone) {
        // 手机横屏：窗口尺寸由系统决定，不套桌面端 940x600 的最低尺寸。
        setMinimumSize(0, 0);
    } else {
        const QRect avail = screen() ? screen()->availableGeometry() : QRect(0, 0, 1440, 900);
        resize(qMin(1440, avail.width()), qMin(920, avail.height()));
        setMinimumSize(940, 600);
    }

    auto *root = new QWidget;
    root->setObjectName(QStringLiteral("Root"));
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ---- sidebar ---------------------------------------------------------
    sidebar_ = new QWidget;
    sidebar_->setObjectName(QStringLiteral("Sidebar"));
    // 手机横屏宽度有限（约 900dp），侧栏收窄到 140dp 把空间让给内容区。
    const int sideW = phone ? 140 : 220;
    sidebar_->setFixedWidth(sideW);
    auto *side = new QVBoxLayout(sidebar_);
    side->setContentsMargins(phone ? 10 : 14, phone ? 12 : 18, phone ? 10 : 14, phone ? 12 : 16);
    side->setSpacing(2);

    auto *brand = new QHBoxLayout;
    brand->setContentsMargins(8, 0, 8, 10);
    brand->setSpacing(10);
    brandBadge_ = new IconBadge(Icons::Kind::Wallet, Theme::accent(), Qt::white, phone ? 30 : 36, 11);
    brand->addWidget(brandBadge_);
    auto *brandText = new QVBoxLayout;
    brandText->setSpacing(2);
    // 手机上侧栏窄，品牌名缩小到 11px 并省掉副标题，避免被截成「LedgerD…」。
    brandText->addWidget(makeLabel(QStringLiteral("LedgerDesk"), phone ? 11 : 16, Theme::Text, QFont::Bold));
    if (!phone)
        brandText->addWidget(makeLabel(QStringLiteral("个人记账台"), 11, Theme::TextDim));
    brand->addLayout(brandText);
    brand->addStretch();
    side->addLayout(brand);

    auto *dashboard = new DashboardPage;
    auto *transactions = new TransactionsPage;
    transactions_ = transactions;
    auto *statistics = new StatisticsPage;
    auto *budgets = new BudgetPage;
    auto *goals = new GoalsPage;
    auto *report = new ReportPage;
    auto *accounts = new AccountsPage;
    auto *categories = new CategoriesPage;
    auto *tags = new TagsPage;
    auto *templates = new TemplatesPage;
    auto *scheduled = new ScheduledPage;
    auto *rates = new RatesPage;
    auto *settings = new SettingsPage;
    auto *about = new AboutPage;

    stack_ = new QStackedWidget;
    for (QWidget *p : QList<QWidget *>{dashboard, transactions, statistics, budgets, goals,
                                       report, accounts, categories, tags, templates,
                                       scheduled, settings, rates, about})
        stack_->addWidget(p);

    struct Entry {
        const char *section;
        Icons::Kind kind;
        const char *title;
    };
    const QVector<Entry> entries = {
        {"交易数据", Icons::Kind::Home, "概览"},
        {nullptr, Icons::Kind::List, "交易详情"},
        {nullptr, Icons::Kind::Pie, "统计分析"},
        {nullptr, Icons::Kind::BarChart, "预算管理"},
        {nullptr, Icons::Kind::Coins, "储蓄目标"},
        {nullptr, Icons::Kind::CalendarYear, "年度报告"},
        {"基础数据", Icons::Kind::Wallet, "账户"},
        {nullptr, Icons::Kind::Grid, "交易分类"},
        {nullptr, Icons::Kind::Tag, "交易标签"},
        {nullptr, Icons::Kind::Layers, "交易模板"},
        {nullptr, Icons::Kind::Clock, "定时交易"},
        {"选项", Icons::Kind::Settings, "设置"},
        {nullptr, Icons::Kind::Exchange, "汇率数据"},
        {nullptr, Icons::Kind::Info, "关于"},
    };

    for (int i = 0; i < entries.size(); ++i) {
        const Entry &e = entries[i];
        if (e.section) {
            if (i > 0)
                side->addSpacing(6);
            side->addWidget(new SectionTitle(QString::fromUtf8(e.section)));
        }
        auto *button = new SidebarButton(e.kind, QString::fromUtf8(e.title));
        nav_ << button;
        side->addWidget(button);
        connect(button, &SidebarButton::clicked, this, [this, i] {
            // 手动点「交易详情」时清掉从概览带过来的时间范围，回到默认视图。
            if (i == 1 && transactions_)
                transactions_->clearRange();
            switchTo(i);
        });
    }

    side->addStretch();
    auto *footer = makeLabel(QStringLiteral("本地数据 · 版本 3.0.0"), 11, Theme::TextFaint);
    footer->setContentsMargins(10, 0, 0, 0);
    side->addWidget(footer);

    if (phone) {
        // 手机屏幕高度只有 400dp 上下，14 个导航按钮放不下：侧栏装进滚动区，
        // 按钮保持 46dp 的触摸高度，上下滑动查看。
        auto *sideScroll = new QScrollArea;
        sideScroll->setObjectName(QStringLiteral("SideScroll"));
        sideScroll->setWidget(sidebar_);
        sideScroll->setWidgetResizable(true);
        sideScroll->setFrameShape(QFrame::NoFrame);
        sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sideScroll->setFixedWidth(sideW);
        sideScroll->viewport()->setAutoFillBackground(false);
#ifdef Q_OS_ANDROID
        QScroller::grabGesture(sideScroll->viewport(), QScroller::TouchGesture);
#endif
        layout->addWidget(sideScroll);
    } else {
        layout->addWidget(sidebar_);
    }
    layout->addWidget(stack_, 1);
    setCentralWidget(root);

    // 记下侧栏里除导航按钮之外的固定占用（品牌 + 三个分段标题 + 页脚 + 各层间距），
    // resizeEvent 里据此给 12 个导航按钮分配剩余高度。
    navFixed_ = side->sizeHint().height() - nav_.size() * 46;

    connect(dashboard, &DashboardPage::addTransactionRequested, this,
            [this, transactions] {
                switchTo(1);
                transactions->addEntry();
            });
    connect(dashboard, &DashboardPage::viewTransactionsRequested, this,
            [this, transactions] {
                transactions->clearRange();
                switchTo(1);
            });
    // 概览页四张周期卡右上角的「⋮」：切到交易详情并按该周期筛选。
    connect(dashboard, &DashboardPage::periodTransactionsRequested, this,
            &MainWindow::showPeriod);

    // 背景色调变了（Store 里存着它），窗口图标、品牌图标与侧栏配色一起跟着变。
    connect(Store::instance(), &Store::changed, this, [this] {
        if (tintKey_ == Theme::bgColor().name())
            return;
        applyTint();
    });
    tintKey_ = Theme::bgColor().name();

    switchTo(0);
}

void MainWindow::applyTint()
{
    tintKey_ = Theme::bgColor().name();
    setWindowIcon(Icons::icon(Icons::Kind::Wallet, Theme::accent(), 64));
    if (brandBadge_)
        brandBadge_->setColors(Theme::accent(), Qt::white);
    for (SidebarButton *b : nav_)
        b->update();
    if (sidebar_)
        sidebar_->update();
    update();
}

void MainWindow::showPeriod(int period)
{
    const QDate today = QDate::currentDate();
    QString label;
    DateRange range;
    switch (period) {
    case 0:
        label = QStringLiteral("今天");
        range = Store::dayRange(today);
        break;
    case 1:
        label = QStringLiteral("本周");
        range = Store::weekRange(today);
        break;
    case 2:
        label = QStringLiteral("本月");
        range = Store::monthRange(today);
        break;
    default:
        label = QStringLiteral("今年");
        range = Store::yearRange(today.year());
        break;
    }
    switchTo(1);
    if (transactions_)
        transactions_->showRange(label, range);
}

void MainWindow::switchTo(int index)
{
    if (index < 0 || index >= stack_->count())
        return;
    for (int i = 0; i < nav_.size(); ++i)
        nav_[i]->setActive(i == index);
    stack_->setCurrentIndex(index);
}

int MainWindow::pageCount() const
{
    return stack_->count();
}

void MainWindow::showPage(int index)
{
    switchTo(index);
}

void MainWindow::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    if (!sidebar_ || nav_.isEmpty())
        return;
    if (Theme::isPhone())
        return;   // 手机端侧栏在滚动区里，按钮保持 46dp，不做压缩
    // 侧栏里品牌、分段标题、页脚都是固定高度，剩下的分给 12 个导航按钮，
    // 这样在 1080p 以下的屏幕上也能整栏放下、且不挤压品牌区。
    const int fixed = navFixed_ > 0 ? navFixed_ : 225;
    const int h = qBound(30, (height() - fixed) / nav_.size(), 46);
    for (SidebarButton *b : nav_)
        b->setFixedHeight(h);
}
