# LedgerDesk 个人记账台

C++17 / Qt 6 Widgets 桌面记账应用（C++ 课程设计，版本 2.0）。
单机离线、本地 JSON 存储，业务层与界面层分离，图表与控件全部 QPainter 自绘。

## 功能

- **记账**：支出 / 收入 / 账户间转账，账户余额自动联动（改账、删账均正确回滚）
- **查询统计**：关键字搜索 + 类型 / 账户 / 分类 / 月份四重筛选；今天 / 本周 / 本月 / 今年周期统计、
  12 个月趋势、分类占比环形图（自绘）
- **预算管理（2.0）**：总支出 / 分类月度限额，80% 预警（可调 70–90%）、超支标红、
  按当前节奏线性外推预测月末支出；历史月份可回看
- **数据导出（2.0）**：当前筛选口径一键导出 CSV（UTF-8 BOM，Excel 双击不乱码）或
  JSON 快照（含汇总统计）；`DataExporter` 模板方法基类 + `CsvExporter` / `JsonExporter` 派生
- **辅助**：交易模板、日 / 周 / 月定时交易、多币种显示（美元基准存储）、12 种主题色一键切换

## 目录结构

```
src/core/     业务核心（无 UI 依赖）：Theme / Icons / Model(Store) / Budget(BudgetManager) / Export(DataExporter)
src/widgets/  自绘控件与对话框：Card / AmountText / TrendChart / DonutChart / BudgetBar / Dialogs
src/pages/    主窗口与 12 个页面
tests/        单元测试（93 项断言，直链 core 源码，无第三方框架）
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

双击 `dist\LedgerDesk.exe`。首次启动自动填充示例账本与示例预算；
数据存于 `%APPDATA%\LedgerDesk\LedgerDesk\`（ledgerdesk.json + budgets.json，QSaveFile 原子写）。

## 版本迭代

- **1.0**：记账核心与桌面主界面（11 页、自绘控件库、多币种、模板与定时交易）
- **2.0**：预算管理 + CSV / JSON 导出 + 93 项单元测试；v1.0 数据无损升级

## 质量验证

- 单元测试：`ledger_tests.exe` 93 项断言全部通过（余额联动 / 统计口径 / 预算规则 / 导出格式 / 货币换算）
- 稳定性：620 秒自动化连续操作（635 次页面切换 + 窗口缩放）无崩溃，
  内存峰值 87.5 MB、句柄无泄漏（见 `stability_log.txt`）