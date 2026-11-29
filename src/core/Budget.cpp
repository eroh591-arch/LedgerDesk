#include "Budget.h"

#include "Model.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

QString budgetStatusLabel(BudgetStatus s)
{
    switch (s) {
    case BudgetStatus::Normal:  return QStringLiteral("正常");
    case BudgetStatus::Warning: return QStringLiteral("预警");
    case BudgetStatus::Over:    return QStringLiteral("超支");
    default:                    return QStringLiteral("未设限额");
    }
}

// ---------------------------------------------------------------------------
// 增删改查
// ---------------------------------------------------------------------------

int BudgetManager::add(const Budget &b)
{
    Budget copy = b;
    copy.name = copy.name.trimmed();
    // 业务校验：空名字 / 负限额都是非法输入，拒绝写入并让调用方提示用户。
    if (copy.name.isEmpty() || copy.limit < 0.0)
        return 0;
    if (conflicts(copy.categoryId))
        return 0;
    copy.id = nextId_++;
    if (!copy.created.isValid())
        copy.created = QDate::currentDate();
    budgets_.append(copy);
    return copy.id;
}

bool BudgetManager::update(const Budget &b)
{
    for (int i = 0; i < budgets_.size(); ++i) {
        if (budgets_[i].id != b.id)
            continue;
        Budget copy = b;
        copy.name = copy.name.trimmed();
        if (copy.name.isEmpty() || copy.limit < 0.0)
            return false;
        if (conflicts(copy.categoryId, b.id))
            return false;
        budgets_[i] = copy;
        return true;
    }
    return false;
}

bool BudgetManager::remove(int id)
{
    for (int i = 0; i < budgets_.size(); ++i) {
        if (budgets_[i].id == id) {
            budgets_.removeAt(i);
            return true;
        }
    }
    return false;
}

const Budget *BudgetManager::find(int id) const
{
    for (const auto &b : budgets_)
        if (b.id == id)
            return &b;
    return nullptr;
}

void BudgetManager::clear()
{
    budgets_.clear();
    nextId_ = 1;
}

bool BudgetManager::conflicts(int categoryId, int excludeId) const
{
    for (const auto &b : budgets_)
        if (b.id != excludeId && b.categoryId == categoryId)
            return true;
    return false;
}

// ---------------------------------------------------------------------------
// 业务规则
// ---------------------------------------------------------------------------

void BudgetManager::setWarnThreshold(double t)
{
    // 阈值夹在 [0.5, 0.95]：太低会天天误报，太高就失去预警意义。
    warnThreshold_ = qBound(0.5, t, 0.95);
}

double BudgetManager::spentIn(const Budget &b, const DateRange &range)
{
    Store *s = Store::instance();
    if (b.categoryId == 0)
        return s->sum(TxType::Expense, range);
    return s->expenseForCategory(b.categoryId, range);
}

BudgetProgress BudgetManager::evaluate(const Budget &b, const QDate &month,
                                       const QDate &today) const
{
    BudgetProgress p;
    p.budget = b;

    const QDate first(month.year(), month.month(), 1);
    const QDate last = first.addDays(first.daysInMonth() - 1);
    p.daysTotal = first.daysInMonth();

    // 统计窗口的右端点：历史月取月末；当前月取今天；未来月没有支出。
    QDate cutoff = last;
    if (first > today) {
        p.spent = 0.0;
        p.daysElapsed = 0;
        p.remaining = b.limit;
        p.ratio = 0.0;
        p.projected = 0.0;
        p.status = b.limit > 0.0 ? BudgetStatus::Normal : BudgetStatus::Idle;
        return p;
    }
    if (today < last)
        cutoff = today;
    p.daysElapsed = first.daysTo(cutoff) + 1;

    const DateRange range(QDateTime(first, QTime(0, 0, 0)),
                          QDateTime(cutoff, QTime(23, 59, 59, 999)));
    p.spent = spentIn(b, range);
    p.remaining = b.limit - p.spent;
    // 线性外推：按本月已经过去的天数折算整月节奏（历史月即实际值）。
    // daysElapsed 至少为 1，除法不会碰到 0；未设限额时也给出预测。
    p.projected = p.spent / p.daysElapsed * p.daysTotal;

    if (b.limit <= 0.0) {
        p.ratio = 0.0;
        p.status = BudgetStatus::Idle;
        return p;
    }

    p.ratio = p.spent / b.limit;

    if (p.ratio >= 1.0)
        p.status = BudgetStatus::Over;
    else if (p.ratio >= warnThreshold_)
        p.status = BudgetStatus::Warning;
    else
        p.status = BudgetStatus::Normal;
    return p;
}

QVector<BudgetProgress> BudgetManager::evaluateAll(const QDate &month,
                                                   const QDate &today) const
{
    QVector<BudgetProgress> out;
    for (const auto &b : budgets_) {
        if (!b.enabled)
            continue;
        out.append(evaluate(b, month, today));
    }
    auto severity = [](BudgetStatus s) {
        switch (s) {
        case BudgetStatus::Over:    return 0;
        case BudgetStatus::Warning: return 1;
        case BudgetStatus::Normal:  return 2;
        default:                    return 3;
        }
    };
    std::sort(out.begin(), out.end(),
              [&severity](const BudgetProgress &a, const BudgetProgress &b) {
                  const int sa = severity(a.status);
                  const int sb = severity(b.status);
                  if (sa != sb)
                      return sa < sb;
                  return a.ratio > b.ratio;
              });
    return out;
}

BudgetManager::Summary BudgetManager::summarize(const QDate &month,
                                                const QDate &today) const
{
    Summary s;
    for (const auto &p : evaluateAll(month, today)) {
        ++s.active;
        s.totalLimit += p.budget.limit;
        s.totalSpent += p.spent;
        if (p.status == BudgetStatus::Over)
            ++s.over;
        else if (p.status == BudgetStatus::Warning)
            ++s.warning;
    }
    return s;
}

// ---------------------------------------------------------------------------
// 持久化：独立文件 budgets.json，schema 自描述（version = 1）
// ---------------------------------------------------------------------------

QString BudgetManager::dataPath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/budgets.json");
}

QJsonObject BudgetManager::toJson() const
{
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("warnThreshold")] = warnThreshold_;
    QJsonArray arr;
    for (const auto &b : budgets_) {
        QJsonObject o;
        o[QStringLiteral("id")] = b.id;
        o[QStringLiteral("name")] = b.name;
        o[QStringLiteral("categoryId")] = b.categoryId;
        o[QStringLiteral("limit")] = b.limit;
        o[QStringLiteral("enabled")] = b.enabled;
        o[QStringLiteral("created")] = b.created.toString(Qt::ISODate);
        arr.append(o);
    }
    root[QStringLiteral("budgets")] = arr;
    return root;
}

bool BudgetManager::fromJson(const QJsonObject &root)
{
    budgets_.clear();
    nextId_ = 1;
    warnThreshold_ = qBound(0.5, root.value(QStringLiteral("warnThreshold")).toDouble(0.8), 0.95);
    for (const auto &v : root.value(QStringLiteral("budgets")).toArray()) {
        const QJsonObject o = v.toObject();
        Budget b;
        b.id = o.value(QStringLiteral("id")).toInt();
        b.name = o.value(QStringLiteral("name")).toString();
        b.categoryId = o.value(QStringLiteral("categoryId")).toInt();
        b.limit = o.value(QStringLiteral("limit")).toDouble();
        b.enabled = o.value(QStringLiteral("enabled")).toBool(true);
        b.created = QDate::fromString(o.value(QStringLiteral("created")).toString(), Qt::ISODate);
        if (b.id <= 0 || b.name.isEmpty())
            continue;   // 跳过损坏条目而不是让整个文件作废
        budgets_.append(b);
        nextId_ = qMax(nextId_, b.id + 1);
    }
    return true;
}

bool BudgetManager::load()
{
    QFile file(dataPath());
    if (!file.exists())
        return false;
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray raw = file.readAll();
    file.close();
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    return fromJson(doc.object());
}

bool BudgetManager::save() const
{
    QSaveFile file(dataPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    return file.commit();
}

void BudgetManager::seedDemo()
{
    budgets_.clear();
    nextId_ = 1;
    warnThreshold_ = 0.8;

    // 示例账本以 USD 存储（界面默认按 ¥7.12 显示），限额同样按 USD 写。
    // 数值对应界面人民币口径：总预算 ¥50,000 / 餐饮 ¥5,000 / 购物 ¥12,000 / 交通 ¥1,500。
    auto addSeed = [this](const QString &name, int categoryId, double limit) {
        Budget b;
        b.id = nextId_++;
        b.name = name;
        b.categoryId = categoryId;
        b.limit = limit;
        b.enabled = true;
        b.created = QDate::currentDate().addDays(-20);
        budgets_.append(b);
    };
    // 分类 id 与 Store::seedDemo 保持一致：1 餐饮 / 2 购物 / 3 交通。
    // 限额刻意铺成三种状态，方便演示：购物超支、餐饮预警、总预算与交通正常。
    addSeed(QStringLiteral("本月总支出"), 0, 50000.0 / 7.12);
    addSeed(QStringLiteral("餐饮预算"), 1, 5000.0 / 7.12);
    addSeed(QStringLiteral("购物预算"), 2, 12000.0 / 7.12);
    addSeed(QStringLiteral("交通预算"), 3, 1500.0 / 7.12);
}