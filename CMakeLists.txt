cmake_minimum_required(VERSION 3.21)
project(LedgerDesk VERSION 3.0.0 LANGUAGES CXX)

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
)

add_executable(LedgerDesk WIN32 ${LEDGERDESK_SOURCES} ${LEDGERDESK_HEADERS})

# 源码内部一律用裸文件名互相 include（"Model.h"、"Widgets.h" 等），
# 所以四个目录都要进 include 路径。
target_include_directories(LedgerDesk PRIVATE
    src
    src/core
    src/widgets
    src/pages
)
target_link_libraries(LedgerDesk PRIVATE Qt6::Widgets)

if(WIN32)
    enable_language(RC)
    target_sources(LedgerDesk PRIVATE resources/app.rc)
    set_target_properties(LedgerDesk PROPERTIES
        WIN32_EXECUTABLE TRUE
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
