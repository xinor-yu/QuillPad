cmake_minimum_required(VERSION 3.21)

project(QuillPad
    VERSION 1.0.0
    DESCRIPTION "QuillPad - 离线多标签文本/笔记编辑器"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

if(MSVC)
    add_compile_options(/utf-8 /permissive- /W3 /MP /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    add_compile_options(-Wall -Wextra)
endif()

find_package(Qt5 5.15 REQUIRED COMPONENTS Core Gui Widgets Test Concurrent)

# 测试运行需要 Qt DLL 在 PATH 中；从 Qt5::Core 的导入位置推导 bin 目录。
if(NOT QUILLPAD_QT_BIN_DIR)
    get_target_property(_quillpad_qt_core_loc Qt5::Core IMPORTED_LOCATION_RELEASE)
    if(NOT _quillpad_qt_core_loc)
        get_target_property(_quillpad_qt_core_loc Qt5::Core IMPORTED_LOCATION)
    endif()
    if(_quillpad_qt_core_loc)
        get_filename_component(QUILLPAD_QT_BIN_DIR "${_quillpad_qt_core_loc}" DIRECTORY)
    endif()
endif()
message(STATUS "Qt bin dir: ${QUILLPAD_QT_BIN_DIR}")

# ---------------------------------------------------------------- third_party
# 说明：本机在中文源码路径下，CMake 同时启用 C/CXX 会在 C ABI 检测阶段崩溃
# （见 third_party/md4c/PATCHES.md）。因此工程只启用 CXX，md4c 的 .c 按 C++ 编译；
# 补丁仅添加了 9 处显式 void* 转换，语义不变。
add_library(md4c STATIC
    third_party/md4c/md4c.c
    third_party/md4c/md4c-html.c
    third_party/md4c/entity.c
)
set_source_files_properties(
    third_party/md4c/md4c.c
    third_party/md4c/md4c-html.c
    third_party/md4c/entity.c
    PROPERTIES LANGUAGE CXX
)
target_include_directories(md4c PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/md4c)
if(MSVC)
    target_compile_options(md4c PRIVATE /W0)
endif()

# ---------------------------------------------------------------- core（无 UI 依赖）
set(QUILLPAD_CORE_SOURCES
    src/core/CodecUtil.cpp
    src/core/Encoding.cpp
    src/core/EncodingDetector.cpp
    src/core/EolDetector.cpp
    src/core/BinaryDetector.cpp
    src/core/LargeFilePolicy.cpp
    src/core/DocumentCodec.cpp
    src/core/SearchEngine.cpp
    src/core/SettingsStore.cpp
    src/util/HumanSize.cpp
    src/util/PathUtils.cpp
    src/util/Logging.cpp
)

add_library(quillpad_core STATIC ${QUILLPAD_CORE_SOURCES})
target_include_directories(quillpad_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(quillpad_core PUBLIC Qt5::Core md4c)

# UI / 应用 / 插件 / 基准（源码存在时启用）
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/app/MainWindow.cpp)
    add_subdirectory(src)
    add_subdirectory(plugins/sample_tools)
    add_subdirectory(bench)
endif()

enable_testing()
add_subdirectory(tests)
