find_package(Qt6 REQUIRED COMPONENTS Test)

function(zedit_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
    target_link_libraries(${name} PRIVATE
        zeditcore zeditmedia zeditrender
        Qt6::Core Qt6::Gui Qt6::Test
        PkgConfig::AV)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

zedit_add_test(tst_timeline)
zedit_add_test(tst_keyframes)
zedit_add_test(tst_serialization)
zedit_add_test(tst_export)

target_compile_definitions(tst_serialization PRIVATE
    ZEDIT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

if(ZEDIT_ENABLE_FUZZ AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_executable(fuzz_project_parser fuzz_project_parser.cpp)
    target_include_directories(fuzz_project_parser PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
    target_link_libraries(fuzz_project_parser PRIVATE zeditcore Qt6::Core)
    target_compile_options(fuzz_project_parser PRIVATE -fsanitize=fuzzer)
    target_link_options(fuzz_project_parser PRIVATE -fsanitize=fuzzer)
endif()
