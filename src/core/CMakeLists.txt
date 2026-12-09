find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui)

add_library(zeditcore STATIC
    Keyframe.cpp
    Easing.cpp
    Serialization.cpp
    Effect.cpp
    EffectBuiltins.cpp
    Model.cpp
    Expressions.cpp
    Document.cpp
)

target_include_directories(zeditcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(zeditcore PUBLIC Qt6::Core Qt6::Gui)
