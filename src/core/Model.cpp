#include "Model.h"
#include "Theme.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace {

QDateTime startOfDay(const QDate &d) { return QDateTime(d, QTime(0, 0, 0)); }
QDateTime endOfDay(const QDate &d) { return QDateTime(d, QTime(23, 59, 59, 999)); }

QJsonArray toArray(const QList<int> &ints)
{
    QJsonArray a;
    for (int v : ints)
        a.append(v);
    return a;
}

QList<int> fromArray(const QJsonArray &a)
{
    QList<int> out;
    for (const auto &v : a)
        out.append(v.toInt());
    return out;
}

} // namespace

QString typeLabel(TxType t)
{
    switch (t) {
    case TxType::Income: return QStringLiteral("收入");
    case TxType::Transfer: return QStringLiteral("转账");
    default: return QStringLiteral("支出");
    }
}

QString chineseMonth(int month)
{
    static const char *names[] = {"一月", "二月", "三月", "四月", "五月", "六月",
                                  "七月", "八月", "九月", "十月", "十一月", "十二月"};
    if (month < 1 || month > 12)
        return QString();
    return QString::fromUtf8(names[month - 1]);
}

Store::Store(QObject *parent) : QObject(parent)
{
    budgetManager_.load();  // v2.0：预算独立存 budgets.json，账本加载前先就位
    goalManager_.load();    // v3.0：储蓄目标独立存 goals.json
    currencies_ = {
        {QStringLiteral("USD"), QStringLiteral("美元"), QStringLiteral("$"), 1.0},
        {QStringLiteral("CNY"), QStringLiteral("人民币"), QStringLiteral("¥"), 7.12},
        {QStringLiteral("EUR"), QStringLiteral("欧元"), QStringLiteral("€"), 0.92},
        {QStringLiteral("JPY"), QStringLiteral("日元"), QStringLiteral("¥"), 151.0},
        {QStringLiteral("GBP"), QStringLiteral("英镑"), QStringLiteral("£"), 0.79},
        {QStringLiteral("HKD"), QStringLiteral("港币"), QStringLiteral("HK$"), 7.80},
    };
}

Store *Store::instance()
{
    static Store s;
    return &s;
}

QString Store::dataPath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/ledgerdesk.json");
}

QString Store::newIdPath() { return QString(); }

void Store::touchIds()
{
    int maxA = 0, maxC = 0, maxT = 0, maxTx = 0, maxTp = 0, maxS = 0;
    for (const auto &a : accounts_) maxA = qMax(maxA, a.id);
    for (const auto &c : categories_) maxC = qMax(maxC, c.id);
    for (const auto &t : tags_) maxT = qMax(maxT, t.id);
    for (const auto &t : transactions_) maxTx = qMax(maxTx, t.id);
    for (const auto &t : templates_) maxTp = qMax(maxTp, t.id);
    for (const auto &s : scheduled_) maxS = qMax(maxS, s.id);
    nextAccountId_ = maxA + 1;
    nextCategoryId_ = maxC + 1;
    nextTagId_ = maxT + 1;
    nextTransactionId_ = maxTx + 1;
    nextTemplateId_ = maxTp + 1;
    nextScheduledId_ = maxS + 1;
}

Account *Store::mutableAccount(int id)
{
    for (auto &a : accounts_)
        if (a.id == id)
            return &a;
    return nullptr;
}

const Account *Store::account(int id) const
{
    for (const auto &a : accounts_)
        if (a.id == id)
            return &a;
    return nullptr;
}

const Category *Store::category(int id) const
{
    for (const auto &c : categories_)
        if (c.id == id)
            return &c;
    return nullptr;
}

const Tag *Store::tag(int id) const
{
    for (const auto &t : tags_)
        if (t.id == id)
            return &t;
    return nullptr;
}

QString Store::accountName(int id) const
{
    const Account *a = account(id);
    return a ? a->name : QStringLiteral("未指定");
}

QString Store::categoryName(int id) const
{
    const Category *c = category(id);
    return c ? c->name : QStringLiteral("未分类");
}

QString Store::tagNames(const QList<int> &ids) const
{
    QStringList names;
    for (int id : ids)
        if (const Tag *t = tag(id))
            names << t->name;
    return names.join(QStringLiteral(" · "));
}

QList<Transaction> Store::transactionsSorted() const
{
    QList<Transaction> list = transactions_;
    std::sort(list.begin(), list.end(), [](const Transaction &a, const Transaction &b) {
        if (a.time == b.time)
            return a.id > b.id;
        return a.time > b.time;
    });
    return list;
}

QList<Category> Store::categoriesOf(TxType t) const
{
    QList<Category> out;
    for (const auto &c : categories_)
        if (c.type == t)
            out << c;
    return out;
}

void Store::applyBalance(const Transaction &t, int sign)
{
    auto delta = [this](int id, double d) {
        if (Account *a = mutableAccount(id))
            a->balance += d;
    };
    if (t.type == TxType::Income) {
        delta(t.accountId, t.amount * sign);
    } else if (t.type == TxType::Expense) {
        delta(t.accountId, -t.amount * sign);
    } else {
        delta(t.accountId, -t.amount * sign);
        delta(t.toAccountId, t.amount * sign);
    }
}

int Store::addTransaction(Transaction t)
{
    if (t.id == 0)
        t.id = nextTransactionId_++;
    if (!t.time.isValid())
        t.time = QDateTime::currentDateTime();
    transactions_.append(t);
    applyBalance(t, +1);
    save();
    emit changed();
    return t.id;
}

bool Store::updateTransaction(const Transaction &t)
{
    for (int i = 0; i < transactions_.size(); ++i) {
        if (transactions_[i].id != t.id)
            continue;
        applyBalance(transactions_[i], -1);
        transactions_[i] = t;
        applyBalance(t, +1);
        save();
        emit changed();
        return true;
    }
    return false;
}

bool Store::removeTransaction(int id)
{
    for (int i = 0; i < transactions_.size(); ++i) {
        if (transactions_[i].id != id)
            continue;
        applyBalance(transactions_[i], -1);
        transactions_.removeAt(i);
        save();
        emit changed();
        return true;
    }
    return false;
}

int Store::clearTransactions()
{
    const int n = transactions_.size();
    // v2.0 修复：v1.0 在空账本时提前 return，导致残留余额清不掉；
    // 现在无论有没有流水都把余额归零，保证“余额=流水累计”恒成立。
    transactions_.clear();
    // 账户余额是交易的累计结果：流水清空后余额一起归零，避免留下对不上账的数字。
    for (auto &a : accounts_)
        a.balance = 0.0;
    nextTransactionId_ = 1;
    save();
    emit changed();
    return n;
}

int Store::addAccount(Account a)
{
    a.id = nextAccountId_++;
    accounts_.append(a);
    save();
    emit changed();
    return a.id;
}

bool Store::updateAccount(const Account &a)
{
    for (auto &acc : accounts_) {
        if (acc.id == a.id) {
            acc = a;
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

int Store::transactionCountForAccount(int id) const
{
    int n = 0;
    for (const auto &t : transactions_)
        if (t.accountId == id || t.toAccountId == id)
            ++n;
    return n;
}

bool Store::removeAccount(int id)
{
    if (transactionCountForAccount(id) > 0)
        return false;
    for (int i = 0; i < accounts_.size(); ++i) {
        if (accounts_[i].id == id) {
            accounts_.removeAt(i);
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

int Store::addCategory(Category c)
{
    c.id = nextCategoryId_++;
    categories_.append(c);
    save();
    emit changed();
    return c.id;
}

bool Store::updateCategory(const Category &c)
{
    for (auto &cat : categories_) {
        if (cat.id == c.id) {
            cat = c;
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

int Store::transactionCountForCategory(int id) const
{
    int n = 0;
    for (const auto &t : transactions_)
        if (t.categoryId == id)
            ++n;
    return n;
}

bool Store::removeCategory(int id)
{
    if (transactionCountForCategory(id) > 0)
        return false;
    for (int i = 0; i < categories_.size(); ++i) {
        if (categories_[i].id == id) {
            categories_.removeAt(i);
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

int Store::addTag(Tag t)
{
    t.id = nextTagId_++;
    tags_.append(t);
    save();
    emit changed();
    return t.id;
}

bool Store::updateTag(const Tag &t)
{
    for (auto &tag : tags_) {
        if (tag.id == t.id) {
            tag = t;
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

void Store::removeTag(int id)
{
    for (int i = 0; i < tags_.size(); ++i) {
        if (tags_[i].id == id) {
            tags_.removeAt(i);
            break;
        }
    }
    for (auto &t : transactions_)
        t.tagIds.removeAll(id);
    save();
    emit changed();
}

int Store::addTemplate(Template t)
{
    t.id = nextTemplateId_++;
    templates_.append(t);
    save();
    emit changed();
    return t.id;
}

bool Store::updateTemplate(const Template &t)
{
    for (auto &tpl : templates_) {
        if (tpl.id == t.id) {
            tpl = t;
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

void Store::removeTemplate(int id)
{
    for (int i = 0; i < templates_.size(); ++i) {
        if (templates_[i].id == id) {
            templates_.removeAt(i);
            break;
        }
    }
    save();
    emit changed();
}

int Store::addScheduled(Scheduled s)
{
    if (!s.nextDate.isValid())
        s.nextDate = QDate::currentDate();
    s.id = nextScheduledId_++;
    scheduled_.append(s);
    save();
    emit changed();
    return s.id;
}

bool Store::updateScheduled(const Scheduled &s)
{
    for (auto &sc : scheduled_) {
        if (sc.id == s.id) {
            sc = s;
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

void Store::removeScheduled(int id)
{
    for (int i = 0; i < scheduled_.size(); ++i) {
        if (scheduled_[i].id == id) {
            scheduled_.removeAt(i);
            break;
        }
    }
    save();
    emit changed();
}

bool Store::runScheduled(int id)
{
    for (auto &sc : scheduled_) {
        if (sc.id != id)
            continue;
        Transaction t;
        t.type = sc.type;
        t.amount = sc.amount;
        t.accountId = sc.accountId;
        t.categoryId = sc.categoryId;
        t.note = sc.name;
        t.time = QDateTime(QDate::currentDate(), QTime::currentTime());
        addTransaction(t);

        if (sc.frequency == QStringLiteral("每日"))
            sc.nextDate = sc.nextDate.addDays(1);
        else if (sc.frequency == QStringLiteral("每周"))
            sc.nextDate = sc.nextDate.addDays(7);
        else if (sc.frequency == QStringLiteral("每年"))
            sc.nextDate = sc.nextDate.addYears(1);
        else
            sc.nextDate = sc.nextDate.addMonths(1);
        save();
        emit changed();
        return true;
    }
    return false;
}

double Store::totalAssets() const
{
    double v = 0;
    for (const auto &a : accounts_)
        if (!a.isLiability())
            v += a.balance;
    return v;
}

double Store::totalLiabilities() const
{
    double v = 0;
    for (const auto &a : accounts_)
        if (a.isLiability())
            v += -a.balance;
    return v;
}

double Store::netWorth() const
{
    double v = 0;
    for (const auto &a : accounts_)
        v += a.balance;
    return v;
}

double Store::sum(TxType type, const DateRange &range) const
{
    double v = 0;
    for (const auto &t : transactions_) {
        if (t.type != type)
            continue;
        if (t.time < range.first || t.time > range.second)
            continue;
        v += t.amount;
    }
    return v;
}

double Store::sumForAccount(int accountId, TxType type, const DateRange &range) const
{
    double v = 0;
    for (const auto &t : transactions_) {
        if (t.type != type || t.accountId != accountId)
            continue;
        if (t.time < range.first || t.time > range.second)
            continue;
        v += t.amount;
    }
    return v;
}

double Store::averageMonthlyNet(int months) const
{
    if (months <= 0)
        return 0.0;
    const QDate today = QDate::currentDate();
    double total = 0.0;
    // monthRange(today, i) 取的是「今天所在月份往前 i 个自然月」，即最近 months 个完整月份。
    for (int i = 1; i <= months; ++i) {
        const DateRange r = monthRange(today, i);
        total += sum(TxType::Income, r) - sum(TxType::Expense, r);
    }
    return total / months;
}

QVector<MonthStat> Store::lastMonths(int count) const
{
    QVector<MonthStat> out;
    const QDate today = QDate::currentDate();
    const QDate current(today.year(), today.month(), 1);
    for (int i = count - 1; i >= 0; --i) {
        MonthStat st;
        st.month = current.addMonths(-i);
        st.label = QStringLiteral("%1月").arg(st.month.month());
        const DateRange r = monthRange(st.month);
        st.income = sum(TxType::Income, r);
        st.expense = sum(TxType::Expense, r);
        out.append(st);
    }
    return out;
}

double Store::expenseForCategory(int categoryId, const DateRange &range) const
{
    double v = 0;
    for (const auto &t : transactions_) {
        if (t.type != TxType::Expense || t.categoryId != categoryId)
            continue;
        if (t.time < range.first || t.time > range.second)
            continue;
        v += t.amount;
    }
    return v;
}

QVector<QPair<int, double>> Store::expenseByCategory(const DateRange &range) const
{
    QVector<QPair<int, double>> out;
    for (const auto &c : categories_) {
        if (c.type != TxType::Expense)
            continue;
        const double v = expenseForCategory(c.id, range);
        if (v > 0.0001)
            out.append({c.id, v});
    }
    std::sort(out.begin(), out.end(),
              [](const auto &a, const auto &b) { return a.second > b.second; });
    return out;
}

DateRange Store::dayRange(const QDate &d) { return {startOfDay(d), endOfDay(d)}; }

DateRange Store::weekRange(const QDate &d)
{
    const QDate start = d.addDays(-(d.dayOfWeek() % 7)); // Sunday-first week
    return {startOfDay(start), endOfDay(start.addDays(6))};
}

DateRange Store::monthRange(const QDate &d)
{
    const QDate first(d.year(), d.month(), 1);
    return {startOfDay(first), endOfDay(first.addMonths(1).addDays(-1))};
}

DateRange Store::monthRange(const QDate &d, int monthsBack)
{
    return monthRange(QDate(d.year(), d.month(), 1).addMonths(-monthsBack));
}

DateRange Store::yearRange(int year) { return {startOfDay(QDate(year, 1, 1)), endOfDay(QDate(year, 12, 31))}; }

void Store::setDisplayCurrency(const QString &code)
{
    for (const auto &c : currencies_) {
        if (c.code == code) {
            displayCode_ = code;
            Theme::setCurrency(c.code, c.symbol, c.rate);
            save();
            emit changed();
            return;
        }
    }
}

bool Store::setRate(const QString &code, double rate)
{
    if (rate <= 0)
        return false;
    for (auto &c : currencies_) {
        if (c.code == code) {
            c.rate = rate;
            if (code == displayCode_)
                Theme::setCurrency(c.code, c.symbol, c.rate);
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

QString Store::symbol() const { return Theme::symbol(); }

QString Store::format(double base) const { return Theme::money(base); }

void Store::setBackgroundColor(const QColor &c)
{
    Theme::setBgColor(c);
    save();
    emit changed();
}

void Store::resetBackgroundColor()
{
    Theme::resetBgColor();
    save();
    emit changed();
}

QString Store::backgroundHex() const { return Theme::bgColor().name(); }

QString Store::formatWithSymbol(double base) const
{
    return Theme::symbol() + QStringLiteral(" ") + Theme::money(base);
}

void Store::notifyChanged() { emit changed(); }

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

bool Store::save() const
{
    QJsonObject root;
    root[QStringLiteral("version")] = 2;
    root[QStringLiteral("displayCurrency")] = displayCode_;
    root[QStringLiteral("backgroundColor")] = Theme::bgColor().name();

    QJsonObject rates;
    for (const auto &c : currencies_)
        rates[c.code] = c.rate;
    root[QStringLiteral("rates")] = rates;

    QJsonArray accArr;
    for (const auto &a : accounts_) {
        QJsonObject o;
        o[QStringLiteral("id")] = a.id;
        o[QStringLiteral("name")] = a.name;
        o[QStringLiteral("type")] = a.type;
        o[QStringLiteral("balance")] = a.balance;
        o[QStringLiteral("color")] = a.color;
        accArr.append(o);
    }
    root[QStringLiteral("accounts")] = accArr;

    QJsonArray catArr;
    for (const auto &c : categories_) {
        QJsonObject o;
        o[QStringLiteral("id")] = c.id;
        o[QStringLiteral("name")] = c.name;
        o[QStringLiteral("type")] = int(c.type);
        o[QStringLiteral("color")] = c.color;
        catArr.append(o);
    }
    root[QStringLiteral("categories")] = catArr;

    QJsonArray tagArr;
    for (const auto &t : tags_) {
        QJsonObject o;
        o[QStringLiteral("id")] = t.id;
        o[QStringLiteral("name")] = t.name;
        o[QStringLiteral("color")] = t.color;
        tagArr.append(o);
    }
    root[QStringLiteral("tags")] = tagArr;

    QJsonArray txArr;
    for (const auto &t : transactions_) {
        QJsonObject o;
        o[QStringLiteral("id")] = t.id;
        o[QStringLiteral("type")] = int(t.type);
        o[QStringLiteral("amount")] = t.amount;
        o[QStringLiteral("accountId")] = t.accountId;
        o[QStringLiteral("toAccountId")] = t.toAccountId;
        o[QStringLiteral("categoryId")] = t.categoryId;
        o[QStringLiteral("tagIds")] = toArray(t.tagIds);
        o[QStringLiteral("time")] = t.time.toString(Qt::ISODate);
        o[QStringLiteral("note")] = t.note;
        txArr.append(o);
    }
    root[QStringLiteral("transactions")] = txArr;

    QJsonArray tplArr;
    for (const auto &t : templates_) {
        QJsonObject o;
        o[QStringLiteral("id")] = t.id;
        o[QStringLiteral("name")] = t.name;
        o[QStringLiteral("type")] = int(t.type);
        o[QStringLiteral("amount")] = t.amount;
        o[QStringLiteral("accountId")] = t.accountId;
        o[QStringLiteral("categoryId")] = t.categoryId;
        o[QStringLiteral("note")] = t.note;
        tplArr.append(o);
    }
    root[QStringLiteral("templates")] = tplArr;

    QJsonArray schArr;
    for (const auto &s : scheduled_) {
        QJsonObject o;
        o[QStringLiteral("id")] = s.id;
        o[QStringLiteral("name")] = s.name;
        o[QStringLiteral("type")] = int(s.type);
        o[QStringLiteral("amount")] = s.amount;
        o[QStringLiteral("accountId")] = s.accountId;
        o[QStringLiteral("categoryId")] = s.categoryId;
        o[QStringLiteral("frequency")] = s.frequency;
        o[QStringLiteral("nextDate")] = s.nextDate.toString(Qt::ISODate);
        o[QStringLiteral("enabled")] = s.enabled;
        schArr.append(o);
    }
    root[QStringLiteral("scheduled")] = schArr;

    QSaveFile file(dataPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}

bool Store::load()
{
    QFile file(dataPath());
    if (!file.exists())
        return resetDemo();
    if (!file.open(QIODevice::ReadOnly))
        return resetDemo();

    const QByteArray raw = file.readAll();
    file.close();
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return resetDemo();
    const QJsonObject root = doc.object();

    accounts_.clear();
    categories_.clear();
    tags_.clear();
    transactions_.clear();
    templates_.clear();
    scheduled_.clear();

    for (const auto &v : root.value(QStringLiteral("accounts")).toArray()) {
        const QJsonObject o = v.toObject();
        Account a;
        a.id = o.value(QStringLiteral("id")).toInt();
        a.name = o.value(QStringLiteral("name")).toString();
        a.type = o.value(QStringLiteral("type")).toString(QStringLiteral("储蓄卡"));
        a.balance = o.value(QStringLiteral("balance")).toDouble();
        a.color = o.value(QStringLiteral("color")).toString(QStringLiteral("#B6763C"));
        accounts_ << a;
    }
    for (const auto &v : root.value(QStringLiteral("categories")).toArray()) {
        const QJsonObject o = v.toObject();
        Category c;
        c.id = o.value(QStringLiteral("id")).toInt();
        c.name = o.value(QStringLiteral("name")).toString();
        c.type = TxType(o.value(QStringLiteral("type")).toInt());
        c.color = o.value(QStringLiteral("color")).toString(QStringLiteral("#C0803F"));
        categories_ << c;
    }
    for (const auto &v : root.value(QStringLiteral("tags")).toArray()) {
        const QJsonObject o = v.toObject();
        Tag t;
        t.id = o.value(QStringLiteral("id")).toInt();
        t.name = o.value(QStringLiteral("name")).toString();
        t.color = o.value(QStringLiteral("color")).toString(QStringLiteral("#B6763C"));
        tags_ << t;
    }
    for (const auto &v : root.value(QStringLiteral("transactions")).toArray()) {
        const QJsonObject o = v.toObject();
        Transaction t;
        t.id = o.value(QStringLiteral("id")).toInt();
        t.type = TxType(o.value(QStringLiteral("type")).toInt());
        t.amount = o.value(QStringLiteral("amount")).toDouble();
        t.accountId = o.value(QStringLiteral("accountId")).toInt();
        t.toAccountId = o.value(QStringLiteral("toAccountId")).toInt();
        t.categoryId = o.value(QStringLiteral("categoryId")).toInt();
        t.tagIds = fromArray(o.value(QStringLiteral("tagIds")).toArray());
        t.time = QDateTime::fromString(o.value(QStringLiteral("time")).toString(), Qt::ISODate);
        t.note = o.value(QStringLiteral("note")).toString();
        transactions_ << t;
    }
    for (const auto &v : root.value(QStringLiteral("templates")).toArray()) {
        const QJsonObject o = v.toObject();
        Template t;
        t.id = o.value(QStringLiteral("id")).toInt();
        t.name = o.value(QStringLiteral("name")).toString();
        t.type = TxType(o.value(QStringLiteral("type")).toInt());
        t.amount = o.value(QStringLiteral("amount")).toDouble();
        t.accountId = o.value(QStringLiteral("accountId")).toInt();
        t.categoryId = o.value(QStringLiteral("categoryId")).toInt();
        t.note = o.value(QStringLiteral("note")).toString();
        templates_ << t;
    }
    for (const auto &v : root.value(QStringLiteral("scheduled")).toArray()) {
        const QJsonObject o = v.toObject();
        Scheduled s;
        s.id = o.value(QStringLiteral("id")).toInt();
        s.name = o.value(QStringLiteral("name")).toString();
        s.type = TxType(o.value(QStringLiteral("type")).toInt());
        s.amount = o.value(QStringLiteral("amount")).toDouble();
        s.accountId = o.value(QStringLiteral("accountId")).toInt();
        s.categoryId = o.value(QStringLiteral("categoryId")).toInt();
        s.frequency = o.value(QStringLiteral("frequency")).toString(QStringLiteral("每月"));
        s.nextDate = QDate::fromString(o.value(QStringLiteral("nextDate")).toString(), Qt::ISODate);
        s.enabled = o.value(QStringLiteral("enabled")).toBool(true);
        scheduled_ << s;
    }

    const QJsonObject rates = root.value(QStringLiteral("rates")).toObject();
    for (auto &c : currencies_) {
        if (rates.contains(c.code))
            c.rate = rates.value(c.code).toDouble(c.rate);
    }
    displayCode_ = root.value(QStringLiteral("displayCurrency")).toString(QStringLiteral("CNY"));
    // 旧数据文件（version < 2）默认是美元，升级时统一切到人民币；
    // 之后的版本就完全尊重用户自己的选择。
    const int version = root.value(QStringLiteral("version")).toInt(1);
    if (version < 2)
        displayCode_ = QStringLiteral("CNY");
    for (const auto &c : currencies_) {
        if (c.code == displayCode_) {
            Theme::setCurrency(c.code, c.symbol, c.rate);
            break;
        }
    }
    const QString bg = root.value(QStringLiteral("backgroundColor")).toString();
    if (!bg.isEmpty())
        Theme::setBgColor(QColor(bg));

    // v2.0 升级路径：老账本文件已存在、但预算文件还没有（v1.0 升上来）时，
    // 铺一组与示例账本匹配的预算，保证预算页开箱即有内容。
    if (budgetManager_.count() == 0 && !QFile::exists(budgetManager_.dataPath())) {
        budgetManager_.seedDemo();
        budgetManager_.save();
    }

    // v3.0 升级路径：同理，预算之后目标文件还没有（v2.0 升上来）时铺一组示例目标。
    if (goalManager_.count() == 0 && !QFile::exists(goalManager_.dataPath())) {
        goalManager_.seedDemo();
        goalManager_.save();
    }

    touchIds();
    return true;
}

bool Store::resetDemo()
{
    seedDemo();
    return true;
}

void Store::seedDemo()
{
    accounts_.clear();
    categories_.clear();
    tags_.clear();
    transactions_.clear();
    templates_.clear();
    scheduled_.clear();
    nextAccountId_ = nextCategoryId_ = nextTagId_ = 1;
    nextTransactionId_ = nextTemplateId_ = nextScheduledId_ = 1;

    auto addAcc = [this](const QString &name, const QString &type, double balance,
                         const QString &color) {
        Account a;
        a.id = nextAccountId_++;
        a.name = name;
        a.type = type;
        a.balance = 0.0;
        a.color = color;
        accounts_ << a;
        Q_UNUSED(balance);
        return a.id;
    };

    const int accBank = addAcc(QStringLiteral("招商银行储蓄卡"), QStringLiteral("储蓄卡"), 0, QStringLiteral("#B6763C"));
    const int accAlipay = addAcc(QStringLiteral("支付宝"), QStringLiteral("电子钱包"), 0, QStringLiteral("#5B8FA8"));
    const int accCard = addAcc(QStringLiteral("中信信用卡"), QStringLiteral("信用卡"), 0, QStringLiteral("#8C6B5D"));

    auto addCat = [this](const QString &name, TxType type, const QString &color) {
        Category c;
        c.id = nextCategoryId_++;
        c.name = name;
        c.type = type;
        c.color = color;
        categories_ << c;
        return c.id;
    };
    const int catFood = addCat(QStringLiteral("餐饮"), TxType::Expense, QStringLiteral("#C0803F"));
    const int catShop = addCat(QStringLiteral("购物"), TxType::Expense, QStringLiteral("#B5716A"));
    const int catTraffic = addCat(QStringLiteral("交通"), TxType::Expense, QStringLiteral("#7A9E9F"));
    const int catHome = addCat(QStringLiteral("住房"), TxType::Expense, QStringLiteral("#A78A6E"));
    const int catFun = addCat(QStringLiteral("娱乐"), TxType::Expense, QStringLiteral("#8B7BA8"));
    const int catHealth = addCat(QStringLiteral("医疗"), TxType::Expense, QStringLiteral("#C27C7C"));
    const int catEdu = addCat(QStringLiteral("教育"), TxType::Expense, QStringLiteral("#6E8FA6"));
    const int catComm = addCat(QStringLiteral("通讯"), TxType::Expense, QStringLiteral("#9C9C7C"));
    const int catOther = addCat(QStringLiteral("其他"), TxType::Expense, QStringLiteral("#A9A196"));
    const int catSalary = addCat(QStringLiteral("工资"), TxType::Income, QStringLiteral("#4E8C7B"));
    const int catBonus = addCat(QStringLiteral("奖金"), TxType::Income, QStringLiteral("#8FA85B"));
    const int catInvest = addCat(QStringLiteral("理财收益"), TxType::Income, QStringLiteral("#B08A4A"));
    const int catOtherIn = addCat(QStringLiteral("其他收入"), TxType::Income, QStringLiteral("#8C857B"));

    auto addTag = [this](const QString &name, const QString &color) {
        Tag t;
        t.id = nextTagId_++;
        t.name = name;
        t.color = color;
        tags_ << t;
        return t.id;
    };
    const int tagNeed = addTag(QStringLiteral("必要支出"), QStringLiteral("#B6763C"));
    const int tagQuality = addTag(QStringLiteral("品质生活"), QStringLiteral("#8B7BA8"));
    const int tagReimburse = addTag(QStringLiteral("待报销"), QStringLiteral("#AF3A3E"));

    QDate today = QDate::currentDate();
    QDate monthStart(today.year(), today.month(), 1);
    auto dateOf = [&](int daysBack) { return today.addDays(-daysBack); };

    auto addTx = [this](const QDate &date, TxType type, double amount, int cat, int acc,
                        const QString &note, const QList<int> &tags = {}, int toAcc = 0) {
        Transaction t;
        t.id = nextTransactionId_++;
        t.type = type;
        t.amount = amount;
        t.accountId = acc;
        t.toAccountId = toAcc;
        t.categoryId = cat;
        t.tagIds = tags;
        t.time = QDateTime(date, QTime(12, 0));
        t.note = note;
        transactions_ << t;
    };

    // Current month — arranged so today / this week / this month sums are meaningful.
    addTx(today, TxType::Expense, 18.00, catFood, accAlipay, QStringLiteral("早餐 · 豆浆油条"), {tagNeed});
    addTx(today, TxType::Expense, 45.00, catFood, accAlipay, QStringLiteral("午餐 · 公司楼下"), {tagNeed});
    addTx(today, TxType::Expense, 32.49, catFood, accAlipay, QStringLiteral("手冲咖啡"), {tagQuality});
    addTx(today, TxType::Expense, 22.00, catTraffic, accAlipay, QStringLiteral("打车回家"), {});
    const QDate yesterday = today.addDays(-1);
    addTx(yesterday, TxType::Expense, 800.00, catShop, accCard, QStringLiteral("周末超市采购"), {tagNeed});
    addTx(yesterday, TxType::Expense, 370.80, catFood, accCard, QStringLiteral("朋友聚餐"), {tagQuality});
    addTx(yesterday, TxType::Income, 6000.00, catSalary, accBank, QStringLiteral("十月工资"), {});

    const int offsets[] = {14, 12, 10, 8, 9, 6, 4, 5}; // rent, shopping, dining, transport...
    Q_UNUSED(offsets);
    addTx(dateOf(14), TxType::Expense, 1800.00, catHome, accBank, QStringLiteral("本月房租"), {tagNeed});
    addTx(dateOf(12), TxType::Expense, 486.50, catShop, accCard, QStringLiteral("生鲜与日用品"), {tagNeed});
    addTx(dateOf(10), TxType::Expense, 168.00, catFood, accCard, QStringLiteral("周末早午餐"), {tagQuality});
    addTx(dateOf(8), TxType::Expense, 96.00, catTraffic, accAlipay, QStringLiteral("地铁月卡充值"), {tagNeed});
    addTx(dateOf(9), TxType::Expense, 400.00, catShop, accCard, QStringLiteral("换季衣物"), {tagQuality});
    addTx(dateOf(7), TxType::Expense, 500.00, catShop, accCard, QStringLiteral("无线键盘"), {});
    addTx(dateOf(6), TxType::Expense, 320.00, catHome, accBank, QStringLiteral("水电燃气"), {tagNeed});
    addTx(dateOf(5), TxType::Expense, 374.64, catOther, accBank, QStringLiteral("商业医疗保险"), {tagNeed});
    addTx(dateOf(9), TxType::Income, 200.00, catBonus, accBank, QStringLiteral("周末兼职"), {});
    addTx(dateOf(4), TxType::Expense, 12.80, catTraffic, accAlipay, QStringLiteral("共享单车月卡"), {});
    addTx(dateOf(3), TxType::Expense, 88.00, catComm, accAlipay, QStringLiteral("手机话费"), {tagNeed});

    // Past 11 months: a stable salary / living-cost rhythm that makes the trend chart real.
    for (int i = 1; i <= 11; ++i) {
        const QDate m = monthStart.addMonths(-i);
        const int dim = m.daysInMonth();
        auto day = [&](int d) { return m.addDays(qMin(d, dim) - 1); };

        addTx(day(5), TxType::Income, 6000.00, catSalary, accBank, QStringLiteral("月度工资"), {});
        addTx(day(2), TxType::Expense, 1800.00, catHome, accBank, QStringLiteral("房租"), {tagNeed});
        addTx(day(12), TxType::Expense, 620.0 + (i % 5) * 35.0, catFood, accCard,
              QStringLiteral("餐饮支出"), {tagNeed});
        addTx(day(16), TxType::Expense, 380.0 + (i % 4) * 95.0, catShop, accCard,
              QStringLiteral("日用品与服饰"), {tagQuality});
        addTx(day(20), TxType::Expense, 240.0 + (i % 3) * 30.0, catTraffic, accAlipay,
              QStringLiteral("通勤交通"), {tagNeed});
        addTx(day(22), TxType::Expense, 210.0 + (i % 3) * 60.0, catFun, accCard,
              QStringLiteral("娱乐与订阅"), {});
        addTx(day(25), TxType::Expense, 128.00, catComm, accAlipay, QStringLiteral("宽带与话费"), {tagNeed});
        if (i % 4 == 0)
            addTx(day(18), TxType::Expense, 430.00, catHealth, accBank, QStringLiteral("体检与药品"), {});
        if (i % 3 == 0)
            addTx(day(28), TxType::Income, 260.00, catInvest, accBank, QStringLiteral("基金分红"), {});
        addTx(day(26), TxType::Transfer, 1200.00, 0, accBank, QStringLiteral("信用卡还款"), {}, accCard);
        addTx(day(27), TxType::Transfer, 400.00, 0, accBank, QStringLiteral("支付宝充值"), {}, accAlipay);
    }

    // 期初/期末余额对齐参考截图：总资产 3,701.27，总负债 1,958.78，净资产 1,742.49。
    accounts_[0].balance = 2401.27;
    accounts_[1].balance = 1300.00;
    accounts_[2].balance = -1958.78;

    auto addTpl = [this](const QString &name, TxType type, double amount, int acc, int cat,
                         const QString &note) {
        Template t;
        t.id = nextTemplateId_++;
        t.name = name;
        t.type = type;
        t.amount = amount;
        t.accountId = acc;
        t.categoryId = cat;
        t.note = note;
        templates_ << t;
    };
    addTpl(QStringLiteral("早餐"), TxType::Expense, 18.00, accAlipay, catFood, QStringLiteral("早餐 · 豆浆油条"));
    addTpl(QStringLiteral("地铁通勤"), TxType::Expense, 6.00, accAlipay, catTraffic, QStringLiteral("地铁单程"));
    addTpl(QStringLiteral("水电燃气"), TxType::Expense, 320.00, accBank, catHome, QStringLiteral("水电燃气"));
    addTpl(QStringLiteral("月度工资"), TxType::Income, 6000.00, accBank, catSalary, QStringLiteral("月度工资"));

    auto addSch = [this](const QString &name, TxType type, double amount, int acc, int cat,
                         const QString &freq, const QDate &next) {
        Scheduled s;
        s.id = nextScheduledId_++;
        s.name = name;
        s.type = type;
        s.amount = amount;
        s.accountId = acc;
        s.categoryId = cat;
        s.frequency = freq;
        s.nextDate = next;
        s.enabled = true;
        scheduled_ << s;
    };
    auto nextOccurrence = [&](int dayOfMonth) {
        QDate d(today.year(), today.month(), qMin(dayOfMonth, today.daysInMonth()));
        if (d < today)
            d = QDate(today.year(), today.month(), 1).addMonths(1).addDays(dayOfMonth - 1);
        return d;
    };
    addSch(QStringLiteral("房租"), TxType::Expense, 1800.00, accBank, catHome, QStringLiteral("每月"),
           nextOccurrence(1));
    addSch(QStringLiteral("视频会员"), TxType::Expense, 25.00, accAlipay, catFun, QStringLiteral("每月"),
           nextOccurrence(18));
    addSch(QStringLiteral("工资"), TxType::Income, 6000.00, accBank, catSalary, QStringLiteral("每月"),
           nextOccurrence(5));

    displayCode_ = QStringLiteral("CNY");
    Theme::setCurrency(QStringLiteral("CNY"), QStringLiteral("¥"), 7.12);
    Theme::resetBgColor();
    budgetManager_.seedDemo();
    budgetManager_.save();
    goalManager_.seedDemo();
    goalManager_.save();
    touchIds();
    save();
    emit changed();
}

// ---- 预算编排：业务校验在 BudgetManager，这里只负责持久化与广播 ----

int Store::addBudget(Budget b)
{
    const int id = budgetManager_.add(b);
    if (id > 0) {
        budgetManager_.save();
        emit changed();
    }
    return id;
}

bool Store::updateBudget(const Budget &b)
{
    if (!budgetManager_.update(b))
        return false;
    budgetManager_.save();
    emit changed();
    return true;
}

void Store::removeBudget(int id)
{
    budgetManager_.remove(id);
    budgetManager_.save();
    emit changed();
}

// ---- 储蓄目标编排（v3.0）：业务校验在 GoalManager，这里只负责持久化与广播 ----

int Store::addGoal(SavingsGoal g)
{
    const int id = goalManager_.add(g);
    if (id > 0) {
        goalManager_.save();
        emit changed();
    }
    return id;
}

bool Store::updateGoal(const SavingsGoal &g)
{
    if (!goalManager_.update(g))
        return false;
    goalManager_.save();
    emit changed();
    return true;
}

void Store::removeGoal(int id)
{
    goalManager_.remove(id);
    goalManager_.save();
    emit changed();
}

double Store::contributeGoal(int id, double amount)
{
    const double applied = goalManager_.contribute(id, amount);
    if (applied > 0.0) {
        goalManager_.save();
        emit changed();
    }
    return applied;
}

double Store::withdrawGoal(int id, double amount)
{
    const double applied = goalManager_.withdraw(id, amount);
    if (applied > 0.0) {
        goalManager_.save();
        emit changed();
    }
    return applied;
}
