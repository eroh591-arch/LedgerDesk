#include "Dialogs.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QDoubleValidator>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScroller>
#include <QVBoxLayout>
#include <functional>

#include "Theme.h"
#include "Widgets.h"

namespace {

// 桌面表单控件高 38dp 是给鼠标设计的；手机上统一抬到 46dp（Material 触摸下限之上）。
int fieldHeight()
{
    return Theme::isPhone() ? 46 : 38;
}

QLabel *cap(const QString &text)
{
    return makeLabel(text, 12, Theme::TextDim, QFont::Medium);
}

// 按最终宽度把高度算死的自动换行标签。弹层高度来自布局的 sizeHint，
// 而 sizeHint 是在「还不知道标签多宽」时算的，自动换行的标签会被算矮、文字被裁。
QLabel *wrappedBody(const QString &text, int px, const QColor &color, int contentWidth)
{
    auto *l = makeLabel(text, px, color);
    l->setWordWrap(true);
    const QFontMetrics fm(l->font());
    const QRect r = fm.boundingRect(QRect(0, 0, qMax(40, contentWidth), 10000),
                                    Qt::TextWordWrap, text);
    l->setFixedHeight(r.height() + 2);
    return l;
}

QLineEdit *lineInput(const QString &placeholder)
{
    auto *e = new QLineEdit;
    e->setPlaceholderText(placeholder);
    e->setFixedHeight(fieldHeight());
    e->setClearButtonEnabled(true);
    return e;
}

QComboBox *comboInput()
{
    auto *c = new QComboBox;
    c->setFixedHeight(fieldHeight());
    c->setCursor(Qt::PointingHandCursor);
    return c;
}

QDoubleSpinBox *moneyInput()
{
    auto *sp = new QDoubleSpinBox;
    sp->setDecimals(2);
    sp->setRange(0.0, 1e12);
    sp->setSingleStep(10.0);
    sp->setFixedHeight(fieldHeight());
    sp->setButtonSymbols(QAbstractSpinBox::NoButtons);
    sp->setAlignment(Qt::AlignRight);
    return sp;
}

QPushButton *actionButton(const QString &text, const QString &kind)
{
    auto *b = new QPushButton(text);
    b->setObjectName(kind);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(fieldHeight());
    b->setMinimumWidth(Theme::isPhone() ? 104 : 94);
    return b;
}

QVBoxLayout *shell(QDialog &dlg, const QString &title, const QString &subtitle, int width)
{
    dlg.setWindowTitle(title);
    dlg.setModal(true);
    if (Theme::isPhone()) {
        // 手机上可用高度有限：表单装进滚动区，对话框固定成接近屏幕大小，
        // 「取消 / 保存」钉在滚动区外面的底栏，表单再长按钮也不会被挤出屏幕。
        // 注意传的是对话框的父窗口：sheetSize 要的是「屏幕 / 手机窗口」的尺寸，
        // 传 &dlg 会拿到对话框自己还没布局时的默认大小。
        const QSize avail = Theme::sheetSize(dlg.parentWidget());
        // 同样做成整屏，避免底下页面的按钮从四周的缝里露出来。
        dlg.setFixedSize(avail);
        auto *outer = new QVBoxLayout(&dlg);
        outer->setContentsMargins(0, 0, 0, 0);
        auto *area = new QScrollArea;
        area->setFrameShape(QFrame::NoFrame);
        area->setWidgetResizable(true);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *content = new QWidget;
        auto *v = new QVBoxLayout(content);
        v->setContentsMargins(20, 14, 20, 14);
        v->setSpacing(8);
        area->setWidget(content);
        outer->addWidget(area, 1);
#ifdef Q_OS_ANDROID
        QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
#endif
        // 记下外层布局：footer() 把「取消 / 保存」钉在滚动区外面的底部，
        // 这样表单再长、校验提示再多，按钮也不会被挤出屏幕。
        dlg.setProperty("ldFooterLayout", QVariant::fromValue<QObject *>(outer));
        v->addWidget(makeLabel(title, 18, Theme::Text, QFont::Bold));
        if (!subtitle.isEmpty())
            v->addWidget(makeLabel(subtitle, 12, Theme::TextDim));
        v->addSpacing(2);
        return v;
    }
    dlg.setMinimumWidth(width);
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(10);
    v->addWidget(makeLabel(title, 19, Theme::Text, QFont::Bold));
    if (!subtitle.isEmpty())
        v->addWidget(makeLabel(subtitle, 12, Theme::TextDim));
    v->addSpacing(4);
    return v;
}

QPushButton *footer(QDialog &dlg, QVBoxLayout *v, QLabel *error,
                    const std::function<bool()> &validate,
                    const QString &okText = QStringLiteral("保存"))
{
    // 手机模式下按钮行挂在滚动区外层的固定底栏，其余情况仍加在表单末尾。
    QVBoxLayout *host = v;
    if (QObject *o = dlg.property("ldFooterLayout").value<QObject *>())
        if (auto *outer = qobject_cast<QVBoxLayout *>(o))
            host = outer;
    if (error) {
        error->setWordWrap(true);
        error->setStyleSheet(QStringLiteral("color:#B03A3E; font-size:12px;"));
        error->hide();
        if (host == v) {
            v->addWidget(error);
        } else {
            // 手机模式：校验提示也放在固定底栏里，滚动到任何位置都能看到为什么存不了。
            auto *errRow = new QHBoxLayout;
            errRow->setContentsMargins(20, 0, 20, 2);
            errRow->addWidget(error);
            host->addLayout(errRow);
        }
    }
    if (host == v)
        v->addSpacing(4);
    else
        // 表单末尾补一个弹性空隙。内容控件会被滚动区拉伸到视口高度，
        // 如果表单里没有一个「能吃掉多余空间」的项，QVBoxLayout 会把多余高度
        // 平摊给每一个标签和输入框——手机上就是把整张表单撑得稀稀拉拉。
        v->addStretch(1);
    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    if (host != v)
        row->setContentsMargins(20, 0, 20, 12);
    row->addStretch(1);
    auto *cancel = actionButton(QStringLiteral("取消"), QStringLiteral("ghost"));
    auto *ok = actionButton(okText, QStringLiteral("primary"));
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&dlg, validate]() {
        if (validate())
            dlg.accept();
    });
    row->addWidget(cancel);
    row->addWidget(ok);
    host->addLayout(row);
    return ok;
}

void addField(QVBoxLayout *v, const QString &label, QWidget *field)
{
    v->addWidget(cap(label));
    v->addWidget(field);
}

void fillAccounts(QComboBox *c, int selected)
{
    c->clear();
    for (const auto &a : Store::instance()->accounts())
        c->addItem(a.name, a.id);
    if (selected > 0) {
        const int idx = c->findData(selected);
        if (idx >= 0)
            c->setCurrentIndex(idx);
    }
}

void fillCategories(QComboBox *c, TxType type, int selected)
{
    c->clear();
    for (const auto &cat : Store::instance()->categoriesOf(type))
        c->addItem(cat.name, cat.id);
    if (selected > 0) {
        const int idx = c->findData(selected);
        if (idx >= 0)
            c->setCurrentIndex(idx);
    }
}

QString chipStyle()
{
    // 胶囊底/边框跟画布色相走，选中态用强调色，换背景色调时自然协调。
    return QStringLiteral(
               "QPushButton{background:%1;border:1px solid %2;border-radius:13px;"
               "padding:4px 12px;font-size:12px;color:%7;}"
               "QPushButton:hover{border-color:%3;}"
               "QPushButton:checked{background:%4;border-color:%5;color:%6;"
               "font-weight:600;}")
        .arg(Theme::softBg().name(), Theme::divider().name(), Theme::accentLine().name(),
             Theme::accentSoft().name(), Theme::accentLine().name(),
             Theme::accentDark().name(), Theme::textSoft().name());
}

} // namespace

// ---------------------------------------------------------------------------
// 交易
// ---------------------------------------------------------------------------
bool Dialogs::transaction(QWidget *parent, const Transaction *edit, TxType preset)
{
    Store *store = Store::instance();
    const bool isEdit = edit && edit->id > 0;
    if (!isEdit)
        edit = nullptr;
    QDialog dlg(parent);
    auto *v = shell(dlg, isEdit ? QStringLiteral("编辑交易") : QStringLiteral("添加交易"),
                    QStringLiteral("记录一笔支出、收入，或账户之间的转账"), 520);

    auto *typeSeg = new SegmentedControl({QStringLiteral("支出"), QStringLiteral("收入"),
                                          QStringLiteral("转账")});
    typeSeg->setCurrentIndex(edit ? int(edit->type) : int(preset));
    v->addWidget(typeSeg);
    v->addSpacing(2);

    v->addWidget(cap(QStringLiteral("金额")));
    auto *amountBox = new QFrame;
    amountBox->setObjectName(QStringLiteral("amountBox"));
    amountBox->setFixedHeight(Theme::isPhone() ? 64 : 58);
    amountBox->setStyleSheet(QStringLiteral(
        "QFrame#amountBox{background:%1;border:1px solid %2;border-radius:12px;}"
        "QLineEdit{background:transparent;border:none;font-size:24px;font-weight:600;"
        "color:#34302B;padding:0px;}")
                                 .arg(Theme::softBg().name(), Theme::divider().name()));
    auto *amountRow = new QHBoxLayout(amountBox);
    amountRow->setContentsMargins(15, 4, 15, 4);
    amountRow->setSpacing(8);
    auto *symbol = makeLabel(Theme::symbol(), 19, Theme::TextDim, QFont::DemiBold);
    amountRow->addWidget(symbol, 0, Qt::AlignVCenter);
    auto *amountEdit = new QLineEdit;
    auto *validator = new QDoubleValidator(0.0, 1e12, 2, amountEdit);
    validator->setNotation(QDoubleValidator::StandardNotation);
    amountEdit->setValidator(validator);
    amountEdit->setPlaceholderText(QStringLiteral("0.00"));
    amountEdit->setText(edit ? QString::number(edit->amount, 'f', 2) : QString());
    amountRow->addWidget(amountEdit, 1);
    v->addWidget(amountBox);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(14);

    auto *leftCol = new QVBoxLayout;
    leftCol->setSpacing(6);
    auto *accountCap = cap(QStringLiteral("账户"));
    auto *accountCombo = comboInput();
    fillAccounts(accountCombo, edit ? edit->accountId : 0);
    leftCol->addWidget(accountCap);
    leftCol->addWidget(accountCombo);
    leftCol->addStretch(1);

    auto *rightCol = new QVBoxLayout;
    rightCol->setSpacing(6);
    auto *catCap = cap(QStringLiteral("分类"));
    auto *catCombo = comboInput();
    auto *toCap = cap(QStringLiteral("转入账户"));
    auto *toCombo = comboInput();
    fillAccounts(toCombo, edit ? edit->toAccountId : 0);
    rightCol->addWidget(catCap);
    rightCol->addWidget(catCombo);
    rightCol->addWidget(toCap);
    rightCol->addWidget(toCombo);
    rightCol->addStretch(1);

    cols->addLayout(leftCol, 1);
    cols->addLayout(rightCol, 1);
    v->addLayout(cols);

    auto *whenRow = new QHBoxLayout;
    whenRow->setSpacing(14);
    auto *whenCol = new QVBoxLayout;
    whenCol->setSpacing(6);
    auto *whenEdit = new QDateTimeEdit(edit ? edit->time : QDateTime::currentDateTime());
    whenEdit->setCalendarPopup(true);
    whenEdit->setDisplayFormat(QStringLiteral("yyyy年M月d日 HH:mm"));
    whenEdit->setFixedHeight(fieldHeight());
    whenCol->addWidget(cap(QStringLiteral("日期时间")));
    whenCol->addWidget(whenEdit);

    auto *noteCol = new QVBoxLayout;
    noteCol->setSpacing(6);
    auto *noteEdit = lineInput(QStringLiteral("比如：午餐 · 公司楼下"));
    noteEdit->setClearButtonEnabled(false);
    noteEdit->setText(edit ? edit->note : QString());
    noteCol->addWidget(cap(QStringLiteral("备注")));
    noteCol->addWidget(noteEdit);

    whenRow->addLayout(whenCol, 1);
    whenRow->addLayout(noteCol, 1);
    v->addLayout(whenRow);

    v->addWidget(cap(QStringLiteral("标签")));
    auto *tagWrap = new QWidget;
    auto *tagGrid = new QGridLayout(tagWrap);
    tagGrid->setContentsMargins(0, 0, 0, 0);
    tagGrid->setHorizontalSpacing(8);
    tagGrid->setVerticalSpacing(8);
    QList<QPair<int, QPushButton *>> tagButtons;
    int tagIndex = 0;
    for (const auto &tag : store->tags()) {
        auto *b = new QPushButton(tag.name);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(chipStyle());
        b->setChecked(edit && edit->tagIds.contains(tag.id));
        b->setMinimumHeight(Theme::isPhone() ? 44 : 28);
        tagGrid->addWidget(b, tagIndex / 4, tagIndex % 4);
        tagButtons.append({tag.id, b});
        ++tagIndex;
    }
    tagGrid->setColumnStretch(3, 1);
    v->addWidget(tagWrap);

    auto applyType = [&](int idx) {
        const TxType type = TxType(idx);
        const bool transfer = type == TxType::Transfer;
        accountCap->setText(transfer ? QStringLiteral("转出账户") : QStringLiteral("账户"));
        catCap->setVisible(!transfer);
        catCombo->setVisible(!transfer);
        toCap->setVisible(transfer);
        toCombo->setVisible(transfer);
        if (!transfer) {
            const int keep = edit ? edit->categoryId : 0;
            fillCategories(catCombo, type, keep);
        }
        if (transfer && toCombo->count() > 1 && toCombo->currentIndex() == 0)
            toCombo->setCurrentIndex(1);
    };
    QObject::connect(typeSeg, &SegmentedControl::currentChanged, &dlg, applyType);
    applyType(typeSeg->currentIndex());

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        const double amount = amountEdit->text().toDouble();
        if (amount <= 0.001) {
            error->setText(QStringLiteral("请输入大于 0 的金额"));
            error->show();
            return false;
        }
        if (typeSeg->currentIndex() == int(TxType::Transfer)) {
            if (accountCombo->currentData().toInt() <= 0 || toCombo->currentData().toInt() <= 0) {
                error->setText(QStringLiteral("请选择转出与转入账户"));
                error->show();
                return false;
            }
            if (accountCombo->currentData().toInt() == toCombo->currentData().toInt()) {
                error->setText(QStringLiteral("转出与转入账户不能相同"));
                error->show();
                return false;
            }
        } else if (catCombo->currentData().toInt() <= 0) {
            error->setText(QStringLiteral("请选择分类"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Transaction t = edit ? *edit : Transaction();
    t.type = TxType(typeSeg->currentIndex());
    t.amount = amountEdit->text().toDouble();
    t.accountId = accountCombo->currentData().toInt();
    t.categoryId = t.type == TxType::Transfer ? 0 : catCombo->currentData().toInt();
    t.toAccountId = t.type == TxType::Transfer ? toCombo->currentData().toInt() : 0;
    t.time = whenEdit->dateTime();
    t.note = noteEdit->text().trimmed();
    t.tagIds.clear();
    for (const auto &pair : tagButtons)
        if (pair.second->isChecked())
            t.tagIds << pair.first;

    if (edit)
        store->updateTransaction(t);
    else
        store->addTransaction(t);
    return true;
}

// ---------------------------------------------------------------------------
// 账户
// ---------------------------------------------------------------------------
bool Dialogs::account(QWidget *parent, const Account *edit)
{
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑账户") : QStringLiteral("添加账户"),
                    QStringLiteral("账户余额会随每一笔交易自动更新"), 460);

    auto *nameEdit = lineInput(QStringLiteral("比如：招商银行储蓄卡"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("账户名称"), nameEdit);

    auto *typeCombo = comboInput();
    typeCombo->addItems({QStringLiteral("储蓄卡"), QStringLiteral("信用卡"), QStringLiteral("电子钱包"),
                         QStringLiteral("现金"), QStringLiteral("投资"), QStringLiteral("贷款")});
    if (edit) {
        const int idx = typeCombo->findText(edit->type);
        if (idx >= 0)
            typeCombo->setCurrentIndex(idx);
    }
    addField(v, QStringLiteral("账户类型"), typeCombo);

    auto *balanceSpin = moneyInput();
    balanceSpin->setRange(-1e12, 1e12);
    balanceSpin->setPrefix(Theme::symbol() + QStringLiteral(" "));
    balanceSpin->setValue(edit ? edit->balance : 0.0);
    addField(v, QStringLiteral("当前余额"), balanceSpin);

    v->addWidget(cap(QStringLiteral("账户颜色")));
    auto *picker = new ColorPicker;
    picker->setColor(edit ? QColor(edit->color) : Theme::accent());
    v->addWidget(picker);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            error->setText(QStringLiteral("请输入账户名称"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Account a = edit ? *edit : Account();
    a.name = nameEdit->text().trimmed();
    a.type = typeCombo->currentText();
    a.balance = balanceSpin->value();
    a.color = picker->color().name();
    if (edit)
        Store::instance()->updateAccount(a);
    else
        Store::instance()->addAccount(a);
    return true;
}

// ---------------------------------------------------------------------------
// 分类
// ---------------------------------------------------------------------------
bool Dialogs::category(QWidget *parent, const Category *edit, TxType preset)
{
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑分类") : QStringLiteral("添加分类"),
                    QStringLiteral("分类用于统计支出与收入的去向"), 440);

    auto *typeSeg = new SegmentedControl({QStringLiteral("支出"), QStringLiteral("收入")});
    typeSeg->setCurrentIndex(edit ? (edit->type == TxType::Income ? 1 : 0)
                                  : (preset == TxType::Income ? 1 : 0));
    v->addWidget(cap(QStringLiteral("分类类型")));
    v->addWidget(typeSeg);

    auto *nameEdit = lineInput(QStringLiteral("比如：餐饮"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("分类名称"), nameEdit);

    v->addWidget(cap(QStringLiteral("分类颜色")));
    auto *picker = new ColorPicker;
    picker->setColor(edit ? QColor(edit->color) : Theme::accent());
    v->addWidget(picker);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            error->setText(QStringLiteral("请输入分类名称"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Category c = edit ? *edit : Category();
    c.name = nameEdit->text().trimmed();
    c.type = typeSeg->currentIndex() == 1 ? TxType::Income : TxType::Expense;
    c.color = picker->color().name();
    if (edit)
        Store::instance()->updateCategory(c);
    else
        Store::instance()->addCategory(c);
    return true;
}

// ---------------------------------------------------------------------------
// 标签
// ---------------------------------------------------------------------------
bool Dialogs::tag(QWidget *parent, const Tag *edit)
{
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑标签") : QStringLiteral("添加标签"),
                    QStringLiteral("标签让账目可以跨分类检索"), 420);

    auto *nameEdit = lineInput(QStringLiteral("比如：必要支出"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("标签名称"), nameEdit);

    v->addWidget(cap(QStringLiteral("标签颜色")));
    auto *picker = new ColorPicker;
    picker->setColor(edit ? QColor(edit->color) : Theme::accent());
    v->addWidget(picker);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            error->setText(QStringLiteral("请输入标签名称"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Tag t = edit ? *edit : Tag();
    t.name = nameEdit->text().trimmed();
    t.color = picker->color().name();
    if (edit)
        Store::instance()->updateTag(t);
    else
        Store::instance()->addTag(t);
    return true;
}

// ---------------------------------------------------------------------------
// 模板
// ---------------------------------------------------------------------------
bool Dialogs::templateEdit(QWidget *parent, const Template *edit)
{
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑模板") : QStringLiteral("添加模板"),
                    QStringLiteral("把常用的记账内容存成模板，一键复用"), 480);

    auto *nameEdit = lineInput(QStringLiteral("比如：早餐"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("模板名称"), nameEdit);

    auto *typeSeg = new SegmentedControl({QStringLiteral("支出"), QStringLiteral("收入")});
    typeSeg->setCurrentIndex(edit && edit->type == TxType::Income ? 1 : 0);
    v->addWidget(cap(QStringLiteral("类型")));
    v->addWidget(typeSeg);

    auto *amountSpin = moneyInput();
    amountSpin->setPrefix(Theme::symbol() + QStringLiteral(" "));
    amountSpin->setValue(edit ? edit->amount : 0.0);
    addField(v, QStringLiteral("金额"), amountSpin);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(14);
    auto *accCol = new QVBoxLayout;
    accCol->setSpacing(6);
    auto *accountCombo = comboInput();
    fillAccounts(accountCombo, edit ? edit->accountId : 0);
    accCol->addWidget(cap(QStringLiteral("账户")));
    accCol->addWidget(accountCombo);

    auto *catCol = new QVBoxLayout;
    catCol->setSpacing(6);
    auto *catCombo = comboInput();
    catCol->addWidget(cap(QStringLiteral("分类")));
    catCol->addWidget(catCombo);
    cols->addLayout(accCol, 1);
    cols->addLayout(catCol, 1);
    v->addLayout(cols);

    auto *noteEdit = lineInput(QStringLiteral("备注"));
    noteEdit->setText(edit ? edit->note : QString());
    addField(v, QStringLiteral("备注"), noteEdit);

    auto *error = new QLabel;

    auto applyType = [&](int idx) {
        fillCategories(catCombo, idx == 1 ? TxType::Income : TxType::Expense,
                       edit ? edit->categoryId : 0);
    };
    QObject::connect(typeSeg, &SegmentedControl::currentChanged, &dlg, applyType);
    applyType(typeSeg->currentIndex());

    footer(dlg, v, error, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            error->setText(QStringLiteral("请输入模板名称"));
            error->show();
            return false;
        }
        if (amountSpin->value() <= 0.001) {
            error->setText(QStringLiteral("请输入大于 0 的金额"));
            error->show();
            return false;
        }
        if (catCombo->currentData().toInt() <= 0) {
            error->setText(QStringLiteral("请选择分类"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Template t = edit ? *edit : Template();
    t.name = nameEdit->text().trimmed();
    t.type = typeSeg->currentIndex() == 1 ? TxType::Income : TxType::Expense;
    t.amount = amountSpin->value();
    t.accountId = accountCombo->currentData().toInt();
    t.categoryId = catCombo->currentData().toInt();
    t.note = noteEdit->text().trimmed();
    if (edit)
        Store::instance()->updateTemplate(t);
    else
        Store::instance()->addTemplate(t);
    return true;
}

// ---------------------------------------------------------------------------
// 定时交易
// ---------------------------------------------------------------------------
bool Dialogs::scheduled(QWidget *parent, const Scheduled *edit)
{
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑定时交易")
                              : QStringLiteral("添加定时交易"),
                    QStringLiteral("到期后可以一键记入账本"), 480);

    auto *nameEdit = lineInput(QStringLiteral("比如：每月房租"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("名称"), nameEdit);

    auto *typeSeg = new SegmentedControl({QStringLiteral("支出"), QStringLiteral("收入")});
    typeSeg->setCurrentIndex(edit && edit->type == TxType::Income ? 1 : 0);
    v->addWidget(cap(QStringLiteral("类型")));
    v->addWidget(typeSeg);

    auto *amountSpin = moneyInput();
    amountSpin->setPrefix(Theme::symbol() + QStringLiteral(" "));
    amountSpin->setValue(edit ? edit->amount : 0.0);
    addField(v, QStringLiteral("金额"), amountSpin);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(14);
    auto *accCol = new QVBoxLayout;
    accCol->setSpacing(6);
    auto *accountCombo = comboInput();
    fillAccounts(accountCombo, edit ? edit->accountId : 0);
    accCol->addWidget(cap(QStringLiteral("账户")));
    accCol->addWidget(accountCombo);

    auto *catCol = new QVBoxLayout;
    catCol->setSpacing(6);
    auto *catCombo = comboInput();
    catCol->addWidget(cap(QStringLiteral("分类")));
    catCol->addWidget(catCombo);
    cols->addLayout(accCol, 1);
    cols->addLayout(catCol, 1);
    v->addLayout(cols);

    auto *freqRow = new QHBoxLayout;
    freqRow->setSpacing(14);
    auto *freqCol = new QVBoxLayout;
    freqCol->setSpacing(6);
    auto *freqCombo = comboInput();
    freqCombo->addItems({QStringLiteral("每天"), QStringLiteral("每周"), QStringLiteral("每月"),
                         QStringLiteral("每年")});
    if (edit) {
        const int idx = freqCombo->findText(edit->frequency);
        if (idx >= 0)
            freqCombo->setCurrentIndex(idx);
    }
    freqCol->addWidget(cap(QStringLiteral("频率")));
    freqCol->addWidget(freqCombo);

    auto *dateCol = new QVBoxLayout;
    dateCol->setSpacing(6);
    auto *dateEdit = new QDateEdit(edit ? edit->nextDate : QDate::currentDate().addDays(1));
    dateEdit->setCalendarPopup(true);
    dateEdit->setDisplayFormat(QStringLiteral("yyyy年M月d日"));
    dateEdit->setFixedHeight(fieldHeight());
    dateCol->addWidget(cap(QStringLiteral("下次日期")));
    dateCol->addWidget(dateEdit);
    freqRow->addLayout(freqCol, 1);
    freqRow->addLayout(dateCol, 1);
    v->addLayout(freqRow);

    auto *enabled = new QCheckBox(QStringLiteral("启用这条定时交易"));
    enabled->setChecked(edit ? edit->enabled : true);
    v->addWidget(enabled);

    auto *error = new QLabel;

    auto applyType = [&](int idx) {
        fillCategories(catCombo, idx == 1 ? TxType::Income : TxType::Expense,
                       edit ? edit->categoryId : 0);
    };
    QObject::connect(typeSeg, &SegmentedControl::currentChanged, &dlg, applyType);
    applyType(typeSeg->currentIndex());

    footer(dlg, v, error, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            error->setText(QStringLiteral("请输入名称"));
            error->show();
            return false;
        }
        if (amountSpin->value() <= 0.001) {
            error->setText(QStringLiteral("请输入大于 0 的金额"));
            error->show();
            return false;
        }
        if (catCombo->currentData().toInt() <= 0) {
            error->setText(QStringLiteral("请选择分类"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Scheduled s = edit ? *edit : Scheduled();
    s.name = nameEdit->text().trimmed();
    s.type = typeSeg->currentIndex() == 1 ? TxType::Income : TxType::Expense;
    s.amount = amountSpin->value();
    s.accountId = accountCombo->currentData().toInt();
    s.categoryId = catCombo->currentData().toInt();
    s.frequency = freqCombo->currentText();
    s.nextDate = dateEdit->date();
    s.enabled = enabled->isChecked();
    if (edit)
        Store::instance()->updateScheduled(s);
    else
        Store::instance()->addScheduled(s);
    return true;
}

// ---------------------------------------------------------------------------
// 预算（v2.0）
// ---------------------------------------------------------------------------
bool Dialogs::budget(QWidget *parent, const Budget *edit)
{
    Store *store = Store::instance();
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑预算") : QStringLiteral("添加预算"),
                    QStringLiteral("限额按显示货币输入，保存时换算回美元基准"), 460);

    auto *nameEdit = lineInput(QStringLiteral("比如：餐饮月度预算"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("预算名称"), nameEdit);

    auto *scopeCombo = comboInput();
    scopeCombo->addItem(QStringLiteral("总预算（全部支出）"), 0);
    for (const auto &cat : store->categoriesOf(TxType::Expense))
        scopeCombo->addItem(QStringLiteral("分类 · ") + cat.name, cat.id);
    if (edit) {
        const int idx = scopeCombo->findData(edit->categoryId);
        if (idx >= 0)
            scopeCombo->setCurrentIndex(idx);
    }
    addField(v, QStringLiteral("预算范围"), scopeCombo);

    auto *limitSpin = moneyInput();
    limitSpin->setPrefix(Theme::symbol() + QStringLiteral(" "));
    // 界面显示货币 ↔ USD 基准的换算只在这一处做。
    limitSpin->setValue(edit ? Theme::toDisplay(edit->limit) : 0.0);
    addField(v, QStringLiteral("月度限额"), limitSpin);

    auto *enabled = new QCheckBox(QStringLiteral("启用这条预算（停用后不参与统计与预警）"));
    enabled->setChecked(edit ? edit->enabled : true);
    v->addWidget(enabled);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            error->setText(QStringLiteral("请输入预算名称"));
            error->show();
            return false;
        }
        if (limitSpin->value() <= 0.0) {
            error->setText(QStringLiteral("限额必须大于 0"));
            error->show();
            return false;
        }
        const int catId = scopeCombo->currentData().toInt();
        if (store->budgets().conflicts(catId, edit ? edit->id : 0)) {
            error->setText(QStringLiteral("该范围已有一条预算（含停用的），请编辑那一条"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    Budget b = edit ? *edit : Budget();
    b.name = nameEdit->text().trimmed();
    b.categoryId = scopeCombo->currentData().toInt();
    b.limit = limitSpin->value() / Theme::displayRate();   // 显示货币 → USD
    b.enabled = enabled->isChecked();
    if (!b.created.isValid())
        b.created = QDate::currentDate();
    if (edit)
        store->updateBudget(b);
    else
        store->addBudget(b);
    return true;
}

// ---------------------------------------------------------------------------
// 储蓄目标（v3.0）
// ---------------------------------------------------------------------------
bool Dialogs::goal(QWidget *parent, const SavingsGoal *edit)
{
    Store *store = Store::instance();
    const QDate today = QDate::currentDate();
    QDialog dlg(parent);
    auto *v = shell(dlg, edit ? QStringLiteral("编辑目标") : QStringLiteral("添加储蓄目标"),
                    QStringLiteral("目标金额按显示货币输入，保存时换算回美元基准"), 460);

    auto *nameEdit = lineInput(QStringLiteral("比如：日本旅行基金"));
    nameEdit->setText(edit ? edit->name : QString());
    addField(v, QStringLiteral("目标名称"), nameEdit);

    auto *targetSpin = moneyInput();
    targetSpin->setPrefix(Theme::symbol() + QStringLiteral(" "));
    targetSpin->setValue(edit ? Theme::toDisplay(edit->target) : 0.0);
    addField(v, QStringLiteral("目标金额"), targetSpin);

    auto *deadlineEdit = new QDateEdit;
    deadlineEdit->setCalendarPopup(true);
    deadlineEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    deadlineEdit->setFixedHeight(fieldHeight());
    // 截止日期不能早于创建日期：新建目标时即「今天」。
    deadlineEdit->setMinimumDate((edit && edit->created.isValid()) ? edit->created : today);
    deadlineEdit->setDate(edit ? edit->deadline : today.addDays(180));
    addField(v, QStringLiteral("截止日期"), deadlineEdit);

    auto *noteEdit = lineInput(QStringLiteral("这笔钱打算用来做什么"));
    noteEdit->setText(edit ? edit->note : QString());
    addField(v, QStringLiteral("备注"), noteEdit);

    auto *enabled = new QCheckBox(QStringLiteral("启用这个目标（停用后不参与预警与汇总）"));
    enabled->setChecked(edit ? edit->enabled : true);
    v->addWidget(enabled);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        const QString name = nameEdit->text().trimmed();
        if (name.isEmpty()) {
            error->setText(QStringLiteral("请输入目标名称"));
            error->show();
            return false;
        }
        if (targetSpin->value() <= 0.0) {
            error->setText(QStringLiteral("目标金额必须大于 0"));
            error->show();
            return false;
        }
        if (store->goals().conflicts(name, edit ? edit->id : 0)) {
            error->setText(QStringLiteral("已有同名目标，请换一个名字"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    });

    if (dlg.exec() != QDialog::Accepted)
        return false;

    SavingsGoal g = edit ? *edit : SavingsGoal();
    g.name = nameEdit->text().trimmed();
    g.target = targetSpin->value() / Theme::displayRate();   // 显示货币 → USD
    g.deadline = deadlineEdit->date();
    g.note = noteEdit->text().trimmed();
    g.enabled = enabled->isChecked();
    if (!g.created.isValid())
        g.created = today;
    if (edit) {
        if (!store->updateGoal(g))
            return false;
    } else {
        if (store->addGoal(g) <= 0)
            return false;
    }
    return true;
}

double Dialogs::goalAmount(QWidget *parent, const QString &title, const QString &subtitle,
                           double maxDisplay, double suggestedDisplay)
{
    QDialog dlg(parent);
    auto *v = shell(dlg, title, subtitle, 420);

    auto *spin = moneyInput();
    spin->setPrefix(Theme::symbol() + QStringLiteral(" "));
    spin->setRange(0.0, qMax(0.0, maxDisplay));
    spin->setValue(qBound(0.0, suggestedDisplay, qMax(0.0, maxDisplay)));
    v->addWidget(spin);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() {
        if (spin->value() <= 0.0) {
            error->setText(QStringLiteral("金额必须大于 0"));
            error->show();
            return false;
        }
        error->hide();
        return true;
    }, QStringLiteral("确定"));

    if (dlg.exec() != QDialog::Accepted)
        return 0.0;
    return spin->value() / Theme::displayRate();   // 显示货币 → USD
}

// ---------------------------------------------------------------------------
// 汇率
// ---------------------------------------------------------------------------
bool Dialogs::rate(QWidget *parent, const QString &code)
{
    Store *store = Store::instance();
    const QString name = Theme::currencyName(code);
    double current = 1.0;
    for (const auto &c : store->currencies())
        if (c.code == code)
            current = c.rate;

    QDialog dlg(parent);
    auto *v = shell(dlg, QStringLiteral("汇率设置"),
                    QStringLiteral("以 1 美元为基准，输入对应货币的金额"), 420);

    auto *info = makeLabel(QStringLiteral("%1 · %2").arg(code, name), 14, Theme::Text,
                           QFont::DemiBold);
    v->addWidget(info);

    v->addWidget(cap(QStringLiteral("1 USD =")));
    auto *spin = new QDoubleSpinBox;
    spin->setDecimals(4);
    spin->setRange(0.0001, 100000.0);
    spin->setValue(current);
    spin->setFixedHeight(fieldHeight());
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setSuffix(QStringLiteral("  ") + code);
    spin->setAlignment(Qt::AlignRight);
    v->addWidget(spin);

    auto *error = new QLabel;
    footer(dlg, v, error, [&]() { return spin->value() > 0.0; }, QStringLiteral("保存"));

    if (dlg.exec() != QDialog::Accepted)
        return false;
    return store->setRate(code, spin->value());
}

// ---------------------------------------------------------------------------
// 确认框
// ---------------------------------------------------------------------------
bool Dialogs::confirm(QWidget *parent, const QString &title, const QString &text,
                      const QString &acceptText, bool danger)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setModal(true);
    int phoneW = 0;
    if (Theme::isPhone()) {
        // 手机上确认框按可用宽度收窄，两个按钮各占一半、指尖好按。
        phoneW = qMin(380, Theme::sheetSize(dlg.parentWidget()).width() - 32);
        dlg.setFixedWidth(phoneW);
    } else {
        dlg.setMinimumWidth(400);
    }
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(26, 24, 26, 20);
    v->setSpacing(10);

    v->addWidget(makeLabel(title, 17, Theme::Text, QFont::Bold));
    v->addWidget(phoneW > 0 ? wrappedBody(text, 13, Theme::TextDim, phoneW - 52)
                            : makeLabel(text, 13, Theme::TextDim));
    v->addSpacing(8);

    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    auto *cancel = actionButton(QStringLiteral("取消"), QStringLiteral("ghost"));
    auto *ok = actionButton(acceptText, danger ? QStringLiteral("danger") : QStringLiteral("primary"));
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    if (Theme::isPhone()) {
        row->addWidget(cancel, 1);
        row->addWidget(ok, 1);
    } else {
        row->addStretch(1);
        row->addWidget(cancel);
        row->addWidget(ok);
    }
    v->addLayout(row);

    return dlg.exec() == QDialog::Accepted;
}
