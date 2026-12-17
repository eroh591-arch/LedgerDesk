#include "Dialogs.h"
#include "MainWindow.h"
#include "MobileKit.h"
#include "MobileShell.h"

#include "Model.h"
#include "Theme.h"
#include "Widgets.h"

#include <QApplication>
#include <QColor>
#include <QDialog>
#include <QFile>
#include <QFont>
#include <QLabel>
#include <QLocale>
#include <QScrollBar>
#include <QTextStream>
#include <QTimer>
#include <memory>

namespace {

void dumpGeometry(QWidget *root, const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    QTextStream out(&f);
    out << "window: " << root->width() << "x" << root->height()
        << " dpr=" << root->devicePixelRatioF() << "\n";
    const auto cards = root->findChildren<Card *>();
    for (Card *c : cards) {
        if (!c->isVisible())
            continue;
        out << "card " << c->width() << "x" << c->height()
            << " min=" << c->minimumSizeHint().width() << "x"
            << c->minimumSizeHint().height()
            << " hint=" << c->sizeHint().width() << "x" << c->sizeHint().height()
            << " at " << c->mapTo(root, QPoint(0, 0)).x() << ","
            << c->mapTo(root, QPoint(0, 0)).y() << "\n";
    }
    const auto bars = root->findChildren<QScrollBar *>();
    for (QScrollBar *b : bars)
        out << "scrollbar " << (b->orientation() == Qt::Horizontal ? "h" : "v")
            << " visible=" << b->isVisible() << " max=" << b->maximum() << "\n";
    const auto labels = root->findChildren<QLabel *>();
    for (QLabel *l : labels) {
        if (!l->isVisible())
            continue;
        out << "label \"" << l->text().left(24) << "\" px=" << l->font().pixelSize()
            << " h=" << l->height() << " hint=" << l->sizeHint().height()
            << " minHint=" << l->minimumSizeHint().height()
            << " fm=" << l->fontMetrics().height()
            << " at " << l->mapTo(root, QPoint(0, 0)).y() << "\n";
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);

    QApplication::setOrganizationName(QStringLiteral("LedgerDesk"));
    QApplication::setOrganizationDomain(QStringLiteral("ledgerdesk.local"));
    QApplication::setApplicationName(QStringLiteral("LedgerDesk"));
    QApplication::setApplicationDisplayName(QStringLiteral("LedgerDesk"));
    QApplication::setApplicationVersion(QStringLiteral("4.0.0"));

    // 截图 / 自检用的隐藏参数：--shot <png> [--page N] [--size WxH]
    QString shotPath;
    QString dialogName;
    QString bgHex;
    QString bgLiveHex;
    bool clearFirst = false;
    int startPage = 0;
    int periodPage = -1;
    int subPage = -1;
    QSize sizeOverride;
    for (int i = 1; i < argc; ++i) {
        const QString a = QString::fromLocal8Bit(argv[i]);
        if (a == QLatin1String("--shot") && i + 1 < argc)
            shotPath = QString::fromLocal8Bit(argv[++i]);
        else if (a == QLatin1String("--bg") && i + 1 < argc)
            bgHex = QString::fromLocal8Bit(argv[++i]);
        else if (a == QLatin1String("--bg-live") && i + 1 < argc)
            bgLiveHex = QString::fromLocal8Bit(argv[++i]);
        else if (a == QLatin1String("--clear"))
            clearFirst = true;
        else if (a == QLatin1String("--dialog") && i + 1 < argc)
            dialogName = QString::fromLocal8Bit(argv[++i]);
        else if (a == QLatin1String("--page") && i + 1 < argc)
            startPage = QString::fromLocal8Bit(argv[++i]).toInt();
        else if (a == QLatin1String("--period") && i + 1 < argc)
            periodPage = QString::fromLocal8Bit(argv[++i]).toInt();
        else if (a == QLatin1String("--subpage") && i + 1 < argc)
            subPage = QString::fromLocal8Bit(argv[++i]).toInt();
        else if (a == QLatin1String("--size") && i + 1 < argc) {
            const QStringList wh = QString::fromLocal8Bit(argv[++i]).split(QLatin1Char('x'));
            if (wh.size() == 2)
                sizeOverride = QSize(wh[0].toInt(), wh[1].toInt());
        }
    }

    QLocale::setDefault(QLocale(QLocale::Chinese, QLocale::China));
    app.setFont(Theme::uiFont(13));

    Store *store = Store::instance();
    if (!store->load()) {
        store->seedDemo();
        store->save();
    }
    store->setDisplayCurrency(store->displayCurrency());
    // 自检参数：--bg #RRGGBB 切换背景色调、--clear 清空交易，便于截图验证。
    if (!bgHex.isEmpty() && QColor::isValidColorName(bgHex))
        store->setBackgroundColor(QColor(bgHex));
    if (clearFirst)
        store->clearTransactions();
    // 样式表要在数据加载之后应用：背景色调是存在数据文件里的。
    // 手机端多叠一份「触摸尺寸」样式：下拉项 / 菜单项 / 日历格子放大到手指能点中。
    app.setStyleSheet(Theme::isPhone() ? Mobile::phoneStyleSheet() : Theme::styleSheet());

    // 手机端（Android，或桌面端设置 LEDGERDESK_PHONE=1 自检）走 Mobile::Shell：
    // 底部导航 + 单列卡片；桌面端走原来的 MainWindow：侧栏 + 多列卡片 + 表格。
    // 两者共用同一份业务层，界面层是两套独立实现。
    std::unique_ptr<QMainWindow> windowHolder;
    if (Theme::isPhone())
        windowHolder = std::make_unique<Mobile::Shell>();
    else
        windowHolder = std::make_unique<MainWindow>();
    QMainWindow &window = *windowHolder;
    if (!shotPath.isEmpty() && sizeOverride.isValid()) {
        // 自检：允许用手机尺寸（如 914x411）截图验证窄屏布局。
        window.setMinimumSize(0, 0);
        window.resize(sizeOverride);
    }
    window.show();
    if (auto *desktop = qobject_cast<MainWindow *>(&window))
        desktop->showPage(startPage);
    else if (auto *mobile = qobject_cast<Mobile::Shell *>(&window))
        mobile->showTab(startPage);
    // 自检参数：--period 0|1|2|3 模拟点击概览周期卡的「⋮」（今天/本周/本月/今年）。
    if (periodPage >= 0)
        if (auto *desktop = qobject_cast<MainWindow *>(&window))
            desktop->showPeriod(periodPage);
    if (subPage >= 0)
        if (auto *mobile = qobject_cast<Mobile::Shell *>(&window))
            mobile->openSubPageForShot(subPage);

    // 自检参数：--bg-live #RRGGBB 在窗口已经显示之后再切换背景色调，
    // 用来验证「运行中改色调」这条链路（Store::changed → 各页 applyTint）。
    if (!bgLiveHex.isEmpty() && QColor::isValidColorName(bgLiveHex)) {
        QTimer::singleShot(350, &app, [bgLiveHex] {
            Store::instance()->setBackgroundColor(QColor(bgLiveHex));
            if (qApp)
                qApp->setStyleSheet(Theme::styleSheet());
        });
    }

    if (!shotPath.isEmpty() && !dialogName.isEmpty()) {
        // --dialog tx|account|category|tag|template|scheduled|budget|rate：弹出对应对话框截图后退出
        QTimer::singleShot(700, &app, [shotPath] {
            for (QWidget *w : QApplication::topLevelWidgets()) {
                if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible()) {
                    d->grab().save(shotPath);
                    d->reject();
                    return;
                }
            }
        });
        // 手机端没有「账户」这类二级页的独立入口，记一笔是主入口。
        if (auto *mobile = qobject_cast<Mobile::Shell *>(&window)) {
            if (dialogName == QLatin1String("keypad")) {
                // 数字键盘是「记一笔」里再点「输入」才弹的，单独截一张。
                QTimer::singleShot(300, &app, [&window] {
                    Mobile::askAmount(&window, QStringLiteral("输入金额"),
                                      QStringLiteral("最多两位小数"), 0.0);
                });
                QTimer::singleShot(1100, &app, [shotPath] {
                    for (QWidget *w : QApplication::topLevelWidgets()) {
                        if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible()) {
                            d->grab().save(shotPath);
                            d->reject();
                            return;
                        }
                    }
                    QCoreApplication::quit();
                });
                return app.exec();
            }
            mobile->openQuickAdd();
            QTimer::singleShot(900, &app, [shotPath] {
                for (QWidget *w : QApplication::topLevelWidgets()) {
                    if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible()) {
                        d->grab().save(shotPath);
                        d->reject();
                        QCoreApplication::quit();
                        return;
                    }
                }
                QCoreApplication::quit();
            });
            return app.exec();
        }
        if (dialogName == QLatin1String("account"))
            Dialogs::account(&window);
        else if (dialogName == QLatin1String("category"))
            Dialogs::category(&window);
        else if (dialogName == QLatin1String("tag"))
            Dialogs::tag(&window);
        else if (dialogName == QLatin1String("template"))
            Dialogs::templateEdit(&window);
        else if (dialogName == QLatin1String("scheduled"))
            Dialogs::scheduled(&window);
        else if (dialogName == QLatin1String("budget"))
            Dialogs::budget(&window);
        else if (dialogName == QLatin1String("goal"))
            Dialogs::goal(&window);
        else if (dialogName == QLatin1String("rate"))
            Dialogs::rate(&window, QStringLiteral("CNY"));
        else
            Dialogs::transaction(&window);
        QCoreApplication::quit();
        return 0;
    }

    if (!shotPath.isEmpty()) {
        QTimer::singleShot(900, &app, [&window, shotPath] {
            dumpGeometry(&window, shotPath + QStringLiteral(".txt"));
            window.grab().save(shotPath);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
