#include "Export.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

// ---------------------------------------------------------------------------
// 基类：公共骨架
// ---------------------------------------------------------------------------

QVector<Transaction> DataExporter::collect() const
{
    QVector<Transaction> rows;
    const auto &all = Store::instance()->transactions();
    for (const auto &t : all) {
        if (filter_.hasRange && (t.time < filter_.range.first || t.time > filter_.range.second))
            continue;
        if (filter_.type >= 0 && int(t.type) != filter_.type)
            continue;
        if (filter_.accountId >= 0 && t.accountId != filter_.accountId
            && t.toAccountId != filter_.accountId)
            continue;
        if (filter_.categoryId >= 0 && t.categoryId != filter_.categoryId)
            continue;
        rows.append(t);
    }
    // 时间倒序；同一时刻按 id 倒序，保证导出顺序稳定可复现。
    std::sort(rows.begin(), rows.end(), [](const Transaction &a, const Transaction &b) {
        if (a.time != b.time)
            return a.time > b.time;
        return a.id > b.id;
    });
    return rows;
}

DataExporter::Totals DataExporter::totalsOf(const QVector<Transaction> &rows)
{
    Totals t;
    for (const auto &r : rows) {
        ++t.count;
        if (r.type == TxType::Income)
            t.income += r.amount;
        else if (r.type == TxType::Expense)
            t.expense += r.amount;
    }
    return t;
}

ExportResult DataExporter::exportToFile(const QString &path)
{
    ExportResult result;
    const QVector<Transaction> rows = collect();
    result.rows = rows.size();

    const QByteArray bytes = buildDocument(rows);

    // CSV 前置 UTF-8 BOM（字节级拼接，绕开 QString 编码转换的坑）：
    // Excel / WPS 双击打开时才能正确识别中文。JSON 不需要 BOM。
    QByteArray payload = bytes;
    if (fileSuffix() == QLatin1String("csv"))
        payload = QByteArray("\xEF\xBB\xBF", 3) + bytes;

    // QSaveFile：先写临时文件再原子替换，导出中途失败不会留下半截文件。
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        result.error = QStringLiteral("无法打开目标文件：%1").arg(file.errorString());
        return result;
    }
    if (file.write(payload) != payload.size()) {
        result.error = QStringLiteral("写入不完整：%1").arg(file.errorString());
        file.cancelWriting();
        return result;
    }
    if (!file.commit()) {
        result.error = QStringLiteral("提交文件失败：%1").arg(file.errorString());
        return result;
    }
    result.ok = true;
    return result;
}

// ---------------------------------------------------------------------------
// CSV 派生类
// ---------------------------------------------------------------------------

QString CsvExporter::escapeField(const QString &raw)
{
    // RFC4180：含逗号 / 引号 / 换行的字段要整体加引号，内部引号翻倍。
    bool needQuote = raw.contains(QLatin1Char(',')) || raw.contains(QLatin1Char('"'))
        || raw.contains(QLatin1Char('\n')) || raw.contains(QLatin1Char('\r'));
    if (!needQuote)
        return raw;
    QString escaped = raw;
    escaped.replace(QLatin1Char('"'), QLatin1String("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QByteArray CsvExporter::buildDocument(const QVector<Transaction> &rows) const
{
    Store *s = Store::instance();
    QString text;
    // UTF-8 BOM 不在这里拼：QString 的 toUtf8() 不会自动加 BOM，
    // 统一在基类 exportToFile 里按字节前置（见下面的 bom 常量）。
    text += QStringLiteral("日期,时间,类型,分类,账户,转入账户,金额(USD),金额(%1),标签,备注\n")
                .arg(s->displayCurrency());

    const double rate = [&s] {
        for (const auto &c : s->currencies())
            if (c.code == s->displayCurrency())
                return c.rate;
        return 1.0;
    }();

    for (const auto &t : rows) {
        QStringList fields;
        fields << t.time.date().toString(Qt::ISODate)
               << t.time.time().toString(QStringLiteral("HH:mm"))
               << typeLabel(t.type)
               << (t.categoryId ? s->categoryName(t.categoryId) : QString())
               << s->accountName(t.accountId)
               << (t.type == TxType::Transfer ? s->accountName(t.toAccountId) : QString())
               << QString::number(t.amount, 'f', 2)
               << QString::number(t.amount * rate, 'f', 2)
               << s->tagNames(t.tagIds)
               << t.note;
        for (int i = 0; i < fields.size(); ++i) {
            if (i)
                text += QLatin1Char(',');
            text += escapeField(fields[i]);
        }
        text += QLatin1Char('\n');
    }

    // 尾部汇总行：与交易详情页底部的统计口径一致。
    const Totals totals = totalsOf(rows);
    text += QStringLiteral("\n汇总,%1 笔,收入,%2,支出,%3,净额,%4\n")
                .arg(totals.count)
                .arg(QString::number(totals.income, 'f', 2))
                .arg(QString::number(totals.expense, 'f', 2))
                .arg(QString::number(totals.net(), 'f', 2));
    return text.toUtf8();
}

// ---------------------------------------------------------------------------
// JSON 派生类
// ---------------------------------------------------------------------------

QJsonObject JsonExporter::buildSnapshot(const QVector<Transaction> &rows,
                                        const ExportFilter &filter)
{
    Store *s = Store::instance();
    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("ledgerdesk-export");
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("exportedAt")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root[QStringLiteral("baseCurrency")] = QStringLiteral("USD");
    root[QStringLiteral("displayCurrency")] = s->displayCurrency();

    QJsonObject meta;
    meta[QStringLiteral("hasRange")] = filter.hasRange;
    if (filter.hasRange) {
        meta[QStringLiteral("from")] = filter.range.first.toString(Qt::ISODate);
        meta[QStringLiteral("to")] = filter.range.second.toString(Qt::ISODate);
    }
    meta[QStringLiteral("type")] = filter.type;
    meta[QStringLiteral("accountId")] = filter.accountId;
    meta[QStringLiteral("categoryId")] = filter.categoryId;
    root[QStringLiteral("filter")] = meta;

    const Totals totals = totalsOf(rows);
    QJsonObject sums;
    sums[QStringLiteral("count")] = totals.count;
    sums[QStringLiteral("income")] = totals.income;
    sums[QStringLiteral("expense")] = totals.expense;
    sums[QStringLiteral("net")] = totals.net();
    root[QStringLiteral("totals")] = sums;

    QJsonArray records;
    for (const auto &t : rows) {
        QJsonObject o;
        o[QStringLiteral("id")] = t.id;
        o[QStringLiteral("time")] = t.time.toString(Qt::ISODate);
        o[QStringLiteral("type")] = typeLabel(t.type);
        o[QStringLiteral("amount")] = t.amount;
        o[QStringLiteral("account")] = s->accountName(t.accountId);
        if (t.type == TxType::Transfer)
            o[QStringLiteral("toAccount")] = s->accountName(t.toAccountId);
        o[QStringLiteral("category")] = t.categoryId ? s->categoryName(t.categoryId) : QString();
        QJsonArray tags;
        for (int id : t.tagIds) {
            const Tag *tag = s->tag(id);
            if (tag)
                tags.append(tag->name);
        }
        o[QStringLiteral("tags")] = tags;
        o[QStringLiteral("note")] = t.note;
        records.append(o);
    }
    root[QStringLiteral("records")] = records;
    return root;
}

QByteArray JsonExporter::buildDocument(const QVector<Transaction> &rows) const
{
    return QJsonDocument(buildSnapshot(rows, filter())).toJson(QJsonDocument::Indented);
}