cmake_minimum_required(VERSION 3.16)
project(StudyNotesNoteTester LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#find the required Qt components
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Sql Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Sql Widgets)

#build the note management test executable
add_executable(NoteTestFiles
    ../../mynotespage.cpp
    ../../mynotespage.h
    ../../mynotespage.ui
    ../../noteservice.cpp
    ../../noteservice.h
    ../../adminservice.cpp
    ../../adminservice.h
    note_test.cpp
)

#include headers from the main project directory
target_include_directories(NoteTestFiles PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../..
)

#link the required Qt components
target_link_libraries(NoteTestFiles PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Sql
    Qt${QT_VERSION_MAJOR}::Widgets
)

#register the automated note management tests with CTest
enable_testing()
add_test(NAME NoteManagementTests COMMAND NoteTestFiles)
