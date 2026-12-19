add_executable(quillpad_bench bench_main.cpp)
target_link_libraries(quillpad_bench PRIVATE
    quillpad_ui
    quillpad_core
    Qt5::Widgets
    Qt5::Test
)

foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" config_upper)
    set_target_properties(quillpad_bench PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/bin"
    )
endforeach()
