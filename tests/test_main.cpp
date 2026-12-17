// ---------------------------------------------------------------------------
// LedgerDesk 单元测试（v3.0）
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
#include "Goal.h"
#include "Model.h"
#include "Report.h"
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

    // ---- v3.0 HTML 报表：转义 + 自包含 + 多态 ----
    check(HtmlExporter::escapeHtml(QStringLiteral("a<b>&\"'")) ==
              QStringLiteral("a&lt;b&gt;&amp;&quot;&#39;"),
          QStringLiteral("HTML 特殊字符转义"));
    HtmlExporter html(f);
    DataExporter &asHtml = html;
    const QString htmlPath = dir.filePath(QStringLiteral("out.html"));
    const ExportResult rh = asHtml.exportToFile(htmlPath);
    check(rh.ok, QStringLiteral("HTML 导出成功"));
    checkEq(rh.rows, 1, QStringLiteral("HTML 行数"));
    check(asHtml.formatName() != asCsv.formatName(), QStringLiteral("第三种格式走同一虚函数分派"));
    QFile hf(htmlPath);
    check(hf.open(QIODevice::ReadOnly), QStringLiteral("HTML 可读"));
    const QString htmlText = QString::fromUtf8(hf.readAll());
    hf.close();
    check(htmlText.startsWith(QStringLiteral("<!DOCTYPE html>")), QStringLiteral("HTML 以 DOCTYPE 开头"));
    check(htmlText.contains(QStringLiteral("<meta charset=\"utf-8\">")), QStringLiteral("HTML 声明 utf-8"));
    check(htmlText.contains(QStringLiteral("<table>")), QStringLiteral("HTML 含表格"));
    check(htmlText.contains(QStringLiteral(">支出<")), QStringLiteral("HTML 含类型单元格"));
    check(htmlText.contains(QStringLiteral("2026-11-01 ~ 2026-11-30")), QStringLiteral("HTML 写明过滤时间范围"));
    check(!htmlText.contains(QStringLiteral("<script")), QStringLiteral("HTML 报表不含脚本"));
}

// ---------------------------------------------------------------------------
// 5. 储蓄目标：GoalManager 业务规则（v3.0）
// ---------------------------------------------------------------------------
void testGoalRules()
{
    group(QStringLiteral("Goal · 储蓄目标规则"));
    GoalManager m;
    const QDate today(2026, 11, 18);

    // ---- 业务校验 ----
    SavingsGoal bad;
    bad.name = QStringLiteral("   ");
    bad.target = 100.0;
    bad.created = today;
    bad.deadline = today.addDays(30);
    checkEq(m.add(bad), 0, QStringLiteral("空白名称被拒绝"));

    bad.name = QStringLiteral("目标");
    bad.target = 0.0;
    checkEq(m.add(bad), 0, QStringLiteral("目标金额 <= 0 被拒绝"));

    bad.target = 100.0;
    bad.deadline = today.addDays(-1);
    checkEq(m.add(bad), 0, QStringLiteral("截止日期早于创建日期被拒绝"));

    SavingsGoal g;
    g.name = QStringLiteral("旅行基金");
    g.target = 1000.0;
    g.created = today;
    g.deadline = today.addDays(60);
    const int id = m.add(g);
    check(id > 0, QStringLiteral("合法目标添加成功"));
    checkEq(m.add(g), 0, QStringLiteral("同名目标被拒绝"));

    // ---- 存入 / 取出：封顶规则 ----
    checkEq(m.contribute(id, 300.0), 300.0, QStringLiteral("存入 300"));
    checkEq(m.contribute(id, 5000.0), 700.0, QStringLiteral("存入封顶到目标金额"));
    checkEq(m.find(id)->saved, 1000.0, QStringLiteral("已存 = 目标"));
    checkEq(m.contribute(id, 10.0), 0.0, QStringLiteral("已达成后存入返回 0"));
    checkEq(m.withdraw(id, 100.0), 100.0, QStringLiteral("取出 100"));
    checkEq(m.find(id)->saved, 900.0, QStringLiteral("取出后已存 900"));
    checkEq(m.withdraw(id, 5000.0), 900.0, QStringLiteral("取出封顶到已存"));
    checkEq(m.withdraw(id, 10.0), 0.0, QStringLiteral("已存为 0 时取出返回 0"));
    checkEq(m.contribute(id, 0.0), 0.0, QStringLiteral("非正金额被拒绝"));

    // ---- 进度与状态 ----
    m.contribute(id, 300.0);
    GoalProgress p = m.evaluate(*m.find(id), today, 0.0);
    checkEq(p.ratio, 0.3, QStringLiteral("进度 30%"));
    checkEq(p.remaining, 700.0, QStringLiteral("还差 700"));
    checkEq(p.daysLeft, 60, QStringLiteral("还剩 60 天"));
    check(p.status == GoalStatus::OnTrack, QStringLiteral("无结余能力时按期限分级为进行中"));
    check(p.canProject && p.projectedDate == today.addDays(3),
          QStringLiteral("按 300/天 的节奏外推 3 天后达成"));

    p = m.evaluate(*m.find(id), today, 300.0);
    check(p.status == GoalStatus::Behind, QStringLiteral("每月所需超过月结余能力 → 需加把劲"));
    p = m.evaluate(*m.find(id), today, 400.0);
    check(p.status == GoalStatus::OnTrack, QStringLiteral("月结余能力足够时保持进行中"));

    m.contribute(id, 700.0);
    p = m.evaluate(*m.find(id), today, 300.0);
    check(p.status == GoalStatus::Done, QStringLiteral("存满后已达成"));
    checkEq(p.ratio, 1.0, QStringLiteral("达成时进度 100%"));
    checkEq(p.remaining, 0.0, QStringLiteral("达成时还差 0"));

    // ---- 逾期与停用 ----
    SavingsGoal g2;
    g2.name = QStringLiteral("应急金");
    g2.target = 500.0;
    g2.saved = 100.0;
    g2.created = today.addDays(-30);
    g2.deadline = today.addDays(-5);
    const int id2 = m.add(g2);
    check(id2 > 0, QStringLiteral("逾期目标可添加"));
    p = m.evaluate(*m.find(id2), today, 0.0);
    check(p.status == GoalStatus::Overdue, QStringLiteral("过了截止日期仍未存够 → 已逾期"));
    checkEq(p.daysLeft, -5, QStringLiteral("逾期 5 天"));

    SavingsGoal g3 = *m.find(id2);
    g3.enabled = false;
    check(m.update(g3), QStringLiteral("停用更新成功"));
    p = m.evaluate(*m.find(id2), today, 0.0);
    check(p.status == GoalStatus::Paused, QStringLiteral("停用 → 已停用"));

    // ---- 汇总只算启用目标 ----
    const GoalManager::Summary sum = m.summarize(today, 0.0);
    checkEq(sum.total, 2, QStringLiteral("总数 2（含停用）"));
    checkEq(sum.done, 1, QStringLiteral("达成 1"));
    checkEq(sum.active + sum.behind + sum.overdue, 0, QStringLiteral("停用不参与状态计数"));
    checkEq(sum.totalTarget, 1000.0, QStringLiteral("停用目标不计入目标总额"));
    checkEq(sum.totalSaved, 1000.0, QStringLiteral("停用目标不计入已存总额"));

    // ---- 排序：需加把劲在前、停用在最后；无存入记录无法外推 ----
    SavingsGoal g4;
    g4.name = QStringLiteral("笔记本");
    g4.target = 1500.0;
    g4.created = today;
    g4.deadline = today.addDays(90);
    check(m.add(g4) > 0, QStringLiteral("笔记本目标添加成功"));
    const auto all = m.evaluateAll(today, 300.0);
    checkEq(all.size(), 3, QStringLiteral("evaluateAll 返回全部 3 条"));
    check(all.first().goal.name == QStringLiteral("笔记本") && all.first().status == GoalStatus::Behind,
          QStringLiteral("排序：需加把劲排最前"));
    check(all.last().status == GoalStatus::Paused, QStringLiteral("排序：停用排最后"));
    check(!all.first().canProject, QStringLiteral("没有存入记录时无法外推"));

    // ---- JSON 往返 ----
    GoalManager restored;
    restored.fromJson(m.toJson());
    checkEq(restored.count(), 3, QStringLiteral("往返后条数一致"));
    const SavingsGoal *rg = restored.find(id);
    check(rg != nullptr, QStringLiteral("往返后能按 id 找到"));
    checkEq(rg->saved, 1000.0, QStringLiteral("往返后已存一致"));
    check(rg->deadline == today.addDays(60), QStringLiteral("往返后截止日期一致"));
    check(rg->enabled, QStringLiteral("往返后启用状态一致"));
    check(restored.remove(id), QStringLiteral("删除成功"));
    checkEq(restored.count(), 2, QStringLiteral("删除后条数"));
    check(restored.find(id) == nullptr, QStringLiteral("删除后查不到"));

    // ---- 坏数据容错：损坏条目被跳过而不是整份作废 ----
    QJsonArray arr;
    QJsonObject okObj;
    okObj[QStringLiteral("id")] = 7;
    okObj[QStringLiteral("name")] = QStringLiteral("合法");
    okObj[QStringLiteral("target")] = 10.0;
    okObj[QStringLiteral("saved")] = 5.0;
    okObj[QStringLiteral("deadline")] = QStringLiteral("2026-12-31");
    okObj[QStringLiteral("created")] = QStringLiteral("2026-11-01");
    okObj[QStringLiteral("enabled")] = true;
    QJsonObject badObj;
    badObj[QStringLiteral("id")] = 8;
    badObj[QStringLiteral("name")] = QString();
    badObj[QStringLiteral("target")] = 10.0;
    arr.append(okObj);
    arr.append(badObj);
    QJsonObject root;
    root[QStringLiteral("goals")] = arr;
    GoalManager tolerant;
    tolerant.fromJson(root);
    checkEq(tolerant.count(), 1, QStringLiteral("损坏条目被跳过"));
    SavingsGoal extra;
    extra.name = QStringLiteral("新目标");
    extra.target = 100.0;
    extra.created = today;
    extra.deadline = today.addDays(10);
    checkEq(tolerant.add(extra), 8, QStringLiteral("加载后 nextId 从最大 id 之后继续"));
}

// ---------------------------------------------------------------------------
// 6. 年度报告：ReportService 聚合口径（v3.0）
// ---------------------------------------------------------------------------
void testReport()
{
    group(QStringLiteral("Report · 年度报告"));
    Store *s = Store::instance();
    s->clearTransactions();
    const int bank = s->accounts().at(0).id;
    const int wallet = s->accounts().at(1).id;

    // 2026：收入 6000（1 月）+ 1000（3 月）；支出 700（1 月）+ 300 + 200（3 月）；转账 400（3 月）
    // 分类 id 从当前 Store 里取（示例数据的分类 id 不是固定的 1、2）。
    const QList<Category> expenseCats = s->categoriesOf(TxType::Expense);
    check(expenseCats.size() >= 2, QStringLiteral("测试数据里有至少两个支出分类"));
    const int cat1 = expenseCats.at(0).id;
    const int cat2 = expenseCats.at(1).id;

    s->addTransaction(makeTx(TxType::Income, 6000.0, QDate(2026, 1, 10), bank, 10));
    s->addTransaction(makeTx(TxType::Income, 1000.0, QDate(2026, 3, 5), bank, 10));
    s->addTransaction(makeTx(TxType::Expense, 700.0, QDate(2026, 1, 10), bank, cat1, 0,
                             QStringLiteral("房租")));
    s->addTransaction(makeTx(TxType::Expense, 300.0, QDate(2026, 3, 5), bank, cat2));
    s->addTransaction(makeTx(TxType::Expense, 200.0, QDate(2026, 3, 5), bank, cat2));
    s->addTransaction(makeTx(TxType::Transfer, 400.0, QDate(2026, 3, 6), bank, 0, wallet));
    // 2025：收入 5000；支出 1000
    s->addTransaction(makeTx(TxType::Income, 5000.0, QDate(2025, 6, 1), bank, 10));
    s->addTransaction(makeTx(TxType::Expense, 1000.0, QDate(2025, 6, 1), bank, cat1));

    const QDate today(2026, 11, 18);
    const YearReport r = ReportService::build(*s, 2026, today);
    checkEq(r.year, 2026, QStringLiteral("年份"));
    checkEq(r.income, 7000.0, QStringLiteral("全年收入"));
    checkEq(r.expense, 1200.0, QStringLiteral("全年支出（转账不计）"));
    checkEq(r.net, 5800.0, QStringLiteral("净结余"));
    checkEq(r.savingsRate, 5800.0 / 7000.0, QStringLiteral("储蓄率"));
    checkEq(r.prevIncome, 5000.0, QStringLiteral("去年收入"));
    checkEq(r.prevExpense, 1000.0, QStringLiteral("去年支出"));
    checkEq(r.incomeYoY, 0.4, QStringLiteral("收入同比 +40%"));
    checkEq(r.expenseYoY, 0.2, QStringLiteral("支出同比 +20%"));
    checkEq(r.txCount, 6, QStringLiteral("今年交易 6 笔（含转账）"));
    checkEq(r.expenseCount, 3, QStringLiteral("支出 3 笔"));
    checkEq(r.incomeCount, 2, QStringLiteral("收入 2 笔"));
    checkEq(r.daysElapsed, 322, QStringLiteral("今年已过 322 天"));
    checkEq(r.avgDailyExpense, 1200.0 / 322.0, QStringLiteral("日均支出"));
    checkEq(r.noSpendDays, 320, QStringLiteral("无支出天数 320"));
    checkEq(r.biggestExpense, 700.0, QStringLiteral("最大单笔支出"));
    check(r.biggestExpenseNote == QStringLiteral("房租"), QStringLiteral("最大单笔支出备注"));
    checkEq(r.biggestIncome, 6000.0, QStringLiteral("最大单笔收入"));
    checkEq(r.bestMonth, 1, QStringLiteral("最好月份 1 月"));
    checkEq(r.bestMonthNet, 5300.0, QStringLiteral("1 月净结余"));
    checkEq(r.worstMonth, 3, QStringLiteral("最差月份 3 月"));
    checkEq(r.worstMonthNet, 500.0, QStringLiteral("3 月净结余"));
    checkEq(r.months.size(), 12, QStringLiteral("12 个月趋势"));
    checkEq(r.months[0].income, 6000.0, QStringLiteral("1 月收入"));
    checkEq(r.months[2].expense, 500.0, QStringLiteral("3 月支出"));
    checkEq(r.topCategories.size(), 2, QStringLiteral("支出分类 2 个"));
    checkEq(r.topCategories.first().categoryId, cat1, QStringLiteral("最大分类是房租所在分类"));
    checkEq(r.topCategories.first().amount, 700.0, QStringLiteral("最大分类金额"));
    checkEq(r.topCategories.first().share, 700.0 / 1200.0, QStringLiteral("最大分类占比"));
    check(!r.insights.isEmpty(), QStringLiteral("生成了洞察句子"));
    check(r.insights.join(QString()).contains(QStringLiteral("储蓄率")),
          QStringLiteral("洞察包含储蓄率"));

    // 过去年份：整年口径
    const YearReport p25 = ReportService::build(*s, 2025, today);
    checkEq(p25.daysElapsed, 365, QStringLiteral("过去年份按整年 365 天"));
    checkEq(p25.noSpendDays, 364, QStringLiteral("2025 年无支出 364 天"));
    checkEq(p25.income, 5000.0, QStringLiteral("2025 收入"));
    checkEq(p25.expense, 1000.0, QStringLiteral("2025 支出"));
    checkEq(p25.bestMonth, 6, QStringLiteral("2025 最好月份 6 月"));
    checkEq(p25.bestMonthNet, 4000.0, QStringLiteral("2025 年 6 月净结余"));

    // 未来年份：0 天
    const YearReport f27 = ReportService::build(*s, 2027, today);
    checkEq(f27.daysElapsed, 0, QStringLiteral("未来年份已过天数为 0"));
    checkEq(f27.avgDailyExpense, 0.0, QStringLiteral("未来年份日均 0"));
    checkEq(f27.income, 0.0, QStringLiteral("未来年份收入 0"));
    checkEq(f27.txCount, 0, QStringLiteral("未来年份交易 0"));
    check(f27.insights.join(QString()).contains(QStringLiteral("还没有")),
          QStringLiteral("未来年份洞察提示没有记录"));
}

// ---------------------------------------------------------------------------
// 7. 货币换算：USD 基准 ↔ 显示货币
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

    out << "LedgerDesk 单元测试（v3.0）\n";
    out << "数据目录: " << Store::instance()->dataPath() << "\n";
    out.flush();

    const std::function<void()> suites[] = {
        testStoreBalance, testStoreAggregates, testBudgetRules, testExport, testGoalRules,
        testReport, testCurrency,
    };
    for (const auto &fn : suites)
        fn();

    out << QStringLiteral("\n共 %1 项断言，失败 %2 项。\n").arg(g_checks).arg(g_failures);
    out.flush();
    return g_failures == 0 ? 0 : 1;
}