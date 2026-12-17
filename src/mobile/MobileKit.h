#pragma once

// ---------------------------------------------------------------------------
// 手机端控件库（v4.0）
//
// 设计目标：给拇指用的界面，不是把桌面布局缩小。整套控件遵守三条硬规则：
//   1. 任何可点的东西高度、宽度都不小于 44dp（Material 的触摸下限）；
//   2. 不用 QGraphicsDropShadowEffect——它每帧都要把控件画到离屏缓冲再合成，
//      一屏十几张卡片就是十几次离屏绘制，手机上滑动直接掉帧；卡片改 1px 描边；
//   3. 一个页面只留一个纵向滚动视口（嵌套滚动在触屏上会互相抢手势），
//      所以页面里的列表一律「按内容撑高 + 关掉自己的滚动条」，由外层滚动区统一滚；
//      胶囊组一律用网格换行，不用横向滚动条。
// 视觉风格参考主流记账 App：暖米画布、白色大圆角卡片、胶囊按钮、强调色圆钮。
// ---------------------------------------------------------------------------

#include "Icons.h"
#include "Model.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QColor>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QStyledItemDelegate>
#include <QVariant>
#include <QVector>
#include <QWidget>

#include <functional>

class QDialog;
class QHBoxLayout;
class QVBoxLayout;

namespace Mobile {

// ---- 尺寸基准（dp）-------------------------------------------------------
constexpr int PagePad = 14;    // 页面左右留白
constexpr int Gap = 12;        // 卡片间距
constexpr int CardRadius = 18; // 卡片圆角
constexpr int TouchMin = 44;   // 触摸目标下限
constexpr int RowHeight = 60;  // 列表行高

QFont fontOf(int px, int weight = QFont::Normal);

// 金额格式化——这三个函数不能混用，混用就是二次换算（曾把 55 元显示成 391.60）：
//   money()/moneyPlain() 收「USD 基准值」，由 Theme::money() 换算一次；
//   fmtDisplay()          收「已经是显示货币的数值」，只做千分位。
QString money(double base);
QString moneyPlain(double base);
QString fmtDisplay(double display);

// 把颜色朝白色混合，得到图标底、胶囊底这类浅色块（不透明，比半透明更好压字）。
QColor tintOf(const QColor &c, double towardWhite = 0.86);

// 圆角图标底：纯色填充 + 居中线性图标。
class Badge : public QWidget
{
public:
    explicit Badge(Icons::Kind kind, const QColor &color, int size = 40, int radius = 13,
                   QWidget *parent = nullptr);
    void setKind(Icons::Kind kind);
    void setColor(const QColor &color);
    QSize sizeHint() const override { return {size_, size_}; }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    Icons::Kind kind_;
    QColor color_;
    int size_;
    int radius_;
};

// 过长自动省略的文字：窄屏上宁可不显示全，也不能把整行撑宽。
class ElidedLabel : public QLabel
{
public:
    explicit ElidedLabel(int px, int weight, const QColor &color, QWidget *parent = nullptr);
    void setFullText(const QString &text);
    QString fullText() const { return full_; }
    void setAlign(Qt::Alignment a) { align_ = a; update(); }
    void setColor(const QColor &c);

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QString full_;
    QColor color_;
    Qt::Alignment align_ = Qt::AlignLeft | Qt::AlignVCenter;
};

// 纯图标按钮：返回 / 上一月 / 编辑 / 删除这类不需要文字的动作。
class IconButton : public QAbstractButton
{
    Q_OBJECT
public:
    explicit IconButton(Icons::Kind kind, const QColor &fg, int size = TouchMin,
                        QWidget *parent = nullptr);
    void setKind(Icons::Kind kind);
    void setColor(const QColor &c);
    void setMirrored(bool on) { mirrored_ = on; update(); }
    void setFilled(bool on) { filled_ = on; update(); }
    QSize sizeHint() const override { return {size_, size_}; }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    Icons::Kind kind_;
    QColor fg_;
    int size_;
    bool mirrored_ = false;
    bool filled_ = false;
    bool pressed_ = false;
};

// 白色圆角卡片；hero=true 时换成强调色渐变底（首页的大数字卡）。
class Card : public QWidget
{
    Q_OBJECT
public:
    explicit Card(QWidget *parent = nullptr, bool hero = false);
    QVBoxLayout *body() const { return body_; }
    void setPadding(int l, int t, int r, int b);
    void setRadius(int r);

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QVBoxLayout *body_;
    int radius_ = CardRadius;
    bool hero_ = false;
};

// 胶囊按钮：五种语义，统一样式与触摸尺寸。
enum class PillKind { Soft, Accent, Outline, Danger, Ghost };

class Pill : public QPushButton
{
    Q_OBJECT
public:
    explicit Pill(const QString &text, PillKind kind = PillKind::Soft,
                  QWidget *parent = nullptr);
    void setKind(PillKind kind);
    PillKind kind() const { return kind_; }
    void setCapsule(bool on) { capsule_ = on; restyle(); }

private:
    void restyle();
    PillKind kind_ = PillKind::Soft;
    bool capsule_ = false;
};

// 分区标题：左侧粗体标题 + 右侧可选的「管理 ›」链接。
class SectionHeader : public QWidget
{
    Q_OBJECT
public:
    explicit SectionHeader(const QString &title, QWidget *parent = nullptr);
    void setLink(const QString &text, const std::function<void()> &onClick);

private:
    QHBoxLayout *row_ = nullptr;
};

// 分段选择器（支出 / 收入 / 转账）：整条可点，当前项是强调色胶囊。
class Segmented : public QWidget
{
    Q_OBJECT
public:
    explicit Segmented(const QStringList &items, QWidget *parent = nullptr);
    void setCurrentIndex(int index);
    int currentIndex() const { return current_; }

signals:
    void currentChanged(int index);

private:
    void restyle();
    QStringList items_;
    QVector<Pill *> buttons_;
    int current_ = 0;
};

// 胶囊组：按网格换行（不用横向滚动——嵌套滚动会抢走纵向滑动的手势）。
// 单选时 currentValue() 给出选中值；多选时用 selectedValues()。
class ChipGroup : public QWidget
{
    Q_OBJECT
public:
    ChipGroup(const QStringList &labels, const QVector<QVariant> &values, int columns = 3,
              QWidget *parent = nullptr);
    void setMulti(bool on) { multi_ = on; }
    void setCurrentValue(const QVariant &value);
    void setCurrentValues(const QVector<QVariant> &values);
    QVariant currentValue() const;
    QVector<QVariant> selectedValues() const;

signals:
    void changed();

private:
    void restyle();
    QStringList labels_;
    QVector<QVariant> values_;
    QVector<Pill *> buttons_;
    QVector<bool> checked_;
    bool multi_ = false;
};

// 可点的列表行：图标底 + 标题 / 副标题 + 右侧数值 + 可选操作区 + 可选箭头。
// 点整行触发 clicked()；操作区里的按钮各自独立响应。
class Row : public QAbstractButton
{
    Q_OBJECT
public:
    explicit Row(Icons::Kind kind, const QString &title, QWidget *parent = nullptr);

    void setTitle(const QString &text);
    void setSubtitle(const QString &text);
    // 右侧金额。金额在行内永远不省略：宁可让标题省略，也不能出现「¥17,097…」。
    void setValue(const QString &text, const QColor &color = Theme::Text);
    void setBadgeColor(const QColor &color);
    void setShowChevron(bool on);
    void setShowBadge(bool on);
    void addAction(QWidget *w);

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    Badge *badge_ = nullptr;
    ElidedLabel *title_ = nullptr;
    ElidedLabel *sub_ = nullptr;
    QLabel *value_ = nullptr;
    QHBoxLayout *actions_ = nullptr;
    QWidget *chevron_ = nullptr;
    bool pressed_ = false;
};

// ‹ 2026年12月 ›：月份 / 年份切换条。
class StepBar : public QWidget
{
    Q_OBJECT
public:
    explicit StepBar(QLabel **label, const std::function<void(int)> &onStep,
                     QWidget *parent = nullptr);
};

// 底部导航：5 个入口，中间是强调色的「记一笔」圆钮。
class BottomNav : public QWidget
{
    Q_OBJECT
public:
    explicit BottomNav(QWidget *parent = nullptr);
    void setCurrent(int index);
    QSize sizeHint() const override { return {360, 64}; }

signals:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    QRectF itemRect(int i) const;
    int indexAt(const QPoint &pos) const;

    int current_ = 0;
    int pressed_ = -1;
};

// 顶栏：返回按钮 + 标题 + 右侧动作区（二级页用）。
class TopBar : public QWidget
{
    Q_OBJECT
public:
    explicit TopBar(const QString &title, bool showBack, QWidget *parent = nullptr);
    void setTitle(const QString &text);
    void setAction(QWidget *w);

signals:
    void backRequested();

private:
    ElidedLabel *title_ = nullptr;
    QHBoxLayout *actions_ = nullptr;
};

// 进度条：预算 / 储蓄目标 / 分类占比共用。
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

// 弹层可用尺寸：安卓上取屏幕可用区域；桌面自检（LEDGERDESK_PHONE=1）时
// 取那个小窗口的大小，否则弹层会按 1920 宽的显示器铺开，截图完全失真。
QSize sheetSize(QWidget *parent);

// 数字键盘弹层：手机上录金额不弹系统全键盘（占半屏还容易误触）。
// 返回「显示货币」金额，取消返回 -1。
double askAmount(QWidget *parent, const QString &title, const QString &subtitle,
                 double initialDisplay = 0.0, double maxDisplay = 1e12);

// 轻量确认框 / 提示框（替代 QMessageBox）。
// 整屏铺一层半透明遮罩，卡片居中——和桌面端「浮在窗口中央」的小框不同：
// 手机上表单一律是整屏的，如果确认框也是整屏白底、又没有遮罩，
// 它会和底下的表单混成一片，用户分不清现在点的是表单还是确认框。
bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText = QStringLiteral("删除"));
void notice(QWidget *parent, const QString &title, const QString &text);

// 单选弹层：标题 + 一列可点行（当前项打勾）。返回选中的值，取消返回空 QVariant。
QVariant pickOne(QWidget *parent, const QString &title, const QStringList &labels,
                 const QVector<QVariant> &values, const QVariant &current);

QLabel *sectionLabel(const QString &text);
QLabel *emptyHint(const QString &text);

// 按最终宽度把高度算死的自动换行标签。
//
// 弹层的高度来自布局的 sizeHint，而 sizeHint 是在「还不知道标签最终多宽」时算的，
// 自动换行的标签因此会被算矮一截，文字上下各被裁掉半行。滚动区里的同类标签没这问题
// （QScrollArea 会先定宽再让布局重算），所以只有弹层需要它。
QLabel *wrappedLabel(const QString &text, int px, const QColor &color, int contentWidth);

// 画布上色。不能用 content->setStyleSheet("background:...")——没带选择器的样式表
// 会作用到这个控件下的所有子控件，把每个 QLabel 都刷成米色块。
// 打上 ldCanvas 标记，背景色调变了以后 refreshCanvas() 能找到它们重刷。
void applyCanvas(QWidget *w);
void refreshCanvas(QWidget *root);

// 纵向滚动容器：安卓下接 QScroller，带惯性。
//
// 触屏滚动只靠 QScroller 就够：手指落在子控件上时，子控件不接收触摸事件，
// 事件会冒泡到 viewport，QScroller 因此能看到完整的按下 / 移动 / 抬起；
// 一旦超过拖动阈值，QScroller 会给按下的控件补一个「点在控件外」的鼠标释放，
// 所以拖动不会误触发点击。不需要自己写手势转发——自己写反而容易把点击也吞掉。
QWidget *scrollHost(QWidget *content);

// 把列表撑到内容高度并关掉它自己的滚动条。
// 列表嵌在页面滚动区里，如果它自己还能滚，触屏上就是两层滚动互相抢手势
// （手指在列表上拖，滚的是列表而不是页面，滚到头就卡住）。所以一律交给外层滚。
void fitList(QListWidget *list);

// 手机端追加的全局样式：把下拉项、菜单项、滚动条这些桌面尺寸放大到手指能点中。
QString mobileStyleSheet();

// 桌面样式表 + 手机追加样式（main.cpp 在手机模式下应用这一份）。
QString phoneStyleSheet();

// 交易列表项的角色：同一个 QListWidget 里混排「日期分组头」和「交易行」，
// 比给每一行套一个 QWidget 轻得多（几百条流水时差别明显）。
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
