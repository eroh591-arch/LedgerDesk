#include "MobilePages.h"

#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QHash>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>
#include <QVBoxLayout>

#include "Budget.h"
#include "Dialogs.h"
#include "Export.h"
#include "Goal.h"
#include "Report.h"
#include "Widgets.h"

namespace Mobile {

namespace {

// 给页面画布上色。注意：不能写成 content->setStyleSheet("background:...")——
// 没带选择器的样式表会作用到这个控件下的所有子控件，把每个 QLabel 都刷成米色块。
void applyCanvas(QWidget *w)
{
    QPalette pal = w->palette();
    pal.setColor(QPalette::Window, Theme::bgColor());
    w->setPalette(pal);
    w->setAutoFillBackground(true);
}

QString money(double base)
{
    return Theme::symbol() + Theme::money(base);
}

QString moneyPlain(double base)
{
    return Theme::money(base);
}

QColor statusColor(BudgetStatus s)
{
    switch (s) {
    case BudgetStatus::Over:
        return QColor(0xB0, 0x3A, 0x3E);
    case BudgetStatus::Warning:
        return QColor(0xD9, 0x8E, 0x2B);
    case BudgetStatus::Idle:
        return Theme::TextFaint;
    default:
        return Theme::Expense;
    }
}

QColor goalColor(GoalStatus s)
{
    switch (s) {
    case GoalStatus::Overdue:
        return QColor(0xB0, 0x3A, 0x3E);
    case GoalStatus::Behind:
        return QColor(0xD9, 0x8E, 0x2B);
    case GoalStatus::Done:
        return QColor(0x2F, 0x8F, 0x6F);
    case GoalStatus::Paused:
        return Theme::TextFaint;
    default:
        return Theme::accent();
    }
}

// 分类 / 账户图标的稳定映射：同名分类每次都拿到同一个图标，不随列表顺序变化。
Icons::Kind iconForCategory(const QString &name)
{
    static const QHash<QString, Icons::Kind> map = {
        {QStringLiteral("餐饮"), Icons::Kind::Coins},
        {QStringLiteral("交通"), Icons::Kind::Repeat},
        {QStringLiteral("购物"), Icons::Kind::Wallet},
        {QStringLiteral("居住"), Icons::Kind::Home},
        {QStringLiteral("娱乐"), Icons::Kind::Pie},
        {QStringLiteral("医疗"), Icons::Kind::Plus},
        {QStringLiteral("学习"), Icons::Kind::Layers},
        {QStringLiteral("通讯"), Icons::Kind::Phone},
        {QStringLiteral("工资"), Icons::Kind::Bank},
        {QStringLiteral("奖金"), Icons::Kind::Coins},
        {QStringLiteral("投资"), Icons::Kind::BarChart},
        {QStringLiteral("转账"), Icons::Kind::Exchange},
    };
    return map.value(name, Icons::Kind::Grid);
}

QColor colorOf(const QString &hex, const QColor &fallback = Theme::accent())
{
    const QColor c(hex);
    return c.isValid() ? c : fallback;
}

// 一个可复用的「标题 + 数值」小卡。
QWidget *statBlock(const QString &title, QLabel **value, const QColor &color,
                   int px = 20)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    auto *t = new QLabel(title);
    t->setFont(fontOf(11));
    t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
    v->addWidget(t);
    auto *val = new QLabel(QStringLiteral("—"));
    val->setFont(Theme::numberFont(px, QFont::DemiBold));
    val->setStyleSheet(QStringLiteral("color:%1;").arg(color.name()));
    v->addWidget(val);
    *value = val;
    return w;
}

// 交易编辑对话框（手机版）：单列表单 + 大金额 + 分类胶囊 + 固定底栏。
class TxnDialog : public QDialog
{
public:
    explicit TxnDialog(QWidget *parent, const Transaction *edit, TxType preset)
        : QDialog(parent)
    {
        setWindowTitle(edit ? QStringLiteral("编辑记录") : QStringLiteral("记一笔"));
        setModal(true);
        setStyleSheet(QStringLiteral("QDialog{background:#FFFFFF;}"));
        // 手机上对话框按屏幕可用区域铺开：横屏高度只有 ~400dp，
        // 让表单进滚动区、底栏钉在最下面，比让 Qt 按 sizeHint 撑出一个超屏的框更稳。
        if (Theme::isPhone()) {
            QScreen *scr = screen();
            const QSize avail = scr ? scr->availableGeometry().size() : QSize(914, 411);
            setFixedSize(qMin(460, avail.width() - 40), avail.height() - 16);
        }

        Store *store = Store::instance();
        type_ = edit ? edit->type : preset;
        amount_ = edit ? Theme::toDisplay(edit->amount) : 0.0;

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        auto *bar = new QWidget;
        bar->setFixedHeight(50);
        auto *barRow = new QHBoxLayout(bar);
        barRow->setContentsMargins(16, 0, 16, 0);
        auto *title = new QLabel(edit ? QStringLiteral("编辑记录") : QStringLiteral("记一笔"));
        title->setFont(fontOf(16, QFont::DemiBold));
        title->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        barRow->addWidget(title);
        barRow->addStretch(1);
        outer->addWidget(bar);

        auto *area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *content = new QWidget;
        auto *v = new QVBoxLayout(content);
        v->setContentsMargins(16, 6, 16, 12);
        v->setSpacing(12);

        // ---- 类型切换（三段式）----
        auto *seg = new QWidget;
        auto *segRow = new QHBoxLayout(seg);
        segRow->setContentsMargins(0, 0, 0, 0);
        segRow->setSpacing(8);
        const QStringList names = {QStringLiteral("支出"), QStringLiteral("收入"),
                                   QStringLiteral("转账")};
        for (int i = 0; i < 3; ++i) {
            auto *b = new QPushButton(names.at(i));
            b->setMinimumHeight(42);
            b->setCursor(Qt::PointingHandCursor);
            segButtons_ << b;
            segRow->addWidget(b, 1);
            connect(b, &QPushButton::clicked, this, [this, i] {
                type_ = static_cast<TxType>(i);
                updateSegments();
                rebuildCategories();
            });
        }
        v->addWidget(seg);

        // ---- 金额 ----
        auto *amountCard = new QWidget;
        amountCard->setStyleSheet(QStringLiteral("background:%1;border-radius:14px;")
                                      .arg(Theme::softBg().name()));
        auto *amountBox = new QVBoxLayout(amountCard);
        amountBox->setContentsMargins(16, 12, 16, 14);
        amountBox->setSpacing(2);
        auto *amountHint = new QLabel(QStringLiteral("金额"));
        amountHint->setFont(fontOf(11));
        amountHint->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        amountBox->addWidget(amountHint);
        auto *amountRow = new QHBoxLayout;
        amountRow->setContentsMargins(0, 0, 0, 0);
        amountRow->setSpacing(6);
        auto *sym = new QLabel(Theme::symbol());
        sym->setFont(fontOf(20, QFont::DemiBold));
        sym->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        amountRow->addWidget(sym, 0, Qt::AlignBottom);
        amountValue_ = new QLabel;
        amountValue_->setFont(Theme::numberFont(32, QFont::DemiBold));
        amountValue_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        amountRow->addWidget(amountValue_, 1);
        auto *pick = new QPushButton(QStringLiteral("输入"));
        pick->setMinimumHeight(38);
        pick->setMinimumWidth(74);
        pick->setCursor(Qt::PointingHandCursor);
        pick->setStyleSheet(QStringLiteral(
                                "QPushButton{background:%1;border:none;border-radius:10px;"
                                "color:#FFFFFF;font-size:13px;font-weight:600;}")
                                .arg(Theme::accent().name()));
        connect(pick, &QPushButton::clicked, this, [this] {
            const double v = askAmount(this, QStringLiteral("输入金额"),
                                       QStringLiteral("最多两位小数"), amount_);
            if (v >= 0.0) {
                amount_ = v;
                updateAmount();
            }
        });
        amountRow->addWidget(pick, 0, Qt::AlignBottom);
        amountBox->addLayout(amountRow);
        v->addWidget(amountCard);

        // ---- 分类胶囊 ----
        categoryTitle_ = new QLabel(QStringLiteral("分类"));
        categoryTitle_->setFont(fontOf(12, QFont::Medium));
        categoryTitle_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        v->addWidget(categoryTitle_);
        auto *catWrap = new QWidget;
        catGrid_ = new QGridLayout(catWrap);
        catGrid_->setContentsMargins(0, 0, 0, 0);
        catGrid_->setSpacing(8);
        v->addWidget(catWrap);

        // ---- 账户 / 日期 / 备注 ----
        auto *form = new QVBoxLayout;
        form->setSpacing(8);
        form->addWidget(fieldLabel(QStringLiteral("账户")));
        account_ = new QComboBox;
        account_->setMinimumHeight(46);
        for (const auto &a : store->accounts())
            account_->addItem(a.name, a.id);
        form->addWidget(account_);

        toLabel_ = fieldLabel(QStringLiteral("转入账户"));
        toAccount_ = new QComboBox;
        toAccount_->setMinimumHeight(46);
        for (const auto &a : store->accounts())
            toAccount_->addItem(a.name, a.id);
        form->addWidget(toLabel_);
        form->addWidget(toAccount_);

        form->addWidget(fieldLabel(QStringLiteral("日期")));
        date_ = new QDateEdit;
        date_->setCalendarPopup(true);
        date_->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        date_->setMinimumHeight(46);
        date_->setDate(edit ? edit->time.date() : QDate::currentDate());
        form->addWidget(date_);

        form->addWidget(fieldLabel(QStringLiteral("备注")));
        note_ = new QLineEdit;
        note_->setPlaceholderText(QStringLiteral("写点什么（可不填）"));
        note_->setMinimumHeight(46);
        note_->setText(edit ? edit->note : QString());
        form->addWidget(note_);
        v->addLayout(form);

        error_ = new QLabel;
        error_->setWordWrap(true);
        error_->setFont(fontOf(12));
        error_->setStyleSheet(QStringLiteral("color:#B03A3E;"));
        error_->hide();
        v->addWidget(error_);

        v->addStretch(1);
        area->setWidget(content);
#ifdef Q_OS_ANDROID
        QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
#endif
        outer->addWidget(area, 1);

        // ---- 固定底栏 ----
        auto *footer = new QWidget;
        footer->setStyleSheet(QStringLiteral("background:#FFFFFF;"));
        auto *fRow = new QHBoxLayout(footer);
        fRow->setContentsMargins(16, 8, 16, 10);
        fRow->setSpacing(10);
        auto *cancel = new QPushButton(QStringLiteral("取消"));
        cancel->setMinimumHeight(48);
        cancel->setFont(fontOf(15, QFont::Medium));
        cancel->setStyleSheet(QStringLiteral(
                                  "QPushButton{background:%1;border:none;border-radius:12px;color:%2;}")
                                  .arg(Theme::softBg().name(), Theme::TextDim.name()));
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        auto *save = new QPushButton(QStringLiteral("保存"));
        save->setMinimumHeight(48);
        save->setFont(fontOf(15, QFont::DemiBold));
        save->setStyleSheet(QStringLiteral(
                                "QPushButton{background:%1;border:none;border-radius:12px;color:#FFFFFF;}")
                                .arg(Theme::accent().name()));
        connect(save, &QPushButton::clicked, this, [this, edit, store] {
            const QString err = validate();
            if (!err.isEmpty()) {
                error_->setText(err);
                error_->show();
                return;
            }
            Transaction t = edit ? *edit : Transaction();
            t.type = type_;
            t.amount = amount_ / Theme::displayRate();
            t.accountId = account_->currentData().toInt();
            t.toAccountId = type_ == TxType::Transfer ? toAccount_->currentData().toInt() : 0;
            t.categoryId = type_ == TxType::Transfer ? 0 : selectedCategory_;
            t.note = note_->text().trimmed();
            QDateTime when = t.time.isValid() ? t.time : QDateTime::currentDateTime();
            when.setDate(date_->date());
            t.time = when;
            if (edit) {
                if (!store->updateTransaction(t))
                    return;
            } else if (store->addTransaction(t) <= 0) {
                return;
            }
            accept();
        });
        fRow->addWidget(cancel, 1);
        fRow->addWidget(save, 2);
        outer->addWidget(footer);

        if (edit) {
            const int ai = account_->findData(edit->accountId);
            if (ai >= 0)
                account_->setCurrentIndex(ai);
            const int ti = toAccount_->findData(edit->toAccountId);
            if (ti >= 0)
                toAccount_->setCurrentIndex(ti);
            selectedCategory_ = edit->categoryId;
        }
        updateSegments();
        updateAmount();
        rebuildCategories();
    }

private:
    QLabel *fieldLabel(const QString &text)
    {
        auto *l = new QLabel(text);
        l->setFont(fontOf(12, QFont::Medium));
        l->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        return l;
    }

    void updateAmount()
    {
        amountValue_->setText(Theme::money(amount_));
        amountValue_->setStyleSheet(QStringLiteral("color:%1;")
                                        .arg(amount_ > 0.0 ? Theme::Text.name()
                                                           : Theme::TextFaint.name()));
    }

    void updateSegments()
    {
        for (int i = 0; i < segButtons_.size(); ++i) {
            const bool on = (i == int(type_));
            segButtons_[i]->setStyleSheet(
                QStringLiteral("QPushButton{background:%1;border:none;border-radius:11px;"
                               "color:%2;font-size:14px;font-weight:%3;}")
                    .arg(on ? Theme::accent().name() : Theme::softBg().name(),
                         on ? QStringLiteral("#FFFFFF") : Theme::TextDim.name(),
                         on ? QStringLiteral("600") : QStringLiteral("400")));
        }
        const bool transfer = (type_ == TxType::Transfer);
        categoryTitle_->setVisible(!transfer);
        catGrid_->parentWidget()->setVisible(!transfer);
        toLabel_->setVisible(transfer);
        toAccount_->setVisible(transfer);
    }

    void rebuildCategories()
    {
        while (QLayoutItem *item = catGrid_->takeAt(0)) {
            if (QWidget *w = item->widget())
                w->deleteLater();
            delete item;
        }
        categoryButtons_.clear();
        if (type_ == TxType::Transfer)
            return;
        Store *store = Store::instance();
        const auto cats = store->categoriesOf(type_);
        int row = 0, col = 0;
        for (const auto &c : cats) {
            auto *b = new QPushButton(c.name);
            b->setMinimumHeight(40);
            b->setCursor(Qt::PointingHandCursor);
            b->setCheckable(true);
            b->setChecked(c.id == selectedCategory_);
            b->setStyleSheet(
                QStringLiteral("QPushButton{background:%1;border:1px solid %2;border-radius:10px;"
                               "color:%3;font-size:13px;padding:0 12px;}"
                               "QPushButton:checked{background:%4;border-color:%4;color:#FFFFFF;}")
                    .arg(Theme::softBg().name(), Theme::divider().name(),
                         Theme::TextDim.name(), Theme::accent().name()));
            connect(b, &QPushButton::clicked, this, [this, id = c.id] {
                selectedCategory_ = id;
                for (QPushButton *other : categoryButtons_)
                    other->setChecked(other->property("catId").toInt() == id);
            });
            b->setProperty("catId", c.id);
            categoryButtons_ << b;
            catGrid_->addWidget(b, row, col);
            if (++col == 3) {
                col = 0;
                ++row;
            }
        }
        if (selectedCategory_ == 0 && !cats.isEmpty()) {
            selectedCategory_ = cats.first().id;
            categoryButtons_.first()->setChecked(true);
        }
    }

    QString validate() const
    {
        if (amount_ <= 0.0)
            return QStringLiteral("请输入金额");
        if (account_->currentData().toInt() <= 0)
            return QStringLiteral("请选择账户");
        if (type_ == TxType::Transfer) {
            if (toAccount_->currentData().toInt() <= 0)
                return QStringLiteral("请选择转入账户");
            if (toAccount_->currentData().toInt() == account_->currentData().toInt())
                return QStringLiteral("转出与转入不能是同一个账户");
        } else if (selectedCategory_ <= 0) {
            return QStringLiteral("请选择分类");
        }
        return QString();
    }

    TxType type_ = TxType::Expense;
    double amount_ = 0.0;
    int selectedCategory_ = 0;
    QVector<QPushButton *> segButtons_;
    QVector<QPushButton *> categoryButtons_;
    QLabel *amountValue_ = nullptr;
    QLabel *categoryTitle_ = nullptr;
    QGridLayout *catGrid_ = nullptr;
    QComboBox *account_ = nullptr;
    QComboBox *toAccount_ = nullptr;
    QLabel *toLabel_ = nullptr;
    QDateEdit *date_ = nullptr;
    QLineEdit *note_ = nullptr;
    QLabel *error_ = nullptr;
};

// 顶部「月份切换条」：‹ 2026年12月 ›
QWidget *monthSwitcher(QLabel **label, const std::function<void(int)> &onStep)
{
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *prev = new QPushButton(QStringLiteral("‹"));
    auto *next = new QPushButton(QStringLiteral("›"));
    for (QPushButton *b : {prev, next}) {
        b->setFixedSize(40, 40);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QStringLiteral(
                             "QPushButton{background:%1;border:none;border-radius:11px;"
                             "color:%2;font-size:19px;}")
                             .arg(Theme::softBg().name(), Theme::TextDim.name()));
    }
    QObject::connect(prev, &QPushButton::clicked, w, [onStep] { onStep(-1); });
    QObject::connect(next, &QPushButton::clicked, w, [onStep] { onStep(1); });

    auto *l = new QLabel;
    l->setFont(fontOf(15, QFont::DemiBold));
    l->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    l->setAlignment(Qt::AlignCenter);
    *label = l;

    h->addWidget(prev);
    h->addWidget(l, 1);
    h->addWidget(next);
    return w;
}

} // namespace

// ===========================================================================
// 概览
// ===========================================================================
DashboardPage::DashboardPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 12, PagePad, 14);
    v->setSpacing(Gap);

    // ---- 本月大卡 ----
    auto *hero = new Card;
    hero->setPadding(16, 14, 16, 14);
    {
        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        auto *t = new QLabel(QStringLiteral("本月支出"));
        t->setFont(fontOf(12));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        head->addWidget(t);
        head->addStretch(1);
        auto *link = new QPushButton(QStringLiteral("查看明细 ›"));
        link->setCursor(Qt::PointingHandCursor);
        link->setStyleSheet(QStringLiteral(
                                "QPushButton{background:transparent;border:none;color:%1;"
                                "font-size:12px;padding:2px;}")
                                .arg(Theme::accentDark().name()));
        connect(link, &QPushButton::clicked, this, &DashboardPage::ledgerRequested);
        head->addWidget(link);
        hero->body()->addLayout(head);

        auto *big = new QLabel(QStringLiteral("—"));
        big->setFont(Theme::numberFont(34, QFont::DemiBold));
        big->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        monthExpense_ = big;
        hero->body()->addWidget(big);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(24);
        row->addWidget(statBlock(QStringLiteral("本月收入"), &monthIncome_, Theme::Income, 17));
        row->addWidget(statBlock(QStringLiteral("本月结余"), &monthNet_, Theme::Expense, 17));
        row->addStretch(1);
        hero->body()->addLayout(row);
    }
    v->addWidget(hero);

    // ---- 四个周期 ----
    auto *periodCard = new Card;
    periodCard->setPadding(6, 6, 6, 6);
    {
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(2);
        const QStringList titles = {QStringLiteral("今天"), QStringLiteral("本周"),
                                    QStringLiteral("本月"), QStringLiteral("今年")};
        for (int i = 0; i < 4; ++i) {
            auto *cell = new QWidget;
            auto *cv = new QVBoxLayout(cell);
            cv->setContentsMargins(10, 10, 10, 10);
            cv->setSpacing(2);
            auto *title = new QLabel(titles.at(i));
            title->setFont(fontOf(11));
            title->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
            cv->addWidget(title);
            auto *val = new QLabel(QStringLiteral("—"));
            val->setFont(Theme::numberFont(15, QFont::DemiBold));
            val->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Income.name()));
            cv->addWidget(val);
            periodValue_[i] = val;
            auto *sub = new QLabel;
            sub->setFont(fontOf(10));
            sub->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextFaint.name()));
            cv->addWidget(sub);
            periodSub_[i] = sub;
            grid->addWidget(cell, i / 2, i % 2);
        }
        periodCard->body()->addLayout(grid);
    }
    v->addWidget(periodCard);

    // ---- 资产 ----
    auto *assetsCard = new Card;
    assetsCard->setPadding(16, 12, 16, 12);
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        auto *t = new QLabel(QStringLiteral("净资产"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        row->addWidget(t);
        row->addStretch(1);
        assetsLabel_ = new QLabel(QStringLiteral("—"));
        assetsLabel_->setFont(Theme::numberFont(17, QFont::DemiBold));
        assetsLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        row->addWidget(assetsLabel_);
        assetsCard->body()->addLayout(row);
    }
    v->addWidget(assetsCard);

    // ---- 最近交易 ----
    auto *recentCard = new Card;
    recentCard->setPadding(14, 10, 14, 6);
    {
        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        auto *t = new QLabel(QStringLiteral("最近记录"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        head->addWidget(t);
        head->addStretch(1);
        recentCard->body()->addLayout(head);

        recent_ = new QListWidget;
        recent_->setFrameShape(QFrame::NoFrame);
        recent_->setSelectionMode(QAbstractItemView::NoSelection);
        recent_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        recent_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        recent_->setStyleSheet(QStringLiteral("QListWidget{background:transparent;border:none;}"));
        recent_->setItemDelegate(new LedgerDelegate(recent_));
        recent_->setMinimumHeight(230);
        connect(recent_, &QListWidget::itemClicked, this, &DashboardPage::ledgerRequested);
        recentCard->body()->addWidget(recent_);

        empty_ = emptyHint(QStringLiteral("还没有记录，点下方「+」记第一笔"));
        recentCard->body()->addWidget(empty_);
    }
    v->addWidget(recentCard);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &DashboardPage::refresh);
    refresh();
}

void DashboardPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void DashboardPage::refresh()
{
    Store *s = Store::instance();
    const QDate today = QDate::currentDate();
    const DateRange month = Store::monthRange(today);
    const double exp = s->sum(TxType::Expense, month);
    const double inc = s->sum(TxType::Income, month);

    monthExpense_->setText(money(exp));
    monthIncome_->setText(money(inc));
    const double net = inc - exp;
    monthNet_->setText(money(net));
    monthNet_->setStyleSheet(QStringLiteral("color:%1;")
                                 .arg(net >= 0 ? Theme::Expense.name() : Theme::Income.name()));

    assetsLabel_->setText(money(s->netWorth()));

    const DateRange ranges[4] = {Store::dayRange(today), Store::weekRange(today),
                                 Store::monthRange(today), Store::yearRange(today.year())};
    for (int i = 0; i < 4; ++i) {
        const double e = s->sum(TxType::Expense, ranges[i]);
        periodValue_[i]->setText(money(e));
        periodSub_[i]->setText(QStringLiteral("收 %1").arg(money(s->sum(TxType::Income, ranges[i]))));
    }

    recent_->clear();
    const auto rows = s->transactionsSorted();
    int shown = 0;
    for (const auto &t : rows) {
        if (shown >= 4)
            break;
        const bool transfer = t.type == TxType::Transfer;
        auto *item = new QListWidgetItem;
        item->setData(RoleKind, 1);
        const QString cat = transfer ? QStringLiteral("转账") : s->categoryName(t.categoryId);
        item->setData(RoleTitle, cat);
        item->setData(RoleSubtitle,
                      QStringLiteral("%1 · %2").arg(s->accountName(t.accountId),
                                                    t.note.isEmpty()
                                                        ? QStringLiteral("%1月%2日")
                                                              .arg(t.time.date().month())
                                                              .arg(t.time.date().day())
                                                        : t.note));
        const double v = Theme::toDisplay(t.amount);
        item->setData(RoleValue,
                      (t.type == TxType::Income ? QStringLiteral("+") : QStringLiteral("-"))
                          + Theme::money(v));
        item->setData(RoleColor,
                      transfer ? Theme::TextDim
                               : (t.type == TxType::Income ? Theme::Income : Theme::Expense));
        item->setData(RoleIcon, int(iconForCategory(cat)));
        recent_->addItem(item);
        ++shown;
    }
    empty_->setVisible(shown == 0);
    recent_->setVisible(shown > 0);
}

// ===========================================================================
// 明细
// ===========================================================================
LedgerPage::LedgerPage(QWidget *parent) : QWidget(parent), month_(QDate::currentDate())
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 8, PagePad, 14);
    v->setSpacing(Gap);

    v->addWidget(monthSwitcher(&monthLabel_, [this](int step) {
        month_ = month_.addMonths(step);
        refresh();
    }));

    auto *sum = new Card;
    sum->setPadding(16, 12, 16, 12);
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(24);
        row->addWidget(statBlock(QStringLiteral("收入"), &incomeLabel_, Theme::Income, 17));
        row->addWidget(statBlock(QStringLiteral("支出"), &expenseLabel_, Theme::Expense, 17));
        row->addStretch(1);
        sum->body()->addLayout(row);
    }
    v->addWidget(sum);

    auto *listCard = new Card;
    listCard->setPadding(0, 4, 0, 4);
    {
        list_ = new QListWidget;
        list_->setFrameShape(QFrame::NoFrame);
        list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list_->setStyleSheet(QStringLiteral("QListWidget{background:transparent;border:none;}"));
        list_->setItemDelegate(new LedgerDelegate(list_));
        list_->setMinimumHeight(300);
        connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            if (item->data(RoleKind).toInt() != 1)
                return;
            const int id = item->data(Qt::UserRole + 20).toInt();
            for (const auto &t : rows_) {
                if (t.id != id)
                    continue;
                Transaction copy = t;
                TxnDialog dlg(window(), &copy, copy.type);
                if (dlg.exec() == QDialog::Accepted) {
                    refresh();
                    emit changed();
                }
                break;
            }
        });
        listCard->body()->addWidget(list_);
        empty_ = emptyHint(QStringLiteral("这个月还没有记录"));
        listCard->body()->addWidget(empty_);
    }
    v->addWidget(listCard, 1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &LedgerPage::refresh);
    refresh();
}

void LedgerPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void LedgerPage::openEditor(const Transaction *edit)
{
    TxnDialog dlg(window(), edit, edit ? edit->type : TxType::Expense);
    if (dlg.exec() == QDialog::Accepted) {
        refresh();
        emit changed();
    }
}

void LedgerPage::refresh()
{
    Store *s = Store::instance();
    monthLabel_->setText(QStringLiteral("%1年%2月").arg(month_.year()).arg(month_.month()));

    const DateRange range = Store::monthRange(month_);
    incomeLabel_->setText(money(s->sum(TxType::Income, range)));
    expenseLabel_->setText(money(s->sum(TxType::Expense, range)));

    rows_.clear();
    for (const auto &t : s->transactionsSorted())
        if (t.time.date() >= range.first.date() && t.time.date() <= range.second.date())
            rows_ << t;
    rebuildList();
}

void LedgerPage::rebuildList()
{
    Store *s = Store::instance();
    list_->clear();
    QDate lastDate;
    for (const auto &t : rows_) {
        const QDate d = t.time.date();
        if (d != lastDate) {
            lastDate = d;
            auto *head = new QListWidgetItem;
            head->setData(RoleKind, 0);
            head->setData(RoleTitle,
                          d == QDate::currentDate()
                              ? QStringLiteral("今天")
                              : QStringLiteral("%1月%2日  周%3")
                                    .arg(d.month())
                                    .arg(d.day())
                                    .arg(QStringLiteral("一二三四五六日").mid(d.dayOfWeek() - 1, 1)));
            head->setFlags(Qt::NoItemFlags);
            list_->addItem(head);
        }
        const bool transfer = t.type == TxType::Transfer;
        const QString cat = transfer ? QStringLiteral("转账") : s->categoryName(t.categoryId);
        auto *item = new QListWidgetItem;
        item->setData(RoleKind, 1);
        item->setData(RoleTitle, cat);
        QString sub = s->accountName(t.accountId);
        if (transfer)
            sub = QStringLiteral("%1 → %2").arg(s->accountName(t.accountId),
                                                s->accountName(t.toAccountId));
        if (!t.note.isEmpty())
            sub += QStringLiteral(" · ") + t.note;
        item->setData(RoleSubtitle, sub);
        const double v = Theme::toDisplay(t.amount);
        item->setData(RoleValue,
                      (t.type == TxType::Income ? QStringLiteral("+") : QStringLiteral("-"))
                          + Theme::money(v));
        item->setData(RoleColor,
                      transfer ? Theme::TextDim
                               : (t.type == TxType::Income ? Theme::Income : Theme::Expense));
        item->setData(RoleIcon, int(iconForCategory(cat)));
        item->setData(Qt::UserRole + 20, t.id);
        list_->addItem(item);
    }
    empty_->setVisible(rows_.isEmpty());
    list_->setVisible(!rows_.isEmpty());
}

// ===========================================================================
// 统计
// ===========================================================================
StatsPage::StatsPage(QWidget *parent) : QWidget(parent), month_(QDate::currentDate())
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 8, PagePad, 14);
    v->setSpacing(Gap);

    v->addWidget(monthSwitcher(&monthLabel_, [this](int step) {
        month_ = month_.addMonths(step);
        refresh();
    }));

    auto *donutCard = new Card;
    donutCard->setPadding(12, 12, 12, 8);
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(12);
        auto *dc = new DonutChart;
        dc->setMinimumSize(150, 150);
        dc->setMaximumSize(160, 160);
        donut_ = dc;
        row->addWidget(dc);
        auto *right = new QVBoxLayout;
        right->setSpacing(4);
        auto *t = new QLabel(QStringLiteral("本月支出"));
        t->setFont(fontOf(11));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        right->addWidget(t);
        totalLabel_ = new QLabel(QStringLiteral("—"));
        totalLabel_->setFont(Theme::numberFont(20, QFont::DemiBold));
        totalLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        right->addWidget(totalLabel_);
        right->addStretch(1);
        row->addLayout(right, 1);
        donutCard->body()->addLayout(row);
    }
    v->addWidget(donutCard);

    auto *rankCard = new Card;
    rankCard->setPadding(14, 10, 14, 10);
    {
        auto *t = new QLabel(QStringLiteral("分类排行"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        rankCard->body()->addWidget(t);
        ranking_ = new QVBoxLayout;
        ranking_->setSpacing(8);
        rankCard->body()->addLayout(ranking_);
    }
    v->addWidget(rankCard);

    auto *trendCard = new Card;
    trendCard->setPadding(12, 10, 12, 10);
    {
        auto *t = new QLabel(QStringLiteral("最近 12 个月"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        trendCard->body()->addWidget(t);
        auto *tc = new TrendChart;
        tc->setMinimumHeight(170);
        trend_ = tc;
        trendCard->body()->addWidget(tc);
    }
    v->addWidget(trendCard);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &StatsPage::refresh);
    refresh();
}

void StatsPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void StatsPage::refresh()
{
    Store *s = Store::instance();
    monthLabel_->setText(QStringLiteral("%1年%2月").arg(month_.year()).arg(month_.month()));
    const DateRange range = Store::monthRange(month_);
    const double total = s->sum(TxType::Expense, range);
    totalLabel_->setText(money(total));

    const auto shares = ReportService::categoryShares(*s, range, 5);
    QVector<DonutChart::Slice> slices;
    QVector<QColor> palette = {Theme::accent(), QColor(0xC9, 0x8A, 0x4B), QColor(0x9C, 0x6B, 0x3E),
                               QColor(0xD9, 0xA3, 0x6C), QColor(0xB8, 0x8B, 0x5E),
                               QColor(0x8A, 0x6A, 0x4A)};
    for (int i = 0; i < shares.size(); ++i) {
        DonutChart::Slice sl;
        sl.label = shares[i].name;
        sl.value = shares[i].amount;
        sl.color = palette.at(i % palette.size());
        slices << sl;
    }
    auto *dc = static_cast<DonutChart *>(donut_);
    if (dc)
        dc->setSlices(slices, QStringLiteral("支出"), moneyPlain(total));

    // 分类排行：名称 + 金额 + 占比条。
    while (QLayoutItem *item = ranking_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }
    if (shares.isEmpty()) {
        ranking_->addWidget(emptyHint(QStringLiteral("本月还没有支出记录")));
    } else {
        for (int i = 0; i < shares.size(); ++i) {
            auto *row = new QWidget;
            auto *rv = new QVBoxLayout(row);
            rv->setContentsMargins(0, 0, 0, 0);
            rv->setSpacing(4);
            auto *top = new QHBoxLayout;
            top->setContentsMargins(0, 0, 0, 0);
            auto *name = new QLabel(shares[i].name);
            name->setFont(fontOf(13, QFont::Medium));
            name->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
            top->addWidget(name);
            top->addStretch(1);
            auto *amt = new QLabel(money(shares[i].amount));
            amt->setFont(Theme::numberFont(13, QFont::DemiBold));
            amt->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
            top->addWidget(amt);
            rv->addLayout(top);
            auto *bar = new Bar;
            bar->setProgress(shares[i].share, palette.at(i % palette.size()));
            rv->addWidget(bar);
            ranking_->addWidget(row);
        }
    }

    QVector<TrendChart::Item> items;
    for (const auto &m : s->lastMonths(12)) {
        TrendChart::Item it;
        it.label = QStringLiteral("%1月").arg(m.month.month());
        it.income = m.income;
        it.expense = m.expense;
        items << it;
    }
    if (auto *tc = qobject_cast<TrendChart *>(trend_))
        tc->setItems(items);
}

// ===========================================================================
// 我的
// ===========================================================================
ProfilePage::ProfilePage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 12, PagePad, 14);
    v->setSpacing(Gap);

    auto *head = new Card;
    head->setPadding(16, 14, 16, 14);
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(12);
        auto *badge = new IconBadge(Icons::Kind::Wallet, Theme::accent(), QColor(Qt::white), 48, 14);
        row->addWidget(badge);
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        auto *t = new QLabel(QStringLiteral("LedgerDesk"));
        t->setFont(fontOf(16, QFont::DemiBold));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        col->addWidget(t);
        summary_ = new QLabel;
        summary_->setFont(fontOf(11));
        summary_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        col->addWidget(summary_);
        row->addLayout(col, 1);
        head->body()->addLayout(row);
    }
    v->addWidget(head);

    auto addGroup = [&](const QString &title) {
        v->addWidget(sectionLabel(title));
        auto *card = new Card;
        card->setPadding(4, 4, 4, 4);
        card->body()->setSpacing(0);
        v->addWidget(card);
        return card;
    };

    auto *moneyGroup = addGroup(QStringLiteral("记账"));
    {
        auto *r1 = new Row(Icons::Kind::BarChart, QStringLiteral("预算管理"));
        r1->setSubtitle(QStringLiteral("月度限额 · 预警 · 月末预测"));
        connect(r1, &Row::clicked, this, &ProfilePage::openBudgets);
        auto *r2 = new Row(Icons::Kind::Coins, QStringLiteral("储蓄目标"));
        r2->setSubtitle(QStringLiteral("目标进度 · 达成外推"));
        connect(r2, &Row::clicked, this, &ProfilePage::openGoals);
        auto *r3 = new Row(Icons::Kind::CalendarYear, QStringLiteral("年度报告"));
        r3->setSubtitle(QStringLiteral("全年体检 · 自动洞察"));
        connect(r3, &Row::clicked, this, &ProfilePage::openReport);
        moneyGroup->body()->addWidget(r1);
        moneyGroup->body()->addWidget(r2);
        moneyGroup->body()->addWidget(r3);
    }

    auto *dataGroup = addGroup(QStringLiteral("基础数据"));
    {
        struct Item {
            Icons::Kind kind;
            const char *title;
            void (ProfilePage::*signal)();
        };
        const Item items[] = {
            {Icons::Kind::Wallet, "账户", &ProfilePage::openAccounts},
            {Icons::Kind::Grid, "交易分类", &ProfilePage::openCategories},
            {Icons::Kind::Tag, "交易标签", &ProfilePage::openTags},
            {Icons::Kind::Layers, "交易模板", &ProfilePage::openTemplates},
            {Icons::Kind::Clock, "定时交易", &ProfilePage::openScheduled},
        };
        for (const Item &it : items) {
            auto *r = new Row(it.kind, QString::fromUtf8(it.title));
            connect(r, &Row::clicked, this, it.signal);
            dataGroup->body()->addWidget(r);
        }
    }

    auto *optGroup = addGroup(QStringLiteral("设置"));
    {
        auto *r1 = new Row(Icons::Kind::Palette, QStringLiteral("主题与外观"));
        connect(r1, &Row::clicked, this, &ProfilePage::openSettings);
        auto *r2 = new Row(Icons::Kind::Exchange, QStringLiteral("汇率与货币"));
        connect(r2, &Row::clicked, this, &ProfilePage::openRates);
        auto *r3 = new Row(Icons::Kind::Info, QStringLiteral("关于"));
        connect(r3, &Row::clicked, this, &ProfilePage::openAbout);
        optGroup->body()->addWidget(r1);
        optGroup->body()->addWidget(r2);
        optGroup->body()->addWidget(r3);
    }

    version_ = new QLabel(QStringLiteral("本地数据 · 版本 4.0.0"));
    version_->setFont(fontOf(11));
    version_->setAlignment(Qt::AlignCenter);
    version_->setStyleSheet(QStringLiteral("color:%1; padding:10px;")
                                .arg(Theme::TextFaint.name()));
    v->addWidget(version_);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &ProfilePage::refresh);
    refresh();
}

void ProfilePage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void ProfilePage::refresh()
{
    Store *s = Store::instance();
    summary_->setText(QStringLiteral("%1 笔记录 · %2 个账户 · 净资产 %3")
                          .arg(s->transactions().size())
                          .arg(s->accounts().size())
                          .arg(money(s->netWorth())));
}

// ===========================================================================
// 预算
// ===========================================================================
BudgetPage::BudgetPage(QWidget *parent) : QWidget(parent), month_(QDate::currentDate())
{
    auto *content = new QWidget;
    scrollContent_ = content;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 8, PagePad, 14);
    v->setSpacing(Gap);

    v->addWidget(monthSwitcher(&monthLabel_, [this](int step) {
        month_ = month_.addMonths(step);
        refresh();
    }));

    summaryLabel_ = new QLabel;
    summaryLabel_->setFont(fontOf(12));
    summaryLabel_->setWordWrap(true);
    summaryLabel_->setStyleSheet(QStringLiteral("color:%1; padding:0 4px;")
                                     .arg(Theme::TextDim.name()));
    v->addWidget(summaryLabel_);

    cards_ = new QVBoxLayout;
    cards_->setSpacing(Gap);
    v->addLayout(cards_);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &BudgetPage::refresh);
    refresh();
}

void BudgetPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void BudgetPage::editBudget(const Budget *edit)
{
    if (Dialogs::budget(window(), edit))
        refresh();
}

void BudgetPage::refresh()
{
    Store *s = Store::instance();
    monthLabel_->setText(QStringLiteral("%1年%2月").arg(month_.year()).arg(month_.month()));

    const auto sum = s->budgets().summarize(month_);
    if (sum.active > 0) {
        summaryLabel_->setText(QStringLiteral("限额 %1 · 已花 %2 · 预警 %3 · 超支 %4")
                                   .arg(money(sum.totalLimit), money(sum.totalSpent))
                                   .arg(sum.warning)
                                   .arg(sum.over));
    } else {
        summaryLabel_->setText(QStringLiteral("还没有启用中的预算，点右上角「+」添加"));
    }

    while (QLayoutItem *item = cards_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }

    const double threshold = s->budgets().warnThreshold();
    const auto items = s->budgets().evaluateAll(month_);
    if (items.isEmpty()) {
        auto *hint = emptyHint(QStringLiteral("给总支出或某个分类设一个月度限额，\n"
                                              "这里会实时显示执行进度与月末预测"));
        cards_->addWidget(hint);
        return;
    }

    for (const auto &p : items) {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        head->setSpacing(8);
        auto *name = new QLabel(p.budget.name);
        name->setFont(fontOf(15, QFont::DemiBold));
        name->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        head->addWidget(name);
        auto *chip = makeChip(budgetStatusLabel(p.status), statusColor(p.status),
                              statusColor(p.status));
        head->addWidget(chip);
        head->addStretch(1);
        auto *edit = new QToolButton;
        edit->setText(QStringLiteral("编辑"));
        edit->setCursor(Qt::PointingHandCursor);
        edit->setMinimumSize(52, 34);
        edit->setStyleSheet(QStringLiteral(
                                "QToolButton{background:%1;border:none;border-radius:9px;color:%2;"
                                "font-size:12px;}")
                                .arg(Theme::softBg().name(), Theme::TextDim.name()));
        connect(edit, &QToolButton::clicked, this, [this, b = p.budget] { editBudget(&b); });
        head->addWidget(edit);
        card->body()->addLayout(head);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(20);
        QLabel *spentLbl = nullptr;
        QLabel *limitLbl = nullptr;
        QLabel *leftLbl = nullptr;
        row->addWidget(statBlock(QStringLiteral("已花"), &spentLbl, statusColor(p.status), 16));
        row->addWidget(statBlock(QStringLiteral("限额"), &limitLbl, Theme::TextDim, 16));
        row->addWidget(statBlock(p.remaining >= 0 ? QStringLiteral("剩余") : QStringLiteral("超支"),
                                 &leftLbl,
                                 p.remaining >= 0 ? Theme::Expense : QColor(0xB0, 0x3A, 0x3E), 16));
        row->addStretch(1);
        card->body()->addLayout(row);
        spentLbl->setText(money(p.spent));
        limitLbl->setText(money(p.budget.limit));
        leftLbl->setText(money(qAbs(p.remaining)));

        auto *bar = new Bar;
        bar->setProgress(p.ratio, statusColor(p.status));
        card->body()->addWidget(bar);

        auto *foot = new QLabel(QStringLiteral("已用 %1% · 本月已过 %2/%3 天 · 月末约 %4")
                                    .arg(QString::number(p.ratio * 100.0, 'f', 1))
                                    .arg(p.daysElapsed)
                                    .arg(p.daysTotal)
                                    .arg(money(p.projected)));
        foot->setFont(fontOf(11));
        foot->setWordWrap(true);
        foot->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextFaint.name()));
        card->body()->addWidget(foot);
        Q_UNUSED(threshold);

        cards_->addWidget(card);
    }
}

// ===========================================================================
// 储蓄目标
// ===========================================================================
GoalsPage::GoalsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    scrollContent_ = content;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 14);
    v->setSpacing(Gap);

    summaryLabel_ = new QLabel;
    summaryLabel_->setFont(fontOf(12));
    summaryLabel_->setWordWrap(true);
    summaryLabel_->setStyleSheet(QStringLiteral("color:%1; padding:0 4px;")
                                     .arg(Theme::TextDim.name()));
    v->addWidget(summaryLabel_);

    capacityLabel_ = new QLabel;
    capacityLabel_->setFont(fontOf(11));
    capacityLabel_->setWordWrap(true);
    capacityLabel_->setStyleSheet(QStringLiteral("color:%1; padding:0 4px;")
                                      .arg(Theme::TextFaint.name()));
    v->addWidget(capacityLabel_);

    cards_ = new QVBoxLayout;
    cards_->setSpacing(Gap);
    v->addLayout(cards_);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &GoalsPage::refresh);
    refresh();
}

void GoalsPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void GoalsPage::editGoal(const SavingsGoal *edit)
{
    if (Dialogs::goal(window(), edit))
        refresh();
}

void GoalsPage::refresh()
{
    Store *s = Store::instance();
    const QDate today = QDate::currentDate();
    const double capacity = s->averageMonthlyNet(3);

    const auto sum = s->goals().summarize(today, capacity);
    if (sum.total > 0) {
        summaryLabel_->setText(QStringLiteral("目标总额 %1 · 已存 %2 · 还差 %3")
                                   .arg(money(sum.totalTarget), money(sum.totalSaved),
                                        money(qMax(0.0, sum.totalTarget - sum.totalSaved))));
        capacityLabel_->setText(QStringLiteral("进行中 %1 · 需加把劲 %2 · 已逾期 %3 · 已达成 %4%5")
                                    .arg(sum.active)
                                    .arg(sum.behind)
                                    .arg(sum.overdue)
                                    .arg(sum.done)
                                    .arg(capacity > 1e-9
                                             ? QStringLiteral("　·　月结余能力 %1")
                                                   .arg(money(capacity))
                                             : QString()));
    } else {
        summaryLabel_->setText(QStringLiteral("还没有储蓄目标，点右上角「+」添加"));
        capacityLabel_->clear();
    }

    while (QLayoutItem *item = cards_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }

    const auto items = s->goals().evaluateAll(today, capacity);
    if (items.isEmpty()) {
        cards_->addWidget(emptyHint(QStringLiteral("给旅行、换电脑这类目标定个金额和期限，\n"
                                                   "存钱进度会跟着实时更新")));
        return;
    }

    for (const auto &p : items) {
        auto *card = new Card;
        card->setPadding(14, 12, 14, 12);
        auto *head = new QHBoxLayout;
        head->setContentsMargins(0, 0, 0, 0);
        head->setSpacing(8);
        auto *name = new QLabel(p.goal.name);
        name->setFont(fontOf(15, QFont::DemiBold));
        name->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        head->addWidget(name);
        head->addWidget(makeChip(goalStatusLabel(p.status), goalColor(p.status),
                                 goalColor(p.status)));
        head->addStretch(1);
        auto *edit = new QToolButton;
        edit->setText(QStringLiteral("编辑"));
        edit->setCursor(Qt::PointingHandCursor);
        edit->setMinimumSize(52, 34);
        edit->setStyleSheet(QStringLiteral(
                                "QToolButton{background:%1;border:none;border-radius:9px;color:%2;"
                                "font-size:12px;}")
                                .arg(Theme::softBg().name(), Theme::TextDim.name()));
        connect(edit, &QToolButton::clicked, this, [this, g = p.goal] { editGoal(&g); });
        head->addWidget(edit);
        card->body()->addLayout(head);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(20);
        QLabel *savedLbl = nullptr;
        QLabel *targetLbl = nullptr;
        QLabel *leftLbl = nullptr;
        row->addWidget(statBlock(QStringLiteral("已存"), &savedLbl, QColor(0x2F, 0x8F, 0x6F), 16));
        row->addWidget(statBlock(QStringLiteral("目标"), &targetLbl, Theme::TextDim, 16));
        row->addWidget(statBlock(QStringLiteral("还差"), &leftLbl, Theme::Text, 16));
        row->addStretch(1);
        card->body()->addLayout(row);
        savedLbl->setText(money(p.saved));
        targetLbl->setText(money(p.goal.target));
        leftLbl->setText(money(p.remaining));

        auto *bar = new Bar;
        bar->setProgress(p.ratio, goalColor(p.status));
        card->body()->addWidget(bar);

        QString foot = QStringLiteral("进度 %1%").arg(QString::number(p.ratio * 100.0, 'f', 1));
        if (p.daysLeft >= 0)
            foot += QStringLiteral(" · 还剩 %1 天").arg(p.daysLeft);
        else
            foot += QStringLiteral(" · 已逾期 %1 天").arg(-p.daysLeft);
        if (p.requiredMonthly > 0.0)
            foot += QStringLiteral(" · 每月需存 %1").arg(money(p.requiredMonthly));
        if (p.canProject)
            foot += QStringLiteral(" · 预计 %1 达成").arg(p.projectedDate.toString(QStringLiteral("yyyy-MM-dd")));
        auto *footLabel = new QLabel(foot);
        footLabel->setFont(fontOf(11));
        footLabel->setWordWrap(true);
        footLabel->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextFaint.name()));
        card->body()->addWidget(footLabel);

        if (p.status != GoalStatus::Done && p.status != GoalStatus::Paused) {
            auto *actions = new QHBoxLayout;
            actions->setContentsMargins(0, 4, 0, 0);
            actions->setSpacing(8);
            auto *inBtn = new QPushButton(QStringLiteral("存入"));
            auto *outBtn = new QPushButton(QStringLiteral("取出"));
            for (QPushButton *b : {inBtn, outBtn}) {
                b->setMinimumHeight(42);
                b->setCursor(Qt::PointingHandCursor);
                actions->addWidget(b, 1);
            }
            inBtn->setStyleSheet(QStringLiteral(
                                     "QPushButton{background:%1;border:none;border-radius:11px;"
                                     "color:#FFFFFF;font-size:14px;font-weight:600;}")
                                     .arg(Theme::accent().name()));
            outBtn->setStyleSheet(QStringLiteral(
                                      "QPushButton{background:%1;border:none;border-radius:11px;"
                                      "color:%2;font-size:14px;}")
                                      .arg(Theme::softBg().name(), Theme::TextDim.name()));
            const int id = p.goal.id;
            const double remainingDisplay = Theme::toDisplay(p.remaining);
            const double savedDisplay = Theme::toDisplay(p.saved);
            connect(inBtn, &QPushButton::clicked, this,
                    [this, id, remainingDisplay] {
                        const double v = askAmount(window(), QStringLiteral("存入金额"),
                                                   QStringLiteral("不能超过还差的部分"),
                                                   0.0, qMax(0.0, remainingDisplay));
                        if (v < 0.0)
                            return;
                        Store::instance()->contributeGoal(id, v / Theme::displayRate());
                        refresh();
                    });
            connect(outBtn, &QPushButton::clicked, this,
                    [this, id, savedDisplay] {
                        const double v = askAmount(window(), QStringLiteral("取出金额"),
                                                   QStringLiteral("不能超过已存金额"),
                                                   0.0, qMax(0.0, savedDisplay));
                        if (v < 0.0)
                            return;
                        Store::instance()->withdrawGoal(id, v / Theme::displayRate());
                        refresh();
                    });
            card->body()->addLayout(actions);
        }

        cards_->addWidget(card);
    }
}

// ===========================================================================
// 年度报告
// ===========================================================================
ReportPage::ReportPage(QWidget *parent) : QWidget(parent), year_(QDate::currentDate().year())
{
    auto *content = new QWidget;
    scrollContent_ = content;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 14);
    v->setSpacing(Gap);

    auto *switcher = new QWidget;
    auto *row = new QHBoxLayout(switcher);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    auto *prev = new QPushButton(QStringLiteral("‹"));
    auto *next = new QPushButton(QStringLiteral("›"));
    for (QPushButton *b : {prev, next}) {
        b->setFixedSize(40, 40);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QStringLiteral(
                             "QPushButton{background:%1;border:none;border-radius:11px;"
                             "color:%2;font-size:19px;}")
                             .arg(Theme::softBg().name(), Theme::TextDim.name()));
    }
    yearLabel_ = new QLabel;
    yearLabel_->setFont(fontOf(15, QFont::DemiBold));
    yearLabel_->setAlignment(Qt::AlignCenter);
    yearLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
    row->addWidget(prev);
    row->addWidget(yearLabel_, 1);
    row->addWidget(next);
    connect(prev, &QPushButton::clicked, this, [this] {
        --year_;
        refresh();
    });
    connect(next, &QPushButton::clicked, this, [this] {
        ++year_;
        refresh();
    });
    v->addWidget(switcher);

    content_ = new QVBoxLayout;
    content_->setSpacing(Gap);
    v->addLayout(content_);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &ReportPage::refresh);
    refresh();
}

void ReportPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void ReportPage::refresh()
{
    Store *s = Store::instance();
    yearLabel_->setText(QStringLiteral("%1 年").arg(year_));

    while (QLayoutItem *item = content_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }

    const YearReport r = ReportService::build(*s, year_);

    auto *hero = new Card;
    hero->setPadding(16, 14, 16, 14);
    {
        auto *t = new QLabel(QStringLiteral("全年支出"));
        t->setFont(fontOf(12));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        hero->body()->addWidget(t);
        auto *big = new QLabel(money(r.expense));
        big->setFont(Theme::numberFont(30, QFont::DemiBold));
        big->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        hero->body()->addWidget(big);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(20);
        QLabel *inc = nullptr;
        QLabel *net = nullptr;
        QLabel *rate = nullptr;
        row->addWidget(statBlock(QStringLiteral("收入"), &inc, Theme::Income, 15));
        row->addWidget(statBlock(QStringLiteral("结余"), &net,
                                 r.net >= 0 ? Theme::Expense : Theme::Income, 15));
        row->addWidget(statBlock(QStringLiteral("储蓄率"), &rate, Theme::Text, 15));
        row->addStretch(1);
        hero->body()->addLayout(row);
        inc->setText(money(r.income));
        net->setText(money(r.net));
        rate->setText(QStringLiteral("%1%").arg(QString::number(r.savingsRate * 100.0, 'f', 1)));
    }
    content_->addWidget(hero);

    auto *grid = new Card;
    grid->setPadding(14, 10, 14, 10);
    {
        auto *g = new QGridLayout;
        g->setContentsMargins(0, 0, 0, 0);
        g->setHorizontalSpacing(12);
        g->setVerticalSpacing(10);
        struct Cell {
            QString title;
            QString value;
        };
        const QVector<Cell> cells = {
            {QStringLiteral("交易笔数"), QStringLiteral("%1 笔").arg(r.txCount)},
            {QStringLiteral("日均支出"), money(r.avgDailyExpense)},
            {QStringLiteral("无支出天数"), QStringLiteral("%1 天").arg(r.noSpendDays)},
            {QStringLiteral("最大单笔"), money(r.biggestExpense)},
            {QStringLiteral("收入同比"), QStringLiteral("%1%").arg(QString::number(r.incomeYoY * 100.0, 'f', 1))},
            {QStringLiteral("支出同比"), QStringLiteral("%1%").arg(QString::number(r.expenseYoY * 100.0, 'f', 1))},
        };
        for (int i = 0; i < cells.size(); ++i) {
            auto *cell = new QWidget;
            auto *cv = new QVBoxLayout(cell);
            cv->setContentsMargins(0, 0, 0, 0);
            cv->setSpacing(1);
            auto *t = new QLabel(cells[i].title);
            t->setFont(fontOf(11));
            t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
            cv->addWidget(t);
            auto *val = new QLabel(cells[i].value);
            val->setFont(fontOf(14, QFont::DemiBold));
            val->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
            cv->addWidget(val);
            g->addWidget(cell, i / 3, i % 3);
        }
        grid->body()->addLayout(g);
    }
    content_->addWidget(grid);

    if (!r.insights.isEmpty()) {
        auto *insight = new Card;
        insight->setPadding(14, 12, 14, 12);
        auto *t = new QLabel(QStringLiteral("洞察"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        insight->body()->addWidget(t);
        for (const QString &line : r.insights) {
            auto *l = new QLabel(QStringLiteral("·  ") + line);
            l->setFont(fontOf(12));
            l->setWordWrap(true);
            l->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
            insight->body()->addWidget(l);
        }
        content_->addWidget(insight);
    }

    if (!r.topCategories.isEmpty()) {
        auto *topCard = new Card;
        topCard->setPadding(14, 12, 14, 12);
        auto *t = new QLabel(QStringLiteral("支出分类 Top 5"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        topCard->body()->addWidget(t);
        for (const auto &c : r.topCategories) {
            auto *row = new QWidget;
            auto *rv = new QVBoxLayout(row);
            rv->setContentsMargins(0, 2, 0, 0);
            rv->setSpacing(4);
            auto *top = new QHBoxLayout;
            top->setContentsMargins(0, 0, 0, 0);
            auto *name = new QLabel(c.name);
            name->setFont(fontOf(13));
            name->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
            top->addWidget(name);
            top->addStretch(1);
            auto *amt = new QLabel(QStringLiteral("%1 · %2%")
                                       .arg(money(c.amount))
                                       .arg(QString::number(c.share * 100.0, 'f', 1)));
            amt->setFont(fontOf(12));
            amt->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
            top->addWidget(amt);
            rv->addLayout(top);
            auto *bar = new Bar;
            bar->setProgress(c.share, Theme::accent());
            rv->addWidget(bar);
            topCard->body()->addWidget(row);
        }
        content_->addWidget(topCard);
    }

    auto *trendCard = new Card;
    trendCard->setPadding(12, 10, 12, 10);
    {
        auto *t = new QLabel(QStringLiteral("12 个月收支"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        trendCard->body()->addWidget(t);
        auto *tc = new TrendChart;
        tc->setMinimumHeight(170);
        QVector<TrendChart::Item> items;
        for (const auto &m : r.months) {
            TrendChart::Item it;
            it.label = QStringLiteral("%1月").arg(m.month.month());
            it.income = m.income;
            it.expense = m.expense;
            items << it;
        }
        tc->setItems(items);
        trendCard->body()->addWidget(tc);
    }
    content_->addWidget(trendCard);
}

// ===========================================================================
// 基础数据列表
// ===========================================================================
DataListPage::DataListPage(Kind kind, QWidget *parent) : QWidget(parent), kind_(kind)
{
    auto *content = new QWidget;
    scrollContent_ = content;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 14);
    v->setSpacing(Gap);

    hint_ = new QLabel;
    hint_->setFont(fontOf(11));
    hint_->setWordWrap(true);
    hint_->setStyleSheet(QStringLiteral("color:%1; padding:0 4px;")
                             .arg(Theme::TextDim.name()));
    v->addWidget(hint_);

    auto *card = new Card;
    card->setPadding(4, 4, 4, 4);
    card->body()->setSpacing(0);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(0);
    card->body()->addLayout(rows_);
    v->addWidget(card);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &DataListPage::refresh);
    refresh();
}

void DataListPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void DataListPage::addItem()
{
    Store *s = Store::instance();
    switch (kind_) {
    case Accounts: Dialogs::account(window()); break;
    case Categories: Dialogs::category(window()); break;
    case Tags: Dialogs::tag(window()); break;
    case Templates: Dialogs::templateEdit(window()); break;
    case ScheduledItems: Dialogs::scheduled(window()); break;
    }
    Q_UNUSED(s);
    refresh();
}

void DataListPage::editItem(int id)
{
    Store *s = Store::instance();
    switch (kind_) {
    case Accounts:
        if (const Account *a = s->account(id))
            Dialogs::account(window(), a);
        break;
    case Categories:
        if (const Category *c = s->category(id))
            Dialogs::category(window(), c);
        break;
    case Tags:
        if (const Tag *t = s->tag(id))
            Dialogs::tag(window(), t);
        break;
    case Templates:
        for (const auto &t : s->templates())
            if (t.id == id)
                Dialogs::templateEdit(window(), &t);
        break;
    case ScheduledItems:
        for (const auto &t : s->scheduled())
            if (t.id == id)
                Dialogs::scheduled(window(), &t);
        break;
    }
    refresh();
}

void DataListPage::refresh()
{
    Store *s = Store::instance();
    while (QLayoutItem *item = rows_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }

    auto addRow = [this](Icons::Kind kind, const QString &title, const QString &sub,
                         const QString &value, const QColor &color, int id) {
        auto *r = new Row(kind, title);
        r->setSubtitle(sub);
        r->setValue(value, color);
        r->setBadgeColor(color);
        connect(r, &Row::clicked, this, [this, id] { editItem(id); });
        rows_->addWidget(r);
    };

    switch (kind_) {
    case Accounts:
        hint_->setText(QStringLiteral("点任意一行编辑，长按可删除（在编辑框里删除）"));
        for (const auto &a : s->accounts()) {
            addRow(a.isLiability() ? Icons::Kind::Card : Icons::Kind::Wallet, a.name, a.type,
                   money(a.balance), colorOf(a.color), a.id);
        }
        break;
    case Categories: {
        hint_->setText(QStringLiteral("支出与收入分类分开管理"));
        for (const auto &c : s->categories()) {
            addRow(iconForCategory(c.name), c.name, typeLabel(c.type),
                   QStringLiteral("%1 笔").arg(s->transactionCountForCategory(c.id)),
                   colorOf(c.color), c.id);
        }
        break;
    }
    case Tags:
        hint_->setText(QStringLiteral("标签用于给交易打多个角标"));
        for (const auto &t : s->tags())
            addRow(Icons::Kind::Tag, t.name, QString(), QString(), colorOf(t.color), t.id);
        break;
    case Templates:
        hint_->setText(QStringLiteral("常用记账模板，记账时一键带出"));
        for (const auto &t : s->templates())
            addRow(Icons::Kind::Layers, t.name,
                   QStringLiteral("%1 · %2").arg(typeLabel(t.type), s->categoryName(t.categoryId)),
                   money(t.amount), Theme::accent(), t.id);
        break;
    case ScheduledItems:
        hint_->setText(QStringLiteral("按日 / 周 / 月自动记账"));
        for (const auto &t : s->scheduled())
            addRow(Icons::Kind::Clock, t.name,
                   QStringLiteral("%1 · 下次 %2")
                       .arg(t.frequency, t.nextDate.toString(QStringLiteral("yyyy-MM-dd"))),
                   money(t.amount),
                   t.enabled ? Theme::accent() : Theme::TextFaint, t.id);
        break;
    }

    if (rows_->count() == 0)
        rows_->addWidget(emptyHint(QStringLiteral("还没有数据")));
}

// ===========================================================================
// 设置
// ===========================================================================
SettingsPage::SettingsPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 14);
    v->setSpacing(Gap);

    auto *themeCard = new Card;
    themeCard->setPadding(14, 12, 14, 14);
    {
        auto *t = new QLabel(QStringLiteral("背景色调"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        themeCard->body()->addWidget(t);
        bgName_ = new QLabel;
        bgName_->setFont(fontOf(11));
        bgName_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        themeCard->body()->addWidget(bgName_);

        auto *wrap = new QWidget;
        swatches_ = new QVBoxLayout(wrap);
        swatches_->setContentsMargins(0, 6, 0, 0);
        swatches_->setSpacing(10);
        themeCard->body()->addWidget(wrap);
    }
    v->addWidget(themeCard);

    auto *dataCard = new Card;
    dataCard->setPadding(14, 12, 14, 12);
    {
        auto *t = new QLabel(QStringLiteral("数据"));
        t->setFont(fontOf(13, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        dataCard->body()->addWidget(t);
        countLabel_ = new QLabel;
        countLabel_->setFont(fontOf(11));
        countLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        dataCard->body()->addWidget(countLabel_);

        auto *reset = new QPushButton(QStringLiteral("恢复示例账本"));
        reset->setMinimumHeight(46);
        reset->setCursor(Qt::PointingHandCursor);
        reset->setStyleSheet(QStringLiteral(
                                 "QPushButton{background:%1;border:none;border-radius:11px;"
                                 "color:%2;font-size:14px;}")
                                 .arg(Theme::softBg().name(), Theme::Text.name()));
        connect(reset, &QPushButton::clicked, this, [this] {
            if (!confirm(window(), QStringLiteral("恢复示例账本"),
                         QStringLiteral("当前全部交易会被示例数据覆盖，此操作不可撤销。")))
                return;
            Store::instance()->resetDemo();
            emit changed();
            refresh();
        });
        dataCard->body()->addWidget(reset);

        auto *clear = new QPushButton(QStringLiteral("清空全部交易"));
        clear->setMinimumHeight(46);
        clear->setCursor(Qt::PointingHandCursor);
        clear->setStyleSheet(QStringLiteral(
                                 "QPushButton{background:rgba(176,58,62,0.10);border:none;"
                                 "border-radius:11px;color:#B03A3E;font-size:14px;}")
                                 .arg(QString()));
        connect(clear, &QPushButton::clicked, this, [this] {
            if (!confirm(window(), QStringLiteral("清空全部交易"),
                         QStringLiteral("所有收支记录会被删除，账户余额一并归零。")))
                return;
            Store::instance()->clearTransactions();
            emit changed();
            refresh();
        });
        dataCard->body()->addWidget(clear);
    }
    v->addWidget(dataCard);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &SettingsPage::refresh);
    refresh();
}

void SettingsPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void SettingsPage::refresh()
{
    Store *s = Store::instance();
    bgName_->setText(Theme::bgPresetName(Theme::bgColor()));
    countLabel_->setText(QStringLiteral("共 %1 笔交易 · %2 个账户")
                             .arg(s->transactions().size())
                             .arg(s->accounts().size()));

    while (QLayoutItem *item = swatches_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(10);
    int count = 0;
    for (const QColor &c : Theme::bgPresets()) {
        auto *b = new QToolButton;
        b->setFixedSize(44, 44);
        b->setCursor(Qt::PointingHandCursor);
        const bool on = (c.name() == Theme::bgColor().name());
        b->setStyleSheet(QStringLiteral(
                             "QToolButton{background:%1;border:%2;border-radius:12px;}")
                             .arg(c.name(),
                                  on ? QStringLiteral("2px solid ") + Theme::accent().name()
                                     : QStringLiteral("1px solid rgba(0,0,0,0.10)")));
        connect(b, &QToolButton::clicked, this, [this, c] {
            Store::instance()->setBackgroundColor(c);
            if (qApp)
                qApp->setStyleSheet(Theme::styleSheet());
            emit changed();
            refresh();
        });
        row->addWidget(b);
        if (++count % 5 == 0) {
            swatches_->addLayout(row);
            row = new QHBoxLayout;
            row->setContentsMargins(0, 0, 0, 0);
            row->setSpacing(10);
        }
    }
    if (row->count() > 0) {
        row->addStretch(1);
        swatches_->addLayout(row);
    }
}

// ===========================================================================
// 关于
// ===========================================================================
AboutPage::AboutPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 12, PagePad, 14);
    v->setSpacing(Gap);

    auto *head = new Card;
    head->setPadding(16, 16, 16, 16);
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(12);
        row->addWidget(new IconBadge(Icons::Kind::Wallet, Theme::accent(), QColor(Qt::white), 52, 15));
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        auto *t = new QLabel(QStringLiteral("LedgerDesk"));
        t->setFont(fontOf(18, QFont::DemiBold));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        col->addWidget(t);
        auto *sub = new QLabel(QStringLiteral("版本 4.0.0 · Qt 6 / C++17"));
        sub->setFont(fontOf(11));
        sub->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        col->addWidget(sub);
        row->addLayout(col, 1);
        head->body()->addLayout(row);
    }
    v->addWidget(head);

    auto *featCard = new Card;
    featCard->setPadding(14, 12, 14, 12);
    {
        const QStringList features = {
            QStringLiteral("概览：本月收支、四个周期、净资产与最近记录。"),
            QStringLiteral("明细：按月浏览，点任意一笔即可编辑。"),
            QStringLiteral("统计：分类环形图、排行与 12 个月趋势。"),
            QStringLiteral("预算：总支出或分类月度限额，超支标红、月末预测。"),
            QStringLiteral("储蓄目标：定金额与期限，存入 / 取出实时更新进度。"),
            QStringLiteral("年度报告：全年体检、同比、洞察与分类 Top 5。"),
            QStringLiteral("基础数据：账户、分类、标签、模板、定时交易。"),
            QStringLiteral("设置：背景色调一键切换、数据管理。"),
        };
        for (const QString &f : features) {
            auto *l = new QLabel(QStringLiteral("·  ") + f);
            l->setFont(fontOf(12));
            l->setWordWrap(true);
            l->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
            featCard->body()->addWidget(l);
        }
    }
    v->addWidget(featCard);

    auto *pathCard = new Card;
    pathCard->setPadding(14, 12, 14, 12);
    {
        auto *t = new QLabel(QStringLiteral("数据文件"));
        t->setFont(fontOf(12, QFont::Medium));
        t->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::TextDim.name()));
        pathCard->body()->addWidget(t);
        auto *p = new QLabel(Store::instance()->dataPath());
        p->setFont(fontOf(11));
        p->setWordWrap(true);
        p->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::Text.name()));
        pathCard->body()->addWidget(p);
    }
    v->addWidget(pathCard);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));
}

// ===========================================================================
// 汇率
// ===========================================================================
RatesPage::RatesPage(QWidget *parent) : QWidget(parent)
{
    auto *content = new QWidget;
    scrollContent_ = content;
    applyCanvas(content);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(PagePad, 10, PagePad, 14);
    v->setSpacing(Gap);

    auto *t = new QLabel(QStringLiteral("金额以美元为基准存储，显示时按下面的汇率换算。"));
    t->setFont(fontOf(11));
    t->setWordWrap(true);
    t->setStyleSheet(QStringLiteral("color:%1; padding:0 4px;").arg(Theme::TextDim.name()));
    v->addWidget(t);

    auto *card = new Card;
    card->setPadding(4, 4, 4, 4);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(0);
    card->body()->addLayout(rows_);
    v->addWidget(card);
    v->addStretch(1);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scrollHost(content));

    connect(Store::instance(), &Store::changed, this, &RatesPage::refresh);
    refresh();
}

void RatesPage::showEvent(QShowEvent *e)
{
    refresh();
    QWidget::showEvent(e);
}

void RatesPage::refresh()
{
    Store *s = Store::instance();
    while (QLayoutItem *item = rows_->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }
    for (const auto &c : s->currencies()) {
        auto *r = new Row(Icons::Kind::Exchange,
                          QStringLiteral("%1 · %2").arg(c.code, c.name));
        const bool current = (c.code == s->displayCurrency());
        r->setSubtitle(current ? QStringLiteral("当前显示货币") : QStringLiteral("点按设置汇率"));
        r->setValue(QStringLiteral("%1%2").arg(c.symbol, QString::number(c.rate, 'f', 4)),
                    current ? Theme::accent() : Theme::TextDim);
        const QString code = c.code;
        connect(r, &Row::clicked, this, [this, code] {
            if (Dialogs::rate(window(), code))
                refresh();
        });
        rows_->addWidget(r);
    }
}

} // namespace Mobile
