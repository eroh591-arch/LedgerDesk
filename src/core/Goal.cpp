#include "Goal.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

QString goalStatusLabel(GoalStatus s)
{
    switch (s) {
    case GoalStatus::OnTrack: return QStringLiteral("进行中");
    case GoalStatus::Behind:  return QStringLiteral("需加把劲");
    case GoalStatus::Overdue: return QStringLiteral("已逾期");
    case GoalStatus::Done:    return QStringLiteral("已达成");
    default:                  return QStringLiteral("已停用");
    }
}

// ---------------------------------------------------------------------------
// 增删改查
// ---------------------------------------------------------------------------

int GoalManager::add(const SavingsGoal &g)
{
    SavingsGoal copy = g;
    copy.name = copy.name.trimmed();
    // 业务校验：空名字 / 非正目标 / 截止日期早于创建日期都是非法输入。
    if (copy.name.isEmpty() || copy.target <= 0.0)
        return 0;
    if (!copy.created.isValid())
        copy.created = QDate::currentDate();
    if (!copy.deadline.isValid() || copy.deadline < copy.created)
        return 0;
    if (conflicts(copy.name))
        return 0;
    copy.saved = qBound(0.0, copy.saved, copy.target);
    copy.id = nextId_++;
    goals_.append(copy);
    return copy.id;
}

bool GoalManager::update(const SavingsGoal &g)
{
    for (int i = 0; i < goals_.size(); ++i) {
        if (goals_[i].id != g.id)
            continue;
        SavingsGoal copy = g;
        copy.name = copy.name.trimmed();
        if (copy.name.isEmpty() || copy.target <= 0.0)
            return false;
        if (!copy.deadline.isValid() || (copy.created.isValid() && copy.deadline < copy.created))
            return false;
        if (conflicts(copy.name, g.id))
            return false;
        copy.saved = qBound(0.0, copy.saved, copy.target);
        goals_[i] = copy;
        return true;
    }
    return false;
}

bool GoalManager::remove(int id)
{
    for (int i = 0; i < goals_.size(); ++i) {
        if (goals_[i].id == id) {
            goals_.removeAt(i);
            return true;
        }
    }
    return false;
}

const SavingsGoal *GoalManager::find(int id) const
{
    for (const auto &g : goals_)
        if (g.id == id)
            return &g;
    return nullptr;
}

void GoalManager::clear()
{
    goals_.clear();
    nextId_ = 1;
}

bool GoalManager::conflicts(const QString &name, int excludeId) const
{
    const QString trimmed = name.trimmed();
    for (const auto &g : goals_)
        if (g.id != excludeId && g.name == trimmed)
            return true;
    return false;
}

// ---------------------------------------------------------------------------
// 业务规则
// ---------------------------------------------------------------------------

double GoalManager::contribute(int id, double amount)
{
    if (amount <= 0.0)
        return 0.0;
    for (auto &g : goals_) {
        if (g.id != id)
            continue;
        const double remaining = qMax(0.0, g.target - g.saved);
        if (remaining <= 1e-9)
            return 0.0;   // 已达成，不再接受存入
        const double applied = qMin(amount, remaining);
        g.saved += applied;
        return applied;
    }
    return 0.0;
}

double GoalManager::withdraw(int id, double amount)
{
    if (amount <= 0.0)
        return 0.0;
    for (auto &g : goals_) {
        if (g.id != id)
            continue;
        const double applied = qMin(amount, g.saved);
        if (applied <= 1e-9)
            return 0.0;
        g.saved -= applied;
        return applied;
    }
    return 0.0;
}

GoalProgress GoalManager::evaluate(const SavingsGoal &g, const QDate &today,
                                   double monthlyCapacity) const
{
    GoalProgress p;
    p.goal = g;
    p.saved = g.saved;
    p.monthlyCapacity = monthlyCapacity;
    p.remaining = qMax(0.0, g.target - g.saved);
    p.ratio = g.target > 0.0 ? g.saved / g.target : 0.0;
    p.daysLeft = today.daysTo(g.deadline);

    // 按期完成每月需要存多少：已到期时视为剩余要一次性补齐。
    if (p.remaining <= 1e-9) {
        p.requiredMonthly = 0.0;
    } else if (p.daysLeft <= 0) {
        p.requiredMonthly = p.remaining;
    } else {
        const double monthsLeft = p.daysLeft / 30.44;
        p.requiredMonthly = p.remaining / monthsLeft;
    }

    // 按创建以来的平均存入速度外推达成日期；没有存入记录则无法外推。
    if (p.remaining > 1e-9 && g.saved > 1e-9) {
        const QDate start = g.created.isValid() ? g.created : today;
        const int elapsed = qMax(1, start.daysTo(today) + 1);
        const double perDay = g.saved / elapsed;
        if (perDay > 1e-9) {
            const int needDays = int(std::ceil(p.remaining / perDay));
            p.projectedDate = today.addDays(needDays);
            p.canProject = true;
        }
    }

    if (!g.enabled)
        p.status = GoalStatus::Paused;
    else if (p.ratio >= 1.0 - 1e-9)
        p.status = GoalStatus::Done;
    else if (p.daysLeft < 0)
        p.status = GoalStatus::Overdue;
    else if (monthlyCapacity > 0.0 && p.requiredMonthly > monthlyCapacity + 1e-9)
        p.status = GoalStatus::Behind;
    else
        p.status = GoalStatus::OnTrack;
    return p;
}

QVector<GoalProgress> GoalManager::evaluateAll(const QDate &today, double monthlyCapacity) const
{
    QVector<GoalProgress> out;
    for (const auto &g : goals_)
        out.append(evaluate(g, today, monthlyCapacity));

    auto severity = [](GoalStatus s) {
        switch (s) {
        case GoalStatus::Overdue: return 0;
        case GoalStatus::Behind:  return 1;
        case GoalStatus::OnTrack: return 2;
        case GoalStatus::Done:    return 3;
        default:                  return 4;
        }
    };
    std::sort(out.begin(), out.end(),
              [&severity](const GoalProgress &a, const GoalProgress &b) {
                  const int sa = severity(a.status);
                  const int sb = severity(b.status);
                  if (sa != sb)
                      return sa < sb;
                  if (a.daysLeft != b.daysLeft)
                      return a.daysLeft < b.daysLeft;
                  return a.ratio > b.ratio;
              });
    return out;
}

GoalManager::Summary GoalManager::summarize(const QDate &today, double monthlyCapacity) const
{
    Summary s;
    for (const auto &g : goals_) {
        const GoalProgress p = evaluate(g, today, monthlyCapacity);
        ++s.total;
        if (p.status == GoalStatus::Paused)
            continue;
        s.totalTarget += g.target;
        s.totalSaved += g.saved;
        switch (p.status) {
        case GoalStatus::Done:    ++s.done; break;
        case GoalStatus::Overdue: ++s.overdue; break;
        case GoalStatus::Behind:  ++s.behind; break;
        default:                  ++s.active; break;
        }
    }
    return s;
}

double GoalManager::totalTarget() const
{
    double v = 0.0;
    for (const auto &g : goals_)
        if (g.enabled)
            v += g.target;
    return v;
}

double GoalManager::totalSaved() const
{
    double v = 0.0;
    for (const auto &g : goals_)
        if (g.enabled)
            v += g.saved;
    return v;
}

// ---------------------------------------------------------------------------
// 持久化：独立文件 goals.json，schema 自描述（version = 1）
// ---------------------------------------------------------------------------

QString GoalManager::dataPath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/goals.json");
}

QJsonObject GoalManager::toJson() const
{
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    QJsonArray arr;
    for (const auto &g : goals_) {
        QJsonObject o;
        o[QStringLiteral("id")] = g.id;
        o[QStringLiteral("name")] = g.name;
        o[QStringLiteral("target")] = g.target;
        o[QStringLiteral("saved")] = g.saved;
        o[QStringLiteral("deadline")] = g.deadline.toString(Qt::ISODate);
        o[QStringLiteral("note")] = g.note;
        o[QStringLiteral("enabled")] = g.enabled;
        o[QStringLiteral("created")] = g.created.toString(Qt::ISODate);
        arr.append(o);
    }
    root[QStringLiteral("goals")] = arr;
    return root;
}

bool GoalManager::fromJson(const QJsonObject &root)
{
    goals_.clear();
    nextId_ = 1;
    for (const auto &v : root.value(QStringLiteral("goals")).toArray()) {
        const QJsonObject o = v.toObject();
        SavingsGoal g;
        g.id = o.value(QStringLiteral("id")).toInt();
        g.name = o.value(QStringLiteral("name")).toString();
        g.target = o.value(QStringLiteral("target")).toDouble();
        g.saved = o.value(QStringLiteral("saved")).toDouble();
        g.deadline = QDate::fromString(o.value(QStringLiteral("deadline")).toString(), Qt::ISODate);
        g.note = o.value(QStringLiteral("note")).toString();
        g.enabled = o.value(QStringLiteral("enabled")).toBool(true);
        g.created = QDate::fromString(o.value(QStringLiteral("created")).toString(), Qt::ISODate);
        if (g.id <= 0 || g.name.isEmpty() || g.target <= 0.0)
            continue;   // 跳过损坏条目而不是让整个文件作废
        g.saved = qBound(0.0, g.saved, g.target);
        goals_.append(g);
        nextId_ = qMax(nextId_, g.id + 1);
    }
    return true;
}

bool GoalManager::load()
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

bool GoalManager::save() const
{
    QSaveFile file(dataPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    return file.commit();
}

void GoalManager::seedDemo()
{
    goals_.clear();
    nextId_ = 1;

    // 示例数值与账本一样以 USD 为基准存储（界面默认按 ¥7.12 显示）。
    // 刻意铺出三种状态：进行中、需加把劲、已达成，方便演示。
    const QDate today = QDate::currentDate();
    auto addSeed = [this, today](const QString &name, double target, double saved,
                                 int days, const QString &note, int createdDaysAgo) {
        SavingsGoal g;
        g.id = nextId_++;
        g.name = name;
        g.target = target;
        g.saved = saved;
        g.deadline = today.addDays(days);
        g.note = note;
        g.enabled = true;
        g.created = today.addDays(-createdDaysAgo);
        goals_.append(g);
    };
    addSeed(QStringLiteral("应急储备金"), 3000.0, 1200.0, 180,
            QStringLiteral("六个月生活费的应急缓冲"), 60);
    addSeed(QStringLiteral("换新笔记本电脑"), 1500.0, 900.0, 90,
            QStringLiteral("写代码用的 16 寸新本"), 40);
    addSeed(QStringLiteral("日本旅行基金"), 4000.0, 300.0, 45,
            QStringLiteral("年底前出发的十天行程"), 20);
    addSeed(QStringLiteral("健身年卡"), 600.0, 600.0, 30,
            QStringLiteral("已经攒够，等开卡"), 30);
}
