# LedgerDesk 个人记账台

一个用 C++17 / Qt 6 Widgets 手写的个人记账应用，单机离线运行，数据存本地 JSON。
面向 Windows 的单机桌面应用，业务层与界面层分离，数据保存在本地 JSON。

业务层与界面层完全分离：`src/core/` 里不出现任何 Qt Widgets 类型，页面只负责展示与收集输入。
界面没有用任何图表库，环形图、趋势柱状图、进度条、图标全部由 `QPainter` 自绘，因此能跟着主题色一起换色。

![概览](screenshots/01-overview.png)

## 功能

- **记账**：支出 / 收入 / 账户间转账，账户余额随流水自动联动，改账与删账都能正确回滚
- **查询筛选**：关键字搜索，加上类型 / 账户 / 分类 / 月份四重筛选，底部实时汇总笔数与净额
- **统计分析**：分类占比环形图、分类排行、12 个月收支柱状图，可切换支出 / 收入口径
- **预算管理**：给总支出或某个分类设月度限额，进度条带阈值刻度，到 80% 预警、超 100% 标红，
  并按当前花钱节奏外推预测月末支出；可回看历史月份
- **储蓄目标**：为旅行、换电脑这类目标定金额与期限，存入 / 取出实时更新进度，
  按当前节奏预测达成日期，并按「进行中 / 需加把劲 / 已逾期 / 已达成 / 已停用」分级提醒
- **年度报告**：一页看完全年收支、储蓄率、同比、日均支出、无支出天数、最大单笔、
  12 个月趋势与支出分类 Top 5，并自动生成一段洞察结论
- **数据导出**：当前筛选结果导出 CSV（UTF-8 BOM，Excel 双击不乱码）、JSON 快照，
  年度报告可导出为自包含 HTML 报表，浏览器直接打开或打印
- **辅助**：交易模板、日 / 周 / 月定时交易、多币种显示（美元基准存储）、12 种主题色一键切换

## 界面

| 交易详情 | 统计分析 |
| --- | --- |
| ![交易详情](screenshots/02-transactions.png) | ![统计分析](screenshots/03-statistics.png) |

| 预算管理 | 储蓄目标 |
| --- | --- |
| ![预算管理](screenshots/04-budget.png) | ![储蓄目标](screenshots/16-goals.png) |

| 年度报告 | 设置 |
| --- | --- |
| ![年度报告](screenshots/17-report.png) | ![设置](screenshots/10-settings.png) |

## 下载

到 [Releases](../../releases) 下载：

- **Windows**：解压 `LedgerDesk-*-Windows.zip`，双击 `LedgerDesk.exe`（Qt 运行库已随包，无需安装）

首次启动会填充 12 个月示例账本、示例预算与示例储蓄目标，可以直接上手试；
数据存在 `%APPDATA%\LedgerDesk\LedgerDesk\`，
`ledgerdesk.json` + `budgets.json` + `goals.json` 三个文件，写入走 `QSaveFile` 原子替换。

## 构建

Windows 环境：Qt 6.9.3（MinGW 13.1）+ CMake + Ninja。

```powershell
.\构建.ps1            # 编译 + 运行单元测试 + windeployqt 打包到 dist\
.\构建.ps1 -NoTests   # 跳过测试
.\构建.ps1 -NoDeploy  # 只编译不打包
```

构建脚本会把源码 junction 到 ASCII 路径，因为 Qt 的 moc 写不了含中文的绝对路径。

## 目录结构

```
src/core/     业务核心，无 UI 依赖
              Theme / Icons / Model(Store) / Budget(BudgetManager)
              / Goal(GoalManager) / Report(ReportService) / Export(DataExporter)
src/widgets/  自绘控件与对话框
              Card / AmountText / TrendChart / DonutChart / BudgetBar / GoalBar / Dialogs
src/pages/    桌面端主窗口与 14 个页面（侧栏 + 多列卡片 + 表格）
tests/        单元测试（196 项断言，直链 core 源码，无第三方框架）
resources/    应用图标
```

几个关键类：

| 类 | 职责 |
| --- | --- |
| `Store` | 账本数据与全部业务规则的单例门面：账户、交易、分类、标签、模板、定时任务、汇率 |
| `BudgetManager` | 预算的增删改、同范围冲突检查、执行进度与月末外推预测 |
| `GoalManager` | 储蓄目标的状态分级与达成日期外推，用近 3 个月平均净结余衡量「还得存多快」 |
| `ReportService` | 年度聚合：同比、无支出天数、分类 Top 5、自动洞察句子 |
| `DataExporter` | 导出模板方法基类，`CsvExporter` / `JsonExporter` / `HtmlExporter` 三个派生类 |

## 数据格式

`ledgerdesk.json` 里金额统一以美元为基准存储，显示时按当前货币的汇率换算，
所以切换货币不会动到任何一条历史数据。结构大致是：

```json
{
  "version": 3,
  "accounts": [{ "id": 1, "name": "招商银行", "kind": "银行卡", "balance": 12400.0 }],
  "transactions": [{ "id": 1, "type": "expense", "amount": 42.5, "categoryId": 3 }],
  "categories": [], "tags": [], "templates": [], "scheduled": [], "currencies": []
}
```

## 版本迭代

- **1.0**：记账核心与桌面主界面（11 页、自绘控件库、多币种、模板与定时交易）
- **2.0**：预算管理 + CSV / JSON 导出 + 93 项单元测试；v1.0 数据无损升级
- **3.0**：储蓄目标 + 年度报告 + HTML 报表导出 + 196 项单元测试；v2.0 数据无损升级

## 许可

MIT
