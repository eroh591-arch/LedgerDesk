#pragma once

#include <QWidget>
#include <QVector>

#include "Widgets.h"

class QLabel;
class QGridLayout;
class QComboBox;
class QPushButton;
class TrendChart;
class IconBadge;

class DashboardPage : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardPage(QWidget *parent = nullptr);

signals:
    void viewTransactionsRequested();
    void addTransactionRequested();
    // 0 = 今天 / 1 = 本周 / 2 = 本月 / 3 = 今年
    void periodTransactionsRequested(int period);

protected:
    void showEvent(QShowEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    void refresh();
    void relayout(bool narrow);
    // 背景色调变了以后，把内联样式与图标底色重新算一遍。
    void applyTint();

    struct PeriodCard {
        Card *card = nullptr;
        AmountText *expense = nullptr;
        AmountText *income = nullptr;
        QLabel *range = nullptr;
        QLabel *title = nullptr;
        IconBadge *badge = nullptr;
    };

    QLabel *monthTitle_ = nullptr;
    AmountText *monthExpense_ = nullptr;
    AmountText *monthIncome_ = nullptr;
    QLabel *accountsHint_ = nullptr;
    AmountText *assets_ = nullptr;
    AmountText *liabilities_ = nullptr;
    AmountText *netWorth_ = nullptr;
    TrendChart *chart_ = nullptr;
    QVector<PeriodCard> periods_;
    QGridLayout *grid_ = nullptr;
    Card *chartCard_ = nullptr;
    QWidget *canvas_ = nullptr;
    QComboBox *currency_ = nullptr;
    QPushButton *detail_ = nullptr;
    QVector<IconBadge *> statBadges_;
    bool narrow_ = false;
};
