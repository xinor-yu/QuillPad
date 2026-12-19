# QuillPad

一款轻量、离线、多标签的 **Windows 文本与 Markdown 编辑器**。设计上只围绕一个目标：
**绝不弄坏你的文件、绝不崩溃、绝不卡顿**。

无需联网、无账号、无云同步 —— 纯本地桌面应用，启动快、不打扰。

<p align="center">
  <img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg">
  <img alt="Platform: Windows" src="https://img.shields.io/badge/platform-Windows%2010%2F11-0078D6.svg">
  <img alt="Language: C++17" src="https://img.shields.io/badge/language-C%2B%2B17-f34b7d.svg">
  <a href="https://github.com/xinor-yu/QuillPad/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/xinor-yu/QuillPad/actions/workflows/ci.yml/badge.svg"></a>
</p>

![QuillPad 编辑器](assets/screenshots/editor.png)

![JSON 语法高亮](assets/screenshots/json.png)

## 为什么是 QuillPad

大多数编辑器以「功能多」论高下，QuillPad 只问一个更根本的问题：**它会不会弄丢你的工作？**
它的核心是一条字节级精确的文档管线，提供三重结构性保证：

1. **未修改的文件，原样字节写回。** 打开一个文件后如果什么都没改，保存时直接写回打开时的
   原始字节快照 —— 不重新编码、没有任何意外。
2. **修改过的文件按原始状态显式重建。** 依据原始编码、BOM、换行风格和文末换行状态重建，
   绝不依赖编辑器控件的隐式行为。
3. **预览与语法高亮严格只读。** Markdown 预览渲染到独立的查看器中，结构上不可能回写缓冲区。

## 功能特性

- **文件与标签** —— 新建 / 打开 / 保存 / 另存为，最近文件，逐标签未保存提醒，以及会话恢复
  （打开的文件、光标和滚动位置）。
- **编码安全** —— UTF-8、UTF-8 BOM、UTF-16 LE/BE、GB18030 与 Latin-1。BOM 优先探测、严格 UTF-8
  校验、GB18030 回环验证。未知编码以只读方式打开，并提供显式「重新解释」命令。
- **换行符** —— CRLF / LF / CR 探测、混合换行提示、首次保存前统一确认，并保留文末换行。
- **编辑体验** —— 行号、当前行高亮、搜索高亮（上限 5000）、多光标（Alt+点击、Ctrl+Alt+↑/↓）、
  自动换行、字号缩放、无上限撤销。
- **查找与替换** —— 大小写 / 整词 / 正则（仅查找）、循环、命中计数，超大文档异步查找。
- **Markdown 预览** —— 基于内置 [md4c](https://github.com/mity/md4c) 的 GFM（表格、任务列表、
  删除线、围栏代码、脚注），左右分栏只读预览，150 ms 防抖，50%–300% 缩放。
- **JSON** —— 语法高亮、带行列号的校验、可撤销的格式化（绝不自动格式化、绝不自动保存）。
- **大文件与异常文件** —— ≥ 32 MB 的文件只读打开、分块加载并显示进度；二进制特征文件会被
  检测并以只读方式打开。
- **插件体系** —— 稳定的 `IPlugin` 接口 + `QPluginLoader` + 命令注册表；损坏插件只记日志并跳过，
  绝不崩溃。
- **主题与高 DPI** —— 亮/暗一键切换（持久化），150% 缩放下渲染正确。

## 环境要求

| 项目 | 要求 |
| --- | --- |
| 系统 | Windows 10/11 x64 |
| 编译器 | Visual Studio 2022（MSVC v143） |
| CMake | ≥ 3.21 |
| Qt | 5.15.2 `msvc2019_64`（Core / Gui / Widgets / Test / Concurrent） |
| PowerShell | 7.0+（`pwsh`，用于构建脚本） |

## 构建

```powershell
# 指定 Qt 所在目录（也可用 -QtDir 参数传入）
$env:QUILLPAD_QT_DIR = "C:\Qt\5.15.2\msvc2019_64"

pwsh -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

产物位于 `build\bin\`：`QuillPad.exe`、`plugins\` 目录以及 `quillpad_bench.exe`。

打包成自包含目录：

```powershell
pwsh -ExecutionPolicy Bypass -File .\scripts\dist.ps1
.\dist\QuillPad.exe "docs\01-使用说明.md"
```

## 使用

| 操作 | 快捷键 |
| --- | --- |
| 打开 / 保存 / 另存为 | Ctrl+O / Ctrl+S / Ctrl+Shift+S |
| 查找 / 替换 | Ctrl+F / Ctrl+H |
| 开关 Markdown 预览 | F9 或 Ctrl+Shift+P |
| 添加光标 | Alt+点击、Ctrl+Alt+↑/↓ |
| 缩放预览 | Ctrl+滚轮（预览内） |
| 切换暗色主题 | 「查看」菜单 |

## 架构

```
src/
  core/      编码 / EOL / 二进制 / 大文件 / 搜索 / 设置（无 UI 依赖）
  editor/    编辑器控件、行号、多光标、语法高亮、查找条
  preview/   md4c 桥接 + 只读 Markdown 预览
  plugin/    IPlugin / 命令注册表 / 插件宿主 / 插件管理器
  app/       主窗口、标签管理、状态栏、主题、会话
  util/      日志、路径处理、容量格式化
plugins/sample_tools/    示例插件
third_party/md4c/        内置的 GFM Markdown 解析器（MIT）
tests/                   12 个 QtTest 可执行 + fixture
bench/                   P1–P8 性能采集与报告生成
scripts/                 build / test / bench / dist / fixtures / gui-check
```

代码刻意把纯粹、可测试的核心（编码与文档编解码）与 Qt UI 层分离，让「绝不弄坏文件」这一
保证落在没有控件依赖、且被往返测试矩阵覆盖的逻辑中。

## 测试

```powershell
pwsh -File .\scripts\test.ps1    # 构建并运行 12 个 QtTest 套件
pwsh -File .\scripts\bench.ps1   # P1–P8 性能测量
```

核心验收测试是 `tst_roundtrip`：它遍历「编码 × BOM × 换行 × 文末换行」矩阵，打开后立即保存，
并断言字节完全一致。

## Roadmap

- [ ] 更多语言的语法高亮（Rust、Python、YAML）
- [ ] 正则替换与选区替换
- [ ] 分屏与固定标签
- [ ] 便携模式（设置随可执行文件存放）

## 许可证

[MIT](LICENSE)。QuillPad 内置了 [md4c](https://github.com/mity/md4c)，同样是 MIT 许可 ——
详见 `third_party/md4c/LICENSE.md`。
