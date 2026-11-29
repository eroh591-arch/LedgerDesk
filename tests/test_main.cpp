// ---------------------------------------------------------------------------
// LedgerDesk 单元测试（v2.0）
//
// 不引第三方测试框架：一个 60 行的断言器 + 按业务域分组的用例函数。
// 测试直接链接主程序同一份 core 源码（见 CMakeLists 的 LEDGERDESK_CORE_SOURCES），
// 测的就是跑的。运行方式：构建目录里 ctest -C Release --output-on-failure，
// 或直接运行 ledger_tests.exe。
//
// 数据隔离：main 里把 OrganizationName 设成 LedgerDeskTests，
// QStandardPaths 会把数据写到独立的测试目录，不会碰真实账本。
// ---------------------------------------------------------------------------

#include "Budget.h"
#include "Export.h"
#include "Model.h"
#include "Theme.h"

#include <QCoreApplication>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <functional>

namespace {

int g_checks = 0;
int g_failures = 0;
QString g_group;
QTextStream out(stdout);

void group(const QString &name)
{
    g_group = name;
    out << "\n[" << name << "]\n";
    out.flush();
}

void check(bool cond, const QString &what)
{
    ++g_checks;
    if (!cond) {
        ++g_failures;
        out << "  FAIL  " << g_group << " / " << what << "\n";
    }
    out.flush();
}

void checkEq(double got, double want, const QString &what, double eps = 1e-6)
{
    check(std::abs(got - want) <= eps,
          QStringLiteral("%1（期望 %2，实际 %3）").arg(what).arg(want).arg(got));
}

void checkEq(int got, int want, const QString &what)
{
    check(got == want,
          QStringLiteral("%1（期望 %2，实际 %3）").arg(what).arg(want).arg(got));
}

// 造一笔交易：日期固定给 12:00，避免落在日界线上。
Transaction makeTx(TxType type, double amount, const QDate &date,
                   int accountId, int categoryId = 0, int toAccountId = 0,
                   const QString &note = QString())
{
    Transaction t;
    t.type = type;
    t.amount = amount;
    t.accountId = accountId;
    t.toAccountId = toAccountId;
    t.categoryId = categoryId;
    t.time = QDateTime(date, QTime(12, 0));
    t.note = note;
    return t;
}

// ---------------------------------------------------------------------------
// 1. Store：账户余额随交易联动（业务规则的核心不变量）
// ---------------------------------------------------------------------------
void testStoreBalance()
{
    group(QStringLiteral("Store · 余额联动"));
    Store *s = Store::instance();
    s->clearTransactions();
    s->seedDemo();
    s->clearTransactions();   // 从空账本 + 零余额开始，数字完全可控

    const int bank = s->accounts().at(0).id;
    const int wallet = s->accounts().at(1).id;
    const double bank0 = s->account(bank)->balance;
    const double wallet0 = s->account(wallet)->balance;

    const QDate today = QDate::currentDate();
    const int id1 = s->addTransaction(makeTx(TxType::Income, 1000.0, today, bank));
    checkEq(s->account(bank)->balance, bank0 + 1000.0, QStringLiteral("收入入账"));

    const int id2 = s->addTransaction(makeTx(TxType::Expense, 200.0, today, bank));
    checkEq(s->account(bank)->balance, bank0 + 800.0, QStringLiteral("支出扣账"));

    s->addTransaction(makeTx(TxType::Transfer, 300.0, today, bank, 0, wallet));
    checkEq(s->account(bank)->balance, bank0 + 500.0, QStringLiteral("转账出账"));
    checkEq(s->account(wallet)->balance, wallet0 + 300.0, QStringLiteral("转账入账"));

    // 修改：先回滚旧值再应用新值。
    Transaction t2;
    for (const auto &t : s->transactions())
        if (t.id == id2)
            t2 = t;
    t2.amount = 250.0;
    check(s->updateTransaction(t2), QStringLiteral("修改交易成功"));
    checkEq(s->account(bank)->balance, bank0 + 450.0, QStringLiteral("修改后余额 = 回滚旧值 + 应用新值"));

    check(s->removeTransaction(id1), QStringLiteral("删除交易成功"));
    checkEq(s->account(bank)->balance, bank0 - 550.0, QStringLiteral("删除后余额回滚"));

    // 清空：余额归零（v2.0 修正过的空账本分支也一并验证）。
    s->clearTransactions();
    checkEq(s->transactions().size(), 0, QStringLiteral("清空后 0 笔"));
    checkEq(s->account(bank)->balance, 0.0, QStringLiteral("清空后余额归零"));
    s->clearTransactions();
    checkEq(s->account(bank)->balance, 0.0, QStringLiteral("空账本再清空仍为零"));
}

// ---------------------------------------------------------------------------
// 2. Store：统计口径（转账不计入收支；周界从周日开始）
// ---------------------------------------------------------------------------
void testStoreAggregates()
{
    group(QStringLiteral("Store · 统计口径"));
    Store *s = Store::instance();
    s->clearTransactions();

    const int bank = s->accounts().at(0).id;
    const int wallet = s->accounts().at(1).id;
    // 固定日期：2026-11-15 是周日，2026-11-18 是周三。
    const QDate sun(2026, 11, 15);
    const QDate wed(2026, 11, 18);
    const QDate prevSat(2026, 11, 14);

    s->addTransaction(makeTx(TxType::Income, 5000.0, wed, bank, 10));
    s->addTransaction(makeTx(TxType::Expense, 700.0, wed, bank, 1));
    s->addTransaction(makeTx(TxType::Expense, 300.0, sun, wallet, 1));
    s->addTransaction(makeTx(TxType::Expense, 999.0, prevSat, bank, 1));   // 上一周
    s->addTransaction(makeTx(TxType::Transfer, 400.0, wed, bank, 0, wallet));

    const DateRange week = Store::weekRange(wed);
    check(week.first.date() == sun, QStringLiteral("周起点是周日"));
    checkEq(s->sum(TxType::Expense, week), 1000.0, QStringLiteral("本周支出（跨账户，不含上周）"));
    checkEq(s->sum(TxType::Income, week), 5000.0, QStringLiteral("本周收入"));
    checkEq(s->sum(TxType::Transfer, week), 400.0, QStringLiteral("转账单独统计"));

    const DateRange month = Store::monthRange(wed);
    checkEq(s->sum(TxType::Expense, month), 1999.0, QStringLiteral("本月支出（含上周六）"));
    checkEq(s->expenseForCategory(1, month), 1999.0, QStringLiteral("分类 1 的本月支出"));
    checkEq(s->expenseForCategory(2, month), 0.0, QStringLiteral("无支出分类为 0"));

    const auto byCat = s->expenseByCategory(month);
    check(!byCat.isEmpty() && byCat.first().first == 1, QStringLiteral("分类排行第一名是分类 1"));

    const DateRange day = Store::dayRange(wed);
    checkEq(s->sum(TxType::Expense, day), 700.0, QStringLiteral("单日支出"));
}

// ---------------------------------------------------------------------------
// 3. BudgetManager：校验 / 冲突 / 状态分级 / 预测 / 排序 / 序列化
// ---------------------------------------------------------------------------
void testBudgetRules()
{
    group(QStringLiteral("Budget · 业务规则"));
    Store *s = Store::instance();
    s->clearTransactions();
    // 预算测试不依赖真实分类表：把分类清成两个已知 id，避免示例数据漂移。
    for (const Category &c : s->categories())
        s->removeCategory(c.id);
    Category c1;
    c1.name = QStringLiteral("餐饮");
    c1.type = TxType::Expense;
    const int cat1 = s->addCategory(c1);
    Category c2 = c1;
    c2.name = QStringLiteral("购物");
    const int cat2 = s->addCategory(c2);

    BudgetManager &m = s->budgets();
    m.clear();

    // 固定测试月：2026 年 11 月（30 天），「今天」钉在 11 月 10 日。
    const QDate month(2026, 11, 1);
    const QDate today(2026, 11, 10);
    const int bank = s->accounts().at(0).id;

    // 支出节奏：11 月 1~10 日共 800（分类 cat1 花 600，分类 cat2 花 200），
    // 11 月 20 日再花 400（今天之后，不该计入当前月进度）。
    for (int d = 1; d <= 10; ++d)
        s->addTransaction(makeTx(TxType::Expense, 60.0, QDate(2026, 11, d), bank, cat1));
    for (int d = 1; d <= 10; ++d)
        s->addTransaction(makeTx(TxType::Expense, 20.0, QDate(2026, 11, d), bank, cat2));
    s->addTransaction(makeTx(TxType::Expense, 400.0, QDate(2026, 11, 20), bank, cat1));
    s->addTransaction(makeTx(TxType::Income, 9000.0, QDate(2026, 11, 5), bank, 0));

    // ---- 输入校验 ----
    Budget bad;
    bad.name = QStringLiteral("   ");
    bad.limit = 100;
    checkEq(m.add(bad), 0, QStringLiteral("空白名称被拒绝"));
    bad.name = QStringLiteral("负限额");
    bad.limit = -5;
    checkEq(m.add(bad), 0, QStringLiteral("负限额被拒绝"));

    // ---- 添加与冲突 ----
    Budget total;
    total.name = QStringLiteral("总预算");
    total.categoryId = 0;
    total.limit = 1000.0;
    const int idTotal = m.add(total);
    check(idTotal > 0, QStringLiteral("总预算添加成功"));
    check(m.conflicts(0), QStringLiteral("同范围冲突检测"));
    Budget dup = total;
    dup.name = QStringLiteral("重复总预算");
    checkEq(m.add(dup), 0, QStringLiteral("同范围第二条被拒绝"));

    Budget food;
    food.name = QStringLiteral("餐饮");
    food.categoryId = cat1;
    food.limit = 800.0;    // 已花 600 → 75%，阈值 80% 下是 Normal
    const int idFood = m.add(food);

    Budget shop;
    shop.name = QStringLiteral("购物");
    shop.categoryId = cat2;
    shop.limit = 200.0;    // 已花 200 → 100%，Over
    const int idShop = m.add(shop);

    // ---- 状态分级（阈值 0.8）----
    m.setWarnThreshold(0.8);
    const BudgetProgress pt = m.evaluate(*m.find(idTotal), month, today);
    checkEq(pt.spent, 800.0, QStringLiteral("总预算只算今天为止"));
    checkEq(pt.ratio, 0.8, QStringLiteral("使用率 80%"));
    check(pt.status == BudgetStatus::Warning, QStringLiteral("80% 进入预警"));
    checkEq(pt.daysElapsed, 10, QStringLiteral("已过 10 天"));
    checkEq(pt.daysTotal, 30, QStringLiteral("11 月 30 天"));
    checkEq(pt.projected, 2400.0, QStringLiteral("线性外推 800/10*30"));
    checkEq(pt.remaining, 200.0, QStringLiteral("剩余 = 限额 - 已花"));

    const BudgetProgress pf = m.evaluate(*m.find(idFood), month, today);
    check(pf.status == BudgetStatus::Normal, QStringLiteral("75% 正常"));
    const BudgetProgress ps = m.evaluate(*m.find(idShop), month, today);
    check(ps.status == BudgetStatus::Over, QStringLiteral("100% 超支"));
    checkEq(ps.remaining, 0.0, QStringLiteral("恰好用完剩余为 0"));

    // ---- 阈值边界 ----
    m.setWarnThreshold(0.7);
    check(m.evaluate(*m.find(idFood), month, today).status == BudgetStatus::Warning,
          QStringLiteral("阈值降到 70% 后 75% 变预警"));
    m.setWarnThreshold(0.9);
    check(m.evaluate(*m.find(idFood), month, today).status == BudgetStatus::Normal,
          QStringLiteral("阈值升到 90% 后 75% 回到正常"));
    m.setWarnThreshold(0.2);   // 越界输入应被夹到 0.5
    checkEq(m.warnThreshold(), 0.5, QStringLiteral("阈值下界夹取"));
    m.setWarnThreshold(0.99);
    checkEq(m.warnThreshold(), 0.95, QStringLiteral("阈值上界夹取"));
    m.setWarnThreshold(0.8);

    // ---- 历史月 / 未来月 ----
    const BudgetProgress past = m.evaluate(*m.find(idTotal), QDate(2026, 10, 1), today);
    checkEq(past.spent, 0.0, QStringLiteral("10 月没有支出"));
    checkEq(past.daysElapsed, 31, QStringLiteral("历史月统计整月"));
    const BudgetProgress future = m.evaluate(*m.find(idTotal), QDate(2026, 12, 1), today);
    checkEq(future.spent, 0.0, QStringLiteral("未来月为 0"));
    check(future.status == BudgetStatus::Normal, QStringLiteral("未来月不预警"));

    // ---- 排序：超支 > 预警 > 正常 ----
    const auto all = m.evaluateAll(month, today);
    checkEq(all.size(), 3, QStringLiteral("3 条启用预算"));
    check(all[0].budget.id == idShop, QStringLiteral("超支排最前"));
    check(all[1].budget.id == idTotal, QStringLiteral("预警其次"));
    check(all[2].budget.id == idFood, QStringLiteral("正常最后"));

    const auto sum = m.summarize(month, today);
    checkEq(sum.active, 3, QStringLiteral("汇总启用数"));
    checkEq(sum.over, 1, QStringLiteral("汇总超支数"));
    checkEq(sum.warning, 1, QStringLiteral("汇总预警数"));
    checkEq(sum.totalLimit, 2000.0, QStringLiteral("汇总限额"));
    checkEq(sum.totalSpent, 1600.0, QStringLiteral("汇总已花"));

    // ---- 停用不参与统计 ----
    Budget off = *m.find(idShop);
    off.enabled = false;
    check(m.update(off), QStringLiteral("停用更新成功"));
    checkEq(m.evaluateAll(month, today).size(), 2, QStringLiteral("停用后不参与统计"));
    off.enabled = true;
    m.update(off);

    // ---- JSON 往返 ----
    const QJsonObject json = m.toJson();
    BudgetManager restored;
    check(restored.fromJson(json), QStringLiteral("fromJson 成功"));
    checkEq(restored.count(), m.count(), QStringLiteral("往返后条数一致"));
    const Budget *rb = restored.find(idTotal);
    check(rb != nullptr, QStringLiteral("往返后能按 id 找到"));
    if (rb) {
        checkEq(rb->limit, 1000.0, QStringLiteral("往返后限额一致"));
        check(rb->name == QStringLiteral("总预算"), QStringLiteral("往返后名称一致"));
    }
    checkEq(restored.warnThreshold(), 0.8, QStringLiteral("往返后阈值一致"));

    // ---- 删除 ----
    check(m.remove(idShop), QStringLiteral("删除成功"));
    check(!m.remove(idShop), QStringLiteral("重复删除返回 false"));
    checkEq(m.count(), 2, QStringLiteral("删除后条数"));
}

// ---------------------------------------------------------------------------
// 4. 导出：CSV 转义 / JSON schema / 过滤口径 / 文件落盘
// ---------------------------------------------------------------------------
void testExport()
{
    group(QStringLiteral("Export · 继承体系"));
    Store *s = Store::instance();
    s->clearTransactions();
    const int bank = s->accounts().at(0).id;
    const int wallet = s->accounts().at(1).id;
    const QDate d(2026, 11, 18);

    s->addTransaction(makeTx(TxType::Income, 5000.0, d, bank, 10, 0,
                             QStringLiteral("工资,含\"引号\"与\n换行")));
    s->addTransaction(makeTx(TxType::Expense, 700.0, d, bank, 1));
    s->addTransaction(makeTx(TxType::Transfer, 400.0, d, bank, 0, wallet));
    s->addTransaction(makeTx(TxType::Expense, 999.0, QDate(2026, 10, 1), bank, 1));

    // ---- CSV 字段转义（RFC4180）----
    check(CsvExporter::escapeField(QStringLiteral("普通")) == QStringLiteral("普通"),
          QStringLiteral("无特殊字符不加引号"));
    check(CsvExporter::escapeField(QStringLiteral("a,b")) == QStringLiteral("\"a,b\""),
          QStringLiteral("逗号字段加引号"));
    check(CsvExporter::escapeField(QStringLiteral("a\"b")) == QStringLiteral("\"a\"\"b\""),
          QStringLiteral("内部引号翻倍"));
    check(CsvExporter::escapeField(QStringLiteral("a\nb")) == QStringLiteral("\"a\nb\""),
          QStringLiteral("换行字段加引号"));

    // ---- 过滤：11 月 + 支出 ----
    ExportFilter f;
    f.hasRange = true;
    f.range = Store::monthRange(d);
    f.type = int(TxType::Expense);
    CsvExporter csv(f);
    const auto rows = csv.collect();
    checkEq(rows.size(), 1, QStringLiteral("11 月支出只有 1 笔"));
    const auto totals = DataExporter::totalsOf(rows);
    checkEq(totals.expense, 700.0, QStringLiteral("汇总支出"));
    checkEq(totals.income, 0.0, QStringLiteral("过滤后无收入"));

    // ---- 多态：基类引用调用两种派生实现 ----
    QTemporaryDir dir;
    check(dir.isValid(), QStringLiteral("临时目录可用"));
    DataExporter &asCsv = csv;
    JsonExporter json(f);
    DataExporter &asJson = json;
    const QString csvPath = dir.filePath(QStringLiteral("out.csv"));
    const QString jsonPath = dir.filePath(QStringLiteral("out.json"));
    const ExportResult rc = asCsv.exportToFile(csvPath);
    const ExportResult rj = asJson.exportToFile(jsonPath);
    check(rc.ok && rj.ok, QStringLiteral("两种格式都导出成功"));
    checkEq(rc.rows, 1, QStringLiteral("CSV 行数"));
    checkEq(rj.rows, 1, QStringLiteral("JSON 行数"));
    check(asCsv.formatName() != asJson.formatName(), QStringLiteral("虚函数分派到各自格式名"));

    // ---- CSV 文件内容：BOM + 表头 + 汇总行 ----
    QFile cf(csvPath);
    check(cf.open(QIODevice::ReadOnly), QStringLiteral("CSV 可读"));
    const QByteArray csvBytes = cf.readAll();
    cf.close();
    check(csvBytes.startsWith("\xEF\xBB\xBF"), QStringLiteral("UTF-8 BOM 存在"));
    const QString csvText = QString::fromUtf8(csvBytes);
    check(csvText.contains(QStringLiteral("日期,时间,类型")), QStringLiteral("表头存在"));
    check(csvText.contains(QStringLiteral("汇总,1 笔")), QStringLiteral("汇总行存在"));

    // ---- JSON 文件内容：schema 完整 ----
    QFile jf(jsonPath);
    check(jf.open(QIODevice::ReadOnly), QStringLiteral("JSON 可读"));
    const QJsonDocument doc = QJsonDocument::fromJson(jf.readAll());
    jf.close();
    check(doc.isObject(), QStringLiteral("JSON 是对象"));
    const QJsonObject root = doc.object();
    check(root.value(QStringLiteral("format")).toString() == QStringLiteral("ledgerdesk-export"),
          QStringLiteral("format 标记"));
    checkEq(root.value(QStringLiteral("records")).toArray().size(), 1, QStringLiteral("records 条数"));
    checkEq(root.value(QStringLiteral("totals")).toObject().value(QStringLiteral("expense")).toDouble(),
            700.0, QStringLiteral("totals.expense"));

    // ---- 不过滤：全部 4 笔，转账进 JSON 但不进收支汇总 ----
    ExportFilter all;
    JsonExporter jsonAll(all);
    const auto allRows = jsonAll.collect();
    checkEq(allRows.size(), 4, QStringLiteral("无过滤导出全部"));
    const auto allTotals = DataExporter::totalsOf(allRows);
    checkEq(allTotals.income, 5000.0, QStringLiteral("全量收入"));
    checkEq(allTotals.expense, 1699.0, QStringLiteral("全量支出"));
    check(allRows.first().time >= allRows.last().time, QStringLiteral("按时间倒序"));

    // ---- 含特殊字符的备注走完整 CSV 链路 ----
    ExportFilter incomeOnly;
    incomeOnly.type = int(TxType::Income);
    CsvExporter csvIncome(incomeOnly);
    const QString specialPath = dir.filePath(QStringLiteral("special.csv"));
    check(csvIncome.exportToFile(specialPath).ok, QStringLiteral("特殊字符导出成功"));
    QFile sf(specialPath);
    sf.open(QIODevice::ReadOnly);
    const QString specialText = QString::fromUtf8(sf.readAll());
    sf.close();
    check(specialText.contains(QStringLiteral("\"工资,含\"\"引号\"\"与\n换行\"")),
          QStringLiteral("备注字段按 RFC4180 转义"));
}

// ---------------------------------------------------------------------------
// 5. 货币换算：USD 基准 ↔ 显示货币
// ---------------------------------------------------------------------------
void testCurrency()
{
    group(QStringLiteral("Theme · 货币换算"));
    Theme::setCurrency(QStringLiteral("CNY"), QStringLiteral("¥"), 7.12);
    checkEq(Theme::toDisplay(100.0), 712.0, QStringLiteral("USD→CNY"));
    checkEq(712.0 / Theme::displayRate(), 100.0, QStringLiteral("CNY→USD 逆运算"));
    Theme::setCurrency(QStringLiteral("USD"), QStringLiteral("$"), 1.0);
    checkEq(Theme::toDisplay(100.0), 100.0, QStringLiteral("USD 显示不变"));
    Theme::setCurrency(QStringLiteral("CNY"), QStringLiteral("¥"), 7.12);
}

} // namespace

int main(int argc, char *argv[])
{
    // 数据隔离：测试专用的组织名 → 独立的 AppData 目录。
    QCoreApplication::setOrganizationName(QStringLiteral("LedgerDeskTests"));
    QCoreApplication::setApplicationName(QStringLiteral("LedgerDeskTests"));
    QCoreApplication app(argc, argv);

    out << "LedgerDesk 单元测试（v2.0）\n";
    out << "数据目录: " << Store::instance()->dataPath() << "\n";
    out.flush();

    const std::function<void()> suites[] = {
        testStoreBalance, testStoreAggregates, testBudgetRules, testExport, testCurrency,
    };
    for (const auto &fn : suites)
        fn();

    out << QStringLiteral("\n共 %1 项断言，失败 %2 项。\n").arg(g_checks).arg(g_failures);
    out.flush();
    return g_failures == 0 ? 0 : 1;
}