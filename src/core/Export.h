#pragma once

#include "Model.h"

#include <QJsonObject>
#include <QString>
#include <QVector>

// ---------------------------------------------------------------------------
// 数据导出（v2.0 新增业务层）—— 继承体系的落点
//
// 抽象过程：
//   「把账本数据交付到外部」这件事有共同的骨架：
//       选数据（时间范围 + 类型过滤）→ 组织成目标格式 → 写文件。
//   骨架对任何格式都一样，差异只在「组织成目标格式」一步，
//   于是把骨架放进抽象基类 DataExporter::exportToFile()（模板方法模式），
//   把差异步骤声明为纯虚函数 buildDocument()，交给派生类实现：
//       CsvExporter  → 逗号分隔文本，可被 Excel / WPS 直接打开；
//       JsonExporter → 结构化快照，含汇总统计，用于备份或程序间交换。
//   以后再支持第三种格式（如 HTML 报表）只需要再派生一个类，
//   过滤、汇总、写盘、错误处理的代码一行都不用改——这就是继承服务于题目的地方。
// ---------------------------------------------------------------------------

// 导出过滤条件：与交易详情页的筛选口径一致。
struct ExportFilter {
    DateRange range;                    // 时间范围（闭区间）
    bool hasRange = false;              // false = 不限时间
    int type = -1;                      // -1 = 全部；否则为 int(TxType)
    int accountId = -1;                 // -1 = 全部账户
    int categoryId = -1;                // -1 = 全部分类
};

// 导出结果：行数 + 错误信息（成功时 error 为空）。
struct ExportResult {
    bool ok = false;
    int rows = 0;
    QString error;
};

class DataExporter
{
public:
    explicit DataExporter(ExportFilter filter) : filter_(std::move(filter)) {}
    virtual ~DataExporter() = default;

    // 模板方法：过滤 → buildDocument（派生类差异点）→ 原子写盘。
    // 非虚：流程不允许派生类改，保证每种格式的行数统计口径一致。
    ExportResult exportToFile(const QString &path);

    // 过滤后的交易（按时间倒序），两种格式共用同一份数据源。
    QVector<Transaction> collect() const;

    // 汇总：收入 / 支出 / 净额（USD 基准），报表尾部和 JSON 头都要用。
    struct Totals {
        double income = 0.0;
        double expense = 0.0;
        int count = 0;
        double net() const { return income - expense; }
    };
    static Totals totalsOf(const QVector<Transaction> &rows);

    virtual QString formatName() const = 0;      // 「CSV 表格」/「JSON 快照」
    virtual QString fileSuffix() const = 0;      // 「csv」/「json」

protected:
    // 差异步骤：把同一批 rows 组装成各自格式的字节流。
    virtual QByteArray buildDocument(const QVector<Transaction> &rows) const = 0;

    const ExportFilter &filter() const { return filter_; }

private:
    ExportFilter filter_;
};

// CSV：UTF-8 带 BOM（Excel 双击不乱码），字段按 RFC4180 转义。
class CsvExporter : public DataExporter
{
public:
    explicit CsvExporter(ExportFilter filter) : DataExporter(std::move(filter)) {}
    QString formatName() const override { return QStringLiteral("CSV 表格"); }
    QString fileSuffix() const override { return QStringLiteral("csv"); }

    // 单个字段的转义规则独立成静态函数，方便单元测试直接打点。
    static QString escapeField(const QString &raw);

protected:
    QByteArray buildDocument(const QVector<Transaction> &rows) const override;
};

// JSON：带 meta（导出时间 / 过滤条件 / 汇总）+ records 数组的结构化快照。
class JsonExporter : public DataExporter
{
public:
    explicit JsonExporter(ExportFilter filter) : DataExporter(std::move(filter)) {}
    QString formatName() const override { return QStringLiteral("JSON 快照"); }
    QString fileSuffix() const override { return QStringLiteral("json"); }

    // 组装逻辑独立成静态函数（不写盘），单元测试可验证 schema。
    static QJsonObject buildSnapshot(const QVector<Transaction> &rows,
                                     const ExportFilter &filter);

protected:
    QByteArray buildDocument(const QVector<Transaction> &rows) const override;
};

// HTML：自包含报表（内联 CSS），浏览器直接打开或打印，用于分享与存档。
// v3.0 新增——只派生一个类、实现 buildDocument 一个差异点，过滤 / 汇总 /
// 原子写盘全部复用基类，这就是 v2.0 模板方法设计带来的扩展性。
class HtmlExporter : public DataExporter
{
public:
    explicit HtmlExporter(ExportFilter filter) : DataExporter(std::move(filter)) {}
    QString formatName() const override { return QStringLiteral("HTML 报表"); }
    QString fileSuffix() const override { return QStringLiteral("html"); }

    // HTML 特殊字符转义，独立成静态函数方便单元测试直接打点。
    static QString escapeHtml(const QString &raw);

    // 组装整页 HTML（不写盘），单元测试可验证结构与转义。
    static QString buildHtml(const QVector<Transaction> &rows, const ExportFilter &filter);

protected:
    QByteArray buildDocument(const QVector<Transaction> &rows) const override;
};