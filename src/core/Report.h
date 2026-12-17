#pragma once

#include "Model.h"

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

// ---------------------------------------------------------------------------
// 年度报告（v3.0 新增业务层）
//
// 设计说明：
//   * YearReport 是某一年的财务体检快照（纯数据）：收支合计、储蓄率、
//     同比、日均支出、无支出天数、最大单笔、最好 / 最差月份、12 个月趋势、
//     支出分类 Top N 与自动生成的洞察句子；
//   * ReportService 是业务规则类：负责把 Store 里的流水聚合为 YearReport。
//     它不依赖任何 UI，可以脱离界面做单元测试。
//   * 口径约定：只统计支出 / 收入，转账不计入收支；今年按已过去的天数计算
//     日均与无支出天数，过去年份按整年，未来年份为 0。
// ---------------------------------------------------------------------------

struct CategoryShare {
    int categoryId = 0;
    QString name;
    double amount = 0.0;
    double share = 0.0;   // 占全年支出比例（0 ~ 1）
};

struct YearReport {
    int year = 0;
    double income = 0.0;            // 全年收入（USD 基准）
    double expense = 0.0;           // 全年支出（USD 基准）
    double net = 0.0;               // 净结余 = 收入 - 支出
    double savingsRate = 0.0;       // 储蓄率 = 净结余 / 收入（无收入时为 0）
    double prevIncome = 0.0;        // 去年收入
    double prevExpense = 0.0;       // 去年支出
    double incomeYoY = 0.0;         // 收入同比变化率（去年为 0 时记 0）
    double expenseYoY = 0.0;        // 支出同比变化率
    int txCount = 0;                // 全年交易笔数（含转账）
    int expenseCount = 0;           // 支出笔数
    int incomeCount = 0;            // 收入笔数
    int daysElapsed = 0;            // 已统计的天数（今年到 today，过去年份为整年）
    double avgDailyExpense = 0.0;   // 日均支出
    int noSpendDays = 0;            // 没有支出记录的天数
    double biggestExpense = 0.0;    // 最大单笔支出
    QString biggestExpenseNote;
    QDate biggestExpenseDate;
    double biggestIncome = 0.0;     // 最大单笔收入
    QString biggestIncomeNote;
    QDate biggestIncomeDate;
    int bestMonth = 0;              // 净结余最高的月份（1-12，0 表示无数据）
    double bestMonthNet = 0.0;
    int worstMonth = 0;             // 净结余最低的月份
    double worstMonthNet = 0.0;
    QVector<MonthStat> months;      // 12 个月收支
    QVector<CategoryShare> topCategories;   // 支出分类 Top N
    QStringList insights;           // 自动生成的洞察句子
};

class ReportService
{
public:
    // 聚合某一年的财务快照。today 用于确定「今年已过去多少天」。
    static YearReport build(const Store &store, int year,
                            const QDate &today = QDate::currentDate());

    // 某一年的 12 个月收支（转账不计入）。
    static QVector<MonthStat> monthly(const Store &store, int year);

    // 某时间范围内支出分类占比，按金额降序，limit <= 0 表示不限制条数。
    static QVector<CategoryShare> categoryShares(const Store &store, const DateRange &range,
                                                 int limit = 5);

    // 某时间范围内没有支出记录的天数（只算 Expense，转账不算支出）。
    static int noSpendDays(const Store &store, const DateRange &range);

    // 根据快照生成中文洞察句子（储蓄率、同比、最大分类、无支出天数、最大单笔、最好/最差月份）。
    static QStringList buildInsights(const YearReport &r);
};
