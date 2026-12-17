# LedgerDesk 个人记账台

C++17 / Qt 6 Widgets 桌面记账应用（C++ 课程设计，版本 3.0）。
单机离线、本地 JSON 存储，业务层与界面层分离，图表与控件全部 QPainter 自绘。

## 功能

- **记账**：支出 / 收入 / 账户间转账，账户余额自动联动（改账、删账均正确回滚）
- **查询统计**：关键字搜索 + 类型 / 账户 / 分类 / 月份四重筛选；今天 / 本周 / 本月 / 今年周期统计、
  12 个月趋势、分类占比环形图（自绘）
- **预算管理（2.0）**：总支出 / 分类月度限额，80% 预警（可调 70–90%）、超支标红、
  按当前节奏线性外推预测月末支出；历史月份可回看
- **数据导出（2.0 / 3.0）**：当前筛选口径一键导出 CSV（UTF-8 BOM，Excel 双击不乱码）、
  JSON 快照（含汇总统计）或 HTML 报表（内联 CSS、自包含、浏览器直接打开 / 打印）；
  `DataExporter` 模板方法基类 + `CsvExporter` / `JsonExporter` / `HtmlExporter` 派生
- **储蓄目标（3.0）**：为旅行、换电脑等目标定金额与期限，存入 / 取出实时更新进度（封顶到目标 / 已存），
  按当前节奏外推达成日期；按「进行中 / 需加把劲 / 已逾期 / 已达成 / 已停用」分级，
  以近 3 个月平均净结余作为参考月结余能力判断「需加把劲」；独立存于 goals.json，v2.0 数据无损升级
- **年度报告（3.0）**：一页看懂全年收入 / 支出 / 净结余 / 储蓄率、同比、日均支出、无支出天数、
  最大单笔、12 个月趋势、支出分类 Top 5（环形图 + 排行）与自动生成的洞察句子；
  可切换年份，并一键导出该年 HTML 报表
- **辅助**：交易模板、日 / 周 / 月定时交易、多币种显示（美元基准存储）、12 种主题色一键切换

## 目录结构

```
src/core/     业务核心（无 UI 依赖）：Theme / Icons / Model(Store) / Budget(BudgetManager)
              / Goal(GoalManager) / Report(ReportService) / Export(DataExporter)
src/widgets/  自绘控件与对话框：Card / AmountText / TrendChart / DonutChart / BudgetBar / GoalBar / Dialogs
src/pages/    主窗口与 14 个页面
tests/        单元测试（196 项断言，直链 core 源码，无第三方框架）
resources/    应用图标资源
```

## 构建

环境：Windows + Qt 6.9.3（MinGW 13.1）+ CMake + Ninja。

```powershell
.\构建.ps1            # 编译 + 自动运行单元测试 + windeployqt 打包到 dist\
.\构建.ps1 -NoTests   # 跳过测试
.\构建.ps1 -NoDeploy  # 只编译不打包
```

构建脚本会把源码 junction 到 ASCII 路径（Qt moc 不支持中文路径）。

## 运行

双击 `dist\LedgerDesk.exe`。首次启动自动填充示例账本、示例预算与示例储蓄目标；
数据存于 `%APPDATA%\LedgerDesk\LedgerDesk\`（ledgerdesk.json + budgets.json + goals.json，QSaveFile 原子写）。

## 版本迭代

- **1.0**：记账核心与桌面主界面（11 页、自绘控件库、多币种、模板与定时交易）
- **2.0**：预算管理 + CSV / JSON 导出 + 93 项单元测试；v1.0 数据无损升级
- **3.0**：储蓄目标（GoalManager + 目标页）+ 年度报告（ReportService + 报告页）
  + HTML 报表导出（HtmlExporter）+ 196 项单元测试；v2.0 数据无损升级

## 质量验证

- 单元测试：`ledger_tests.exe` 196 项断言全部通过（余额联动 / 统计口径 / 预算规则 / 导出格式 /
  储蓄目标 / 年度报告 / 货币换算）
- 稳定性：620 秒自动化连续操作（14 个页面循环切换 + 窗口缩放）无崩溃，句柄无泄漏
  （见 `stability_log.txt`）
