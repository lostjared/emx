cmake_minimum_required(VERSION 3.20)

project(emx LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(MSVC)
    add_compile_options(/W3 /utf-8)
else()
    add_compile_options(-Wall -pedantic)
endif()

set(EMX_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(EMX_CORE_SOURCES
    ${EMX_SOURCE_DIR}/camera.cpp
    ${EMX_SOURCE_DIR}/game.cpp
    ${EMX_SOURCE_DIR}/game_level.cpp
    ${EMX_SOURCE_DIR}/gfx_data.cpp
    ${EMX_SOURCE_DIR}/gfx_file.cpp
    ${EMX_SOURCE_DIR}/level.cpp
    ${EMX_SOURCE_DIR}/object.cpp
    ${EMX_SOURCE_DIR}/particles.cpp
    ${EMX_SOURCE_DIR}/star_field.cpp
)
set(SOURCES ${EMX_CORE_SOURCES} ${EMX_SOURCE_DIR}/window.cpp)

set(HEADERS
    ${EMX_SOURCE_DIR}/camera.hpp
    ${EMX_SOURCE_DIR}/game.hpp
    ${EMX_SOURCE_DIR}/game_level.hpp
    ${EMX_SOURCE_DIR}/gfx_data.hpp
    ${EMX_SOURCE_DIR}/gfx_file.hpp
    ${EMX_SOURCE_DIR}/level.hpp
    ${EMX_SOURCE_DIR}/object.hpp
    ${EMX_SOURCE_DIR}/particles.hpp
    ${EMX_SOURCE_DIR}/star_field.hpp
    ${EMX_SOURCE_DIR}/version.hpp
    ${EMX_SOURCE_DIR}/window_const.hpp
    ${EMX_SOURCE_DIR}/window.hpp
    ${EMX_SOURCE_DIR}/argz.hpp
)

# The browser build shares the SDL2 simulation and supplies assets at run time.
if(EMSCRIPTEN)
    add_executable(viewer scroller/main.cpp ${SOURCES})
    target_include_directories(viewer PRIVATE ${EMX_SOURCE_DIR})
    target_compile_definitions(viewer PRIVATE FOR_WASM)
    target_compile_options(viewer PRIVATE --use-port=sdl2 --use-port=sdl2_ttf)
    target_link_options(viewer PRIVATE --use-port=sdl2 --use-port=sdl2_ttf
        -sMODULARIZE=1 -sEXPORT_NAME=createEMX -sENVIRONMENT=web
        -sEXPORTED_RUNTIME_METHODS=FS -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1
        -sSINGLE_FILE=1 -sSINGLE_FILE_BINARY_ENCODE=0)
    # Embed the demo and runtime so the page also opens directly from disk.
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(art "${CMAKE_CURRENT_SOURCE_DIR}/scroller/assets/img")
    set(demo "${CMAKE_CURRENT_SOURCE_DIR}/scroller/assets/levels/starfall.lvl"
        "${art}/level.gfx" "${art}/hero.gfx" "${art}/enemy1.gfx" "${art}/shot.bmp"
        "${art}/DejaVuSans-Bold.ttf" "${art}/backgrounds/bg1.bmp" "${art}/bg1.gfx")
    add_custom_command(OUTPUT web/index.html
        COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/web/bundle.py"
                "${CMAKE_BINARY_DIR}/web/index.html" "$<TARGET_FILE:viewer>" ${demo}
        DEPENDS viewer web/bundle.py web/catalog.py web/index.html web/player.js web/style.css web/scene.js
                ${demo} "${art}/FONT-LICENSE.txt"
        VERBATIM)
    add_custom_target(web-player ALL DEPENDS web/index.html)
    return()
endif()

find_package(SDL2 REQUIRED)
find_package(SDL2_ttf REQUIRED)

add_library(emxStatic STATIC ${SOURCES})
if(WIN32)
    set_target_properties(emxStatic PROPERTIES OUTPUT_NAME "emx_static")
else()
    set_target_properties(emxStatic PROPERTIES OUTPUT_NAME "emx")
endif()
target_include_directories(emxStatic PUBLIC ${EMX_SOURCE_DIR})
target_link_libraries(emxStatic PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)

add_library(emxShared SHARED ${SOURCES})
set_target_properties(emxShared PROPERTIES OUTPUT_NAME "emx" WINDOWS_EXPORT_ALL_SYMBOLS ON)
target_include_directories(emxShared PUBLIC ${EMX_SOURCE_DIR})
target_link_libraries(emxShared PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)

install(FILES ${HEADERS} DESTINATION include/emx)
install(TARGETS emxStatic emxShared
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/emxConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/emxConfig.cmake"
    INSTALL_DESTINATION lib/cmake/emx
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/emxConfig.cmake"
    DESTINATION lib/cmake/emx
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
    @ONLY
)

add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
)

set(SCROLLER_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/scroller/main.cpp)

add_executable(gfx-cmp ${CMAKE_CURRENT_SOURCE_DIR}/gfx/gfx_main.cpp)
target_link_libraries(gfx-cmp PRIVATE SDL2::SDL2 emxShared)
install(TARGETS gfx-cmp RUNTIME DESTINATION bin)

add_executable(lvl-convert ${CMAKE_CURRENT_SOURCE_DIR}/convert/main.cpp)
target_link_libraries(lvl-convert PRIVATE SDL2::SDL2 emxShared)
install(TARGETS lvl-convert RUNTIME DESTINATION bin)

add_executable(scroller ${SCROLLER_SOURCE})
target_include_directories(scroller PRIVATE ${EMX_SOURCE_DIR})
target_link_libraries(scroller PRIVATE SDL2::SDL2 emxShared)

set(SCROLLER_ASSET_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/scroller/assets)
set(SCROLLER_ASSET_DEST "$<TARGET_FILE_DIR:scroller>/assets")
add_custom_target(scroller_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${SCROLLER_ASSET_SOURCE}
            ${SCROLLER_ASSET_DEST}
    COMMENT "Copying scroller assets to the build directory"
)
add_dependencies(scroller scroller_assets)

# The two viewers share gameplay, but each links only one SDL major version.
option(EMX_BUILD_SDL3 "Build the SDL3/OpenGL viewer when its dependencies are installed" ON)
if(EMX_BUILD_SDL3)
    find_package(SDL3 CONFIG QUIET)
    find_package(SDL3_ttf CONFIG QUIET)
    find_package(OpenGL QUIET)
    if(TARGET SDL3::SDL3 AND TARGET SDL3_ttf::SDL3_ttf AND TARGET OpenGL::GL)
        add_executable(scroller-gl ${SCROLLER_SOURCE} ${EMX_CORE_SOURCES}
            src/window_gl.cpp src/gl_batch.cpp src/gl_batch.hpp)
        target_include_directories(scroller-gl PRIVATE ${EMX_SOURCE_DIR})
        target_compile_definitions(scroller-gl PRIVATE EMX_SDL3_GL)
        target_link_libraries(scroller-gl PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf OpenGL::GL)
        add_dependencies(scroller-gl scroller_assets)
    else()
        message(STATUS "SDL3, SDL3_ttf or OpenGL unavailable. Building the SDL2 viewer only.")
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    option(EMX_TEST_OPENGL "Run native viewer tests (requires an OpenGL display)" OFF)
    foreach(map level1 level2 brick training starfall clockwork)
        if(TARGET scroller-gl AND EMX_TEST_OPENGL)
            add_test(NAME viewer-gl-${map} COMMAND scroller-gl -t -r 640x360
                -l "$<TARGET_FILE_DIR:scroller-gl>/assets/levels/${map}.lvl")
            set_tests_properties(viewer-gl-${map} PROPERTIES TIMEOUT 15 LABELS opengl)
        endif()
        add_test(NAME viewer-${map} COMMAND scroller -t -l "$<TARGET_FILE_DIR:scroller>/assets/levels/${map}.lvl")
        set_tests_properties(viewer-${map} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 15)
    endforeach()
endif()

add_subdirectory(editor)

if(TARGET editor)
    set_target_properties(editor PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}
        ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_ARCHIVE_OUTPUT_DIRECTORY}
    )
endif()
