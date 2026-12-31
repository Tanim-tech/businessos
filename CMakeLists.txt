cmake_minimum_required(VERSION 3.16)
project(BusinessOS VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(BUILD_GUI "Build the Qt desktop application" ON)

# SQLite is included as source code, so nothing extra has to be installed.
find_package(Threads REQUIRED)
add_library(sqlite3 STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sqlite)
target_link_libraries(sqlite3 PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

# Business logic: standard C++ only, no user interface code.
add_library(core STATIC
    src/utils/Money.cpp src/utils/Date.cpp src/utils/Csv.cpp
    src/database/Database.cpp
    src/services/InventoryService.cpp src/services/SalesService.cpp
    src/services/PeopleService.cpp src/services/FinanceService.cpp
    src/logic/Analytics.cpp src/logic/Rules.cpp
    src/reports/Reports.cpp src/reports/SampleData.cpp)
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC sqlite3)
if(MSVC)
    target_compile_options(core PRIVATE /W4 /utf-8)
else()
    target_compile_options(core PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_executable(core_tests tests/core_tests.cpp)
target_link_libraries(core_tests PRIVATE core)
add_test(NAME core COMMAND core_tests)

if(BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    add_library(gui STATIC src/ui/Widgets.cpp src/ui/BarChart.cpp src/ui/InsightPages.cpp
                           src/ui/TradePages.cpp src/ui/PeoplePages.cpp src/ui/MainWindow.cpp)
    target_link_libraries(gui PUBLIC core Qt6::Widgets)
    if(MSVC)
        target_compile_options(gui PUBLIC /utf-8)
    endif()

    add_executable(BusinessOS WIN32 src/main.cpp)
    target_link_libraries(BusinessOS PRIVATE gui)

    add_executable(gui_tests tests/gui_tests.cpp)
    target_link_libraries(gui_tests PRIVATE gui)
    add_test(NAME gui COMMAND gui_tests)
    set_tests_properties(gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
