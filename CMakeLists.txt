cmake_minimum_required(VERSION 3.24)
project(Zedit VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

option(ZEDIT_BUILD_TESTS "Build unit tests" ON)
option(ZEDIT_BUILD_APP "Build the GUI application" ON)
option(ZEDIT_ENABLE_FUZZ "Build libFuzzer fuzz targets when a fuzzing compiler is present" OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick QuickControls2)
find_package(PkgConfig REQUIRED)
pkg_check_modules(AV REQUIRED IMPORTED_TARGET
    libavcodec libavformat libavutil libswscale libswresample libavfilter)
pkg_check_modules(FREETYPE IMPORTED_TARGET freetype2)

add_compile_definitions(
    ZEDIT_VERSION="${PROJECT_VERSION}"
    ZEDIT_SCHEMA_VERSION=1
)

add_subdirectory(src/core)
add_subdirectory(src/media)
add_subdirectory(src/render)
if(ZEDIT_BUILD_APP)
    add_subdirectory(src/app)
endif()
if(ZEDIT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(ZEDIT_BUILD_APP)
    install(TARGETS zedit RUNTIME DESTINATION bin)
    install(DIRECTORY resources/qml DESTINATION share/zedit)
    install(FILES packaging/linux/com.zedit.Zedit.desktop DESTINATION share/applications)
    install(FILES packaging/linux/com.zedit.Zedit.svg DESTINATION share/icons/hicolor/scalable/apps)
endif()
