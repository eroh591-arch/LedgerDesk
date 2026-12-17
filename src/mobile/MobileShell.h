#pragma once

// ---------------------------------------------------------------------------
// 手机端主壳（v4.0）
//
// 布局：QStackedWidget 装 5 个主页面 + 若干二级页面，底部固定 BottomNav。
// 二级页面（预算 / 目标 / 报告 / 基础数据 / 设置 / 汇率 / 关于）从「我的」
// 进去，顶部用 TopBar 的返回按钮退回，和主流记账 App 的导航习惯一致。
// ---------------------------------------------------------------------------

#include <QMainWindow>
#include <QVector>

class QStackedWidget;

namespace Mobile {

class BottomNav;
class TopBar;

class Shell : public QMainWindow
{
    Q_OBJECT
public:
    explicit Shell(QWidget *parent = nullptr);

    // 截图 / 自检用：切到指定主页面（0~4，与底部导航的下标一致）。
    void showTab(int index);
    // 截图 / 自检用：直接弹出「记一笔」对话框。
    void openQuickAdd();
    // 截图 / 自检用：直接打开第 index 个二级页面（顺序同 ProfilePage 的入口）。
    void openSubPageForShot(int index);

protected:
    // 安卓返回键：有二级页面就退一层，在主页面就退到后台而不是结束进程。
    void keyPressEvent(QKeyEvent *e) override;

private:
    // 把某个二级页面推到栈顶（自动补一个带返回按钮的 TopBar）。
    QWidget *wrapSubPage(const QString &title, QWidget *page, QWidget *action = nullptr);
    void pushSubPage(QWidget *page);
    void popSubPage();
    void activateTab(int index);

    QStackedWidget *stack_ = nullptr;
    BottomNav *nav_ = nullptr;
    QWidget *mainHost_ = nullptr;
    QStackedWidget *tabs_ = nullptr;
    class LedgerPage *ledger_ = nullptr;
    QVector<class QWidget *> subPageTemplates_;
    QVector<QWidget *> subPages_;
};

} // namespace Mobile
