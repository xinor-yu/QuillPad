#pragma once

#include <QString>
#include <QtPlugin>

namespace quillpad {
class PluginHost;
}

// 插件稳定接口（版本化）。插件必须与主程序使用同一 Qt / MSVC 工具集构建，
// 跨 ABI 的 DLL 不得直接传递 QWidget* 等实现相关类型。
//
// 注：接口放在全局命名空间，是为了让 Qt 5 的 Q_INTERFACES / Q_PLUGIN_METADATA
// 与 moc 能正确解析；项目内部仍可通过 quillpad::IPlugin 别名使用。
class IPlugin
{
public:
    virtual ~IPlugin() = default;

    virtual QString name() const = 0;
    virtual QString version() const = 0;
    virtual bool initialize(quillpad::PluginHost *host) = 0;   // 在这里注册命令
    virtual void shutdown() = 0;
};

#define QUILLPAD_EDITOR_PLUGIN_IID "com.quillpad.Editor.Plugin/1.0"

// 说明：Qt 5 的 moc 在解析 Q_INTERFACES 时不会可靠地跟随 -I 包含路径里的
// Q_DECLARE_INTERFACE。插件源文件可在 include 之前定义
// QUILLPAD_PLUGIN_DECLARES_INTERFACE_IN_CPP，并在本文件中自行写一次
// Q_DECLARE_INTERFACE(IPlugin, QUILLPAD_EDITOR_PLUGIN_IID)，避免重复声明。
#ifndef QUILLPAD_PLUGIN_DECLARES_INTERFACE_IN_CPP
Q_DECLARE_INTERFACE(IPlugin, QUILLPAD_EDITOR_PLUGIN_IID)
#endif

namespace quillpad {
using ::IPlugin;
} // namespace quillpad
