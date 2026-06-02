# C++ 文本编辑器

基于 SDL2 的文本编辑器，支持中文字符处理和多编码文件读写。

## 架构概述

采用 **Model-View-Controller (MVC)** 模式：

| 层 | 模块 | 说明 |
|----|------|------|
| **Model** | `TextBuffer`, `Cursor`, `Selection` | 文本存储、光标管理、选区管理 |
| **View** | `Renderer`, `FontManager`, `WordWrap` | 绘制、字体测量、自动换行 |
| **Controller** | `Editor`, `InputHandler`, `SearchEngine`, `FileManager` | 事件分发、命令执行、查找替换、文件读写 |

## 功能特性

- 文本编辑基础操作（插入、删除、换行、Tab）
- 光标移动（逐字符、逐词、行首/尾、翻页）
- 文本选择与系统剪贴板（Ctrl+C/V/X）
- 查找/替换（KMP 算法）
- 自动换行（基于字体测量）
- 十六进制查看模式
- 多编码支持（UTF-8 / GBK / ANSI）
- IME 输入法支持（中文输入候选窗）
- 文件操作（新建、打开、保存、另存为）
- 字体缩放

## 技术要点

- 内部使用 `std::wstring` (UTF-16) 存储文本，便于中文处理
- 文件读写时自动编码转换：UTF-8/GBK ↔ UTF-16
- 所有资源使用 RAII 管理，无手动 `new`/`delete`

## 依赖

- **SDL2** — 图形窗口和渲染
- **SDL2_ttf** — TrueType 字体渲染
- **simhei.ttf** — 默认字体文件

`SDL2.dll` 和 `SDL2_ttf.dll` 已包含在 `Text editor/` 目录中。

## 编译运行

### Windows (MinGW/GCC)

```bash
g++ -std=c++23 -o editor.exe Text\ editor/*.cpp \
  -I"<SDL2 include path>" -L"<SDL2 lib path>" \
  -lSDL2 -lSDL2_ttf
```

或者使用 CMake：

```bash
mkdir build && cd build
cmake .. -G "MinGW Makefiles"
cmake --build .
```

### 运行

确保 `simhei.ttf`、`SDL2.dll`、`SDL2_ttf.dll` 与可执行文件在同一目录。
