find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui)
find_package(PkgConfig REQUIRED)
pkg_check_modules(AV REQUIRED IMPORTED_TARGET
    libavcodec libavformat libavutil libswscale libswresample libavfilter)

find_path(ZEDIT_FFMPEG_INCLUDE_DIR libavcodec/avcodec.h
    PATHS /usr/include/x86_64-linux-gnu /usr/local/include/x86_64-linux-gnu
    NO_DEFAULT_PATH)
if(NOT ZEDIT_FFMPEG_INCLUDE_DIR)
    find_path(ZEDIT_FFMPEG_INCLUDE_DIR libavcodec/avcodec.h)
endif()

add_library(zeditmedia STATIC
    Decoder.cpp
    Encoder.cpp
    AudioMixer.cpp
    RenderQueue.cpp
)

target_include_directories(zeditmedia PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
if(ZEDIT_FFMPEG_INCLUDE_DIR)
    target_include_directories(zeditmedia PUBLIC ${ZEDIT_FFMPEG_INCLUDE_DIR})
endif()
target_link_libraries(zeditmedia PUBLIC zeditcore Qt6::Core Qt6::Gui PkgConfig::AV)
