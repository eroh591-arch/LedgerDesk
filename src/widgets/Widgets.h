#pragma once

#include "Icons.h"
#include "Model.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QColor>
#include <QWidget>
#include <QVector>

class QLabel;
class QVBoxLayout;
class QPushButton;
class QToolButton;

// White rounded surface that carries the dashboard cards.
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
    int radius_ = 16;
};

class IconBadge : public QWidget
{
public:
    IconBadge(Icons::Kind kind, const QColor &bg, const QColor &fg, int size = 44,
              int radius = 12, QWidget *parent = nullptr);
    void setKind(Icons::Kind kind);
    void setColors(const QColor &bg, const QColor &fg);
    QSize sizeHint() const override { return {size_, size_}; }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    Icons::Kind kind_;
    QColor bg_;
    QColor fg_;
    int size_;
    int radius_;
};

// Currency amount with a smaller superscript-ish symbol, matching the reference.
class AmountText : public QWidget
{
public:
    explicit AmountText(QWidget *parent = nullptr);
    void setAmount(double v);
    double amount() const { return amount_; }
    void setColor(const QColor &c);
    void setPixelSize(int px);
    void setShowSymbol(bool on);
    void setDecimals(int d);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    double amount_ = 0.0;
    QColor color_ = Theme::Text;
    int px_ = 30;
    bool showSymbol_ = true;
    int decimals_ = 2;
};

class SidebarButton : public QAbstractButton
{
    Q_OBJECT
public:
    SidebarButton(Icons::Kind kind, const QString &text, QWidget *parent = nullptr);
    void setActive(bool active);
    bool isActive() const { return active_; }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    Icons::Kind kind_;
    bool active_ = false;
    bool hover_ = false;
};

class SectionTitle : public QWidget
{
public:
    explicit SectionTitle(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override { return {180, 34}; }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QString text_;
};

class TrendChart : public QWidget
{
    Q_OBJECT
public:
    struct Item {
        QString label;
        double income = 0.0;
        double expense = 0.0;
    };
    explicit TrendChart(QWidget *parent = nullptr);
    void setItems(const QVector<Item> &items);
    QSize minimumSizeHint() const override { return {320, 220}; }

protected:
    void paintEvent(QPaintEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    QVector<Item> items_;
    int hover_ = -1;
};

class DonutChart : public QWidget
{
public:
    struct Slice {
        QString label;
        double value = 0.0;
        QColor color;
    };
    explicit DonutChart(QWidget *parent = nullptr);
    void setSlices(const QVector<Slice> &slices, const QString &centerTitle,
                   const QString &centerSub);
    QSize minimumSizeHint() const override { return {190, 190}; }

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QVector<Slice> slices_;
    QString title_;
    QString sub_;
};

class SegmentedControl : public QWidget
{
    Q_OBJECT
public:
    explicit SegmentedControl(const QStringList &items, QWidget *parent = nullptr);
    void setCurrentIndex(int index);
    int currentIndex() const { return current_; }
    QSize sizeHint() const override { return {220, 34}; }

signals:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    int indexAt(const QPoint &pos) const;
    QStringList items_;
    int current_ = 0;
    int hover_ = -1;
};

class ColorPicker : public QWidget
{
    Q_OBJECT
public:
    explicit ColorPicker(QWidget *parent = nullptr);
    void setColor(const QColor &c);
    QColor color() const { return current_; }
    QSize sizeHint() const override;

signals:
    void colorChanged(const QColor &c);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;

private:
    int indexAt(const QPoint &pos) const;
    QColor colorAt(int i) const;
    int rows() const { return (palette_.size() + perRow_ - 1) / perRow_; }
    QVector<QColor> palette_;
    QColor current_;
    int cell_ = 30;      // 每格边长（dp）
    int perRow_ = 12;    // 每行几个
};

// ---------------------------------------------------------------------------
// 预算执行进度条（v2.0）：轨道 + 阈值刻度 + 按状态着色的填充。
// 超支时填充封顶铺满整条轨道（比例本身可以 >100%，用数字表达）。
// ---------------------------------------------------------------------------
class BudgetBar : public QWidget
{
    Q_OBJECT
public:
    explicit BudgetBar(QWidget *parent = nullptr);
    void setProgress(double ratio, double threshold, BudgetStatus status);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    double ratio_ = 0.0;
    double threshold_ = 0.8;
    BudgetStatus status_ = BudgetStatus::Idle;
};

// ---------------------------------------------------------------------------
// GoalBar —— 储蓄目标进度条（v3.0）
//
// 与 BudgetBar 一样只负责画：轨道、按目标状态着色的填充与一条淡淡的
// 完成刻度。状态由 GoalManager::evaluate 算好传入，控件不做业务判断。
// ---------------------------------------------------------------------------
class GoalBar : public QWidget
{
    Q_OBJECT
public:
    explicit GoalBar(QWidget *parent = nullptr);
    void setProgress(double ratio, GoalStatus status);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    double ratio_ = 0.0;
    GoalStatus status_ = GoalStatus::OnTrack;
};

// ---------------------------------------------------------------------------
// Small factory helpers shared by every page.
// ---------------------------------------------------------------------------
QLabel *makeLabel(const QString &text, int px, const QColor &color = Theme::Text,
                  int weight = QFont::Normal);
QWidget *makePageHeader(const QString &title, const QString &subtitle, QWidget *right = nullptr);
QPushButton *makePrimaryButton(const QString &text, Icons::Kind icon = Icons::Kind::Plus);
QPushButton *makeOutlineButton(const QString &text, Icons::Kind icon = Icons::Kind::Plus);
QToolButton *makeIconButton(Icons::Kind kind, const QColor &color, int buttonSize = 30,
                            int iconSize = 18);
QLabel *makeChip(const QString &text, const QColor &fg, const QColor &bg);
QWidget *makeScrollPage(QWidget *content);
void clearLayout(QLayout *layout);
QString monthDayText(const QDate &d);   // 10月4日
QString rangeText(const DateRange &r);  // 9月28日 - 10月4日
