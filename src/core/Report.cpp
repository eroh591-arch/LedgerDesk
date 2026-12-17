#include "Report.h"

#include "Theme.h"

#include <QDateTime>
#include <QSet>

QVector<MonthStat> ReportService::monthly(const Store &store, int year)
{
    QVector<MonthStat> out;
    for (int m = 1; m <= 12; ++m) {
        MonthStat st;
        st.month = QDate(year, m, 1);
        st.label = QStringLiteral("%1月").arg(m);
        const DateRange r = Store::monthRange(st.month);
        st.income = store.sum(TxType::Income, r);
        st.expense = store.sum(TxType::Expense, r);
        out.append(st);
    }
    return out;
}

QVector<CategoryShare> ReportService::categoryShares(const Store &store, const DateRange &range,
                                                     int limit)
{
    QVector<CategoryShare> out;
    const double total = store.sum(TxType::Expense, range);
    const auto ranked = store.expenseByCategory(range);   // 已按金额降序
    for (const auto &p : ranked) {
        if (limit > 0 && out.size() >= limit)
            break;
        CategoryShare s;
        s.categoryId = p.first;
        s.name = store.categoryName(p.first);
        s.amount = p.second;
        s.share = total > 0.0 ? p.second / total : 0.0;
        out.append(s);
    }
    return out;
}

int ReportService::noSpendDays(const Store &store, const DateRange &range)
{
    if (!range.first.isValid() || !range.second.isValid() || range.first > range.second)
        return 0;

    // 先收集「有支出」的日期，再逐日数没有支出的天数。
    QSet<QDate> spendDays;
    for (const auto &t : store.transactions()) {
        if (t.type != TxType::Expense)
            continue;
        if (t.time < range.first || t.time > range.second)
            continue;
        spendDays.insert(t.time.date());
    }
    int count = 0;
    const QDate last = range.second.date();
    for (QDate d = range.first.date(); d <= last; d = d.addDays(1)) {
        if (!spendDays.contains(d))
            ++count;
    }
    return count;
}

QStringList ReportService::buildInsights(const YearReport &r)
{
    QStringList out;
    const QString sym = Theme::symbol();

    // 1. 储蓄率
    if (r.income > 0.0) {
        const double rate = r.savingsRate * 100.0;
        QString tone;
        if (rate >= 30.0)
            tone = QStringLiteral("属于很健康的储蓄水平");
        else if (rate >= 10.0)
            tone = QStringLiteral("保持得不错");
        else if (rate > 0.0)
            tone = QStringLiteral("还有提升空间");
        else
            tone = QStringLiteral("支出已经超过收入");
        out << QStringLiteral("储蓄率 %1%，%2。").arg(QString::number(rate, 'f', 1), tone);
    } else if (r.expense > 0.0) {
        out << QStringLiteral("这一年还没有收入记录，先补上收入数据吧。");
    } else {
        out << QStringLiteral("这一年还没有收支记录。");
    }

    // 2. 支出同比
    if (r.prevExpense > 0.0 && r.expense > 0.0) {
        const double pct = r.expenseYoY * 100.0;
        if (pct > 0.5)
            out << QStringLiteral("支出较去年上升 %1%。").arg(QString::number(pct, 'f', 1));
        else if (pct < -0.5)
            out << QStringLiteral("支出较去年下降 %1%。").arg(QString::number(-pct, 'f', 1));
        else
            out << QStringLiteral("支出与去年基本持平。");
    }

    // 3. 最大支出分类
    if (!r.topCategories.isEmpty()) {
        const CategoryShare &top = r.topCategories.first();
        out << QStringLiteral("最大支出分类是「%1」，占全年支出的 %2%。")
                   .arg(top.name, QString::number(top.share * 100.0, 'f', 1));
    }

    // 4. 无支出天数
    if (r.daysElapsed > 0) {
        if (r.noSpendDays > 0)
            out << QStringLiteral("已统计的 %1 天里有 %2 天没有支出。")
                       .arg(r.daysElapsed)
                       .arg(r.noSpendDays);
        else
            out << QStringLiteral("已统计的每一天都有支出记录。");
    }

    // 5. 最大单笔支出
    if (r.biggestExpense > 0.0) {
        const QString note = r.biggestExpenseNote.isEmpty()
            ? QStringLiteral("未备注")
            : r.biggestExpenseNote;
        out << QStringLiteral("最大单笔支出 %1%2（%3 月 %4 日，%5）。")
                   .arg(sym, Theme::money(r.biggestExpense))
                   .arg(r.biggestExpenseDate.month())
                   .arg(r.biggestExpenseDate.day())
                   .arg(note);
    }

    // 6. 最好 / 最差月份
    if (r.bestMonth > 0) {
        out << QStringLiteral("净结余最高的月份是 %1 月（%2%3），最低的是 %4 月（%5%6）。")
                   .arg(r.bestMonth)
                   .arg(sym, Theme::money(r.bestMonthNet))
                   .arg(r.worstMonth)
                   .arg(sym, Theme::money(r.worstMonthNet));
    }
    return out;
}

YearReport ReportService::build(const Store &store, int year, const QDate &today)
{
    YearReport r;
    r.year = year;
    r.months = monthly(store, year);
    const DateRange range = Store::yearRange(year);

    for (const auto &m : r.months) {
        r.income += m.income;
        r.expense += m.expense;
    }
    r.net = r.income - r.expense;
    r.savingsRate = r.income > 0.0 ? r.net / r.income : 0.0;

    // 交易计数与最大单笔
    for (const auto &t : store.transactions()) {
        if (t.time < range.first || t.time > range.second)
            continue;
        ++r.txCount;
        if (t.type == TxType::Expense) {
            ++r.expenseCount;
            if (t.amount > r.biggestExpense) {
                r.biggestExpense = t.amount;
                r.biggestExpenseNote = t.note;
                r.biggestExpenseDate = t.time.date();
            }
        } else if (t.type == TxType::Income) {
            ++r.incomeCount;
            if (t.amount > r.biggestIncome) {
                r.biggestIncome = t.amount;
                r.biggestIncomeNote = t.note;
                r.biggestIncomeDate = t.time.date();
            }
        }
    }

    // 天数口径：过去年份按整年，今年按已过去的天数，未来年份为 0。
    QDate cutoff;
    if (year < today.year())
        cutoff = QDate(year, 12, 31);
    else if (year == today.year())
        cutoff = today;
    if (cutoff.isValid() && cutoff >= QDate(year, 1, 1)) {
        const QDate first(year, 1, 1);
        r.daysElapsed = first.daysTo(cutoff) + 1;
        r.avgDailyExpense = r.expense / r.daysElapsed;
        const DateRange statRange(QDateTime(first, QTime(0, 0, 0)),
                                  QDateTime(cutoff, QTime(23, 59, 59, 999)));
        r.noSpendDays = noSpendDays(store, statRange);
    }

    // 同比
    const DateRange prevRange = Store::yearRange(year - 1);
    r.prevIncome = store.sum(TxType::Income, prevRange);
    r.prevExpense = store.sum(TxType::Expense, prevRange);
    r.incomeYoY = r.prevIncome > 0.0 ? (r.income - r.prevIncome) / r.prevIncome : 0.0;
    r.expenseYoY = r.prevExpense > 0.0 ? (r.expense - r.prevExpense) / r.prevExpense : 0.0;

    // 最好 / 最差月份：只看有记录的月份
    bool any = false;
    for (const auto &m : r.months) {
        if (m.income <= 0.0 && m.expense <= 0.0)
            continue;
        const double net = m.income - m.expense;
        if (!any) {
            r.bestMonth = r.worstMonth = m.month.month();
            r.bestMonthNet = r.worstMonthNet = net;
            any = true;
        } else {
            if (net > r.bestMonthNet) {
                r.bestMonth = m.month.month();
                r.bestMonthNet = net;
            }
            if (net < r.worstMonthNet) {
                r.worstMonth = m.month.month();
                r.worstMonthNet = net;
            }
        }
    }

    r.topCategories = categoryShares(store, range, 5);
    r.insights = buildInsights(r);
    return r;
}
