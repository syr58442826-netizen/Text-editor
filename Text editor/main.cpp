/**
 * main.cpp - 文本编辑器入口点
 *
 * 创建 Editor 实例并运行主事件循环。
 * 整个程序的生命周期在这里管理。
 *
 * ========== 程序架构概览（给初学者） ==========
 *
 * 【整体架构：Model-View-Controller (MVC) 模式】
 *
 *   Model（数据层）：
 *     - TextBuffer::Buffer   → 存储文本内容（按行存储，每行是一个 wstring）
 *     - Cursor::Caret        → 管理光标位置
 *     - Selection::Manager   → 管理文本选择（锚点-光标模型）
 *
 *   View（视图层）：
 *     - Renderer::View       → 所有绘制工作（文本、光标、高亮、滚动条、状态栏）
 *     - FontManager::Manager → 字体加载和文本测量
 *     - WordWrap::Engine     → 自动换行计算
 *
 *   Controller（控制层）：
 *     - Editor（主类）       → 顶层协调器，拥有所有子系统，管理整个生命周期
 *     - InputHandler::Processor → 将 SDL 事件转为编辑器命令
 *     - SearchEngine::Engine → 查找/替换（KMP 算法）
 *     - FileManager::Manager → 文件读写（多编码支持）
 *
 * 【数据流：一次按键的处理过程】
 *   1. 用户按键 → SDL 产生 SDL_Event
 *   2. Editor::handleEvent() 接收事件
 *   3. InputHandler::translate() 将事件转为 Command（如 "MOVE_LEFT"）
 *   4. Editor::executeCommand() 执行命令，修改 TextBuffer / Cursor
 *   5. Editor::render() 调用 Renderer 重绘画面
 *   6. SDL_RenderPresent() 提交到屏幕
 *   7. 用户看到结果
 *
 * 【编码说明】
 *   程序内部使用 std::wstring (UTF-16) 存储文本，方便中文处理。
 *   文件读写时自动转换：UTF-8/GBK ←→ UTF-16。
 *   SDL_ttf 需要 UTF-8，渲染前再转换：UTF-16 → UTF-8。
 */

// 引入自定义的编辑器类头文件，包含Editor类的声明
#include "editor.h"
// 引入C标准输入输出库，用于控制台错误信息打印
#include <cstdio>
// 引入C标准库，用于程序退出码、system暂停等功能
#include <cstdlib>
// 引入C++标准异常库，用于捕获程序运行时错误
#include <stdexcept>

/**
 * @brief 程序主函数，C/C++程序的唯一入口
 * @param argc 命令行参数个数
 * @param argv 命令行参数数组
 * @return 程序退出状态码
 */
int main(int argc, char *argv[])
{
    try
    {
        // ===================== 0. SDL IME 配置（必须在 SDL_Init 之前） =====================
        // "1" = SDL 不截获 IME 事件，完全交给 Windows 系统输入法处理
        // 这样 Windows 自带的候选窗口才能正常弹出
        SDL_SetHint(SDL_HINT_IME_INTERNAL_EDITING, "1");

        // ===================== 1. 初始化编辑器 =====================
        // 创建Editor类的实例对象editor
        // 构造函数内部会自动完成：SDL初始化、创建窗口、渲染器、加载字体、初始化UI等所有准备工作
        Editor editor;

        // ===================== 2. 处理命令行参数（打开文件） =====================
        // 判断命令行参数数量是否大于1（argc>1代表用户在启动程序时传入了文件名）
        // 例如：命令行输入 editor.exe test.txt ，则 argc=2，argv[1] = "test.txt"
        if (argc > 1)
        {
            // 预留接口：如果传入了文件名，调用编辑器的打开文件功能
            // 目前代码中仅做占位，实际功能可通过 editor.openFile(argv[1]) 实现
            // 正常使用时也可以通过快捷键 Ctrl+O 手动打开文件
        }

        // ===================== 3. 启动编辑器主循环 =====================
        // 调用编辑器的run()方法，启动主事件循环
        // 这是一个阻塞函数：程序会一直停在这里，直到用户关闭编辑器窗口才会继续向下执行
        // 循环内部处理：键盘输入、鼠标点击、界面刷新、文本渲染、快捷键响应等所有核心功能
        editor.run();

        // ===================== 4. 异常捕获与错误处理 =====================
        // 捕获编辑器抛出的运行时异常（如：SDL初始化失败、字体加载失败、窗口创建失败等）
    }
    catch (const std::runtime_error &e)
    {
        // 向控制台打印红色错误信息（标准错误流stderr）
        fprintf(stderr, "编辑器启动失败: %s\n", e.what()); // 输出具体的错误原因
        // 提示用户缺失的依赖文件
        fprintf(stderr, "请确保 simhei.ttf 字体文件在程序同目录下。\n");
        fprintf(stderr, "请确保 SDL2.dll 和 SDL2_ttf.dll 在程序同目录下。\n");
        // 调用系统命令暂停控制台，让用户能看到错误信息（防止窗口一闪而过）
        system("pause");
        // 返回异常退出码，表示程序启动失败
        return EXIT_FAILURE;
    }
    // 捕获所有其他未知类型的异常
    catch (...)
    {
        // 打印通用未知错误提示
        fprintf(stderr, "编辑器发生未知错误。\n");
        system("pause");
        return EXIT_FAILURE;
    }

    // ===================== 5. 程序正常退出 =====================
    // 编辑器窗口正常关闭后，执行到这里，返回成功退出码
    return EXIT_SUCCESS;
}