#pragma once

#include <QMainWindow>
#include <QString>
#include <QVector>

class QStackedWidget;
class SidebarButton;
class IconBadge;
class TransactionsPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    int pageCount() const;
    void showPage(int index);
    // 0 = 今天 / 1 = 本周 / 2 = 本月 / 3 = 今年：切到交易详情并按该周期筛选。
    void showPeriod(int period);

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void switchTo(int index);
    // 背景色调变了以后，重新算品牌图标、窗口图标与侧栏自绘色。
    void applyTint();

    QWidget *sidebar_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    TransactionsPage *transactions_ = nullptr;
    IconBadge *brandBadge_ = nullptr;
    QString tintKey_; // 上一次应用配色时的背景色，用来判断是否需要重刷
    QVector<SidebarButton *> nav_;
    int navFixed_ = 0; // 侧栏里除导航按钮外（品牌、分段标题、页脚、边距）占用的高度
};
