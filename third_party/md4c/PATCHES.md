# md4c 本地补丁说明

来源：https://github.com/mity/md4c（MIT License，见 LICENSE.md）。

## 为什么打补丁

本机 Windows 环境使用中文源码路径（`E:\Exam\QuillPad--run-28-WC5Efz`）时，
CMake 3.28/3.31 在同时启用 C 与 CXX 两种语言时会于 C 编译器 ABI 检测阶段崩溃
（退出码 `0xC0000409`）。经最小化复现确认：C 单独、CXX 单独都正常，二者同时启用
+ 非 ASCII 源码路径即崩溃；换 ASCII 路径正常。这属于 CMake 的环境缺陷，与项目代码无关。

为让工程在中文路径下可构建，项目改为**只启用 CXX**，并把 md4c 的 `.c` 按 C++ 编译。
md4c 是合法 C 代码，但与 C++ 的差异仅在若干 `void*` 隐式转换处（C 允许、C++ 要求显式转换）。
因此对以下 9 处补了 C 风格显式转换（C 风格转换在 C 与 C++ 下都合法，补丁不改变语义）：

- `md4c.c`：
  - 哈希表 buckets `malloc` → `(void**)`
  - 临时缓冲区 `realloc` → `(CHAR*)`
  - marks `realloc` → `(MD_MARK*)`
  - `md_mark_get_ptr` 返回值 → `(const MD_CHAR*)`
  - 表格对齐数组 `malloc` → `(MD_ALIGN*)`
  - `md_push_block_bytes` 返回值 → `(MD_BLOCK*)`
  - containers `realloc` → `(MD_CONTAINER*)`
  - footnote_order `malloc` → `(MD_FOOTNOTE_DEF**)`
- `entity.c`：`bsearch` 返回值 → `(const ENTITY*)`

`md4c.h` / `md4c-html.h` 自带 `extern "C"` 保护，按 C++ 编译后符号仍为 C 链接，与接口约定一致。

除上述显式转换外，未改动 md4c 任何逻辑或数据。升级 md4c 时需重新应用同样的转换。
