#pragma once

#include <QWidget>

#include "Report.h"
#include "Widgets.h"

class QLabel;
class QVBoxLayout;

// ---------------------------------------------------------------------------
// 年度报告页（v3.0 新增）
//
// 职责边界：页面只做「展示 + 交互」，全部数字来自 ReportService::build
// 生成的 YearReport 快照（含 12 个月趋势、分类 Top5 与自动洞察），
// 页面自己不做任何统计运算。右上角可切换年份，并一键导出该年的 HTML 报表。
// ---------------------------------------------------------------------------
class ReportPage : public QWidget
{
    Q_OBJECT
public:
    explicit ReportPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;

private:
    void refresh();
    void shiftYear(int delta);
    void exportHtml();

    int year_ = 0;
    QLabel *yearLabel_ = nullptr;
    AmountText *income_ = nullptr;
    AmountText *expense_ = nullptr;
    AmountText *net_ = nullptr;
    QLabel *rateValue_ = nullptr;
    QLabel *metaLabel_ = nullptr;
    QLabel *yoyLabel_ = nullptr;
    TrendChart *trend_ = nullptr;
    DonutChart *donut_ = nullptr;
    QLabel *donutCaption_ = nullptr;
    QVBoxLayout *ranking_ = nullptr;
    QVBoxLayout *insights_ = nullptr;
};
