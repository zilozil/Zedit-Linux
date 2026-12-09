add_library(zeditrender STATIC
    FrameCache.cpp
    MediaPool.cpp
    EffectsRaster.cpp
    Raster.cpp
    Compositor.cpp
)

target_include_directories(zeditrender PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(zeditrender PUBLIC zeditmedia Qt6::Core Qt6::Gui)
