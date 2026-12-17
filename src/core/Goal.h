#pragma once

#include <QDate>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVector>

// ---------------------------------------------------------------------------
// 储蓄目标管理（v3.0 新增业务层）
//
// 设计说明：
//   * SavingsGoal 是一条储蓄目标（纯数据）：目标金额 target 与已存金额 saved
//     与账本一致，以 USD 为基准存储；
//   * GoalManager 是业务规则类：负责目标的增删改查、存入 / 取出、进度计算、
//     状态分级（进行中 / 需加把劲 / 已逾期 / 已达成 / 已停用）与达成日期外推，
//     以及 JSON 序列化。它不依赖任何 UI，可以脱离界面做单元测试。
//   * 与预算一样，目标独立存于 goals.json，老版本账本文件不需要迁移。
// ---------------------------------------------------------------------------

// 目标状态：按「进度 + 期限 + 月结余能力」分级。
enum class GoalStatus {
    OnTrack,    // 进行中：按当前节奏可以在截止日前完成
    Behind,     // 需加把劲：每月需要存入的金额超过近几个月平均月结余
    Overdue,    // 已逾期：过了截止日期仍未存够
    Done,       // 已达成：已存 >= 目标
    Paused      // 已停用：不参与预警与汇总
};

QString goalStatusLabel(GoalStatus s);   // 进行中 / 需加把劲 / 已逾期 / 已达成 / 已停用

struct SavingsGoal {
    int id = 0;
    QString name;
    double target = 0.0;        // 目标金额，USD 基准
    double saved = 0.0;         // 已存金额，USD 基准
    QDate deadline;             // 截止日期
    QString note;               // 备注（如用途说明）
    bool enabled = true;        // 停用后不参与预警与汇总
    QDate created;              // 创建日期（用于按存入速度外推）
};

// 一条目标在某天的执行快照：由 GoalManager::evaluate 计算，
// 页面只负责展示，不再自己算数。
struct GoalProgress {
    SavingsGoal goal;
    double saved = 0.0;             // 已存（USD 基准）
    double remaining = 0.0;         // 还差多少 = max(0, 目标 - 已存)
    double ratio = 0.0;             // 进度 = 已存 / 目标
    int daysLeft = 0;               // 距截止日期的天数（负数为已逾期）
    double requiredMonthly = 0.0;   // 按期完成每月还需存入（USD 基准）
    double monthlyCapacity = 0.0;   // 参考月结余能力（近几个月平均，USD 基准）
    QDate projectedDate;            // 按当前存入节奏外推的达成日期
    bool canProject = false;        // 没有存入记录时无法外推
    GoalStatus status = GoalStatus::OnTrack;
};

class GoalManager
{
public:
    GoalManager() = default;

    // ---- 增删改查 ----------------------------------------------------------
    // 返回新 id；name 去掉首尾空白后不能为空，target 必须 > 0，
    // deadline 必须有效且不早于 created，否则返回 0。
    int add(const SavingsGoal &g);
    bool update(const SavingsGoal &g);
    bool remove(int id);
    const SavingsGoal *find(int id) const;
    const QList<SavingsGoal> &goals() const { return goals_; }
    int count() const { return goals_.size(); }
    void clear();

    // 同名目标只允许一条，避免列表里出现两条一模一样的卡片。
    bool conflicts(const QString &name, int excludeId = 0) const;

    // ---- 业务规则 ----------------------------------------------------------
    // 存入 / 取出（金额 USD 基准，必须 > 0）：返回实际变动的金额。
    // 存入不会超过目标金额；取出不会超过已存金额；已达成时存入返回 0。
    double contribute(int id, double amount);
    double withdraw(int id, double amount);

    // 计算某条目标在 today 这天的执行情况。
    // today 参数是为了单元测试能固定「今天」；默认取系统日期。
    // 规则：
    //   * ratio = saved / target；remaining = max(0, target - saved)；
    //   * 已达成（saved >= target）→ Done；停用 → Paused；
    //   * 过了截止日期仍未达成 → Overdue；
    //   * 每月所需 = remaining / (daysLeft / 30.44)，若它大于参考月结余
    //     monthlyCapacity（> 0 时才比较）→ Behind；否则 OnTrack；
    //   * 按创建以来的平均存入速度外推达成日期（没有存入记录则无法外推）。
    GoalProgress evaluate(const SavingsGoal &g, const QDate &today = QDate::currentDate(),
                          double monthlyCapacity = 0.0) const;

    // 批量计算：按「已逾期 > 需加把劲 > 进行中 > 已达成 > 已停用」排序，
    // 同级按剩余天数升序（越紧急越靠前）。
    QVector<GoalProgress> evaluateAll(const QDate &today = QDate::currentDate(),
                                      double monthlyCapacity = 0.0) const;

    struct Summary {
        int total = 0;          // 目标总数（含停用）
        int active = 0;         // 进行中（OnTrack）
        int behind = 0;         // 需加把劲
        int overdue = 0;        // 已逾期
        int done = 0;           // 已达成
        double totalTarget = 0.0;   // 启用目标的目标总额
        double totalSaved = 0.0;    // 启用目标的已存总额
    };
    Summary summarize(const QDate &today = QDate::currentDate(),
                      double monthlyCapacity = 0.0) const;

    double totalTarget() const;   // 启用目标的目标总额
    double totalSaved() const;    // 启用目标的已存总额

    // ---- 持久化 ------------------------------------------------------------
    bool load();
    bool save() const;
    QString dataPath() const;
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject &root);

    // 首次运行时铺一组示例目标，让界面开箱即有内容。
    void seedDemo();

private:
    QList<SavingsGoal> goals_;
    int nextId_ = 1;
};
