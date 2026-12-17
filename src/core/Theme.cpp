#include "Theme.h"

#include <QFontMetrics>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QLocale>
#include <QPainter>
#include <QScreen>

#include <cmath>

namespace {
QString g_symbol = QStringLiteral("$");
QString g_code = QStringLiteral("USD");
double g_rate = 1.0;
bool g_masked = false;
QColor g_bg = Theme::Bg;

// 把颜色朝白色混合，t=0 原色，t=1 纯白。
QColor lighten(const QColor &c, double t)
{
    return QColor(int(c.red() + (255 - c.red()) * t + 0.5),
                  int(c.green() + (255 - c.green()) * t + 0.5),
                  int(c.blue() + (255 - c.blue()) * t + 0.5));
}

double clamp01(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

QColor hsl(double hue, double sat, double light)
{
    double h = std::fmod(hue, 360.0);
    if (h < 0.0)
        h += 360.0;
    return QColor::fromHslF(float(h / 360.0), float(clamp01(sat)),
                            float(clamp01(light)), 1.0);
}

// 画布色相（0..360）。纯灰没有色相，按暖米 40° 处理。
double canvasHue()
{
    float h, s, l, a;
    QColor c = g_bg;
    c.getHslF(&h, &s, &l, &a);
    if (h < 0.0f)
        return 40.0;
    return double(h) * 360.0;
}

// 强调色相：画布色相偏冷 11.5°，默认暖米 40° → 陶土棕 28.5°（即 #B6763C）。
// 画布几乎没有彩度时（岩灰一类），退回默认暖棕，避免出现脏黄。
double accentHue()
{
    float h, s, l, a;
    QColor c = g_bg;
    c.getHslF(&h, &s, &l, &a);
    if (h < 0.0f || s < 0.12f)
        return 28.5;
    double hue = double(h) * 360.0 - 11.5;
    if (hue < 0.0)
        hue += 360.0;
    return hue;
}
} // namespace

namespace Theme {

QFont uiFont(int px, int weight)
{
    QFont f;
    f.setFamilies({QStringLiteral("Microsoft YaHei UI"),
                   QStringLiteral("Microsoft YaHei"),
                   QStringLiteral("Segoe UI"),
                   QStringLiteral("Noto Sans CJK SC"),
                   QStringLiteral("Noto Sans SC"),
                   QStringLiteral("Roboto"),
                   QStringLiteral("Arial")});
    f.setPixelSize(px);
    f.setWeight(QFont::Weight(weight));
    return f;
}

QFont numberFont(int px, int weight)
{
    QFont f;
    f.setFamilies({QStringLiteral("Segoe UI"),
                   QStringLiteral("Microsoft YaHei UI"),
                   QStringLiteral("Roboto"),
                   QStringLiteral("Noto Sans CJK SC"),
                   QStringLiteral("Arial")});
    f.setPixelSize(px);
    f.setWeight(QFont::Weight(weight));
    f.setStyleHint(QFont::SansSerif);
    return f;
}

void applyShadow(QWidget *w, int blur, int dy, int alpha)
{
    if (!w || w->graphicsEffect())
        return;
    auto *fx = new QGraphicsDropShadowEffect(w);
    QColor c = ShadowCol;
    c.setAlpha(alpha);
    fx->setColor(c);
    fx->setBlurRadius(blur);
    fx->setOffset(0, dy);
    w->setGraphicsEffect(fx);
}

bool isPhone()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    static const bool phone = qEnvironmentVariableIsSet("LEDGERDESK_PHONE");
    return phone;
#endif
}

QMargins pageMargins()
{
    return isPhone() ? QMargins(14, 12, 14, 16) : QMargins(28, 22, 28, 28);
}

QSize sheetSize(QWidget *parent)
{
#ifdef Q_OS_ANDROID
    QScreen *scr = parent ? parent->screen() : QGuiApplication::primaryScreen();
    if (scr)
        return scr->availableGeometry().size();
    return QSize(411, 800);
#else
    QWidget *w = parent ? parent->window() : nullptr;
    if (w && w->width() > 0 && w->height() > 0)
        return w->size();
    return QSize(411, 800);
#endif
}

QString symbol() { return g_symbol; }
QString currencyCode() { return g_code; }
double displayRate() { return g_rate; }
void setMasked(bool masked) { g_masked = masked; }
bool masked() { return g_masked; }

QString currencyName(const QString &code)
{
    if (code == QStringLiteral("USD"))
        return QStringLiteral("美元");
    if (code == QStringLiteral("CNY"))
        return QStringLiteral("人民币");
    if (code == QStringLiteral("EUR"))
        return QStringLiteral("欧元");
    if (code == QStringLiteral("JPY"))
        return QStringLiteral("日元");
    if (code == QStringLiteral("GBP"))
        return QStringLiteral("英镑");
    if (code == QStringLiteral("HKD"))
        return QStringLiteral("港币");
    return code;
}

void setCurrency(const QString &code, const QString &symbol, double rate)
{
    g_code = code;
    g_symbol = symbol;
    g_rate = rate;
}

double toDisplay(double base) { return base * g_rate; }

QColor bgColor() { return g_bg; }

void setBgColor(const QColor &c)
{
    if (!c.isValid())
        return;
    // 画布只接受浅色调：太深的颜色会把侧栏文字（深色）压得看不清，
    // 这里按 HSL 提亮到 0.84 的明度，保留色相与饱和度。
    QColor v = c;
    if (v.lightnessF() < 0.84) {
        float h, s, l, a;
        v.getHslF(&h, &s, &l, &a);
        if (h < 0)
            h = 0;
        v = QColor::fromHslF(h, s, 0.84, 1.0);
    }
    g_bg = v;
}

void resetBgColor() { g_bg = Theme::Bg; }

// 侧栏比画布更浅一点，保持参考图里「白侧栏 + 米色画布」的层次。
QColor sidebarColor() { return lighten(g_bg, 0.72); }

QColor dialogColor() { return lighten(g_bg, 0.55); }

QList<QColor> bgPresets()
{
    return {
        QColor(0xF4, 0xF0, 0xE8), // 暖米（默认）
        QColor(0xF7, 0xF3, 0xEC), // 象牙
        QColor(0xF3, 0xF1, 0xEC), // 浅灰
        QColor(0xEE, 0xF2, 0xF3), // 雾青
        QColor(0xEC, 0xF1, 0xEE), // 豆绿
        QColor(0xEF, 0xEE, 0xF6), // 藕荷
        QColor(0xF7, 0xEE, 0xEE), // 藕粉
        QColor(0xF8, 0xF2, 0xE4), // 奶油
        QColor(0xEA, 0xEA, 0xE6), // 岩灰
        QColor(0xE8, 0xEC, 0xF1), // 冷蓝
        QColor(0xF0, 0xE7, 0xD6), // 沙金
        QColor(0xE9, 0xEF, 0xE6), // 苔绿
    };
}

QString bgPresetName(const QColor &c)
{
    const QString hex = c.name().toUpper();
    if (hex == QStringLiteral("#F4F0E8"))
        return QStringLiteral("暖米");
    if (hex == QStringLiteral("#F7F3EC"))
        return QStringLiteral("象牙");
    if (hex == QStringLiteral("#F3F1EC"))
        return QStringLiteral("浅灰");
    if (hex == QStringLiteral("#EEF2F3"))
        return QStringLiteral("雾青");
    if (hex == QStringLiteral("#ECF1EE"))
        return QStringLiteral("豆绿");
    if (hex == QStringLiteral("#EFEEF6"))
        return QStringLiteral("藕荷");
    if (hex == QStringLiteral("#F7EEEE"))
        return QStringLiteral("藕粉");
    if (hex == QStringLiteral("#F8F2E4"))
        return QStringLiteral("奶油");
    if (hex == QStringLiteral("#EAEAE6"))
        return QStringLiteral("岩灰");
    if (hex == QStringLiteral("#E8ECF1"))
        return QStringLiteral("冷蓝");
    if (hex == QStringLiteral("#F0E7D6"))
        return QStringLiteral("沙金");
    if (hex == QStringLiteral("#E9EFE6"))
        return QStringLiteral("苔绿");
    return hex;
}

// ---- accent tint -------------------------------------------------------

// 主色：饱和度与明度跟画布走，但夹在一个窄区间里，保证白字压得住。
QColor accent()
{
    return hsl(accentHue(), 0.51, 0.47);
}

QColor accentDark() { return hsl(accentHue(), 0.56, 0.38); }

QColor accentSoft() { return hsl(accentHue(), 0.62, 0.87); }

QColor accentHover() { return hsl(accentHue(), 0.54, 0.43); }

QColor accentPressed() { return hsl(accentHue(), 0.58, 0.37); }

QColor accentLine() { return hsl(accentHue(), 0.45, 0.62); }

QColor accentDisabled() { return hsl(accentHue(), 0.30, 0.77); }

QColor divider() { return hsl(canvasHue(), 0.20, 0.90); }

QColor dividerStrong() { return hsl(canvasHue(), 0.22, 0.83); }

QColor hover() { return hsl(canvasHue(), 0.24, 0.93); }

QColor hoverStrong() { return hsl(canvasHue(), 0.26, 0.89); }

QColor chipBg() { return hsl(canvasHue(), 0.26, 0.94); }

QColor softBg() { return hsl(canvasHue(), 0.30, 0.96); }

QColor rowSelect() { return hsl(canvasHue(), 0.42, 0.96); }

QColor scrollHandle() { return hsl(canvasHue(), 0.22, 0.86); }

// 侧栏未激活图标/文字：带一点强调色相，但压得很灰，不抢激活项。
QColor iconTint() { return hsl(accentHue(), 0.10, 0.36); }

QColor textSoft() { return hsl(accentHue(), 0.12, 0.30); }

QString money(double base, int decimals)
{
    if (g_masked)
        return QStringLiteral("••••••");
    const double v = base * g_rate;
    QLocale loc(QLocale::English, QLocale::UnitedStates);
    return loc.toString(v, 'f', decimals);
}

QString styleSheet()
{
    QString sheet = QStringLiteral(R"(
* {
    color: #34302B;
    font-family: "Microsoft YaHei UI", "Segoe UI", "Noto Sans CJK SC", "Roboto", "Arial";
}
QMainWindow, QWidget#Root { background: @BG@; }
QWidget#Sidebar { background: @SIDEBAR@; border-right: 1px solid @DIVIDER@; }
QScrollArea#SideScroll { background: @SIDEBAR@; border: none; border-right: 1px solid @DIVIDER@; }

QLineEdit, QComboBox, QDateEdit, QDateTimeEdit, QSpinBox, QDoubleSpinBox {
    background: #FFFFFF;
    border: 1px solid @LINE@;
    border-radius: 8px;
    padding: 7px 10px;
    selection-background-color: @ACCENT_SOFT@;
    selection-color: #34302B;
}
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QDateTimeEdit:focus,
QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid @ACCENT@; }
QLineEdit:disabled, QComboBox:disabled { color: #B4AB9E; background: @SOFT@; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background: #FFFFFF;
    border: 1px solid @DIVIDER@;
    border-radius: 8px;
    padding: 4px;
    outline: none;
    selection-background-color: @HOVER@;
    selection-color: #34302B;
}
QComboBox QAbstractItemView::item { min-height: 26px; padding: 2px 8px; }

QPushButton { font-size: 13px; }
QPushButton#primary {
    background: @ACCENT@;
    color: #FFFFFF;
    border: none;
    border-radius: 8px;
    padding: 9px 18px;
    font-weight: bold;
}
QPushButton#primary:hover { background: @ACCENT_HOVER@; }
QPushButton#primary:pressed { background: @ACCENT_PRESSED@; }
QPushButton#primary:disabled { background: @ACCENT_DISABLED@; color: #FCF8F2; }
QPushButton#outline {
    background: #FFFFFF;
    border: 1px solid @LINE@;
    border-radius: 8px;
    padding: 8px 14px;
    color: #5B554C;
}
QPushButton#outline:hover { border-color: @ACCENT_LINE@; background: @SOFT@; }
QPushButton#ghost {
    background: transparent;
    border: none;
    border-radius: 7px;
    padding: 7px 10px;
    color: #8C857B;
}
QPushButton#ghost:hover { background: @HOVER@; color: #34302B; }
QPushButton#danger { background: #B03A3E; color: white; border: none; border-radius: 8px; padding: 9px 16px; }

QToolButton { border: none; background: transparent; border-radius: 7px; }
QToolButton:hover { background: @HOVER@; }
QToolButton:pressed { background: @HOVER_STRONG@; }

QTableWidget {
    background: transparent;
    border: none;
    gridline-color: transparent;
    selection-background-color: @ROW_SELECT@;
    selection-color: #34302B;
    alternate-background-color: transparent;
}
QTableWidget::item { border-bottom: 1px solid @ROW_LINE@; padding: 4px 6px; }
QHeaderView::section {
    background: transparent;
    border: none;
    border-bottom: 1px solid @DIVIDER@;
    padding: 9px 6px;
    color: #9C948A;
    font-size: 12px;
    font-weight: bold;
}
QTableCornerButton::section { background: transparent; border: none; }

QScrollArea { border: none; background: transparent; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: @SCROLL@; border-radius: 4px; min-height: 32px; }
QScrollBar::handle:vertical:hover { background: @DIVIDER_STRONG@; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 10px; }
QScrollBar::handle:horizontal { background: @SCROLL@; border-radius: 4px; min-width: 32px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

QMenu {
    background: #FFFFFF;
    border: 1px solid @DIVIDER@;
    border-radius: 9px;
    padding: 6px;
}
QMenu::item { padding: 7px 24px 7px 14px; border-radius: 6px; font-size: 13px; }
QMenu::item:selected { background: @HOVER@; }
QMenu::separator { height: 1px; background: @DIVIDER@; margin: 5px 8px; }

QToolTip {
    background: #34302B;
    color: #FFFDF8;
    border: none;
    padding: 6px 9px;
    border-radius: 6px;
}

QCheckBox { spacing: 8px; }
QCheckBox::indicator {
    width: 16px; height: 16px;
    border: 1px solid @LINE@;
    border-radius: 5px;
    background: #FFFFFF;
}
QCheckBox::indicator:checked { background: @ACCENT@; border-color: @ACCENT@; }
QCheckBox::indicator:hover { border-color: @ACCENT@; }

QDialog { background: @DIALOG@; }
QMessageBox { background: @DIALOG@; }
QMessageBox QLabel { font-size: 13px; }
)");

    sheet.replace(QStringLiteral("@BG@"), g_bg.name());
    sheet.replace(QStringLiteral("@SIDEBAR@"), sidebarColor().name());
    sheet.replace(QStringLiteral("@DIALOG@"), dialogColor().name());
    sheet.replace(QStringLiteral("@DIVIDER_STRONG@"), dividerStrong().name());
    sheet.replace(QStringLiteral("@DIVIDER@"), divider().name());
    sheet.replace(QStringLiteral("@ROW_LINE@"), hover().name());
    sheet.replace(QStringLiteral("@LINE@"), dividerStrong().name());
    sheet.replace(QStringLiteral("@ROW_SELECT@"), rowSelect().name());
    sheet.replace(QStringLiteral("@SCROLL@"), scrollHandle().name());
    sheet.replace(QStringLiteral("@HOVER_STRONG@"), hoverStrong().name());
    sheet.replace(QStringLiteral("@HOVER@"), hover().name());
    sheet.replace(QStringLiteral("@SOFT@"), softBg().name());
    sheet.replace(QStringLiteral("@ACCENT_SOFT@"), accentSoft().name());
    sheet.replace(QStringLiteral("@ACCENT_LINE@"), accentLine().name());
    sheet.replace(QStringLiteral("@ACCENT_DISABLED@"), accentDisabled().name());
    sheet.replace(QStringLiteral("@ACCENT_HOVER@"), accentHover().name());
    sheet.replace(QStringLiteral("@ACCENT_PRESSED@"), accentPressed().name());
    sheet.replace(QStringLiteral("@ACCENT@"), accent().name());
    return sheet;
}

} // namespace Theme
