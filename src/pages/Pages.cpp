#include "Pages.h"

#include "Dialogs.h"
#include "Export.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

namespace {

// ---------------------------------------------------------------------------
// small shared helpers
// ---------------------------------------------------------------------------
QLabel *mutedLabel(const QString &text, int px = 12)
{
    return makeLabel(text, px, Theme::TextDim);
}

QLabel *dot(const QColor &c, int size = 10)
{
    auto *d = new QLabel;
    d->setFixedSize(size, size);
    d->setStyleSheet(QStringLiteral("background:%1;border-radius:%2px;")
                         .arg(c.name(), QString::number(size / 2)));
    return d;
}

QTableWidget *makeTable(const QStringList &headers, QWidget *parent = nullptr)
{
    auto *t = new QTableWidget(0, headers.size(), parent);
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(48);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->setShowGrid(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setFocusPolicy(Qt::NoFocus);
    t->setWordWrap(false);
    t->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->setMinimumHeight(300);
    return t;
}

QTableWidgetItem *textItem(const QString &text, const QColor &color = Theme::Text,
                           int px = 13, int weight = QFont::Normal,
                           Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *it = new QTableWidgetItem(text);
    it->setForeground(color);
    it->setFont(Theme::uiFont(px, weight));
    it->setTextAlignment(align);
    return it;
}

QTableWidgetItem *amountItem(const QString &currency, double base, const QColor &color)
{
    auto *it = new QTableWidgetItem(currency + Theme::money(base));
    it->setForeground(color);
    it->setFont(Theme::numberFont(14, QFont::DemiBold));
    it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return it;
}

QWidget *actionCell(QWidget *parent, int row, const std::function<void(int)> &onEdit,
                    const std::function<void(int)> &onDelete)
{
    auto *w = new QWidget(parent);
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(2);
    auto *edit = makeIconButton(Icons::Kind::Edit, Theme::TextDim, 28, 15);
    edit->setToolTip(QStringLiteral("编辑"));
    auto *del = makeIconButton(Icons::Kind::Trash, Theme::TextDim, 28, 15);
    del->setToolTip(QStringLiteral("删除"));
    QObject::connect(edit, &QToolButton::clicked, w, [onEdit, row] { onEdit(row); });
    QObject::connect(del, &QToolButton::clicked, w, [onDelete, row] { onDelete(row); });
    l->addWidget(edit);
    l->addWidget(del);
    l->addStretch();
    return w;
}

QWidget *statBlock(const QString &title, const QColor &color, AmountText **out)
{
    auto *box = new QWidget;
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);
    v->addWidget(makeLabel(title, 12, Theme::TextDim));
    auto *amount = new AmountText;
    amount->setPixelSize(21);
    amount->setColor(color);
    v->addWidget(amount);
    *out = amount;
    return box;
}

// 范围胶囊的样式：跟着强调色走，换背景色调后重新取一次即可。
QString rangeChipStyle()
{
    return QStringLiteral("color:%1; background:%2; border-radius:11px; padding:4px 10px;")
        .arg(Theme::accentDark().name(), Theme::accentSoft().name());
}

// 背景色调选择用的小色块：圆形填充 + 选中时外圈描边。
class SwatchButton : public QToolButton
{
public:
    explicit SwatchButton(const QColor &color, QWidget *parent = nullptr)
        : QToolButton(parent), color_(color)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(38, 38);
        setToolTip(Theme::bgPresetName(color));
    }

    QColor color() const { return color_; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF outer = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
        if (isChecked()) {
            p.setPen(QPen(Theme::accent(), 2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(outer);
        }
        const QRectF inner = outer.adjusted(4.5, 4.5, -4.5, -4.5);
        p.setPen(QPen(QColor(0, 0, 0, 26), 1));
        p.setBrush(color_);
        p.drawEllipse(inner);
    }

private:
    QColor color_;
};

// 背景色调预览：一张小画布 + 一块卡片 + 一个侧栏条，实时反映当前色调。
class ThemePreview : public QWidget
{
public:
    explicit ThemePreview(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(220, 108);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(108);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF all = rect();
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::bgColor());
        p.drawRoundedRect(all, 12, 12);
        // sidebar strip
        p.setBrush(Theme::sidebarColor());
        p.drawRoundedRect(QRectF(all.left(), all.top(), 46, all.height()), 12, 12);
        p.setBrush(Theme::bgColor());
        p.drawRect(QRectF(all.left() + 36, all.top(), 12, all.height()));
        // cards
        p.setBrush(Theme::Card);
        p.drawRoundedRect(QRectF(all.left() + 60, all.top() + 16, all.width() - 78, 32), 8, 8);
        p.drawRoundedRect(QRectF(all.left() + 60, all.top() + 58, (all.width() - 90) / 2, 32), 8, 8);
        p.drawRoundedRect(QRectF(all.left() + 68 + (all.width() - 90) / 2, all.top() + 58,
                                 (all.width() - 90) / 2, 32),
                          8, 8);
        // accent pill on the sidebar
        p.setBrush(Theme::accent());
        p.drawRoundedRect(QRectF(all.left() + 8, all.top() + 18, 30, 10), 5, 5);
        p.setBrush(QColor(Theme::iconTint().red(), Theme::iconTint().green(),
                          Theme::iconTint().blue(), 110));
        p.drawRoundedRect(QRectF(all.left() + 8, all.top() + 36, 30, 5), 2.5, 2.5);
        p.drawRoundedRect(QRectF(all.left() + 8, all.top() + 47, 24, 5), 2.5, 2.5);
        // a primary button + a soft chip on the big card, so the tint reads at a glance
        p.setBrush(Theme::accent());
        p.drawRoundedRect(QRectF(all.right() - 96, all.top() + 24, 44, 16), 8, 8);
        p.setBrush(Theme::accentSoft());
        p.drawRoundedRect(QRectF(all.right() - 46, all.top() + 24, 32, 16), 8, 8);
    }
};

// thin bar used by the statistics ranking list
class RankBar : public QWidget
{
public:
    RankBar(double ratio, const QColor &color, QWidget *parent = nullptr)
        : QWidget(parent), ratio_(std::clamp(ratio, 0.0, 1.0)), color_(color)
    {
        setFixedHeight(6);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF track = rect().adjusted(0, 1, 0, -1);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::chipBg());
        p.drawRoundedRect(track, 3, 3);
        if (ratio_ <= 0.0)
            return;
        QRectF fill = track;
        fill.setWidth(std::max(4.0, track.width() * ratio_));
        p.setBrush(color_);
        p.drawRoundedRect(fill, 3, 3);
    }

private:
    double ratio_;
    QColor color_;
};

} // namespace

// ===========================================================================
// 交易详情
// ===========================================================================
TransactionsPage::TransactionsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加交易"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, &TransactionsPage::addEntry);
    // v2.0：把当前筛选结果交给导出器（CSV / JSON 两种格式，多态走同一入口）。
    auto *actions = new QHBoxLayout;
    actions->setSpacing(10);
    auto *csvBtn = makeOutlineButton(QStringLiteral("导出 CSV"), Icons::Kind::Folder);
    auto *jsonBtn = makeOutlineButton(QStringLiteral("导出 JSON"), Icons::Kind::Folder);
    auto *htmlBtn = makeOutlineButton(QStringLiteral("导出 HTML"), Icons::Kind::Folder);
    connect(csvBtn, &QPushButton::clicked, this, &TransactionsPage::exportCsv);
    connect(jsonBtn, &QPushButton::clicked, this, &TransactionsPage::exportJson);
    connect(htmlBtn, &QPushButton::clicked, this, &TransactionsPage::exportHtml);
    actions->addWidget(csvBtn);
    actions->addWidget(jsonBtn);
    actions->addWidget(htmlBtn);
    actions->addWidget(add);
    auto *actionWrap = new QWidget;
    actionWrap->setLayout(actions);
    outer->addWidget(makePageHeader(QStringLiteral("交易详情"),
                                    QStringLiteral("记录每一笔支出、收入与账户之间的转账"), actionWrap));

    auto *filterCard = new Card;
    filterCard->setPadding(16, 14, 16, 14);
    auto *filterRows = new QVBoxLayout;
    filterRows->setSpacing(10);
    auto *filters = new QHBoxLayout;
    filters->setSpacing(10);
    search_ = new QLineEdit;
    search_->setPlaceholderText(QStringLiteral("搜索备注、分类或账户"));
    search_->setClearButtonEnabled(true);
    search_->setMinimumWidth(240);
    search_->setFixedHeight(36);
    typeFilter_ = new QComboBox;
    accountFilter_ = new QComboBox;
    categoryFilter_ = new QComboBox;
    monthFilter_ = new QComboBox;
    for (QComboBox *c : {typeFilter_, accountFilter_, categoryFilter_, monthFilter_}) {
        c->setMinimumHeight(36);
        c->setMinimumWidth(110);
    }
    filterRows->addWidget(search_);
    filters->addWidget(typeFilter_, 1);
    filters->addWidget(accountFilter_, 1);
    filters->addWidget(categoryFilter_, 1);
    filters->addWidget(monthFilter_, 1);
    filterRows->addLayout(filters);

    // 从概览页的周期卡跳转过来时显示的范围胶囊（默认隐藏）。
    rangeBox_ = new QWidget;
    auto *rangeRow = new QHBoxLayout(rangeBox_);
    rangeRow->setContentsMargins(0, 0, 0, 0);
    rangeRow->setSpacing(8);
    rangeChip_ = new QLabel;
    rangeChip_->setFont(Theme::uiFont(12, QFont::Medium));
    rangeChip_->setStyleSheet(rangeChipStyle());
    rangeRow->addWidget(rangeChip_);
    rangeClear_ = makeIconButton(Icons::Kind::Close, Theme::TextDim, 24, 13);
    rangeClear_->setToolTip(QStringLiteral("清除时间范围"));
    connect(rangeClear_, &QToolButton::clicked, this, &TransactionsPage::clearRange);
    rangeRow->addWidget(rangeClear_);
    rangeRow->addStretch(1);
    rangeBox_->setVisible(false);
    filterRows->addWidget(rangeBox_);

    filterCard->body()->addLayout(filterRows);
    outer->addWidget(filterCard);

    auto *tableCard = new Card;
    tableCard->setPadding(14, 10, 14, 12);
    table_ = makeTable({QStringLiteral("日期"), QStringLiteral("类型"), QStringLiteral("分类"),
                        QStringLiteral("账户"), QStringLiteral("备注"), QStringLiteral("标签"),
                        QStringLiteral("金额")});
    table_->setMinimumHeight(420);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setMinimumSectionSize(56);
    tableCard->body()->addWidget(table_);

    auto *footer = new QHBoxLayout;
    summary_ = mutedLabel(QString(), 12);
    footer->addWidget(summary_);
    footer->addStretch();
    tableCard->body()->addLayout(footer);
    outer->addWidget(tableCard, 1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(search_, &QLineEdit::textChanged, this, &TransactionsPage::rebuild);
    connect(typeFilter_, &QComboBox::currentIndexChanged, this, &TransactionsPage::rebuild);
    connect(accountFilter_, &QComboBox::currentIndexChanged, this, &TransactionsPage::rebuild);
    connect(categoryFilter_, &QComboBox::currentIndexChanged, this, &TransactionsPage::rebuild);
    connect(monthFilter_, &QComboBox::currentIndexChanged, this, &TransactionsPage::rebuild);

    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table_, &QTableWidget::customContextMenuRequested, this, &TransactionsPage::showMenu);
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row >= 0 && row < rows_.size())
            if (Dialogs::transaction(this, &rows_[row]))
                refresh();
    });

    connect(Store::instance(), &Store::changed, this, &TransactionsPage::refresh);
}

void TransactionsPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void TransactionsPage::showRange(const QString &label, const DateRange &range)
{
    rangeLabel_ = label;
    range_ = range;
    hasRange_ = true;
    rangeChip_->setText(QStringLiteral("%1 · %2").arg(label, rangeText(range)));
    rangeBox_->setVisible(true);
    monthFilter_->setEnabled(false);
    monthFilter_->setToolTip(QStringLiteral("已按「%1」筛选，清除范围后可用").arg(label));
    refresh();
}

void TransactionsPage::clearRange()
{
    if (!hasRange_)
        return;
    hasRange_ = false;
    rangeLabel_.clear();
    rangeBox_->setVisible(false);
    monthFilter_->setEnabled(true);
    monthFilter_->setToolTip(QString());
    rebuild();
}

void TransactionsPage::refresh()
{
    Store *s = Store::instance();

    // 强调色跟着背景色调走，换色调后重新取一次。
    if (rangeChip_)
        rangeChip_->setStyleSheet(rangeChipStyle());

    {
        const QSignalBlocker b1(typeFilter_);
        const QVariant keepTypeVar = typeFilter_->currentData();
        const int keepType = keepTypeVar.isValid() ? keepTypeVar.toInt() : -1;
        typeFilter_->clear();
        typeFilter_->addItem(QStringLiteral("全部类型"), -1);
        typeFilter_->addItem(QStringLiteral("支出"), 0);
        typeFilter_->addItem(QStringLiteral("收入"), 1);
        typeFilter_->addItem(QStringLiteral("转账"), 2);
        typeFilter_->setCurrentIndex(std::max(0, typeFilter_->findData(keepType)));

        const QSignalBlocker b2(accountFilter_);
        const QVariant keepAccountVar = accountFilter_->currentData();
        const int keepAccount = keepAccountVar.isValid() ? keepAccountVar.toInt() : -1;
        accountFilter_->clear();
        accountFilter_->addItem(QStringLiteral("全部账户"), -1);
        for (const Account &a : s->accounts())
            accountFilter_->addItem(a.name, a.id);
        accountFilter_->setCurrentIndex(std::max(0, accountFilter_->findData(keepAccount)));

        const QSignalBlocker b3(categoryFilter_);
        const QVariant keepCategoryVar = categoryFilter_->currentData();
        const int keepCategory = keepCategoryVar.isValid() ? keepCategoryVar.toInt() : -1;
        categoryFilter_->clear();
        categoryFilter_->addItem(QStringLiteral("全部分类"), -1);
        for (const Category &c : s->categories())
            categoryFilter_->addItem(c.name, c.id);
        categoryFilter_->setCurrentIndex(std::max(0, categoryFilter_->findData(keepCategory)));

        const QSignalBlocker b4(monthFilter_);
        const QString keepMonth = monthFilter_->currentData().toString();
        monthFilter_->clear();
        monthFilter_->addItem(QStringLiteral("全部时间"), QString());
        const QDate today = QDate::currentDate();
        for (int i = 0; i < 12; ++i) {
            const QDate m = today.addMonths(-i);
            monthFilter_->addItem(QStringLiteral("%1年%2月").arg(m.year()).arg(m.month()),
                                 m.toString(QStringLiteral("yyyy-MM")));
        }
        int monthIndex = monthFilter_->findData(keepMonth);
        if (monthIndex < 0)
            monthIndex = 1; // default to the current month
        monthFilter_->setCurrentIndex(monthIndex);
    }

    rebuild();
}

void TransactionsPage::rebuild()
{
    Store *s = Store::instance();
    const QString needle = search_->text().trimmed();
    const QVariant typeVar = typeFilter_->currentData();
    const int typeWanted = typeVar.isValid() ? typeVar.toInt() : -1;
    const QVariant accountVar = accountFilter_->currentData();
    const int accountWanted = accountVar.isValid() ? accountVar.toInt() : -1;
    const QVariant categoryVar = categoryFilter_->currentData();
    const int categoryWanted = categoryVar.isValid() ? categoryVar.toInt() : -1;
    const QString monthWanted = monthFilter_->currentData().toString();

    rows_.clear();
    double income = 0.0;
    double expense = 0.0;
    for (const Transaction &t : s->transactionsSorted()) {
        if (typeWanted >= 0 && int(t.type) != typeWanted)
            continue;
        if (accountWanted >= 0 && t.accountId != accountWanted && t.toAccountId != accountWanted)
            continue;
        if (categoryWanted >= 0 && t.categoryId != categoryWanted)
            continue;
        if (hasRange_) {
            // 来自概览页周期卡的时间范围优先于「月份」下拉。
            if (t.time < range_.first || t.time > range_.second)
                continue;
        } else if (!monthWanted.isEmpty()
                   && t.time.date().toString(QStringLiteral("yyyy-MM")) != monthWanted) {
            continue;
        }
        if (!needle.isEmpty()) {
            const QString hay = t.note + QLatin1Char(' ') + s->categoryName(t.categoryId)
                + QLatin1Char(' ') + s->accountName(t.accountId) + QLatin1Char(' ')
                + s->tagNames(t.tagIds);
            if (!hay.contains(needle, Qt::CaseInsensitive))
                continue;
        }
        rows_ << t;
        if (t.type == TxType::Income)
            income += t.amount;
        else if (t.type == TxType::Expense)
            expense += t.amount;
    }

    const QSignalBlocker blocker(table_);
    table_->clearContents();
    table_->setRowCount(rows_.size());
    for (int i = 0; i < rows_.size(); ++i) {
        const Transaction &t = rows_[i];
        const QDate d = t.time.date();
        table_->setItem(i, 0, textItem(monthDayText(d), Theme::TextDim, 12));
        if (QTableWidgetItem *dateItem = table_->item(i, 0))
            dateItem->setToolTip(t.time.toString(QStringLiteral("yyyy年M月d日 HH:mm")));
        QColor typeColor = Theme::TextDim;
        if (t.type == TxType::Income)
            typeColor = Theme::Income;
        else if (t.type == TxType::Expense)
            typeColor = Theme::Expense;
        table_->setItem(i, 1, textItem(typeLabel(t.type), typeColor, 12, QFont::DemiBold));

        table_->setItem(i, 2, textItem(t.categoryId ? s->categoryName(t.categoryId)
                                                    : QStringLiteral("—")));
        QString accountText = s->accountName(t.accountId);
        if (t.type == TxType::Transfer)
            accountText += QStringLiteral(" → ") + s->accountName(t.toAccountId);
        table_->setItem(i, 3, textItem(accountText, Theme::TextDim, 12));
        table_->setItem(i, 4, textItem(t.note.isEmpty() ? QStringLiteral("—") : t.note,
                                       t.note.isEmpty() ? Theme::TextFaint : Theme::Text));
        table_->setItem(i, 5, textItem(t.tagIds.isEmpty() ? QStringLiteral("—")
                                                          : s->tagNames(t.tagIds),
                                       Theme::TextDim, 12));
        QColor amountColor = Theme::TextDim;
        QString prefix;
        if (t.type == TxType::Expense) {
            amountColor = Theme::Expense;
            prefix = QStringLiteral("-");
        } else if (t.type == TxType::Income) {
            amountColor = Theme::Income;
            prefix = QStringLiteral("+");
        }
        table_->setItem(i, 6, amountItem(prefix + Theme::symbol(), t.amount, amountColor));
        table_->setRowHeight(i, 48);
    }

    const int count = rows_.size();
    const QString scope = hasRange_ ? QStringLiteral("%1 · ").arg(rangeLabel_) : QString();
    summary_->setText(QStringLiteral("%1共 %2 笔记录　·　收入 %3%4　·　支出 %5%6　·　净额 %7%8")
                          .arg(scope)
                          .arg(count)
                          .arg(Theme::symbol(), Theme::money(income))
                          .arg(Theme::symbol(), Theme::money(expense))
                          .arg(Theme::symbol(), Theme::money(income - expense)));
}

void TransactionsPage::updateSummary() { rebuild(); }

// ---- v2.0 数据导出 ---------------------------------------------------------

ExportFilter TransactionsPage::currentExportFilter() const
{
    // 与表格 rebuild() 同一套筛选口径：范围胶囊 > 月份下拉 > 不限时间。
    ExportFilter f;
    const QVariant typeVar = typeFilter_->currentData();
    f.type = typeVar.isValid() ? typeVar.toInt() : -1;
    const QVariant accountVar = accountFilter_->currentData();
    f.accountId = accountVar.isValid() ? accountVar.toInt() : -1;
    const QVariant categoryVar = categoryFilter_->currentData();
    f.categoryId = categoryVar.isValid() ? categoryVar.toInt() : -1;
    if (hasRange_) {
        f.hasRange = true;
        f.range = range_;
    } else {
        const QString month = monthFilter_->currentData().toString();
        if (!month.isEmpty()) {
            const QDate first = QDate::fromString(month + QStringLiteral("-01"),
                                                QStringLiteral("yyyy-MM-dd"));
            if (first.isValid()) {
                f.hasRange = true;
                f.range = Store::monthRange(first);
            }
        }
    }
    return f;
}

void TransactionsPage::exportCsv()
{
    CsvExporter exporter(currentExportFilter());
    runExport(exporter);  // 基类引用调用，运行时走 CsvExporter::buildDocument
}

void TransactionsPage::exportJson()
{
    JsonExporter exporter(currentExportFilter());
    runExport(exporter);
}

void TransactionsPage::exportHtml()
{
    // v3.0：继承体系里再加一个派生类，导出流程本身一行未改。
    HtmlExporter exporter(currentExportFilter());
    runExport(exporter);
}

void TransactionsPage::runExport(DataExporter &exporter)
{
    const QString suffix = exporter.fileSuffix();
    const QString suggested = QStringLiteral("LedgerDesk-%1.%2")
                                  .arg(QDate::currentDate().toString(QStringLiteral("yyyyMMdd")),
                                       suffix);
    // 安卓上没有桌面文件对话框：默认把文件放进应用自己的 Documents 目录，
    // 否则相对路径会落到不可写的当前目录。
    QString suggestedPath = suggested;
#ifdef Q_OS_ANDROID
    suggestedPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                    + QLatin1Char('/') + suggested;
#endif
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出为%1").arg(exporter.formatName()), suggestedPath,
        QStringLiteral("%1 (*.%2)").arg(exporter.formatName(), suffix));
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

void TransactionsPage::addEntry()
{
    if (Dialogs::transaction(this))
        refresh();
}

void TransactionsPage::editSelected()
{
    const int row = table_->currentRow();
    if (row < 0 || row >= rows_.size())
        return;
    if (Dialogs::transaction(this, &rows_[row]))
        refresh();
}

void TransactionsPage::deleteSelected()
{
    const int row = table_->currentRow();
    if (row < 0 || row >= rows_.size())
        return;
    const Transaction &t = rows_[row];
    if (!Dialogs::confirm(this, QStringLiteral("删除这笔记录？"),
                          QStringLiteral("%1 %2%3 将于账户余额中一并回滚。")
                              .arg(typeLabel(t.type), Theme::symbol(), Theme::money(t.amount))))
        return;
    Store::instance()->removeTransaction(t.id);
}

void TransactionsPage::showMenu(const QPoint &pos)
{
    const int row = table_->rowAt(pos.y());
    if (row < 0 || row >= rows_.size())
        return;
    table_->selectRow(row);
    QMenu menu(this);
    QAction *edit = menu.addAction(QStringLiteral("编辑记录"));
    QAction *del = menu.addAction(QStringLiteral("删除记录"));
    QAction *chosen = menu.exec(table_->viewport()->mapToGlobal(pos));
    if (chosen == edit)
        editSelected();
    else if (chosen == del)
        deleteSelected();
}

// ===========================================================================
// 统计分析
// ===========================================================================
StatisticsPage::StatisticsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *headerRight = new QWidget;
    auto *hr = new QHBoxLayout(headerRight);
    hr->setContentsMargins(0, 0, 0, 0);
    kind_ = new SegmentedControl({QStringLiteral("支出"), QStringLiteral("收入")});
    kind_->setFixedWidth(160);
    hr->addWidget(kind_);
    outer->addWidget(makePageHeader(QStringLiteral("统计分析"),
                                    QStringLiteral("按月查看收支结构与 12 个月的走势"), headerRight));

    auto *top = new QHBoxLayout;
    top->setSpacing(18);

    auto *donutCard = new Card;
    donutCard->setPadding(20, 18, 20, 18);
    donutCard->body()->addWidget(makeLabel(QStringLiteral("本月构成"), 15, Theme::Text, QFont::DemiBold));
    donutCaption_ = mutedLabel(QString());
    donutCard->body()->addWidget(donutCaption_);
    donut_ = new DonutChart;
    donut_->setMinimumHeight(240);
    donutCard->body()->addWidget(donut_, 1);
    donutCard->setMinimumWidth(340);
    top->addWidget(donutCard, 10);

    auto *rankCard = new Card;
    rankCard->setPadding(20, 18, 20, 18);
    auto *rankHead = new QHBoxLayout;
    rankHead->addWidget(makeLabel(QStringLiteral("分类排行"), 15, Theme::Text, QFont::DemiBold));
    rankHead->addStretch();
    totalLabel_ = mutedLabel(QString());
    rankHead->addWidget(totalLabel_);
    rankCard->body()->addLayout(rankHead);
    ranking_ = new QVBoxLayout;
    ranking_->setSpacing(14);
    rankCard->body()->addLayout(ranking_);
    rankCard->body()->addStretch();
    top->addWidget(rankCard, 21);
    outer->addLayout(top, 12);

    auto *trendCard = new Card;
    trendCard->setPadding(20, 18, 20, 16);
    auto *trendHead = new QHBoxLayout;
    trendHead->addWidget(makeLabel(QStringLiteral("收入与支出趋势"), 15, Theme::Text, QFont::DemiBold));
    trendHead->addStretch();
    trendHead->addWidget(mutedLabel(QStringLiteral("最近 12 个月")));
    trendCard->body()->addLayout(trendHead);
    trend_ = new TrendChart;
    trend_->setMinimumHeight(260);
    trendCard->body()->addWidget(trend_, 1);
    outer->addWidget(trendCard, 11);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(kind_, &SegmentedControl::currentChanged, this, &StatisticsPage::refresh);
    connect(Store::instance(), &Store::changed, this, &StatisticsPage::refresh);
}

void StatisticsPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void StatisticsPage::refresh()
{
    Store *s = Store::instance();
    const bool incomeMode = kind_->currentIndex() == 1;
    const DateRange month = Store::monthRange(QDate::currentDate());

    QHash<int, double> totals;
    double grand = 0.0;
    for (const Transaction &t : s->transactions()) {
        if (month.first.isValid() && t.time < month.first)
            continue;
        if (month.second.isValid() && t.time > month.second)
            continue;
        if (incomeMode ? t.type != TxType::Income : t.type != TxType::Expense)
            continue;
        totals[t.categoryId] += t.amount;
        grand += t.amount;
    }

    QVector<QPair<int, double>> ranked;
    ranked.reserve(totals.size());
    for (auto it = totals.constBegin(); it != totals.constEnd(); ++it)
        ranked.append({it.key(), it.value()});
    std::sort(ranked.begin(), ranked.end(),
              [](const QPair<int, double> &a, const QPair<int, double> &b) {
                  return a.second > b.second;
              });

    const QString caption = QStringLiteral("本月%1合计 %2%3")
                                .arg(incomeMode ? QStringLiteral("收入") : QStringLiteral("支出"),
                                     Theme::symbol(), Theme::money(grand));
    donutCaption_->setText(caption);
    totalLabel_->setText(caption);

    QVector<DonutChart::Slice> slices;
    double others = 0.0;
    for (int i = 0; i < ranked.size(); ++i) {
        const Category *c = s->category(ranked[i].first);
        const QString name = c ? c->name : QStringLiteral("未分类");
        const QColor color = c ? QColor(c->color) : Theme::TextFaint;
        if (i < 5)
            slices.append({name, ranked[i].second, color});
        else
            others += ranked[i].second;
    }
    if (others > 0.0)
        slices.append({QStringLiteral("其他"), others, Theme::TextFaint});
    donut_->setSlices(slices, Theme::symbol() + Theme::money(grand),
                      incomeMode ? QStringLiteral("本月收入") : QStringLiteral("本月支出"));

    clearLayout(ranking_);
    if (ranked.isEmpty()) {
        ranking_->addWidget(mutedLabel(QStringLiteral("本月还没有记录，添加一笔交易后再回来查看。"), 13));
    } else {
        const int limit = std::min<int>(6, ranked.size());
        for (int i = 0; i < limit; ++i) {
            const Category *c = s->category(ranked[i].first);
            const QColor color = c ? QColor(c->color) : Theme::TextFaint;
            const double value = ranked[i].second;
            const double ratio = grand > 0.0 ? value / grand : 0.0;

            auto *row = new QWidget;
            auto *v = new QVBoxLayout(row);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(7);
            auto *line = new QHBoxLayout;
            line->setSpacing(8);
            line->addWidget(dot(color, 9));
            line->addWidget(makeLabel(c ? c->name : QStringLiteral("未分类"), 13));
            line->addStretch();
            line->addWidget(makeLabel(QStringLiteral("%1%").arg(QString::number(ratio * 100.0, 'f', 1)),
                                      12, Theme::TextDim));
            line->addWidget(makeLabel(Theme::symbol() + Theme::money(value), 13, Theme::Text,
                                      QFont::DemiBold));
            v->addLayout(line);
            v->addWidget(new RankBar(ratio, color));
            ranking_->addWidget(row);
        }
    }

    QVector<TrendChart::Item> items;
    for (const MonthStat &m : s->lastMonths(12))
        items.append({m.label, m.income, m.expense});
    trend_->setItems(items);
}

void StatisticsPage::rebuildRanking() { refresh(); }

// ===========================================================================
// 账户
// ===========================================================================
AccountsPage::AccountsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加账户"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, [this] {
        if (Dialogs::account(this))
            refresh();
    });
    outer->addWidget(makePageHeader(QStringLiteral("账户"),
                                    QStringLiteral("储蓄卡、信用卡与钱包，余额自动随交易更新"), add));

    auto *summary = new Card;
    summary->setPadding(22, 18, 22, 18);
    auto *row = new QHBoxLayout;
    row->setSpacing(30);
    row->addWidget(statBlock(QStringLiteral("总资产"), Theme::Text, &assets_), 1);
    row->addWidget(statBlock(QStringLiteral("总负债"), Theme::Income, &liabilities_), 1);
    row->addWidget(statBlock(QStringLiteral("净资产"), Theme::accent(), &netWorth_), 1);
    summary->body()->addLayout(row);
    outer->addWidget(summary);

    auto *holder = new QWidget;
    grid_ = new QGridLayout(holder);
    grid_->setContentsMargins(0, 0, 0, 0);
    grid_->setHorizontalSpacing(18);
    grid_->setVerticalSpacing(18);
    outer->addWidget(holder);
    outer->addStretch();

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &AccountsPage::refresh);
}

void AccountsPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void AccountsPage::refresh()
{
    Store *s = Store::instance();
    assets_->setAmount(s->totalAssets());
    liabilities_->setAmount(s->totalLiabilities());
    netWorth_->setAmount(s->netWorth());
    // 强调色跟着背景色调走，换色调后重新取一次。
    netWorth_->setColor(Theme::accent());

    for (QWidget *w : cards_)
        w->deleteLater();
    cards_.clear();

    const QList<Account> &list = s->accounts();
    for (int i = 0; i < list.size(); ++i) {
        const Account a = list[i];
        const QColor color(a.color);
        auto *card = new Card;
        card->setPadding(16, 14, 14, 14);
        card->setMinimumHeight(142);
        cards_ << card;

        auto *top = new QHBoxLayout;
        top->setSpacing(10);
        top->addWidget(new IconBadge(a.isLiability() ? Icons::Kind::Card : Icons::Kind::Wallet,
                                     color, Qt::white, 36, 10));
        auto *names = new QVBoxLayout;
        names->setSpacing(2);
        names->addWidget(makeLabel(a.name, 13, Theme::Text, QFont::DemiBold));
        names->addWidget(makeLabel(a.type, 11, Theme::TextDim));
        top->addLayout(names);
        top->addStretch();
        auto *edit = makeIconButton(Icons::Kind::Edit, Theme::TextDim, 24, 13);
        edit->setToolTip(QStringLiteral("编辑账户"));
        auto *del = makeIconButton(Icons::Kind::Trash, Theme::TextDim, 24, 13);
        del->setToolTip(QStringLiteral("删除账户"));
        top->addWidget(edit);
        top->addWidget(del);
        card->body()->addLayout(top);

        card->body()->addStretch();
        auto *amount = new AmountText;
        amount->setPixelSize(21);
        amount->setColor(a.isLiability() ? Theme::Income : Theme::Text);
        amount->setAmount(a.balance);
        auto *amountRow = new QHBoxLayout;
        amountRow->addWidget(amount);
        amountRow->addStretch();
        card->body()->addLayout(amountRow);

        connect(edit, &QToolButton::clicked, this, [this, a] {
            if (Dialogs::account(this, &a))
                refresh();
        });
        connect(del, &QToolButton::clicked, this, [this, a] {
            const int used = Store::instance()->transactionCountForAccount(a.id);
            if (used > 0) {
                QMessageBox::information(this, QStringLiteral("无法删除"),
                                         QStringLiteral("该账户下还有 %1 笔交易，先清理这些记录再删除账户。")
                                             .arg(used));
                return;
            }
            if (Dialogs::confirm(this, QStringLiteral("删除账户？"),
                                 QStringLiteral("「%1」及其余额记录将被移除。").arg(a.name)))
                Store::instance()->removeAccount(a.id);
        });

        grid_->addWidget(card, i / 3, i % 3);
    }
    for (int c = 0; c < 3; ++c)
        grid_->setColumnStretch(c, 1);
}

// ===========================================================================
// 交易分类
// ===========================================================================
CategoriesPage::CategoriesPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加分类"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, [this] {
        if (Dialogs::category(this))
            refresh();
    });
    outer->addWidget(makePageHeader(QStringLiteral("交易分类"),
                                    QStringLiteral("为每一笔支出与收入归类，统计才有意义"), add));

    auto buildCard = [](const QString &title, QVBoxLayout **out) {
        auto *card = new Card;
        card->setPadding(20, 16, 20, 16);
        auto *head = new QHBoxLayout;
        head->addWidget(makeLabel(title, 15, Theme::Text, QFont::DemiBold));
        head->addStretch();
        card->body()->addLayout(head);
        auto *list = new QVBoxLayout;
        list->setSpacing(0);
        card->body()->addLayout(list);
        *out = list;
        return card;
    };
    outer->addWidget(buildCard(QStringLiteral("支出分类"), &expenseBox_));
    outer->addWidget(buildCard(QStringLiteral("收入分类"), &incomeBox_));
    outer->addStretch();

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &CategoriesPage::refresh);
}

void CategoriesPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void CategoriesPage::refresh()
{
    rebuildSection(TxType::Expense);
    rebuildSection(TxType::Income);
}

void CategoriesPage::rebuildSection(TxType type)
{
    Store *s = Store::instance();
    QVBoxLayout *box = type == TxType::Expense ? expenseBox_ : incomeBox_;
    clearLayout(box);

    const QList<Category> list = s->categoriesOf(type);
    if (list.isEmpty()) {
        box->addWidget(mutedLabel(QStringLiteral("还没有分类，点右上角「添加分类」新建一个。"), 13));
        return;
    }
    for (const Category &c : list) {
        auto *row = new QWidget;
        row->setFixedHeight(48);
        auto *h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        h->addWidget(dot(QColor(c.color), 11));
        h->addWidget(makeLabel(c.name, 13));
        h->addStretch();
        h->addWidget(makeLabel(QStringLiteral("%1 笔").arg(s->transactionCountForCategory(c.id)),
                               12, Theme::TextDim));
        auto *edit = makeIconButton(Icons::Kind::Edit, Theme::TextDim, 28, 15);
        auto *del = makeIconButton(Icons::Kind::Trash, Theme::TextDim, 28, 15);
        h->addWidget(edit);
        h->addWidget(del);
        box->addWidget(row);

        auto *line = new QFrame;
        line->setFixedHeight(1);
        line->setStyleSheet(QStringLiteral("background:%1;border:none;")
                                .arg(Theme::divider().name()));
        box->addWidget(line);

        connect(edit, &QToolButton::clicked, this, [this, c] {
            if (Dialogs::category(this, &c))
                refresh();
        });
        connect(del, &QToolButton::clicked, this, [this, c] {
            const int used = Store::instance()->transactionCountForCategory(c.id);
            if (used > 0) {
                QMessageBox::information(this, QStringLiteral("无法删除"),
                                         QStringLiteral("该分类下还有 %1 笔交易，先调整这些记录再删除。")
                                             .arg(used));
                return;
            }
            if (Dialogs::confirm(this, QStringLiteral("删除分类？"),
                                 QStringLiteral("「%1」将被移除。").arg(c.name)))
                Store::instance()->removeCategory(c.id);
        });
    }
}

// ===========================================================================
// 交易标签
// ===========================================================================
TagsPage::TagsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加标签"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, [this] {
        if (Dialogs::tag(this))
            refresh();
    });
    outer->addWidget(makePageHeader(QStringLiteral("交易标签"),
                                    QStringLiteral("比分类更细的标记，比如「报销」「旅行」"), add));

    auto *card = new Card;
    card->setPadding(20, 18, 20, 18);
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    grid_ = new QGridLayout;
    grid_->setHorizontalSpacing(14);
    grid_->setVerticalSpacing(14);
    grid_->setAlignment(Qt::AlignTop);
    card->body()->addLayout(grid_);
    outer->addWidget(card, 0, Qt::AlignTop);
    outer->addStretch();

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &TagsPage::refresh);
}

void TagsPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void TagsPage::refresh()
{
    Store *s = Store::instance();
    clearLayout(grid_);
    const QList<Tag> &tags = s->tags();
    if (tags.isEmpty()) {
        grid_->addWidget(mutedLabel(QStringLiteral("还没有标签，点右上角「添加标签」新建一个。"), 13),
                         0, 0);
        return;
    }
    for (int i = 0; i < tags.size(); ++i) {
        const Tag t = tags[i];
        int used = 0;
        for (const Transaction &tx : s->transactions())
            if (tx.tagIds.contains(t.id))
                ++used;

        auto *chip = new Card;
        chip->setFixedHeight(58);
        chip->setPadding(14, 12, 12, 12);
        chip->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto *h = new QHBoxLayout;
        h->setSpacing(9);
        h->addWidget(dot(QColor(t.color), 11));
        h->addWidget(makeLabel(t.name, 13, Theme::Text, QFont::DemiBold));
        h->addStretch();
        h->addWidget(makeLabel(QStringLiteral("%1 笔").arg(used), 12, Theme::TextDim));
        auto *edit = makeIconButton(Icons::Kind::Edit, Theme::TextDim, 26, 14);
        auto *del = makeIconButton(Icons::Kind::Trash, Theme::TextDim, 26, 14);
        h->addWidget(edit);
        h->addWidget(del);
        chip->body()->addLayout(h);
        grid_->addWidget(chip, i / 3, i % 3);

        connect(edit, &QToolButton::clicked, this, [this, t] {
            if (Dialogs::tag(this, &t))
                refresh();
        });
        connect(del, &QToolButton::clicked, this, [this, t] {
            if (Dialogs::confirm(this, QStringLiteral("删除标签？"),
                                 QStringLiteral("「%1」会从所有交易上移除。").arg(t.name)))
                Store::instance()->removeTag(t.id);
        });
    }
    for (int c = 0; c < 3; ++c)
        grid_->setColumnStretch(c, 1);
}

// ===========================================================================
// 交易模板
// ===========================================================================
TemplatesPage::TemplatesPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加模板"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, [this] {
        if (Dialogs::templateEdit(this))
            refresh();
    });
    outer->addWidget(makePageHeader(QStringLiteral("交易模板"),
                                    QStringLiteral("把常买的几笔存成模板，记账时一键带入"), add));

    auto *card = new Card;
    card->setPadding(14, 10, 14, 12);
    table_ = makeTable({QStringLiteral("模板名称"), QStringLiteral("类型"), QStringLiteral("金额"),
                        QStringLiteral("账户"), QStringLiteral("分类"), QStringLiteral("备注"),
                        QStringLiteral("操作")});
    for (int col : {1, 2})
        table_->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    table_->setColumnWidth(6, 172);
    card->body()->addWidget(table_);
    outer->addWidget(card, 1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &TemplatesPage::refresh);
}

void TemplatesPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void TemplatesPage::refresh()
{
    Store *s = Store::instance();
    rows_ = s->templates();
    const QSignalBlocker blocker(table_);
    table_->clearContents();
    table_->setRowCount(rows_.size());
    for (int i = 0; i < rows_.size(); ++i) {
        const Template &t = rows_[i];
        table_->setItem(i, 0, textItem(t.name, Theme::Text, 13, QFont::DemiBold));
        table_->setItem(i, 1, textItem(typeLabel(t.type),
                                       t.type == TxType::Income ? Theme::Income : Theme::Expense,
                                       12));
        table_->setItem(i, 2, amountItem(Theme::symbol(), t.amount, Theme::Text));
        table_->setItem(i, 3, textItem(s->accountName(t.accountId), Theme::TextDim, 12));
        table_->setItem(i, 4, textItem(t.categoryId ? s->categoryName(t.categoryId)
                                                   : QStringLiteral("—"),
                                       Theme::TextDim, 12));
        table_->setItem(i, 5, textItem(t.note.isEmpty() ? QStringLiteral("—") : t.note,
                                       Theme::TextDim, 12));

        auto *cell = actionCell(table_, i,
                                [this](int row) { editRow(row); },
                                [this](int row) {
                                    if (row < 0 || row >= rows_.size())
                                        return;
                                    const Template t = rows_[row];
                                    if (Dialogs::confirm(this, QStringLiteral("删除模板？"),
                                                         QStringLiteral("「%1」将被移除。").arg(t.name)))
                                        Store::instance()->removeTemplate(t.id);
                                });
        auto *use = new QPushButton(QStringLiteral("记一笔"));
        use->setObjectName(QStringLiteral("ghost"));
        use->setCursor(Qt::PointingHandCursor);
        static_cast<QHBoxLayout *>(cell->layout())->insertWidget(0, use);
        connect(use, &QPushButton::clicked, this, [this, i] { useRow(i); });
        table_->setCellWidget(i, 6, cell);
        table_->setRowHeight(i, 48);
    }
}

void TemplatesPage::editRow(int row)
{
    if (row < 0 || row >= rows_.size())
        return;
    if (Dialogs::templateEdit(this, &rows_[row]))
        refresh();
}

void TemplatesPage::useRow(int row)
{
    if (row < 0 || row >= rows_.size())
        return;
    const Template &t = rows_[row];
    Transaction tx;
    tx.type = t.type;
    tx.amount = t.amount;
    tx.accountId = t.accountId;
    tx.categoryId = t.categoryId;
    tx.note = t.note;
    tx.time = QDateTime::currentDateTime();
    if (Dialogs::transaction(this, &tx))
        refresh();
}

// ===========================================================================
// 定时交易
// ===========================================================================
ScheduledPage::ScheduledPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    auto *add = makePrimaryButton(QStringLiteral("添加定时交易"), Icons::Kind::Plus);
    connect(add, &QPushButton::clicked, this, [this] {
        if (Dialogs::scheduled(this))
            refresh();
    });
    outer->addWidget(makePageHeader(QStringLiteral("定时交易"),
                                    QStringLiteral("房租、订阅这类固定账单到期自动记一笔"), add));

    auto *card = new Card;
    card->setPadding(14, 10, 14, 12);
    table_ = makeTable({QStringLiteral("名称"), QStringLiteral("状态"), QStringLiteral("频率"),
                        QStringLiteral("下次执行"), QStringLiteral("金额"), QStringLiteral("账户"),
                        QStringLiteral("操作")});
    for (int col : {2, 3, 4})
        table_->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    table_->setColumnWidth(1, 88);
    table_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    table_->setColumnWidth(6, 172);
    card->body()->addWidget(table_);
    outer->addWidget(card, 1);

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(Store::instance(), &Store::changed, this, &ScheduledPage::refresh);
}

void ScheduledPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void ScheduledPage::refresh()
{
    Store *s = Store::instance();
    rows_ = s->scheduled();
    const QSignalBlocker blocker(table_);
    table_->clearContents();
    table_->setRowCount(rows_.size());
    for (int i = 0; i < rows_.size(); ++i) {
        const Scheduled sc = rows_[i];
        table_->setItem(i, 0, textItem(sc.name, Theme::Text, 13, QFont::DemiBold));

        auto *check = new QCheckBox(QStringLiteral("启用"));
        check->setChecked(sc.enabled);
        auto *holder = new QWidget(table_);
        auto *hl = new QHBoxLayout(holder);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->addWidget(check);
        hl->addStretch();
        table_->setCellWidget(i, 1, holder);
        connect(check, &QCheckBox::toggled, this, [sc](bool on) {
            Scheduled next = sc;
            next.enabled = on;
            Store::instance()->updateScheduled(next);
        });

        table_->setItem(i, 2, textItem(sc.frequency, Theme::TextDim, 12));
        table_->setItem(i, 3, textItem(sc.nextDate.toString(QStringLiteral("yyyy年M月d日")),
                                       Theme::TextDim, 12));
        table_->setItem(i, 4, amountItem(Theme::symbol(), sc.amount,
                                         sc.type == TxType::Income ? Theme::Income : Theme::Expense));
        table_->setItem(i, 5, textItem(s->accountName(sc.accountId), Theme::TextDim, 12));

        auto *cell = actionCell(table_, i,
                                [this](int row) { editRow(row); },
                                [this](int row) {
                                    if (row < 0 || row >= rows_.size())
                                        return;
                                    const Scheduled sc = rows_[row];
                                    if (Dialogs::confirm(this, QStringLiteral("删除定时交易？"),
                                                         QStringLiteral("「%1」将不再自动记录。").arg(sc.name)))
                                        Store::instance()->removeScheduled(sc.id);
                                });
        auto *run = new QPushButton(QStringLiteral("立即记录"));
        run->setObjectName(QStringLiteral("ghost"));
        run->setCursor(Qt::PointingHandCursor);
        static_cast<QHBoxLayout *>(cell->layout())->insertWidget(0, run);
        connect(run, &QPushButton::clicked, this, [this, i] {
            if (i < 0 || i >= rows_.size())
                return;
            Store::instance()->runScheduled(rows_[i].id);
        });
        table_->setCellWidget(i, 6, cell);
        table_->setRowHeight(i, 48);
    }
}

void ScheduledPage::editRow(int row)
{
    if (row < 0 || row >= rows_.size())
        return;
    if (Dialogs::scheduled(this, &rows_[row]))
        refresh();
}

// ===========================================================================
// 设置
// ===========================================================================
SettingsPage::SettingsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    outer->addWidget(makePageHeader(QStringLiteral("设置"),
                                    QStringLiteral("调整外观色调，管理本地数据")));

    // ---------------- 背景色调 ----------------
    auto *themeCard = new Card;
    themeCard->setPadding(22, 18, 22, 18);
    auto *themeHead = new QHBoxLayout;
    themeHead->addWidget(makeLabel(QStringLiteral("背景色调"), 15, Theme::Text, QFont::DemiBold));
    themeHead->addStretch();
    bgName_ = makeLabel(QString(), 12, Theme::TextDim);
    themeHead->addWidget(bgName_);
    themeCard->body()->addLayout(themeHead);
    themeCard->body()->addWidget(mutedLabel(
        QStringLiteral("选一个底色，整个界面的画布、侧栏与对话框会一起变化。")));

    preview_ = new ThemePreview;
    themeCard->body()->addWidget(preview_);

    auto *swatchRow = new QWidget;
    auto *swatchGrid = new QGridLayout(swatchRow);
    swatchGrid->setContentsMargins(0, 0, 0, 0);
    swatchGrid->setHorizontalSpacing(10);
    swatchGrid->setVerticalSpacing(10);
    const QList<QColor> presets = Theme::bgPresets();
    for (int i = 0; i < presets.size(); ++i) {
        auto *b = new SwatchButton(presets[i]);
        swatches_ << b;
        swatchGrid->addWidget(b, i / 12, i % 12);
        connect(b, &QToolButton::clicked, this, [this, b] { applyBackground(b->color()); });
    }
    swatchGrid->setColumnStretch(12, 1);
    themeCard->body()->addWidget(swatchRow);

    auto *themeActions = new QHBoxLayout;
    themeActions->addStretch();
    auto *resetBg = makeOutlineButton(QStringLiteral("恢复默认"), Icons::Kind::Refresh);
    themeActions->addWidget(resetBg);
    themeCard->body()->addLayout(themeActions);
    outer->addWidget(themeCard);

    // ---------------- 数据管理 ----------------
    auto *dataCard = new Card;
    dataCard->setPadding(22, 18, 22, 18);
    dataCard->body()->addWidget(makeLabel(QStringLiteral("数据管理"), 15, Theme::Text,
                                          QFont::DemiBold));
    dataCard->body()->addWidget(
        mutedLabel(QStringLiteral("清空操作只删除交易流水，账户、分类、标签、模板与定时交易都会保留。")));

    auto *countRow = new QHBoxLayout;
    countRow->setSpacing(12);
    txCount_ = makeLabel(QString(), 13, Theme::Text);
    countRow->addWidget(txCount_);
    countRow->addStretch();
    auto *clear = makeOutlineButton(QStringLiteral("一键清空交易数据"), Icons::Kind::Trash);
    clear->setStyleSheet(QStringLiteral(
        "QPushButton{background:#FFFFFF;border:1px solid #E3B7B7;border-radius:10px;"
        "padding:0px 16px;color:#AF3A3E;font-size:13px;font-weight:600;min-height:36px;}"
        "QPushButton:hover{background:#FBEFEF;border-color:#D19A9A;}"));
    countRow->addWidget(clear);
    dataCard->body()->addLayout(countRow);

    auto *pathRow = new QHBoxLayout;
    pathRow->setSpacing(10);
    auto *pathLabel = makeLabel(Store::instance()->dataPath(), 11, Theme::TextFaint);
    pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathRow->addWidget(pathLabel, 1);
    auto *openDir = makeOutlineButton(QStringLiteral("打开目录"), Icons::Kind::Folder);
    openDir->setFixedHeight(32);
    pathRow->addWidget(openDir);
    dataCard->body()->addLayout(pathRow);
    outer->addWidget(dataCard);
    outer->addStretch();

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(resetBg, &QPushButton::clicked, this, [this] {
        Store::instance()->resetBackgroundColor();
        applyBackground(Theme::bgColor());
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        Store *s = Store::instance();
        const int n = s->transactions().size();
        if (n == 0) {
            Dialogs::confirm(this, QStringLiteral("没有可清空的交易"),
                             QStringLiteral("当前账本里还没有任何交易记录。"), QStringLiteral("知道了"),
                             false);
            return;
        }
        if (Dialogs::confirm(this, QStringLiteral("清空全部交易数据？"),
                             QStringLiteral("将删除 %1 笔交易记录，各账户余额同时归零。此操作不可撤销，"
                                            "建议先在「关于」里确认数据文件位置并自行备份。")
                                 .arg(n),
                             QStringLiteral("清空"), true))
            s->clearTransactions();
    });
    connect(openDir, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(
            QUrl::fromLocalFile(QFileInfo(Store::instance()->dataPath()).absolutePath()));
    });
    connect(Store::instance(), &Store::changed, this, &SettingsPage::refresh);

    refresh();
}

void SettingsPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void SettingsPage::applyBackground(const QColor &c)
{
    Store *s = Store::instance();
    if (s->backgroundHex() != c.name()) {
        s->setBackgroundColor(c); // 内部会 save + emit changed → refresh()
    } else {
        refresh();
    }
    if (qApp)
        qApp->setStyleSheet(Theme::styleSheet());
    if (preview_)
        preview_->update();
    if (auto *w = window())
        w->update();
}

void SettingsPage::refresh()
{
    const QColor current = Theme::bgColor();
    for (QToolButton *b : swatches_) {
        auto *sw = static_cast<SwatchButton *>(b);
        sw->setChecked(sw->color().name() == current.name());
    }
    if (bgName_)
        bgName_->setText(QStringLiteral("%1 · %2").arg(Theme::bgPresetName(current),
                                                       current.name().toUpper()));
    if (preview_)
        preview_->update();
    if (txCount_) {
        Store *s = Store::instance();
        txCount_->setText(QStringLiteral("当前共 %1 笔交易记录").arg(s->transactions().size()));
    }
}

// ===========================================================================
// 汇率数据
// ===========================================================================
RatesPage::RatesPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);

    outer->addWidget(makePageHeader(QStringLiteral("汇率数据"),
                                    QStringLiteral("所有金额以美元为基准存储，显示时按当天汇率换算")));

    auto *displayCard = new Card;
    displayCard->setPadding(20, 16, 20, 16);
    auto *head = new QHBoxLayout;
    head->addWidget(makeLabel(QStringLiteral("显示货币"), 15, Theme::Text, QFont::DemiBold));
    head->addStretch();
    display_ = new QComboBox;
    display_->setMinimumWidth(200);
    display_->setMinimumHeight(36);
    head->addWidget(display_);
    displayCard->body()->addLayout(head);
    note_ = mutedLabel(QString());
    displayCard->body()->addWidget(note_);
    outer->addWidget(displayCard);

    auto *listCard = new Card;
    listCard->setPadding(20, 16, 20, 16);
    listCard->body()->addWidget(makeLabel(QStringLiteral("可用货币"), 15, Theme::Text,
                                          QFont::DemiBold));
    list_ = new QVBoxLayout;
    list_->setSpacing(0);
    listCard->body()->addLayout(list_);
    outer->addWidget(listCard);
    outer->addStretch();

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(display_, &QComboBox::activated, this, [this](int index) {
        const QString code = display_->itemData(index).toString();
        if (!code.isEmpty())
            Store::instance()->setDisplayCurrency(code);
    });
    connect(Store::instance(), &Store::changed, this, &RatesPage::refresh);
}

void RatesPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    refresh();
}

void RatesPage::refresh()
{
    Store *s = Store::instance();
    {
        const QSignalBlocker blocker(display_);
        display_->clear();
        for (const CurrencyInfo &c : s->currencies())
            display_->addItem(QStringLiteral("%1 · %2").arg(c.code, c.name), c.code);
        display_->setCurrentIndex(std::max(0, display_->findData(s->displayCurrency())));
    }
    note_->setText(QStringLiteral("当前显示：%1（%2），1 USD ≈ %3 %4")
                       .arg(Theme::currencyName(s->displayCurrency()), s->displayCurrency(),
                            QString::number(Theme::displayRate(), 'f',
                                            s->displayCurrency() == QStringLiteral("JPY") ? 2 : 4),
                            s->displayCurrency()));

    clearLayout(list_);
    for (const CurrencyInfo &c : s->currencies()) {
        auto *row = new QWidget;
        row->setFixedHeight(56);
        auto *h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(14);
        h->addWidget(makeLabel(c.code, 14, Theme::Text, QFont::DemiBold));
        h->addWidget(makeLabel(c.name, 12, Theme::TextDim));
        h->addStretch();
        h->addWidget(makeLabel(QStringLiteral("1 USD = %1 %2")
                                   .arg(QString::number(c.rate, 'f',
                                                        c.code == QStringLiteral("JPY") ? 2 : 4),
                                        c.code),
                               13, Theme::Text));
        auto *edit = makeOutlineButton(QStringLiteral("调整"), Icons::Kind::Edit);
        edit->setFixedHeight(32);
        h->addWidget(edit);
        list_->addWidget(row);
        auto *line = new QFrame;
        line->setFixedHeight(1);
        line->setStyleSheet(QStringLiteral("background:%1;border:none;")
                                .arg(Theme::divider().name()));
        list_->addWidget(line);

        connect(edit, &QPushButton::clicked, this, [this, c] {
            if (Dialogs::rate(this, c.code))
                refresh();
        });
    }

    const QString current = display_->currentData().toString();
    Q_UNUSED(current);
}

// ===========================================================================
// 关于
// ===========================================================================
AboutPage::AboutPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(Theme::pageMargins());
    outer->setSpacing(18);
    outer->addWidget(makePageHeader(QStringLiteral("关于"),
                                    QStringLiteral("LedgerDesk · 一个用 Qt 6 手写的个人记账台")));

    auto *card = new Card;
    card->setPadding(28, 24, 28, 24);
    auto *brand = new QHBoxLayout;
    brand->setSpacing(16);
    badge_ = new IconBadge(Icons::Kind::Wallet, Theme::accent(), Qt::white, 54, 15);
    brand->addWidget(badge_);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(4);
    titles->addWidget(makeLabel(QStringLiteral("LedgerDesk"), 22, Theme::Text, QFont::Bold));
    titles->addWidget(makeLabel(QStringLiteral("版本 3.0.0 · Qt 6.9.3 / C++17"), 12, Theme::TextDim));
    brand->addLayout(titles);
    brand->addStretch();
    card->body()->addLayout(brand);
    card->body()->addSpacing(16);

    const QStringList features = {
        QStringLiteral("概览：本月支出、资产概要、今天 / 本周 / 本月 / 今年四个周期的收支，以及 12 个月趋势。"),
        QStringLiteral("交易详情：按类型、账户、分类与月份筛选，双击或右键编辑任意一笔记录。"),
        QStringLiteral("统计分析：分类占比环形图、分类排行与 12 个月收支柱状图。"),
        QStringLiteral("预算管理（2.0 新增）：给总支出或分类设月度限额，进度条实时跟踪，达到阈值预警、超支标红，并按当前节奏预测月末支出。"),
        QStringLiteral("数据导出（2.0 新增）：把当前筛选结果导出为 CSV 表格（Excel 直接打开）或 JSON 快照（含汇总统计），两种格式共用同一套导出骨架。"),
        QStringLiteral("储蓄目标（3.0 新增）：为旅行、换电脑等目标定金额与期限，存入 / 取出实时更新进度，按当前节奏预测达成日期，并按状态分级提醒。"),
        QStringLiteral("年度报告（3.0 新增）：一页看懂全年收支、储蓄率、同比、12 个月趋势与分类 Top 5，自动生成洞察句子，并可一键导出 HTML 报表。"),
        QStringLiteral("基础数据：账户、分类、标签、模板与定时交易全部可增删改。"),
        QStringLiteral("汇率数据：金额以美元为基准存储，默认按人民币显示，也可切换欧元、日元、英镑与港币。"),
        QStringLiteral("设置：12 种背景色调一键切换（按钮、图标与图表线条会跟着换色，可随时恢复默认），并能一键清空全部交易流水。"),
    };
    for (const QString &f : features) {
        QLabel *item = makeLabel(QStringLiteral("·  ") + f, 13, Theme::TextDim);
        // 手机横屏宽度有限：长条目自动换行，避免横向滚动才能读完整句。
        if (Theme::isPhone())
            item->setWordWrap(true);
        card->body()->addWidget(item);
    }

    card->body()->addSpacing(18);
    const QString path = Store::instance()->dataPath();
    card->body()->addWidget(makeLabel(QStringLiteral("数据文件"), 12, Theme::TextDim));
    auto *pathRow = new QHBoxLayout;
    auto *pathLabel = makeLabel(path, 12, Theme::Text);
    pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathLabel->setWordWrap(true);
    pathRow->addWidget(pathLabel, 1);
    auto *open = makeOutlineButton(QStringLiteral("打开目录"), Icons::Kind::Folder);
    pathRow->addWidget(open);
    card->body()->addLayout(pathRow);

    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *reset = makeOutlineButton(QStringLiteral("重置为示例数据"), Icons::Kind::Refresh);
    actions->addWidget(reset);
    card->body()->addSpacing(8);
    card->body()->addLayout(actions);

    outer->addWidget(card);
    outer->addStretch();

    auto *scroll = makeScrollPage(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);

    connect(open, &QPushButton::clicked, this, [path] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        if (Dialogs::confirm(this, QStringLiteral("重置为示例数据？"),
                             QStringLiteral("当前所有账户与交易记录都会被示例数据覆盖，此操作不可撤销。"),
                             QStringLiteral("重置"), true))
            Store::instance()->resetDemo();
    });
}

void AboutPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    applyTint();
}

void AboutPage::applyTint()
{
    if (badge_)
        badge_->setColors(Theme::accent(), Qt::white);
}
