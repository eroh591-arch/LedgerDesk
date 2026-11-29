#pragma once

#include <QWidget>

#include "Budget.h"
#include "Widgets.h"

class QComboBox;
class QLabel;
class QToolButton;
class QVBoxLayout;

// ---------------------------------------------------------------------------
// 预算管理页（v2.0 新增）
//
// 职责边界：页面只做「展示 + 交互」，一切数字（已花 / 剩余 / 使用率 /
// 状态 / 月末预测）都来自 BudgetManager::evaluateAll 的快照，
// 页面自己不做业务运算——这是本项目分层设计的落点之一。
// ---------------------------------------------------------------------------
class BudgetPage : public QWidget
{
    Q_OBJECT
public:
    explicit BudgetPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuildCards();
    void addBudget();
    void editBudget(int id);
    void removeBudget(int id);
    void shiftMonth(int delta);
    void applyThreshold(int index);

    QDate month_;                       // 当前查看的月份（任意月的 1 号）
    QComboBox *threshold_ = nullptr;    // 预警阈值：70% / 80% / 90%
    QLabel *monthLabel_ = nullptr;
    QLabel *summaryLabel_ = nullptr;
    QVBoxLayout *cardsBox_ = nullptr;   // 预算卡片容器（每次 refresh 重建）
    QWidget *emptyHint_ = nullptr;
};