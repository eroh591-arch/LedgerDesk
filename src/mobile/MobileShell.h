#pragma once

// ---------------------------------------------------------------------------
// 手机端主壳（v4.0）
//
// 结构：
//   root
//   ├─ stack（QStackedWidget）
//   │   ├─ mainHost = 4 个主页面 + BottomNav
//   │   └─ 11 个二级页（每个都是常驻的 SubPage，自己带顶栏）
//   └─ （没有别的层了——页面里不再新建 / 销毁控件）
//
// 二级页全部在构造时建好，之后只在栈里切换，所以不存在「退出时销毁、
// 再次进入时拿到悬空指针」这类问题；数据刷新由 SubPage::reload() 负责。
// ---------------------------------------------------------------------------

#include <QMainWindow>
#include <QVector>

class QStackedWidget;

namespace Mobile {

class BottomNav;
class DashboardPage;
class LedgerPage;
class ProfilePage;
class StatsPage;
class SubPage;

class Shell : public QMainWindow
{
    Q_OBJECT
public:
    explicit Shell(QWidget *parent = nullptr);

    // 自检 / 截图用：切到指定主页面（0 概览 / 1 账单 / 2 统计 / 3 我的）。
    void showTab(int index);
    // 自检 / 截图用：直接弹出「记一笔」。
    void openQuickAdd();
    // 自检 / 截图用：打开第 index 个二级页（顺序同 SubPageOrder）。
    void openSubPageForShot(int index);

protected:
    // 安卓返回键：二级页退一层，在主页面就退到后台而不是结束进程。
    void keyPressEvent(QKeyEvent *e) override;

private:
    void activateTab(int index);
    void openSub(int index);
    void closeSub();
    void editTransaction(int id);
    void useTemplate(int templateId);

    QStackedWidget *stack_ = nullptr;
    QStackedWidget *tabs_ = nullptr;
    BottomNav *nav_ = nullptr;
    QWidget *mainHost_ = nullptr;
    DashboardPage *dashboard_ = nullptr;
    LedgerPage *ledger_ = nullptr;
    StatsPage *stats_ = nullptr;
    ProfilePage *profile_ = nullptr;
    QVector<SubPage *> subs_;
    int openSub_ = -1;
};

} // namespace Mobile
