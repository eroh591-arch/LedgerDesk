#pragma once

#include <QColor>
#include <QFont>
#include <QList>
#include <QMargins>
#include <QSize>
#include <QString>
#include <QWidget>

// Central visual identity. Colors are sampled from the reference dashboard:
// warm off-white canvas, white cards, terracotta accent, brick income / teal expense.
namespace Theme {

// 默认画布色；实际背景由 bgColor() 决定，可被用户改色（见设置页）。
inline const QColor Bg         {0xF4, 0xF0, 0xE8};
inline const QColor Sidebar    {0xFD, 0xFB, 0xF7};
inline const QColor Card       {0xFF, 0xFF, 0xFF};
inline const QColor Text       {0x34, 0x30, 0x2B};
inline const QColor TextDim    {0x8C, 0x85, 0x7B};
inline const QColor TextFaint  {0xB4, 0xAB, 0x9E};
inline const QColor Accent     {0xB6, 0x76, 0x3C};
inline const QColor AccentDark {0x99, 0x5F, 0x2A};
inline const QColor AccentSoft {0xF5, 0xDE, 0xC8};
inline const QColor Income     {0xAF, 0x3A, 0x3E};
inline const QColor Expense    {0x14, 0xA3, 0x93};
inline const QColor Divider    {0xED, 0xE7, 0xDC};
inline const QColor Hover      {0xF6, 0xF0, 0xE6};
inline const QColor ChipBg     {0xF6, 0xF2, 0xEA};
inline const QColor ShadowCol  {96, 72, 40, 30};

QFont uiFont(int px, int weight = QFont::Normal);
QFont numberFont(int px, int weight = QFont::DemiBold);

void applyShadow(QWidget *w, int blur = 30, int dy = 8, int alpha = 28);

// 手机模式：Android 上恒为真；桌面端设置环境变量 LEDGERDESK_PHONE=1 可模拟，
// 用于在 Windows 上以 914x411 之类的小窗口截图验证手机布局。
bool isPhone();

// 页面外边距：桌面 28/22/28/28，手机收紧到 14/12/14/16，把宽度让给内容。
QMargins pageMargins();

// 弹层（对话框）可用的尺寸。
//   安卓：屏幕可用区域；
//   桌面自检（LEDGERDESK_PHONE=1）：那个手机尺寸小窗口的大小——直接读屏幕会得到
//   1920x1080，弹层铺满显示器，截图完全失真。
// 桌面端不使用这个函数。
QSize sheetSize(QWidget *parent);

// ---- display currency -------------------------------------------------
QString symbol();
QString currencyCode();
double displayRate();
QString currencyName(const QString &code);
void setCurrency(const QString &code, const QString &symbol, double rate);

// Base amounts are stored in USD; this converts + groups + orders the number.
QString money(double base, int decimals = 2);
double toDisplay(double base);

void setMasked(bool masked);
bool masked();

// ---- canvas tint -------------------------------------------------------
// 用户可以改的「背景色调」：画布底色 + 侧栏底色 + 对话框底色都跟着它派生。
QColor bgColor();
void setBgColor(const QColor &c);
void resetBgColor();
QColor sidebarColor();
QColor dialogColor();
// 预设色板（含默认暖米色）。
QList<QColor> bgPresets();
QString bgPresetName(const QColor &c);

// ---- accent tint -------------------------------------------------------
// 强调色不再写死，而是由画布色相派生（默认暖米 40° → 陶土棕 28.5°，
// 即参考图里的 #B6763C）。改背景色调时，按钮、选中态、图标底色一起变。
QColor accent();          // 主色（按钮底、focus 边框、选中图标底）
QColor accentDark();      // 主色加深（强调文字）
QColor accentSoft();      // 主色淡化（胶囊底、软按钮底）
QColor accentHover();     // 主色悬停
QColor accentPressed();   // 主色按下
QColor accentLine();      // 主色描边（浅一档）
QColor accentDisabled();  // 主色禁用
// 由画布派生的中性色：分割线 / 悬停底 / 胶囊底 / 软底 / 行选中 / 滚动条。
QColor divider();
QColor dividerStrong();
QColor hover();
QColor hoverStrong();
QColor chipBg();
QColor softBg();
QColor rowSelect();
QColor scrollHandle();
QColor iconTint();        // 侧栏未激活图标与文字，带一点强调色相
QColor textSoft();        // 比 Text 浅一档的正文色

QString styleSheet();

} // namespace Theme
