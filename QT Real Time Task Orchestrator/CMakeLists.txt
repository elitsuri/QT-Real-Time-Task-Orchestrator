cmake_minimum_required(VERSION 3.16)

project(RealTimeTaskOrchestrator VERSION 1.0.0 LANGUAGES CXX)

# הגדרת סטנדרט C++
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# הגדרות Qt
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# חיפוש Qt - חשוב! כולל Network
find_package(Qt6 COMPONENTS Core Widgets Network QUIET)
if (NOT Qt6_FOUND)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Core Widgets Network)
    set(QT_VERSION_MAJOR 5)
else()
    set(QT_VERSION_MAJOR 6)
endif()

message(STATUS "Using Qt${QT_VERSION_MAJOR}")

# הוספת תיקיות include
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    ${CMAKE_CURRENT_SOURCE_DIR}/include/gui
)

# תמיכה ב-threads
find_package(Threads REQUIRED)

# קבצי Core
set(CORE_SOURCES
    src/core/OrchestratorManager.cpp
)

set(CORE_HEADERS
    include/core/ThreadSafeQueue.h
    include/core/Task.h
    include/core/SchedulingStrategy.h
    include/core/ThreadPool.h
    include/core/Scheduler.h
    include/core/Logger.h
    include/core/TaskFactory.h
    include/core/ProcessInfo.h
    include/core/Command.h
    include/core/OrchestratorManager.h
)

# קבצי GUI
set(GUI_SOURCES
    src/gui/MainWindow.cpp
)

set(GUI_HEADERS
    include/gui/MainWindow.h
    include/gui/ProcessTableModel.h
    include/gui/ChartWidget.h
)

# האפליקציה הראשית
add_executable(TaskOrchestrator
    src/Main.cpp
    ${CORE_SOURCES}
    ${CORE_HEADERS}
    ${GUI_SOURCES}
    ${GUI_HEADERS}
)

target_link_libraries(TaskOrchestrator
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    Threads::Threads
)

# Worker Process
set(WORKER_SOURCES
    src/worker/WorkerMain.cpp
)

add_executable(WorkerProcess
    ${WORKER_SOURCES}
    ${CORE_HEADERS}
)

target_link_libraries(WorkerProcess
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network
    Threads::Threads
)

# העתקת WorkerProcess לתיקיית הבנייה של TaskOrchestrator
add_custom_command(TARGET WorkerProcess POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        $<TARGET_FILE:WorkerProcess>
        $<TARGET_FILE_DIR:TaskOrchestrator>/$<TARGET_FILE_NAME:WorkerProcess>
    COMMENT "Copying WorkerProcess to TaskOrchestrator directory"
)

# הגדרות קומפילציה
if(MSVC)
    target_compile_options(TaskOrchestrator PRIVATE /W4)
    target_compile_options(WorkerProcess PRIVATE /W4)
else()
    target_compile_options(TaskOrchestrator PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(WorkerProcess PRIVATE -Wall -Wextra -Wpedantic)
endif()

# בדיקות יחידה (אופציונלי)
option(BUILD_TESTS "Build unit tests" OFF)

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# הודעות סטטוס
message(STATUS "================================")
message(STATUS "Real Time Task Orchestrator")
message(STATUS "================================")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: C++${CMAKE_CXX_STANDARD}")
message(STATUS "Qt Version: ${QT_VERSION_MAJOR}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "================================")