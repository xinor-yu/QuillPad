# 示例插件：证明 IPlugin / QPluginLoader / 命令注册表 / PluginHost 可用。
add_library(sample_tools MODULE SampleToolsPlugin.cpp)

target_include_directories(sample_tools PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sample_tools PRIVATE Qt5::Core Qt5::Gui)

set_target_properties(sample_tools PROPERTIES
    PREFIX ""
    OUTPUT_NAME "sample_tools"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
)

foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" config_upper)
    set_target_properties(sample_tools PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/bin/plugins"
        RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/bin/plugins"
    )
endforeach()
