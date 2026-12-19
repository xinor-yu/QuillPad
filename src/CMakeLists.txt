# UI 层静态库（编辑器 + 预览 + 主题/标签/状态栏/插件管理），供主程序与测试复用。
set(QUILLPAD_UI_SOURCES
    editor/EditorWidget.cpp
    editor/LineNumberArea.cpp
    editor/MultiCursor.cpp
    editor/FindBar.cpp
    editor/SyntaxTheme.cpp
    editor/SyntaxJson.cpp
    editor/SyntaxCpp.cpp
    editor/SyntaxMarkdown.cpp
    preview/Md4cBridge.cpp
    preview/PreviewPane.cpp
    app/ThemeManager.cpp
    app/StatusBarWidget.cpp
    app/TabManager.cpp
    app/SessionManager.cpp
    app/Actions.cpp
    app/MainWindow.cpp
    plugin/PluginManager.cpp
)

add_library(quillpad_ui STATIC ${QUILLPAD_UI_SOURCES})
target_include_directories(quillpad_ui PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(quillpad_ui PUBLIC quillpad_core Qt5::Widgets Qt5::Concurrent)

# 主程序（WIN32：不弹控制台）
add_executable(QuillPad WIN32
    main.cpp
    ${CMAKE_SOURCE_DIR}/resources/resources.qrc
    ${CMAKE_SOURCE_DIR}/resources/app.rc
)

target_link_libraries(QuillPad PRIVATE
    quillpad_ui
    quillpad_core
    Qt5::Widgets
    Qt5::Concurrent
)

source_group("app" FILES app/MainWindow.cpp)
source_group("resources" FILES ${CMAKE_SOURCE_DIR}/resources/resources.qrc ${CMAKE_SOURCE_DIR}/resources/app.rc)

# 统一输出到 build/bin（插件同级的 plugins/），便于 dist.ps1 打包。
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" config_upper)
    set_target_properties(QuillPad PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/bin"
    )
endforeach()
