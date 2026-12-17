#pragma once

#include <QWidget>

#include "Goal.h"
#include "Widgets.h"

class QLabel;
class QVBoxLayout;

// ---------------------------------------------------------------------------
// 储蓄目标页（v3.0 新增）
//
// 职责边界与预算页一致：页面只做「展示 + 交互」，一切数字（进度 / 还差 /
// 每月还需 / 预计达成日期 / 状态）都来自 GoalManager::evaluateAll 的快照，
// 页面自己不做业务运算。
// ---------------------------------------------------------------------------
class GoalsPage : public QWidget
{
    Q_OBJECT
public:
    explicit GoalsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuildCards();
    void addGoal();
    void editGoal(int id);
    void removeGoal(int id);
    void contribute(int id);
    void withdraw(int id);

    AmountText *targetAmount_ = nullptr;   // 启用目标的目标总额
    AmountText *savedAmount_ = nullptr;    // 启用目标的已存总额
    AmountText *remainAmount_ = nullptr;   // 还差多少
    QLabel *summaryLabel_ = nullptr;       // 条数与状态计数
    QLabel *capacityLabel_ = nullptr;      // 参考月结余能力
    QVBoxLayout *cardsBox_ = nullptr;      // 目标卡片容器（每次 refresh 重建）
    QWidget *emptyHint_ = nullptr;
};
