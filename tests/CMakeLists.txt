# QtTest 用例集合。全部通过 CTest 运行；测试 exe 的 PATH 注入 Qt bin 目录。

set(QUILLPAD_CORE_TESTS
    tst_encodingdetector
    tst_roundtrip
    tst_eol
    tst_documentcodec
    tst_binary
    tst_largefile
    tst_search
    tst_paths
)

function(quillpad_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE quillpad_core Qt5::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "PATH=${QUILLPAD_QT_BIN_DIR}\\;$ENV{PATH}"
        TIMEOUT 300
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    )
endfunction()

foreach(test_name IN LISTS QUILLPAD_CORE_TESTS)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${test_name}.cpp)
        quillpad_add_test(${test_name})
    endif()
endforeach()

# UI / 插件相关测试（依赖 src/editor 与 PluginManager）
if(TARGET quillpad_ui)
    foreach(test_name tst_undo tst_plugin tst_mainwindow tst_preview)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${test_name}.cpp)
            add_executable(${test_name} ${test_name}.cpp)
            target_link_libraries(${test_name} PRIVATE quillpad_ui quillpad_core Qt5::Test)
            target_compile_definitions(${test_name} PRIVATE
                QUILLPAD_SAMPLE_PLUGIN_PATH="$<TARGET_FILE:sample_tools>")
            add_dependencies(${test_name} sample_tools)
            add_test(NAME ${test_name} COMMAND ${test_name})
            # tst_mainwindow 需要真实字体（按键事件会触发文本布局），使用 Windows 平台；
            # 其余 UI 测试用 offscreen。
            set(_test_env "PATH=${QUILLPAD_QT_BIN_DIR}\\;$ENV{PATH}")
            if(test_name STREQUAL "tst_mainwindow")
                string(APPEND _test_env ";QT_QPA_PLATFORM=windows")
            else()
                string(APPEND _test_env ";QT_QPA_PLATFORM=offscreen")
            endif()
            set_tests_properties(${test_name} PROPERTIES
                ENVIRONMENT "${_test_env}"
                TIMEOUT 300
                WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
            )
        endif()
    endforeach()
endif()
