#pragma once

#include "Budget.h"
#include "Goal.h"

#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QVector>

enum class TxType { Expense = 0, Income = 1, Transfer = 2 };

QString typeLabel(TxType t);      // 支出 / 收入 / 转账
QString chineseMonth(int month);  // 十一月

struct Account {
    int id = 0;
    QString name;
    QString type = QStringLiteral("储蓄卡");
    double balance = 0.0;
    QString color = QStringLiteral("#B6763C");
    bool isLiability() const { return type == QStringLiteral("信用卡") || type == QStringLiteral("贷款"); }
};

struct Category {
    int id = 0;
    QString name;
    TxType type = TxType::Expense;
    QString color = QStringLiteral("#C0803F");
};

struct Tag {
    int id = 0;
    QString name;
    QString color = QStringLiteral("#B6763C");
};

struct Transaction {
    int id = 0;
    TxType type = TxType::Expense;
    double amount = 0.0;
    int accountId = 0;
    int toAccountId = 0;
    int categoryId = 0;
    QList<int> tagIds;
    QDateTime time;
    QString note;
};

struct Template {
    int id = 0;
    QString name;
    TxType type = TxType::Expense;
    double amount = 0.0;
    int accountId = 0;
    int categoryId = 0;
    QString note;
};

struct Scheduled {
    int id = 0;
    QString name;
    TxType type = TxType::Expense;
    double amount = 0.0;
    int accountId = 0;
    int categoryId = 0;
    QString frequency = QStringLiteral("每月");
    QDate nextDate;
    bool enabled = true;
};

struct MonthStat {
    QDate month;
    QString label;
    double income = 0.0;
    double expense = 0.0;
};

struct CurrencyInfo {
    QString code;
    QString name;
    QString symbol;
    double rate = 1.0;
};

class Store : public QObject
{
    Q_OBJECT
public:
    explicit Store(QObject *parent = nullptr);
    static Store *instance();

    bool load();
    bool save() const;
    void seedDemo();
    QString dataPath() const;
    bool resetDemo();

    // ---- read access ----
    const QList<Account> &accounts() const { return accounts_; }
    const QList<Category> &categories() const { return categories_; }
    const QList<Tag> &tags() const { return tags_; }
    const QList<Transaction> &transactions() const { return transactions_; }
    const QList<Template> &templates() const { return templates_; }
    const QList<Scheduled> &scheduled() const { return scheduled_; }
    QList<Transaction> transactionsSorted() const;
    QList<Category> categoriesOf(TxType t) const;

    const Account *account(int id) const;
    const Category *category(int id) const;
    const Tag *tag(int id) const;
    QString accountName(int id) const;
    QString categoryName(int id) const;
    QString tagNames(const QList<int> &ids) const;

    // ---- mutations ----
    int addTransaction(Transaction t);
    bool updateTransaction(const Transaction &t);
    bool removeTransaction(int id);
    // 一键清空：删除全部交易记录，并把各账户余额归零（余额是交易的累计结果）。
    int clearTransactions();

    int addAccount(Account a);
    bool updateAccount(const Account &a);
    bool removeAccount(int id);
    int transactionCountForAccount(int id) const;

    int addCategory(Category c);
    bool updateCategory(const Category &c);
    bool removeCategory(int id);
    int transactionCountForCategory(int id) const;

    int addTag(Tag t);
    bool updateTag(const Tag &t);
    void removeTag(int id);

    int addTemplate(Template t);
    bool updateTemplate(const Template &t);
    void removeTemplate(int id);

    int addScheduled(Scheduled s);
    bool updateScheduled(const Scheduled &s);
    void removeScheduled(int id);
    bool runScheduled(int id);

    // ---- 预算管理（组合：账本持有预算管理器，预算独立持久化）----
    BudgetManager &budgets() { return budgetManager_; }
    const BudgetManager &budgets() const { return budgetManager_; }
    int addBudget(Budget b);
    bool updateBudget(const Budget &b);
    void removeBudget(int id);

    // ---- 储蓄目标（v3.0 组合：目标管理器独立持久化到 goals.json）----
    GoalManager &goals() { return goalManager_; }
    const GoalManager &goals() const { return goalManager_; }
    int addGoal(SavingsGoal g);
    bool updateGoal(const SavingsGoal &g);
    void removeGoal(int id);
    double contributeGoal(int id, double amount);
    double withdrawGoal(int id, double amount);

    // ---- aggregates ----
    double totalAssets() const;
    double totalLiabilities() const;
    double netWorth() const;
    double sum(TxType type, const DateRange &range) const;
    double sumForAccount(int accountId, TxType type, const DateRange &range) const;
    // 最近 months 个完整自然月的平均净结余（收入 - 支出），
    // 储蓄目标页用它作为「每月能存多少钱」的参考值。
    double averageMonthlyNet(int months = 3) const;
    QVector<MonthStat> lastMonths(int count) const;
    QVector<QPair<int, double>> expenseByCategory(const DateRange &range) const;
    double expenseForCategory(int categoryId, const DateRange &range) const;

    static DateRange dayRange(const QDate &d);
    static DateRange weekRange(const QDate &d);
    static DateRange monthRange(const QDate &d);
    static DateRange yearRange(int year);
    static DateRange monthRange(const QDate &d, int monthsBack);

    // ---- display currency ----
    QString displayCurrency() const { return displayCode_; }
    void setDisplayCurrency(const QString &code);
    QList<CurrencyInfo> currencies() const { return currencies_; }
    bool setRate(const QString &code, double rate);
    QString symbol() const;
    QString format(double base) const;
    QString formatWithSymbol(double base) const;

    // ---- 背景色调 ----
    void setBackgroundColor(const QColor &c);
    void resetBackgroundColor();
    QString backgroundHex() const;

    void notifyChanged();

signals:
    void changed();

private:
    void applyBalance(const Transaction &t, int sign);
    Account *mutableAccount(int id);
    void touchIds();
    static QString newIdPath();

    QList<Account> accounts_;
    QList<Category> categories_;
    QList<Tag> tags_;
    QList<Transaction> transactions_;
    QList<Template> templates_;
    QList<Scheduled> scheduled_;
    QList<CurrencyInfo> currencies_;
    BudgetManager budgetManager_;  // v2.0：预算业务由独立类承担，Store 只做编排
    GoalManager goalManager_;      // v3.0：储蓄目标业务由独立类承担
    int nextAccountId_ = 1;
    int nextCategoryId_ = 1;
    int nextTagId_ = 1;
    int nextTransactionId_ = 1;
    int nextTemplateId_ = 1;
    int nextScheduledId_ = 1;
    QString displayCode_ = QStringLiteral("CNY");
};
