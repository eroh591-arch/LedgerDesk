#pragma once

// ---------------------------------------------------------------------------
// 手机端控件库（v4.0）
//
// 桌面端的 Card / SidebarButton / QTableWidget 都是为鼠标 + 大屏设计的：
// 卡片挂了 QGraphicsDropShadowEffect（每帧一次离屏合成，手机上滑动直接掉帧）、
// 7 列表格在 400dp 宽的竖屏上只能横向拖。所以手机端另起一套控件，
// 共同点是：无阴影、大触摸目标（≥ 48dp）、单列纵向排布。
// ---------------------------------------------------------------------------

#include "Icons.h"
#include "Model.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QColor>
#include <QStyledItemDelegate>
#include <QWidget>

class QLabel;
class QVBoxLayout;
class QHBoxLayout;
class QListWidget;

namespace Mobile {

// ---- 尺寸基准（dp）-------------------------------------------------------
constexpr int PagePad = 14;      // 页面左右留白
constexpr int CardRadius = 14;
constexpr int RowMinHeight = 56; // 可点行的最小高度，保证手指能点中
constexpr int NavHeight = 60;
constexpr int Gap = 10;          // 卡片之间的间距

QFont fontOf(int px, int weight = QFont::Normal);

// 无阴影圆角卡片：纯色填充 + 1px 描边。
class Card : public QWidget
{
    Q_OBJECT
public:
    explicit Card(QWidget *parent = nullptr);
    QVBoxLayout *body() const { return body_; }
    void setPadding(int l, int t, int r, int b);
    void setRadius(int r);

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QVBoxLayout *body_;
    int radius_ = CardRadius;
};

// 可点的列表行：左图标 + 标题/副标题 + 右侧数值 + 箭头。
class Row : public QAbstractButton
{
    Q_OBJECT
public:
    explicit Row(Icons::Kind kind, const QString &title, QWidget *parent = nullptr);

    void setTitle(const QString &text);
    void setSubtitle(const QString &text);
    void setValue(const QString &text, const QColor &color = Theme::Text);
    void setBadgeColor(const QColor &bg);
    void setShowChevron(bool on);
    void setDanger(bool on);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    Icons::Kind kind_;
    QString title_;
    QString subtitle_;
    QString value_;
    QColor valueColor_ = Theme::Text;
    QColor badge_ = Theme::accent();
    bool chevron_ = true;
    bool danger_ = false;
    bool pressed_ = false;
};

// 底部导航：5 个入口，中间是强调色的「记一笔」圆钮。
class BottomNav : public QWidget
{
    Q_OBJECT
public:
    explicit BottomNav(QWidget *parent = nullptr);
    void setCurrent(int index);
    QSize sizeHint() const override { return {360, NavHeight}; }

signals:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    QRectF itemRect(int i) const;
    int indexAt(const QPoint &pos) const;

    int current_ = 0;
    int hover_ = -1;
    int pressed_ = -1;
};

// 顶部栏：返回按钮 + 标题 + 右侧动作区。
class TopBar : public QWidget
{
    Q_OBJECT
public:
    explicit TopBar(const QString &title, bool showBack, QWidget *parent = nullptr);
    void setTitle(const QString &text);
    void setAction(QWidget *w);
    QSize sizeHint() const override { return {360, 52}; }

signals:
    void backRequested();

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QString title_;
    bool back_;
};

// 进度条：预算 / 储蓄目标共用，颜色由调用方按状态给。
class Bar : public QWidget
{
public:
    explicit Bar(QWidget *parent = nullptr);
    void setProgress(double ratio, const QColor &fill);
    QSize sizeHint() const override { return {200, 8}; }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    double ratio_ = 0.0;
    QColor fill_ = Theme::accent();
};

// 数字键盘弹层：手机上金额录入不该弹系统全键盘（占掉半屏还容易误触），
// 用自绘的 3x4 键盘，确认后返回 USD 基准金额，取消返回 -1。
double askAmount(QWidget *parent, const QString &title, const QString &subtitle,
                 double initialDisplay = 0.0, double maxDisplay = 1e12);

// 轻量确认框（替代 QMessageBox，圆角与主题一致）。
bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText = QStringLiteral("删除"));

// 分组标题（如「今天」「2026年12月」）。
QLabel *sectionLabel(const QString &text);

// 间距辅助：把内容装进可上下拖动的滚动区（安卓下接 QScroller）。
QWidget *scrollHost(QWidget *content);

// 空列表提示。
QLabel *emptyHint(const QString &text);

// 交易列表项的角色定义：同一个 QListWidget 里混排「日期分组头」和「交易行」，
// 比给每一行套一个 QWidget 轻得多（几百条记录时差别很明显）。
enum LedgerRole {
    RoleKind = Qt::UserRole + 1,   // 0 = 分组头，1 = 交易行
    RoleTitle,
    RoleSubtitle,
    RoleValue,
    RoleColor,
    RoleIcon,
    RoleSign                     // 金额正负：+1 收入 / -1 支出 / 0 转账
};

class LedgerDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit LedgerDelegate(QObject *parent = nullptr);
    void paint(QPainter *p, const QStyleOptionViewItem &opt,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
};

} // namespace Mobile
