#include "ReportPage.h"

#include "Export.h"
#include "Icons.h"
#include "Theme.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QToolButton>
#include <QTransform>
#include <QVBoxLayout>

namespace {

QLabel *mutedLabel(const QString &text, int px = 12)
{
    return makeLabel(text, px, Theme::TextDim);
}

QLabel *dot(const QColor &c, int size = 10)
{
    auto *l = new QLabel;
    l->setFixedSize(size, size);
    l->setStyleSheet(QStringLiteral("background:%1; border-radius:%2px;")
                         .arg(c.name())
                         .arg(size / 2));
    return l;
}

} // namespace

ReportPage::ReportPage(QWidget *parent) : QWidget(parent)
{
    year_ = QDate::currentDate().year();

    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    // 头部右侧：年份切换 + 导出 HTML 报表。
    auto *headerRight = new QWidget;
    auto *hr = new QHBoxLayout(headerRight);
    hr->setContentsMargins(0, 0, 0, 0);
    hr->setSpacing(8);
    auto *prev = makeIconButton(Icons::Kind::ChevronRight, Theme::TextDim, 28, 15);
    prev->setIcon(QIcon(Icons::pixmap(Icons::Kind::ChevronRight, Theme::TextDim, 30)
                            .transformed(QTransform().scale(-1, 1))));
    prev->setToolTip(QStringLiteral("上一年"));
    auto *next = makeIconButton(Icons::Kind::ChevronRight, Theme::TextDim, 28, 15);
    next->setToolTip(QStringLiteral("下一年"));
    connect(prev, &QToolButton::clicked, this, [this] { shiftYear(-1); });
    connect(next, &QToolButton::clicked, this, [this] { shiftYear(+1); });
    yearLabel_ = makeLabel(QString(), 15, Theme::Text, QFont::DemiBold);
    yearLabel_->setMinimumWidth(80);
    yearLabel_->setAlignment(Qt::AlignCenter);
    hr->addWidget(prev);
    hr->addWidget(yearLabel_);
    hr->addWidget(next);
    hr->addSpacing(10);
    auto *exportBtn = makeOutlineButton(QStringLiteral("导出 HTML 报表"), Icons::Kind::Folder);
    connect(exportBtn, &QPushButton::clicked, this, &ReportPage::exportHtml);
    hr->addWidget(exportBtn);
    outer->addWidget(makePageHeader(QStringLiteral("年度报告"),
                                    QStringLiteral("把一年的收支浓缩成一页体检报告，自动生成洞察"), headerRight));

    // 汇总卡：收入 / 支出 / 净结余 / 储蓄率 四个大数字 + 两行说明。
    auto *sumCard = new Card;
    sumCard->setPadding(20, 16, 20, 16);
    auto *sumRow = new QHBoxLayout;
    sumRow->setSpacing(26);
    auto statBlock = [](const QString &title, const QColor &color, AmountText **out) {
        auto *box = new QWidget;
        auto *bv = new QVBoxLayout(box);
        bv->setContentsMargins(0, 0, 0, 0);
        bv->setSpacing(3);
        bv->addWidget(makeLabel(title, 12, Theme::TextDim));
        auto *amount = new AmountText;
        amount->setPixelSize(22);
        amount->setColor(color);
        bv->addWidget(amount);
        *out = amount;
        return box;
    };
    sumRow->addWidget(statBlock(QStringLiteral("全年收入"), Theme::Text, &income_));
    sumRow->addWidget(statBlock(QStringLiteral("全年支出"), Theme::Text, &expense_));
    sumRow->addWidget(statBlock(QStringLiteral("净结余"), Theme::Text, &net_));

    auto *rateBox = new QWidget;
    auto *rv = new QVBoxLayout(rateBox);
    rv->setContentsMargins(0, 0, 0, 0);
    rv->setSpacing(3);
    rv->addWidget(makeLabel(QStringLiteral("储蓄率"), 12, Theme::TextDim));
    rateValue_ = new QLabel(QStringLiteral("—"));
    rateValue_->setFont(Theme::uiFont(22, QFont::DemiBold));
    rateValue_->setStyleSheet(QStringLiteral("color:%1; background:transparent;").arg(Theme::Text.name()));
    rv->addWidget(rateValue_);
    sumRow->addWidget(rateBox);
    sumRow->addStretch(1);
    sumCard->body()->addLayout(sumRow);

    auto *metaRow = new QHBoxLayout;
    metaRow->setSpacing(18);
    metaLabel_ = mutedLabel(QString());
    yoyLabel_ = mutedLabel(QString());
    metaRow->addWidget(metaLabel_);
    metaRow->addStretch(1);
    metaRow->addWidget(yoyLabel_);
    sumCard->body()->addLayout(metaRow);
    outer->addWidget(sumCard);

    // 12 个月收支趋势。
    auto *trendCard = new Card;
    trendCard->setPadding(20, 18, 20, 16);
    auto *trendHead = new QHBoxLayout;
    trendHead->addWidget(makeLabel(QStringLiteral("12 个月收支趋势"), 15, Theme::Text, QFont::DemiBold));
    trendHead->addStretch();
    trendHead->addWidget(mutedLabel(QStringLiteral("收入与支出按月对比")));
    trendCard->body()->addLayout(trendHead);
    trend_ = new TrendChart;
    trend_->setMinimumHeight(260);
    trendCard->body()->addWidget(trend_, 1);
    outer->addWidget(trendCard);

    // 支出构成（环形图） + 分类排行。
    auto *mid = new QHBoxLayout;
    mid->setSpacing(18);

    auto *donutCard = new Card;
    donutCard->setPadding(20, 18, 20, 18);
    donutCard->body()->addWidget(makeLabel(QStringLiteral("支出构成"), 15, Theme::Text, QFont::DemiBold));
    donutCaption_ = mutedLabel(QString());
    donutCard->body()->addWidget(donutCaption_);
    donut_ = new DonutChart;
    donut_->setMinimumHeight(240);
    donutCard->body()->addWidget(donut_, 1);
    donutCard->setMinimumWidth(340);
    mid->addWidget(donutCard, 10);

    auto *rankCard = new Card;
    rankCard->setPadding(20, 18, 20, 18);
    rankCard->body()->addWidget(makeLabel(QStringLiteral("支出分类排行 Top 5"), 15, Theme::Text, QFont::DemiBold));
    ranking_ = new QVBoxLayout;
    ranking_->setSpacing(14);
    rankCard->body()->addLayout(ranking_);
    rankCard->body()->addStretch();
    mid->addWidget(rankCard, 21);
    outer->addLayout(mid);

    // 自动洞察。
    auto *insightCard = new Card;
    insightCard->setPadding(20, 18, 20, 18);
    insightCard->body()->addWidget(makeLabel(QStringLiteral("年度洞察"), 15, Theme::Text, QFont::DemiBold));
    insights_ = new QVBoxLayout;
    insights_->setSpacing(9);
    insightCard->body()->addLayout(insights_);
    outer->addWidget(insightCard);

    outer->addStretch(1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &ReportPage::refresh);
}

void ReportPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void ReportPage::shiftYear(int delta)
{
    year_ += delta;
    refresh();
}

void ReportPage::exportHtml()
{
    ExportFilter f;
    f.hasRange = true;
    f.range = Store::yearRange(year_);   // 只导出当前年份的全部流水
    HtmlExporter exporter(f);

    const QString suggested = QStringLiteral("LedgerDesk-%1-年度报表.html").arg(year_);
    QString suggestedPath = suggested;
#ifdef Q_OS_ANDROID
    suggestedPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                    + QLatin1Char('/') + suggested;
#endif
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出为%1").arg(exporter.formatName()), suggestedPath,
        QStringLiteral("%1 (*.%2)").arg(exporter.formatName(), exporter.fileSuffix()));
    if (path.isEmpty())
        return;
    const ExportResult r = exporter.exportToFile(path);
    if (r.ok) {
        QMessageBox::information(this, QStringLiteral("导出完成"),
                                 QStringLiteral("已导出 %1 条记录到\n%2").arg(r.rows).arg(path));
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"), r.error);
    }
}

void ReportPage::refresh()
{
    Store *s = Store::instance();
    const YearReport r = ReportService::build(*s, year_);

    yearLabel_->setText(QStringLiteral("%1 年").arg(year_));
    income_->setAmount(r.income);
    expense_->setAmount(r.expense);
    net_->setAmount(r.net);
    net_->setColor(r.net >= 0 ? Theme::Text : QColor(0xB0, 0x3A, 0x3E));
    rateValue_->setText(r.income > 0.0
                            ? QStringLiteral("%1%").arg(QString::number(r.savingsRate * 100.0, 'f', 1))
                            : QStringLiteral("—"));

    metaLabel_->setText(QStringLiteral("共 %1 笔交易（收入 %2 笔 / 支出 %3 笔）　·　日均支出 %4%5　·　无支出 %6 天")
                            .arg(r.txCount)
                            .arg(r.incomeCount)
                            .arg(r.expenseCount)
                            .arg(Theme::symbol(), Theme::money(r.avgDailyExpense))
                            .arg(r.noSpendDays));

    QString yoy;
    if (r.prevIncome > 0.0 || r.prevExpense > 0.0) {
        yoy = QStringLiteral("同比：收入 %1%2%　·　支出 %3%4%")
                  .arg(r.incomeYoY >= 0.0 ? QStringLiteral("+") : QStringLiteral(""),
                       QString::number(r.incomeYoY * 100.0, 'f', 1),
                       r.expenseYoY >= 0.0 ? QStringLiteral("+") : QStringLiteral(""),
                       QString::number(r.expenseYoY * 100.0, 'f', 1));
    } else {
        yoy = QStringLiteral("去年没有数据，暂无同比");
    }
    yoyLabel_->setText(yoy);

    // 12 个月趋势
    QVector<TrendChart::Item> items;
    for (const MonthStat &m : r.months)
        items.append({m.label, m.income, m.expense});
    trend_->setItems(items);

    // 支出构成：Top 5 + 其他
    QVector<DonutChart::Slice> slices;
    double covered = 0.0;
    for (const CategoryShare &c : r.topCategories) {
        const Category *cat = s->category(c.categoryId);
        const QColor color = cat ? QColor(cat->color) : Theme::TextFaint;
        slices.append({c.name, c.amount, color});
        covered += c.amount;
    }
    if (r.expense - covered > 1e-9)
        slices.append({QStringLiteral("其他"), r.expense - covered, Theme::TextFaint});
    donut_->setSlices(slices, Theme::symbol() + Theme::money(r.expense),
                      QStringLiteral("%1 年支出").arg(year_));
    donutCaption_->setText(QStringLiteral("全年支出合计 %1%2").arg(Theme::symbol(), Theme::money(r.expense)));

    // 分类排行
    clearLayout(ranking_);
    if (r.topCategories.isEmpty()) {
        ranking_->addWidget(mutedLabel(QStringLiteral("这一年还没有支出记录。"), 13));
    } else {
        for (const CategoryShare &c : r.topCategories) {
            const Category *cat = s->category(c.categoryId);
            const QColor color = cat ? QColor(cat->color) : Theme::TextFaint;

            auto *row = new QWidget;
            auto *v = new QVBoxLayout(row);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(7);
            auto *line = new QHBoxLayout;
            line->setSpacing(8);
            line->addWidget(dot(color, 9));
            line->addWidget(makeLabel(c.name, 13));
            line->addStretch();
            line->addWidget(makeLabel(QStringLiteral("%1%").arg(QString::number(c.share * 100.0, 'f', 1)),
                                      12, Theme::TextDim));
            line->addWidget(makeLabel(Theme::symbol() + Theme::money(c.amount), 13, Theme::Text,
                                      QFont::DemiBold));
            v->addLayout(line);

            auto *bar = new QProgressBar;
            bar->setRange(0, 1000);
            bar->setValue(int(qBound(0.0, c.share, 1.0) * 1000.0));
            bar->setTextVisible(false);
            bar->setFixedHeight(8);
            bar->setStyleSheet(QStringLiteral(
                                   "QProgressBar{background:rgba(52,48,43,0.08); border:none; border-radius:4px;}"
                                   "QProgressBar::chunk{background:%1; border-radius:4px;}")
                                   .arg(color.name()));
            v->addWidget(bar);
            ranking_->addWidget(row);
        }
    }

    // 自动洞察
    clearLayout(insights_);
    if (r.insights.isEmpty()) {
        insights_->addWidget(mutedLabel(QStringLiteral("这一年还没有数据，添加交易后再来查看。"), 13));
    } else {
        for (const QString &text : r.insights) {
            auto *row = new QHBoxLayout;
            row->setSpacing(8);
            row->addWidget(dot(Theme::accent(), 8), 0, Qt::AlignTop);
            auto *l = makeLabel(text, 13, Theme::Text);
            l->setWordWrap(true);
            row->addWidget(l, 1);
            insights_->addLayout(row);
        }
    }
}
