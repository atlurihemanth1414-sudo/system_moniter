cmake_minimum_required(VERSION 3.16)
project(SystemMonitor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Charts Sql Core)

set(LIB_SOURCES
    src/MainWindow.cpp
    src/monitors/CpuMonitor.cpp
    src/monitors/MemoryMonitor.cpp
    src/monitors/DiskMonitor.cpp
    src/monitors/NetworkMonitor.cpp
    src/monitors/BatteryMonitor.cpp
    src/monitors/BatteryTracker.cpp
    src/monitors/EnergyMonitor.cpp
    src/monitors/ScreenTimeTracker.cpp
    src/widgets/MetricsTab.cpp
    src/widgets/ProcessesTab.cpp
    src/widgets/LogsTab.cpp
    src/widgets/BatteryStatsTab.cpp
    src/widgets/ScreenTimeTab.cpp
)

set(HEADERS
    src/MainWindow.h
    src/monitors/CpuMonitor.h
    src/monitors/MemoryMonitor.h
    src/monitors/DiskMonitor.h
    src/monitors/NetworkMonitor.h
    src/monitors/BatteryMonitor.h
    src/monitors/BatteryTracker.h
    src/monitors/EnergyMonitor.h
    src/monitors/ScreenTimeTracker.h
    src/widgets/MetricsTab.h
    src/widgets/ProcessesTab.h
    src/widgets/LogsTab.h
    src/widgets/BatteryStatsTab.h
    src/widgets/ScreenTimeTab.h
)

# Core Object Library
add_library(SystemMonitorLib OBJECT ${LIB_SOURCES} ${HEADERS})
target_include_directories(SystemMonitorLib PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(SystemMonitorLib PUBLIC
    Qt6::Widgets
    Qt6::Charts
    Qt6::Sql
    Qt6::Core
    X11
    Xss
)

# Tracker Core Library
add_library(TrackerCore OBJECT src/daemon/sysmon-tracker-core.cpp src/daemon/sysmon-tracker-core.h)
target_include_directories(TrackerCore PUBLIC ${CMAKE_SOURCE_DIR}/src/daemon)
target_link_libraries(TrackerCore PUBLIC sqlite3 X11 Xss)

# Main Executables
add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE SystemMonitorLib)

add_executable(sysmon-tracker src/daemon/sysmon-tracker.cpp)
target_link_libraries(sysmon-tracker PRIVATE TrackerCore)

# Setup Testing with Google Test
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

# Helper for adding granular tests
function(add_granular_test test_name source_file)
    add_executable(${test_name} tests/granular/main.cpp ${source_file})
    target_include_directories(${test_name} PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(${test_name} PRIVATE
        SystemMonitorLib
        TrackerCore
        gtest
        gmock
    )
    add_test(NAME ${test_name} COMMAND ${test_name})
endfunction()

add_granular_test(test_cpu tests/granular/CpuMonitorTest.cpp)
add_granular_test(test_memory_deep tests/granular/MemoryMonitorTest_Deep.cpp)
add_granular_test(test_disk_deep tests/granular/DiskMonitorTest_Deep.cpp)
add_granular_test(test_network_deep tests/granular/NetworkMonitorTest_Deep.cpp)
add_granular_test(test_battery_deep tests/granular/BatteryMonitorTest_Deep.cpp)
add_granular_test(test_energy_deep tests/granular/EnergyMonitorTest_Deep.cpp)
add_granular_test(test_tracker_core tests/granular/SysmonTrackerCoreTest.cpp)
add_granular_test(test_tracker_deep tests/granular/BatteryTrackerTest_Deep.cpp)
add_granular_test(test_screentime_deep tests/granular/ScreenTimeTrackerDeepTest.cpp)
add_granular_test(test_widgets tests/granular/WidgetSuiteTest.cpp)