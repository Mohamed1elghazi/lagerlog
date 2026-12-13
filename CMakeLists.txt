cmake_minimum_required(VERSION 3.16)

project(Produktionslager VERSION 1.1.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Sql Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Sql Network)

set(PROJECT_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/mainwindow.ui
    src/anmeldeseite.cpp
    src/anmeldeseite.h
    src/anmeldeseite.ui
    src/databasemanager.cpp
    src/databasemanager.h
    src/purchasingviewcontroller.cpp
    src/purchasingviewcontroller.h
    src/sessioncontroller.cpp
    src/sessioncontroller.h
    src/warehouseviewcontroller.cpp
    src/warehouseviewcontroller.h
    src/securityhelper.h
    src/localdbrunner.h
    src/redesign.h
    src/theme.h
    src/uihelpers.h
    src/tablemodels.h
    src/pics/pics.qrc
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(Produktionslager
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
else()
    add_executable(Produktionslager
        ${PROJECT_SOURCES}
    )
endif()

target_link_libraries(Produktionslager PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Sql
    Qt${QT_VERSION_MAJOR}::Network
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(Produktionslager)
endif()

# The app looks for these files next to the executable
# (setup SQL for the first-run seed, config template for convenience).
add_custom_command(TARGET Produktionslager POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/database/setup_produktionslager.sql
            $<TARGET_FILE_DIR:Produktionslager>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/config.example.ini
            $<TARGET_FILE_DIR:Produktionslager>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/streamlit_app.py
            $<TARGET_FILE_DIR:Produktionslager>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/requirements-streamlit.txt
            $<TARGET_FILE_DIR:Produktionslager>
    COMMAND ${CMAKE_COMMAND} -E make_directory
            $<TARGET_FILE_DIR:Produktionslager>/database/migrations
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/database/migrations/001_article_fields_and_procedures.sql
            $<TARGET_FILE_DIR:Produktionslager>/database/migrations/001_article_fields_and_procedures.sql
)
