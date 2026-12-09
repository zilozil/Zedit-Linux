qt_add_executable(zedit
    AppController.cpp
    FrameProvider.cpp
    main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../resources/qml.qrc
)

target_include_directories(zedit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(zedit PRIVATE
    zeditcore
    zeditmedia
    zeditrender
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
)
