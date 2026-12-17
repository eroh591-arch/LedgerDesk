#include "Export.h"
#include "Theme.h"

#include <QDateTime>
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

// ---------------------------------------------------------------------------
// HtmlExporter（v3.0）
// ---------------------------------------------------------------------------

QString HtmlExporter::escapeHtml(const QString &raw)
{
    QString out;
    out.reserve(raw.size() + 16);
    for (const QChar ch : raw) {
        switch (ch.unicode()) {
        case '&':  out += QLatin1String("&amp;"); break;
        case '<':  out += QLatin1String("&lt;"); break;
        case '>':  out += QLatin1String("&gt;"); break;
        case '"':  out += QLatin1String("&quot;"); break;
        case '\'': out += QLatin1String("&#39;"); break;
        default:   out += ch; break;
        }
    }
    return out;
}

QString HtmlExporter::buildHtml(const QVector<Transaction> &rows, const ExportFilter &filter)
{
    Store *s = Store::instance();
    const Totals totals = totalsOf(rows);

    // 显示币种汇率：把 USD 基准金额换算成用户当前选择的显示币种。
    double rate = 1.0;
    for (const auto &c : s->currencies())
        if (c.code == s->displayCurrency())
            rate = c.rate;

    // 过滤条件描述（与 CSV / JSON 的 meta 口径保持一致）
    QString filterText;
    if (filter.hasRange)
        filterText += QStringLiteral("时间 %1 ~ %2")
                          .arg(filter.range.first.toString(QStringLiteral("yyyy-MM-dd")),
                               filter.range.second.toString(QStringLiteral("yyyy-MM-dd")));
    else
        filterText += QStringLiteral("时间 全部");
    filterText += QStringLiteral(" · 类型 ")
        + (filter.type >= 0 ? typeLabel(TxType(filter.type)) : QStringLiteral("全部"));
    filterText += QStringLiteral(" · 账户 ")
        + (filter.accountId >= 0 ? s->accountName(filter.accountId) : QStringLiteral("全部"));
    filterText += QStringLiteral(" · 分类 ")
        + (filter.categoryId >= 0 ? s->categoryName(filter.categoryId) : QStringLiteral("全部"));

    QString html;
    html.reserve(4096 + rows.size() * 260);
    html += QStringLiteral(
        "<!DOCTYPE html>\n<html lang=\"zh-CN\">\n<head>\n<meta charset=\"utf-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
        "<title>LedgerDesk 交易报表</title>\n<style>\n"
        "body{font-family:-apple-system,'Segoe UI','Microsoft YaHei',sans-serif;"
        "background:#f4f0e8;color:#34302b;margin:0;padding:32px;}\n"
        ".wrap{max-width:1080px;margin:0 auto;background:#fff;border-radius:16px;"
        "padding:28px 32px;box-shadow:0 6px 24px rgba(96,72,40,.12);}\n"
        "h1{margin:0 0 6px;font-size:24px;}\n"
        ".meta{color:#8c857b;font-size:13px;margin:0 0 20px;}\n"
        ".cards{display:flex;gap:12px;margin-bottom:20px;}\n"
        ".card{flex:1;background:#faf7f2;border:1px solid #ede7dc;border-radius:12px;"
        "padding:12px 16px;}\n"
        ".card span{display:block;color:#8c857b;font-size:12px;}\n"
        ".card b{font-size:19px;font-weight:600;}\n"
        "table{width:100%;border-collapse:collapse;font-size:13px;}\n"
        "th{text-align:left;background:#f6f2ea;color:#6b645c;font-weight:600;"
        "padding:9px 10px;white-space:nowrap;}\n"
        "td{padding:9px 10px;border-bottom:1px solid #f0ebe2;vertical-align:top;}\n"
        "td.num{text-align:right;white-space:nowrap;font-variant-numeric:tabular-nums;}\n"
        ".expense{color:#14a393;}\n"
        ".income{color:#af3a3e;}\n"
        ".transfer{color:#8c857b;}\n"
        ".foot{margin-top:18px;color:#b4ab9e;font-size:12px;}\n"
        "</style>\n</head>\n<body>\n<div class=\"wrap\">\n");

    html += QStringLiteral("<h1>LedgerDesk 交易报表</h1>\n");
    html += QStringLiteral("<p class=\"meta\">生成时间：%1 · %2</p>\n")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")),
                     escapeHtml(filterText));

    // 汇总卡片
    html += QStringLiteral("<div class=\"cards\">\n");
    html += QStringLiteral("<div class=\"card\"><span>记录数</span><b>%1 笔</b></div>\n")
                .arg(totals.count);
    html += QStringLiteral("<div class=\"card\"><span>收入</span><b class=\"income\">%1%2</b></div>\n")
                .arg(Theme::symbol(), Theme::money(totals.income));
    html += QStringLiteral("<div class=\"card\"><span>支出</span><b class=\"expense\">%1%2</b></div>\n")
                .arg(Theme::symbol(), Theme::money(totals.expense));
    html += QStringLiteral("<div class=\"card\"><span>净额</span><b>%1%2</b></div>\n")
                .arg(Theme::symbol(), Theme::money(totals.net()));
    html += QStringLiteral("</div>\n");

    // 明细表格
    html += QStringLiteral("<table>\n<thead><tr>"
                           "<th>日期</th><th>时间</th><th>类型</th><th>分类</th><th>账户</th>"
                           "<th>转入账户</th><th style=\"text-align:right\">金额（%1）</th>"
                           "<th>标签</th><th>备注</th></tr></thead>\n<tbody>\n")
                .arg(escapeHtml(s->displayCurrency()));

    for (const auto &t : rows) {
        const QString cls = t.type == TxType::Income ? QStringLiteral("income")
            : (t.type == TxType::Expense ? QStringLiteral("expense")
                                         : QStringLiteral("transfer"));
        const QString sign = t.type == TxType::Expense ? QStringLiteral("-")
            : (t.type == TxType::Income ? QStringLiteral("+") : QString());

        QString row = QStringLiteral("<tr>");
        row += QStringLiteral("<td>") + t.time.date().toString(Qt::ISODate) + QStringLiteral("</td>");
        row += QStringLiteral("<td>") + t.time.time().toString(QStringLiteral("HH:mm")) + QStringLiteral("</td>");
        row += QStringLiteral("<td class=\"") + cls + QStringLiteral("\">") + typeLabel(t.type) + QStringLiteral("</td>");
        row += QStringLiteral("<td>") + escapeHtml(t.categoryId ? s->categoryName(t.categoryId) : QString()) + QStringLiteral("</td>");
        row += QStringLiteral("<td>") + escapeHtml(s->accountName(t.accountId)) + QStringLiteral("</td>");
        row += QStringLiteral("<td>") + escapeHtml(t.type == TxType::Transfer ? s->accountName(t.toAccountId) : QString()) + QStringLiteral("</td>");
        row += QStringLiteral("<td class=\"num ") + cls + QStringLiteral("\">") + sign
            + Theme::symbol() + Theme::money(t.amount * rate) + QStringLiteral("</td>");
        row += QStringLiteral("<td>") + escapeHtml(s->tagNames(t.tagIds)) + QStringLiteral("</td>");
        row += QStringLiteral("<td>") + escapeHtml(t.note) + QStringLiteral("</td>");
        row += QStringLiteral("</tr>\n");
        html += row;
    }
    html += QStringLiteral("</tbody>\n</table>\n");
    html += QStringLiteral("<p class=\"foot\">由 LedgerDesk 生成 · 金额以 %1 显示（账本以 USD 为基准存储）</p>\n")
                .arg(escapeHtml(s->displayCurrency()));
    html += QStringLiteral("</div>\n</body>\n</html>\n");
    return html;
}

QByteArray HtmlExporter::buildDocument(const QVector<Transaction> &rows) const
{
    return buildHtml(rows, filter()).toUtf8();
}