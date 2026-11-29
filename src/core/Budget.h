#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>
#include <QVector>

// 时间范围（闭区间）。定义放在最底层的 Budget.h，Model.h 会包含本头文件，
// 全项目共用这一个别名，避免 Budget ↔ Model 相互包含。
using DateRange = QPair<QDateTime, QDateTime>;

// ---------------------------------------------------------------------------
// 预算管理（v2.0 新增业务层）
//
// 设计说明：
//   * Budget 是一条预算记录（纯数据），限额 limit 与账本一致，以 USD 为基准存储；
//   * BudgetManager 是业务规则类：负责预算的增删改查、执行进度计算、
//     状态分级（正常 / 预警 / 超支）、月末线性外推预测，以及 JSON 序列化。
//     它不依赖任何 UI，可以脱离界面做单元测试（见 tests/test_budget.cpp）。
//   * 预算分两种范围：总预算（categoryId == 0，统计全部支出）与
//     分类预算（categoryId > 0，只统计该分类的支出）。两种范围可并存，
//     一笔支出会同时计入总预算和它所属的分类预算。
// ---------------------------------------------------------------------------

// 预算执行状态：按「已用 / 限额」的比例分级。
enum class BudgetStatus {
    Idle,       // 未设限额（limit <= 0），不参与预警
    Normal,     // 使用率 < 预警阈值（默认 80%）
    Warning,    // 预警阈值 <= 使用率 < 100%
    Over        // 使用率 >= 100%，已超支
};

QString budgetStatusLabel(BudgetStatus s);   // 未设限额 / 正常 / 预警 / 超支

struct Budget {
    int id = 0;
    QString name;                       // 预算名称（如「餐饮月度预算」）
    int categoryId = 0;                 // 0 = 总预算；> 0 = 分类预算
    double limit = 0.0;                 // 月度限额，USD 基准
    bool enabled = true;                // 停用后不再参与统计与预警
    QDate created;                      // 创建日期（用于报表展示）
};

// 一条预算在某个月份的执行快照：由 BudgetManager::evaluate 计算，
// 页面只负责展示，不再自己算数——业务规则集中在 Manager 一处。
struct BudgetProgress {
    Budget budget;
    double spent = 0.0;                 // 当月已花（USD 基准）
    double remaining = 0.0;             // 剩余 = 限额 - 已花（可为负）
    double ratio = 0.0;                 // 使用率 = 已花 / 限额（0 表示未设限额）
    double projected = 0.0;             // 按当前节奏线性外推的月末总支出
    BudgetStatus status = BudgetStatus::Idle;
    int daysElapsed = 0;                // 统计窗口内已过去的天数（含今天）
    int daysTotal = 0;                  // 统计窗口总天数（当月天数）
};

class BudgetManager
{
public:
    BudgetManager() = default;

    // ---- 增删改查 ----------------------------------------------------------
    // 返回新 id；name 去掉首尾空白后不能为空，limit 不能为负，否则返回 0。
    int add(const Budget &b);
    bool update(const Budget &b);
    bool remove(int id);
    const Budget *find(int id) const;
    const QList<Budget> &budgets() const { return budgets_; }
    int count() const { return budgets_.size(); }
    void clear();

    // 同一分类只允许一条预算（总预算也视为一个「分类 0」），停用的也占位，
    // 避免「两条同范围预算、启用哪条算哪条」的口径漂移。
    // 添加 / 修改时用它可以给出明确的报错，而不是悄悄出现两条口径冲突的预算。
    bool conflicts(int categoryId, int excludeId = 0) const;

    // ---- 业务规则 ----------------------------------------------------------
    // 预警阈值（0.5 ~ 0.95，默认 0.8）：使用率达到它就进入 Warning。
    void setWarnThreshold(double t);
    double warnThreshold() const { return warnThreshold_; }

    // 计算某条预算在 month 所在月份的执行情况。
    // today 参数是为了单元测试能固定「今天」；默认取系统日期。
    // 规则：
    //   * 只统计 TxType::Expense；转账 / 收入不算支出；
    //   * 未来月份 spent = 0；当前月统计到 today 为止；历史月统计整月；
    //   * projected = spent / daysElapsed * daysTotal（历史月即实际值）；
    //   * status 由 ratio 与 warnThreshold_ 分级得出。
    BudgetProgress evaluate(const Budget &b, const QDate &month,
                            const QDate &today = QDate::currentDate()) const;

    // 批量计算：按「超支 > 预警 > 正常 > 未设限额」排序，同级按使用率降序。
    QVector<BudgetProgress> evaluateAll(const QDate &month,
                                        const QDate &today = QDate::currentDate()) const;

    // 汇总一行字：启用预算数 / 总限额 / 总已花 / 超支条数（都按 USD 基准）。
    struct Summary {
        int active = 0;
        int over = 0;
        int warning = 0;
        double totalLimit = 0.0;
        double totalSpent = 0.0;
    };
    Summary summarize(const QDate &month,
                      const QDate &today = QDate::currentDate()) const;

    // ---- 持久化 ------------------------------------------------------------
    // 与 Store 的账本文件分开存（budgets.json），互不影响：
    // 老版本账本文件不需要迁移，v1.0 的数据可以直接被 v2.0 打开。
    bool load();
    bool save() const;
    QString dataPath() const;

    // 序列化接口独立出来，单元测试可以不碰磁盘直接验证往返一致性。
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject &root);

    // 首次运行时铺一组与示例账本匹配的预算，让界面开箱即有内容。
    void seedDemo();

private:
    static double spentIn(const Budget &b, const DateRange &range);

    QList<Budget> budgets_;
    int nextId_ = 1;
    double warnThreshold_ = 0.8;
};