#pragma once

#include <QVector>
#include <QWidget>

#include "Model.h"
#include "Widgets.h"

class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QTableWidget;
class QToolButton;
class QVBoxLayout;

class DonutChart;
class SegmentedControl;
class TrendChart;
class DataExporter;
struct ExportFilter;

// ---------------------------------------------------------------------------
// 交易详情
// ---------------------------------------------------------------------------
class TransactionsPage : public QWidget
{
    Q_OBJECT
public:
    explicit TransactionsPage(QWidget *parent = nullptr);
    void addEntry();
    // 从概览页的周期卡跳转过来时，按指定时间范围筛选。
    void showRange(const QString &label, const DateRange &range);
    void clearRange();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuild();
    void updateSummary();
    void editSelected();
    void deleteSelected();
    void showMenu(const QPoint &pos);
    // v2.0 数据导出：两个槽构造不同派生导出器，共用 runExport 一个入口。
    void exportCsv();
    void exportJson();
    void exportHtml();   // v3.0：新增第三种格式，只多一个槽、不改导出骨架
    ExportFilter currentExportFilter() const;
    void runExport(DataExporter &exporter);

    QLineEdit *search_ = nullptr;
    QComboBox *typeFilter_ = nullptr;
    QComboBox *accountFilter_ = nullptr;
    QComboBox *categoryFilter_ = nullptr;
    QComboBox *monthFilter_ = nullptr;
    QWidget *rangeBox_ = nullptr;
    QLabel *rangeChip_ = nullptr;
    QToolButton *rangeClear_ = nullptr;
    QTableWidget *table_ = nullptr;
    QLabel *summary_ = nullptr;
    QVector<Transaction> rows_;
    QString rangeLabel_;
    DateRange range_;
    bool hasRange_ = false;
};

// ---------------------------------------------------------------------------
// 统计分析
// ---------------------------------------------------------------------------
class StatisticsPage : public QWidget
{
    Q_OBJECT
public:
    explicit StatisticsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuildRanking();

    SegmentedControl *kind_ = nullptr;
    DonutChart *donut_ = nullptr;
    QLabel *donutCaption_ = nullptr;
    QVBoxLayout *ranking_ = nullptr;
    TrendChart *trend_ = nullptr;
    QLabel *totalLabel_ = nullptr;
};

// ---------------------------------------------------------------------------
// 账户
// ---------------------------------------------------------------------------
class AccountsPage : public QWidget
{
    Q_OBJECT
public:
    explicit AccountsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    AmountText *assets_ = nullptr;
    AmountText *liabilities_ = nullptr;
    AmountText *netWorth_ = nullptr;
    QGridLayout *grid_ = nullptr;
    QVector<QWidget *> cards_;
};

// ---------------------------------------------------------------------------
// 基础数据：分类 / 标签 / 模板 / 定时交易
// ---------------------------------------------------------------------------
class CategoriesPage : public QWidget
{
    Q_OBJECT
public:
    explicit CategoriesPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void rebuildSection(TxType type);

    QVBoxLayout *expenseBox_ = nullptr;
    QVBoxLayout *incomeBox_ = nullptr;
};

class TagsPage : public QWidget
{
    Q_OBJECT
public:
    explicit TagsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QGridLayout *grid_ = nullptr;
};

class TemplatesPage : public QWidget
{
    Q_OBJECT
public:
    explicit TemplatesPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void editRow(int row);
    void useRow(int row);

    QTableWidget *table_ = nullptr;
    QVector<Template> rows_;
};

class ScheduledPage : public QWidget
{
    Q_OBJECT
public:
    explicit ScheduledPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void editRow(int row);

    QTableWidget *table_ = nullptr;
    QVector<Scheduled> rows_;
};

// ---------------------------------------------------------------------------
// 选项：设置 / 汇率数据 / 关于
// ---------------------------------------------------------------------------
class SettingsPage : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void applyBackground(const QColor &c);

    QWidget *preview_ = nullptr;
    QLabel *bgName_ = nullptr;
    QLabel *txCount_ = nullptr;
    QList<QToolButton *> swatches_;
    QColor pending_;
};

class RatesPage : public QWidget
{
    Q_OBJECT
public:
    explicit RatesPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();

    QVBoxLayout *list_ = nullptr;
    QComboBox *display_ = nullptr;
    QLabel *note_ = nullptr;
};

class AboutPage : public QWidget
{
    Q_OBJECT
public:
    explicit AboutPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void applyTint();

    class IconBadge *badge_ = nullptr;
};
