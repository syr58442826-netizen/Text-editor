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
自研文本编辑器 - 使用指南
环境要求
依赖	说明
MinGW-w64 (g++ 16+)	C++23 编译器
SDL2 开发库	SDL2.dll + 头文件 + .a 导入库
SDL2_ttf 开发库	SDL2_ttf.dll + 头文件 + .a 导入库
IMM32	Windows 输入法 API（系统自带）
SDL2 运行时 DLL 和字体文件（simhei.ttf）已包含在 Text editor/ 目录中，无需额外下载。

1. 安装 SDL2 开发库（MinGW）

# 使用 MSYS2 + MinGW64
```bash
pacman -S mingw-w64-x86_64-SDL2 mingw-w64-x86_64-SDL2_ttf
```
安装后，头文件在 mingw64/include/SDL2/，库文件在 mingw64/lib/。

2. 编译

```bash
cd "Text editor"

g++ -std=c++23 -Wall -O2 -o editor.exe *.cpp \
  -I<你的mingw64路径>/include \
  -L<你的mingw64路径>/lib \
  -lmingw32 -lSDL2main -lSDL2 -lSDL2_ttf -limm32 -mwindows
```  
链接参数说明：

参数	作用
-lmingw32 -lSDL2main -lSDL2	MinGW 上 SDL2 必须的链接顺序（不可颠倒）
-lSDL2_ttf	TrueType 字体渲染
-limm32	Windows 输入法 API（中文输入必需）
-mwindows	隐藏控制台窗口（GUI 程序）
3. 运行

# 编译产物 editor.exe 和 DLL/字体 必须在同一目录
./editor.exe
或者双击 editor.exe 即可启动。

4. 文件结构

Text editor/
├── editor.exe        # 编译后生成（不在 Git 仓库中）
├── SDL2.dll          # SDL2 运行时（已提供）
├── SDL2_ttf.dll      # SDL2_ttf 运行时（已提供）
├── simhei.ttf        # 黑体字体（已提供）
├── main.cpp          # 程序入口
├── editor.h/cpp      # 主控制器
├── config.h          # 配置常量 & 类型定义
├── text_buffer.h/cpp # 文本缓冲区
├── cursor.h/cpp      # 光标管理
├── selection.h/cpp   # 文本选择
├── renderer.h/cpp    # 界面渲染
├── font_manager.h/cpp # 字体管理
├── word_wrap.h/cpp   # 自动换行
├── input_handler.h/cpp # 输入处理
├── search_engine.h/cpp # KMP 搜索/替换
├── file_manager.h/cpp  # 文件读写
└── 操作说明书.txt     # 快捷键 & 功能介绍
5. 常见问题
Q: 编译时报 undefined reference to WinMain？

检查链接参数是否包含 -lmingw32 -lSDL2main -lSDL2（顺序不能错），以及是否加了 -mwindows。

Q: 编译时报 undefined reference to ImmGetContext？

缺少 -limm32 参数，加上即可。

Q: 中文输入不弹候选窗？

确保 SDL2.dll 和 SDL2_ttf.dll 与 editor.exe 在同一目录，且程序以 GUI 模式（-mwindows）运行。

Q: 打开文件乱码？

编辑器自动检测 UTF-8/GBK 编码，建议统一用 UTF-8 保存文件。
