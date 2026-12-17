#pragma once

// ---------------------------------------------------------------------------
// 手机端页面（v4.0）
//
// 与桌面端 src/pages/ 的关系：业务层完全复用（Store / BudgetManager /
// GoalManager / ReportService / DataExporter 一行没改），功能集与桌面端一一对应，
// 只是界面层按手机重新组织：
//   * 桌面端「侧栏 14 个入口」→ 底部 5 个入口（首页 / 账单 / 记账 / 统计 / 我的），
//     其余 11 个页面作为二级页从「我的」进入，顶栏返回；
//   * 桌面端「多列卡片 + 7 列表格」→ 单列卡片流 + 自绘列表行；
//   * 桌面端「鼠标右键菜单」→ 行内按钮或编辑框里的删除按钮。
// 视觉参考主流记账 App：暖米画布、白色大圆角卡片、强调色大数字、胶囊按钮。
// ---------------------------------------------------------------------------

#include <QDate>
#include <QDialog>
#include <QVector>
#include <QWidget>

#include "Export.h"
#include "Model.h"
#include "MobileKit.h"
#include "Widgets.h"

class QDateEdit;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QTimeEdit;
class QVBoxLayout;

namespace Mobile {

// ---------------------------------------------------------------------------
// 二级页基类
//
// 每个二级页自己带顶栏（返回 + 标题 + 右侧动作）和一个纵向滚动区，
// 外壳只负责把它切到前台——不新建也不销毁任何控件，
// 所以不存在「退出时销毁、再次进入时悬空」这类问题。
// ---------------------------------------------------------------------------
class SubPage : public QWidget
{
    Q_OBJECT
public:
    explicit SubPage(QWidget *parent = nullptr);

    // 顶栏右侧动作（「添加」/「导出」）；空串表示没有动作。
    void setAction(const QString &text, const std::function<void()> &fn);
    // 页面每次被切到前台时由外壳调用。
    virtual void reload() {}
    void setTitle(const QString &text);
    // 子类把内容加到这里（已经包在纵向滚动区里，画布色也已铺好）。
    QVBoxLayout *contentLayout() const { return contentLayout_; }

signals:
    void backRequested();

private:
    TopBar *bar_ = nullptr;
    QVBoxLayout *contentLayout_ = nullptr;
};

// ---------------------------------------------------------------------------
// 首页
// ---------------------------------------------------------------------------
class DashboardPage : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardPage(QWidget *parent = nullptr);

signals:
    void addRequested();
    void ledgerRequested();
    // 查看某个周期（0 今天 / 1 本周 / 2 本月 / 3 今年）的账单。
    void periodRequested(int period);
    // 用某个模板记一笔。
    void templateRequested(int templateId);
    // 编辑某笔记录。
    void editRequested(int transactionId);
    // 管理模板。
    void templatesRequested();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QLabel *monthLabel_ = nullptr;
    QLabel *monthExpense_ = nullptr;
    QLabel *monthIncome_ = nullptr;
    QLabel *monthNet_ = nullptr;
    QLabel *assetValue_[3] = {nullptr, nullptr, nullptr};
    QGridLayout *quickGrid_ = nullptr;
    // 四个周期卡：元素类型是 .cpp 匿名命名空间里的 Tile，这里只按基类存指针。
    QAbstractButton *periodTile_[4] = {nullptr, nullptr, nullptr, nullptr};
    QListWidget *recent_ = nullptr;
    QLabel *recentEmpty_ = nullptr;
    TrendChart *trend_ = nullptr;
};

// ---------------------------------------------------------------------------
// 账单（对应桌面端「交易详情」）
// ---------------------------------------------------------------------------
class LedgerPage : public QWidget
{
    Q_OBJECT
public:
    explicit LedgerPage(QWidget *parent = nullptr);
    void openEditor(const Transaction *edit = nullptr);
    void openEditorForTemplate(const Template &tpl);
    void openEditorById(int id);
    // 从首页的周期卡跳进来：按时间范围筛（范围优先于月份）。
    void showRange(const QString &label, const DateRange &range);
    void clearRange();

signals:
    void changed();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuildList();
    void updateFilterButtons();
    void pickType();
    void pickAccount();
    void pickCategory();
    void runExport(DataExporter &exporter);
    ExportFilter exportFilter() const;

    QDate month_;
    QLabel *monthLabel_ = nullptr;
    QLabel *incomeLabel_ = nullptr;
    QLabel *expenseLabel_ = nullptr;
    QLabel *netLabel_ = nullptr;
    QLabel *countLabel_ = nullptr;
    QLineEdit *search_ = nullptr;
    Pill *typeBtn_ = nullptr;
    Pill *accountBtn_ = nullptr;
    Pill *categoryBtn_ = nullptr;
    QWidget *rangeBox_ = nullptr;
    QLabel *rangeChip_ = nullptr;
    QListWidget *list_ = nullptr;
    QLabel *empty_ = nullptr;
    QVector<Transaction> rows_;
    int typeWanted_ = -1;
    int accountWanted_ = -1;
    int categoryWanted_ = -1;
    QString rangeLabel_;
    DateRange range_;
    bool hasRange_ = false;
};

// ---------------------------------------------------------------------------
// 统计（对应桌面端「统计分析」）
// ---------------------------------------------------------------------------
class StatsPage : public QWidget
{
    Q_OBJECT
public:
    explicit StatsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    Segmented *kind_ = nullptr;
    QLabel *totalLabel_ = nullptr;
    DonutChart *donut_ = nullptr;
    QVBoxLayout *ranking_ = nullptr;
    TrendChart *trend_ = nullptr;
};

// ---------------------------------------------------------------------------
// 我的
// ---------------------------------------------------------------------------
class ProfilePage : public QWidget
{
    Q_OBJECT
public:
    explicit ProfilePage(QWidget *parent = nullptr);

signals:
    // 打开第 index 个二级页（顺序同 SubPageOrder）。
    void openSub(int index);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QLabel *summary_ = nullptr;
};

// 二级页顺序：外壳按这个下标建栈，「我的」按这个下标发信号。
enum SubPageOrder {
    SubBudgets = 0,
    SubGoals,
    SubReport,
    SubAccounts,
    SubCategories,
    SubTags,
    SubTemplates,
    SubScheduled,
    SubSettings,
    SubRates,
    SubAbout,
    SubPageCount
};

// ---------------------------------------------------------------------------
// 预算管理
// ---------------------------------------------------------------------------
class BudgetPage : public SubPage
{
    Q_OBJECT
public:
    explicit BudgetPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();
    void editBudget(int id);
    void removeBudget(int id);

    QDate month_;
    QLabel *monthLabel_ = nullptr;
    QLabel *summaryLabel_ = nullptr;
    ChipGroup *threshold_ = nullptr;
    QVBoxLayout *cards_ = nullptr;
};

// ---------------------------------------------------------------------------
// 储蓄目标
// ---------------------------------------------------------------------------
class GoalsPage : public SubPage
{
    Q_OBJECT
public:
    explicit GoalsPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();
    void editGoal(int id);
    void removeGoal(int id);
    void contribute(int id);
    void withdraw(int id);

    QLabel *summaryLabel_ = nullptr;
    QLabel *capacityLabel_ = nullptr;
    QVBoxLayout *cards_ = nullptr;
};

// ---------------------------------------------------------------------------
// 年度报告
// ---------------------------------------------------------------------------
class ReportPage : public SubPage
{
    Q_OBJECT
public:
    explicit ReportPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();
    void exportHtml();

    int year_;
    QLabel *yearLabel_ = nullptr;
    QVBoxLayout *content_ = nullptr;
};

// ---------------------------------------------------------------------------
// 账户
// ---------------------------------------------------------------------------
class AccountsPage : public SubPage
{
    Q_OBJECT
public:
    explicit AccountsPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();

    QLabel *assetValue_[3] = {nullptr, nullptr, nullptr};
    QVBoxLayout *rows_ = nullptr;
};

// ---------------------------------------------------------------------------
// 交易分类
// ---------------------------------------------------------------------------
class CategoriesPage : public SubPage
{
    Q_OBJECT
public:
    explicit CategoriesPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();

    QVBoxLayout *rows_ = nullptr;
};

// ---------------------------------------------------------------------------
// 交易标签
// ---------------------------------------------------------------------------
class TagsPage : public SubPage
{
    Q_OBJECT
public:
    explicit TagsPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();

    QVBoxLayout *rows_ = nullptr;
};

// ---------------------------------------------------------------------------
// 交易模板
// ---------------------------------------------------------------------------
class TemplatesPage : public SubPage
{
    Q_OBJECT
public:
    explicit TemplatesPage(QWidget *parent = nullptr);
    void reload() override;

signals:
    // 用这个模板记一笔（外壳负责弹编辑框）。
    void useRequested(int templateId);

private:
    void refresh();

    QVBoxLayout *rows_ = nullptr;
};

// ---------------------------------------------------------------------------
// 定时交易
// ---------------------------------------------------------------------------
class ScheduledPage : public SubPage
{
    Q_OBJECT
public:
    explicit ScheduledPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();

    QVBoxLayout *rows_ = nullptr;
};

// ---------------------------------------------------------------------------
// 设置（主题与外观 + 数据管理）
// ---------------------------------------------------------------------------
class SettingsPage : public SubPage
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();

    QGridLayout *swatches_ = nullptr;
    QLabel *bgName_ = nullptr;
    QLabel *countLabel_ = nullptr;
    QLabel *pathLabel_ = nullptr;
};

// ---------------------------------------------------------------------------
// 汇率与货币
// ---------------------------------------------------------------------------
class RatesPage : public SubPage
{
    Q_OBJECT
public:
    explicit RatesPage(QWidget *parent = nullptr);
    void reload() override;

private:
    void refresh();

    ChipGroup *display_ = nullptr;
    QVBoxLayout *rows_ = nullptr;
};

// ---------------------------------------------------------------------------
// 关于
// ---------------------------------------------------------------------------
class AboutPage : public SubPage
{
    Q_OBJECT
public:
    explicit AboutPage(QWidget *parent = nullptr);
};

// ---------------------------------------------------------------------------
// 记账 / 编辑对话框（手机版）
//   大金额 + 数字键盘 + 分类胶囊 + 标签 + 固定底栏（取消 / 删除 / 保存）。
// ---------------------------------------------------------------------------
class TxnDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TxnDialog(QWidget *parent, const Transaction *edit, TxType preset);

private:
    void updateAmount();
    void updateSegments();
    void rebuildCategories();
    void rebuildAccounts();
    QString validate() const;
    void save();
    void removeCurrent();

    Transaction base_;
    bool isEdit_ = false;
    TxType type_ = TxType::Expense;
    double amount_ = 0.0;   // 显示货币
    int categoryId_ = 0;
    int accountId_ = 0;
    int toAccountId_ = 0;
    QVector<int> tagIds_;

    Segmented *typeSeg_ = nullptr;
    QLabel *amountValue_ = nullptr;
    QLabel *categoryTitle_ = nullptr;
    QVBoxLayout *categorySlot_ = nullptr;
    ChipGroup *categoryChips_ = nullptr;
    QLabel *accountTitle_ = nullptr;
    QVBoxLayout *accountSlot_ = nullptr;
    ChipGroup *accountChips_ = nullptr;
    QLabel *toAccountTitle_ = nullptr;
    QVBoxLayout *toAccountSlot_ = nullptr;
    ChipGroup *toAccountChips_ = nullptr;
    QLabel *tagTitle_ = nullptr;
    ChipGroup *tagChips_ = nullptr;
    QDateEdit *date_ = nullptr;
    QTimeEdit *time_ = nullptr;
    QLineEdit *note_ = nullptr;
    QLabel *error_ = nullptr;
    Pill *remove_ = nullptr;
};

} // namespace Mobile
