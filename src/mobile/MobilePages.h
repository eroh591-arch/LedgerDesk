#pragma once

// ---------------------------------------------------------------------------
// 手机端页面（v4.0）
//
// 与桌面端 src/pages/ 的关系：业务层完全复用（Store / BudgetManager /
// GoalManager / ReportService / DataExporter 一行没改），界面层重写。
// 桌面端是「侧栏 + 多列卡片 + 表格」的信息密度优先布局，手机端改成
// 「底部 5 个入口 + 单列卡片 + 大触摸行」的移动端惯例布局。
// ---------------------------------------------------------------------------

#include <QDate>
#include <QWidget>

#include "Model.h"
#include "MobileKit.h"

class QLabel;
class QListWidget;
class QStackedWidget;
class QVBoxLayout;

namespace Mobile {

// 概览：本月收支大卡 + 四个周期 + 最近交易。
class DashboardPage : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardPage(QWidget *parent = nullptr);

signals:
    void addRequested();
    void ledgerRequested();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QLabel *monthExpense_ = nullptr;
    QLabel *monthIncome_ = nullptr;
    QLabel *monthNet_ = nullptr;
    QLabel *periodValue_[4] = {nullptr, nullptr, nullptr, nullptr};
    QLabel *periodSub_[4] = {nullptr, nullptr, nullptr, nullptr};
    QListWidget *recent_ = nullptr;
    QLabel *empty_ = nullptr;
    QLabel *assetsLabel_ = nullptr;
};

// 明细：月份切换 + 收支汇总 + 按日分组的交易列表。
class LedgerPage : public QWidget
{
    Q_OBJECT
public:
    explicit LedgerPage(QWidget *parent = nullptr);
    void openEditor(const Transaction *edit = nullptr);

signals:
    void changed();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuildList();

    QDate month_;
    QLabel *monthLabel_ = nullptr;
    QLabel *incomeLabel_ = nullptr;
    QLabel *expenseLabel_ = nullptr;
    QListWidget *list_ = nullptr;
    QLabel *empty_ = nullptr;
    QVector<Transaction> rows_;
};

// 统计：环形图 + 分类排行 + 12 个月趋势。
class StatsPage : public QWidget
{
    Q_OBJECT
public:
    explicit StatsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QDate month_;
    QLabel *monthLabel_ = nullptr;
    QWidget *donut_ = nullptr;
    QLabel *totalLabel_ = nullptr;
    QVBoxLayout *ranking_ = nullptr;
    QWidget *trend_ = nullptr;
};

// 我的：预算 / 目标 / 报表 / 基础数据 / 设置 的入口列表。
class ProfilePage : public QWidget
{
    Q_OBJECT
public:
    explicit ProfilePage(QWidget *parent = nullptr);

signals:
    void openBudgets();
    void openGoals();
    void openReport();
    void openAccounts();
    void openCategories();
    void openTags();
    void openTemplates();
    void openScheduled();
    void openRates();
    void openSettings();
    void openAbout();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QLabel *summary_ = nullptr;
    QLabel *version_ = nullptr;
};

// 预算：月份切换 + 预算卡片（进度条 / 状态 / 预测）。
class BudgetPage : public QWidget
{
    Q_OBJECT
public:
    explicit BudgetPage(QWidget *parent = nullptr);
    void editBudget(const Budget *edit = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QDate month_;
    QLabel *monthLabel_ = nullptr;
    QLabel *summaryLabel_ = nullptr;
    QVBoxLayout *cards_ = nullptr;
    QWidget *scrollContent_ = nullptr;
};

// 储蓄目标：汇总 + 目标卡片（进度 / 存入 / 取出）。
class GoalsPage : public QWidget
{
    Q_OBJECT
public:
    explicit GoalsPage(QWidget *parent = nullptr);
    void editGoal(const SavingsGoal *edit = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QLabel *summaryLabel_ = nullptr;
    QLabel *capacityLabel_ = nullptr;
    QVBoxLayout *cards_ = nullptr;
    QWidget *scrollContent_ = nullptr;
};

// 年度报告：年度汇总 + 12 个月趋势 + 分类 Top5 + 洞察。
class ReportPage : public QWidget
{
    Q_OBJECT
public:
    explicit ReportPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    int year_;
    QLabel *yearLabel_ = nullptr;
    QVBoxLayout *content_ = nullptr;
    QWidget *scrollContent_ = nullptr;
};

// 基础数据的通用列表页（账户 / 分类 / 标签 / 模板 / 定时交易共用）。
class DataListPage : public QWidget
{
    Q_OBJECT
public:
    enum Kind { Accounts, Categories, Tags, Templates, ScheduledItems };

    explicit DataListPage(Kind kind, QWidget *parent = nullptr);
    void refresh();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void addItem();
    void editItem(int id);

    Kind kind_;
    QVBoxLayout *rows_ = nullptr;
    QWidget *scrollContent_ = nullptr;
    QLabel *hint_ = nullptr;
};

// 设置：主题色 + 数据管理。
class SettingsPage : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr);

signals:
    void changed();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QVBoxLayout *swatches_ = nullptr;
    QLabel *bgName_ = nullptr;
    QLabel *countLabel_ = nullptr;
};

// 关于。
class AboutPage : public QWidget
{
    Q_OBJECT
public:
    explicit AboutPage(QWidget *parent = nullptr);
};

// 汇率。
class RatesPage : public QWidget
{
    Q_OBJECT
public:
    explicit RatesPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QVBoxLayout *rows_ = nullptr;
    QWidget *scrollContent_ = nullptr;
};

} // namespace Mobile
