cmake_minimum_required(VERSION 3.16)

project(editor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 QUIET COMPONENTS Widgets)
if(Qt6_FOUND)
    set(QT_PACKAGE Qt6)
else()
    find_package(Qt5 REQUIRED COMPONENTS Widgets)
    set(QT_PACKAGE Qt5)
endif()

set(EDITOR_SOURCES
    map_canvas.cpp
    map_canvas.hpp
    main_window.cpp
    new_window.cpp
    tool_window.cpp
    run_window.cpp
    debug_window.cpp
    gfx_window.cpp
    open_window.cpp
    about_window.cpp
    pref_window.cpp
    export_window.cpp
    resources.qrc
    main_window.hpp
    new_window.hpp
    tool_window.hpp
    run_window.hpp
    debug_window.hpp
    gfx_window.hpp
    open_window.hpp
    about_window.hpp
    pref_window.hpp
    export_window.hpp
    version_info.hpp
)

add_executable(editor main.cpp ${EDITOR_SOURCES})
set(_editor_output_dir ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
if(NOT _editor_output_dir)
    set(_editor_output_dir ${CMAKE_CURRENT_BINARY_DIR})
endif()

set_target_properties(editor PROPERTIES
    WIN32_EXECUTABLE TRUE
    OUTPUT_NAME emx-editor
    RUNTIME_OUTPUT_DIRECTORY ${_editor_output_dir}
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_ARCHIVE_OUTPUT_DIRECTORY}
)

target_include_directories(editor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../src
)

if(WIN32 AND TARGET Qt6::QWindowsIntegrationPlugin)
    add_custom_command(TARGET editor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:editor>/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>" "$<TARGET_FILE_DIR:editor>/platforms")
endif()

if(TARGET emxShared)
    add_dependencies(editor scroller)
    if(TARGET scroller-gl)
        add_dependencies(editor scroller-gl)
    endif()
    target_link_libraries(editor PRIVATE ${QT_PACKAGE}::Widgets emxShared)
else()
    find_library(EMX_LIBRARY
        NAMES emx
        PATHS
            ${CMAKE_CURRENT_LIST_DIR}/../build
            /usr/local/lib
        REQUIRED
    )
    target_link_libraries(editor PRIVATE ${QT_PACKAGE}::Widgets ${EMX_LIBRARY})
endif()

if(BUILD_TESTING AND TARGET emxShared)
    find_package(${QT_PACKAGE} QUIET COMPONENTS Test)
    if(TARGET ${QT_PACKAGE}::Test)
        add_executable(editor-tests tests.cpp ${EDITOR_SOURCES})
        target_link_libraries(editor-tests PRIVATE ${QT_PACKAGE}::Widgets ${QT_PACKAGE}::Test emxShared)
        add_dependencies(editor-tests editor)
        if(WIN32 AND TARGET Qt6::QOffscreenIntegrationPlugin)
            add_custom_command(TARGET editor-tests POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>"
                    "$<TARGET_FILE_DIR:editor-tests>/platforms")
        endif()
        if(TARGET scroller-gl AND EMX_TEST_OPENGL)
            add_test(NAME editor-backends COMMAND editor-tests graphicsPlaytest)
            set_tests_properties(editor-backends PROPERTIES LABELS opengl TIMEOUT 30
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=$<TARGET_FILE_DIR:editor>/assets/img;EMX_TEST_GL=1")
        endif()
        add_test(NAME editor-startup COMMAND editor --smoke-test)
        add_test(NAME editor-workflow COMMAND editor-tests)
        set_tests_properties(editor-workflow editor-startup PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=$<TARGET_FILE_DIR:editor>/assets/img;SDL_VIDEODRIVER=dummy" TIMEOUT 30)
    endif()
endif()
