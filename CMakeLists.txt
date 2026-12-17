cmake_minimum_required(VERSION 3.21)
project(LedgerDesk VERSION 4.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

# src\ 按依赖层次分四层：
#   src\          入口
#   src\core\     无 UI 依赖的底层（主题、图标、数据模型、预算、目标、报告、导出）
#   src\widgets\  通用控件与对话框
#   src\pages\    页面与主窗口
set(LEDGERDESK_HEADERS
    src/core/Theme.h
    src/core/Icons.h
    src/core/Budget.h
    src/core/Goal.h
    src/core/Report.h
    src/core/Model.h
    src/core/Export.h
    src/widgets/Widgets.h
    src/widgets/Dialogs.h
    src/pages/DashboardPage.h
    src/pages/BudgetPage.h
    src/pages/GoalsPage.h
    src/pages/ReportPage.h
    src/pages/Pages.h
    src/pages/MainWindow.h
    src/mobile/MobileKit.h
    src/mobile/MobilePages.h
    src/mobile/MobileShell.h
)

# 业务核心（主程序与单元测试共用同一份源码，测试测的就是真实实现）。
set(LEDGERDESK_CORE_SOURCES
    src/core/Theme.cpp
    src/core/Icons.cpp
    src/core/Budget.cpp
    src/core/Goal.cpp
    src/core/Report.cpp
    src/core/Model.cpp
    src/core/Export.cpp
)

set(LEDGERDESK_SOURCES
    src/main.cpp
    ${LEDGERDESK_CORE_SOURCES}
    src/widgets/Widgets.cpp
    src/widgets/Dialogs.cpp
    src/pages/DashboardPage.cpp
    src/pages/BudgetPage.cpp
    src/pages/GoalsPage.cpp
    src/pages/ReportPage.cpp
    src/pages/Pages.cpp
    src/pages/MainWindow.cpp
    src/mobile/MobileKit.cpp
    src/mobile/MobilePages.cpp
    src/mobile/MobileShell.cpp
)

# 桌面端用普通可执行文件（Windows 下是 WIN32 子系统，不弹控制台）；
# Android 端用 qt_add_executable，由 Qt 生成 APK 打包目标（apk / apk_install）。
if(ANDROID)
    qt_add_executable(LedgerDesk ${LEDGERDESK_SOURCES} ${LEDGERDESK_HEADERS})
else()
    add_executable(LedgerDesk WIN32 ${LEDGERDESK_SOURCES} ${LEDGERDESK_HEADERS})
endif()

# 源码内部一律用裸文件名互相 include（"Model.h"、"Widgets.h" 等），
# 所以四个目录都要进 include 路径。
target_include_directories(LedgerDesk PRIVATE
    src
    src/core
    src/widgets
    src/pages
    src/mobile
)
target_link_libraries(LedgerDesk PRIVATE Qt6::Widgets)

if(WIN32)
    enable_language(RC)
    target_sources(LedgerDesk PRIVATE resources/app.rc)
    set_target_properties(LedgerDesk PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()

if(ANDROID)
    # 安卓打包参数：包名 / 应用名 / 版本号 / SDK 级别 / 自定义清单目录。
    # 清单里把屏幕方向锁成横屏（sensorLandscape），因为 14 页的桌面式布局
    # 在竖屏 400dp 宽度下放不下。
    set_target_properties(LedgerDesk PROPERTIES
        QT_ANDROID_PACKAGE_NAME "com.ledgerdesk.ledger"
        QT_ANDROID_APP_NAME "LedgerDesk"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE 400
        QT_ANDROID_MIN_SDK_VERSION 28
        QT_ANDROID_TARGET_SDK_VERSION 35
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    )
endif()

# ---- 单元测试（无第三方框架，直链 core 源码；ctest 或手动运行均可）----
option(LEDGERDESK_BUILD_TESTS "Build LedgerDesk unit tests" ON)
if(LEDGERDESK_BUILD_TESTS)
    enable_testing()
    add_executable(ledger_tests tests/test_main.cpp ${LEDGERDESK_CORE_SOURCES})
    target_include_directories(ledger_tests PRIVATE src src/core)
    target_link_libraries(ledger_tests PRIVATE Qt6::Widgets)
    set_target_properties(ledger_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    add_test(NAME ledger_tests COMMAND ledger_tests)
endif()
