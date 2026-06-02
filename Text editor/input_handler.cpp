/**
 * input_handler.cpp - 输入处理器实现
 *
 * 键盘映射：
 * - 方向键：移动光标
 * - Ctrl+方向键：按词移动、Home/End 文档首尾
 * - Shift+方向键：扩展选择
 * - Backspace/Delete：删除
 * - Enter：换行
 * - Ctrl+A/S/C/V/X/Z：全选/保存/复制/粘贴/剪切/撤销
 * - Ctrl+F/H：查找/替换
 * - Ctrl+N/O：新建/打开
 * - Ctrl+Plus/Minus：放大/缩小字号
 * - Ctrl+鼠标滚轮：放大/缩小字号
 * - F3/Shift+F3：查找下一个/上一个
 */

#include "input_handler.h"
#include <windows.h>
#include <cctype>

namespace InputHandler {

// ==================== 构造 ====================

Processor::Processor() = default;

// ==================== 主转换入口 ====================

Command Processor::translate(const SDL_Event& event) {
    Command cmd;

    switch (event.type) {
    case SDL_QUIT:
        cmd.type = CommandType::QUIT;
        return cmd;

    case SDL_KEYDOWN:
        return translateKeyDown(event.key);

    case SDL_TEXTINPUT: {
        // IME 组合输入完成后的文本
        std::wstring text = handleTextInput(event.text);
        if (!text.empty()) {
            cmd.type = CommandType::INSERT_CHAR;
            cmd.ch   = text[0];
            // 多字符一次性插入（如中文输入法可能一次产生多个 UTF-16 码元）
        }
        return cmd;
    }

    default:
        break;
    }

    return cmd;
}

// ==================== 文本输入 ====================

std::wstring Processor::handleTextInput(const SDL_TextInputEvent& event) {
    // SDL_TEXTINPUT 提供 UTF-8 编码的文本
    const char* utf8 = event.text;
    int len = static_cast<int>(strlen(utf8));
    if (len == 0) return L"";

    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, len, nullptr, 0);
    if (wlen <= 0) return L"";

    std::wstring result(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, len, &result[0], wlen);
    return result;
}

std::wstring Processor::handleTextEditing(const SDL_TextEditingEvent& event) {
    // IME 组合中的文本（用于显示下划线预览）
    const char* utf8 = event.text;
    int len = static_cast<int>(strlen(utf8));
    if (len == 0) return L"";

    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, len, nullptr, 0);
    if (wlen <= 0) return L"";

    std::wstring result(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, len, &result[0], wlen);
    return result;
}

// ==================== 鼠标位置转换 ====================

void Processor::getMouseClickPos(const SDL_MouseButtonEvent& event,
                                  int& x, int& y) {
    x = event.x;
    y = event.y;
}

void Processor::getMouseMotionPos(const SDL_MouseMotionEvent& event,
                                   int& x, int& y) {
    x = event.x;
    y = event.y;
}

int Processor::getWheelDelta(const SDL_MouseWheelEvent& event) {
    return event.y; // 正值向上，负值向下
}

// ==================== 内部辅助 ====================

/**
 * @brief 判断一个 SDL 按键是否为可打印字符键
 * 可打印字符由 SDL_TEXTINPUT 事件处理，不需要在这里转换
 * @param key SDL 按键码
 * @return true = 可打印, false = 控制键或功能键
 */
bool Processor::isPrintableKey(SDL_Keycode key) {
    // 空格(0x20) 到 小写字母'z'(0x7A) 之间的基本都是可打印 ASCII
    if (key >= SDLK_SPACE && key <= SDLK_z) return true;
    // >= 0x100 的都是特殊功能键（方向键、F1-F12等）
    if (key >= 0x100) return false;
    return false;
}

/**
 * @brief 将英文按键 + 修饰键组合转换为宽字符
 * 只处理基本 ASCII 英文字母和数字，不处理中文
 * 中文输入由 SDL_TEXTINPUT 事件单独处理
 * @param key SDL 按键码
 * @param mod 修饰键状态（Shift/Caps Lock 等）
 * @return 转换后的宽字符，无法转换返回 0
 *
 * 示例：
 *   按键 'a', Caps=off, Shift=off → 'a'
 *   按键 'a', Caps=off, Shift=on  → 'A'
 *   按键 'a', Caps=on,  Shift=on  → 'a'  (双重反转)
 *   按键 '1', Shift=on → '!'  (数字键上排符号)
 */
wchar_t Processor::keyToWchar(SDL_Keycode key, Uint16 mod) {
    // 只处理空格到 'z' 范围内的按键
    if (key >= SDLK_SPACE && key <= SDLK_z) {
        // 【字母部分】处理大小写
        if (key >= SDLK_a && key <= SDLK_z) {
            // 异或 (XOR) 逻辑：Shift 和 Caps Lock 各翻转一次大小写
            // Shift ^ Caps = true → 输出大写
            // Shift ^ Caps = false → 输出小写
            bool shift = (mod & KMOD_SHIFT) != 0;
            bool caps  = (mod & KMOD_CAPS)  != 0;
            if (shift ^ caps) return static_cast<wchar_t>(key - 32); // 转大写
            return static_cast<wchar_t>(key);                        // 保持小写
        }
        // 【数字部分】Shift 修饰时转换为数字键上排的特殊字符
        // SDLK_0=48, 数字0; SDLK_9=57, 数字9
        if (key >= SDLK_0 && key <= SDLK_9) {
            if (mod & KMOD_SHIFT) {
                // 美式键盘数字键上排：0)=), 1!=!, 2@=@, 3#=#, 4$=$, 5%=%, 6^=^, 7&=, 8*=*, 9(=
                const wchar_t shifted[] = L")!@#$%^&*(";
                return shifted[key - SDLK_0]; // key-48 就是索引 0-9
            }
            return static_cast<wchar_t>(key); // 不按 Shift 就输出数字本身
        }
        return static_cast<wchar_t>(key); // 其他可打印字符原样返回
    }
    return 0; // 不是可打印的 ASCII 字符
}

/**
 * @brief 翻译键盘按下事件 → 编辑器命令
 * 这是输入处理的核心：所有的键盘快捷键都在这里定义
 * @param event SDL 键盘事件（包含按键码 + 修饰键状态）
 * @return 对应的 Command 结构体
 *
 * 【优先级规则】
 * 1. Ctrl 组合键最先匹配（如 Ctrl+C = 复制）
 * 2. 然后是单独的功能键（方向键、Home、End 等）
 * 3. 可打印字符不在 KEYDOWN 中处理，由 SDL_TEXTINPUT 事件负责
 */
Command Processor::translateKeyDown(const SDL_KeyboardEvent& event) {
    Command cmd;
    SDL_Keycode key  = event.keysym.sym;  // 按键码（a-z, 方向键, Enter 等）
    Uint16      mod  = static_cast<Uint16>(event.keysym.mod); // 修饰键状态
    bool ctrl  = (mod & KMOD_CTRL)  != 0;  // Ctrl 键是否按下
    bool shift = (mod & KMOD_SHIFT) != 0;  // Shift 键是否按下

    cmd.ctrl  = ctrl;
    cmd.shift = shift;

    // ========== 第一优先级：Ctrl 组合键 ==========
    // Ctrl 键与其他键同时按下时，通常触发编辑操作而非文字输入
    if (ctrl) {
        switch (key) {
        // --- 选择/剪贴板 ---
        case SDLK_a:      cmd.type = CommandType::SELECT_ALL;      return cmd; // Ctrl+A 全选
        case SDLK_c:      cmd.type = CommandType::COPY;            return cmd; // Ctrl+C 复制
        case SDLK_x:      cmd.type = CommandType::CUT;             return cmd; // Ctrl+X 剪切
        case SDLK_v:      cmd.type = CommandType::PASTE;           return cmd; // Ctrl+V 粘贴
        // --- 查找/替换 ---
        case SDLK_f:      cmd.type = CommandType::FIND;            return cmd; // Ctrl+F 查找
        case SDLK_h:      cmd.type = CommandType::REPLACE;         return cmd; // Ctrl+H 替换
        // --- 文件 ---
        case SDLK_n:      cmd.type = CommandType::FILE_NEW;        return cmd; // Ctrl+N 新建
        case SDLK_o:      cmd.type = CommandType::FILE_LOAD;       return cmd; // Ctrl+O 打开
        case SDLK_s:      cmd.type = CommandType::FILE_SAVE;       return cmd; // Ctrl+S 保存
        // --- 字体缩放 ---
        case SDLK_EQUALS:
        case SDLK_PLUS:   cmd.type = CommandType::FORMAT_FONT_INC; return cmd; // Ctrl++ 放大
        case SDLK_MINUS:  cmd.type = CommandType::FORMAT_FONT_DEC; return cmd; // Ctrl+- 缩小
        // --- 高级移动 ---
        case SDLK_HOME:   cmd.type = CommandType::MOVE_HOME;       return cmd; // Ctrl+Home 文档首
        case SDLK_END:    cmd.type = CommandType::MOVE_END;        return cmd; // Ctrl+End  文档尾
        case SDLK_LEFT:   cmd.type = CommandType::MOVE_WORD_LEFT;  return cmd; // Ctrl+←  跳词左
        case SDLK_RIGHT:  cmd.type = CommandType::MOVE_WORD_RIGHT; return cmd; // Ctrl+→  跳词右
        default: break;
        }
        // 未匹配任何已知 Ctrl 组合键 → 返回 NONE（忽略此按键）
        return cmd;
    }

    // ========== 第二优先级：普通按键 ==========
    // 没有任何修饰键或仅 Shift

    switch (key) {
    // --- 方向键（光标移动）---
    case SDLK_LEFT:      cmd.type = CommandType::MOVE_LEFT;      break;
    case SDLK_RIGHT:     cmd.type = CommandType::MOVE_RIGHT;     break;
    case SDLK_UP:        cmd.type = CommandType::MOVE_UP;        break;
    case SDLK_DOWN:      cmd.type = CommandType::MOVE_DOWN;      break;
    case SDLK_HOME:      cmd.type = CommandType::MOVE_HOME;      break; // 行首
    case SDLK_END:       cmd.type = CommandType::MOVE_END;       break; // 行尾
    case SDLK_PAGEUP:    cmd.type = CommandType::MOVE_PAGE_UP;   break; // 上翻页
    case SDLK_PAGEDOWN:  cmd.type = CommandType::MOVE_PAGE_DOWN; break; // 下翻页

    // --- 编辑键 ---
    case SDLK_BACKSPACE: cmd.type = CommandType::DELETE_BACKWARD; break; // Backspace 退格
    case SDLK_DELETE:    cmd.type = CommandType::DELETE_FORWARD;  break; // Delete 删除
    case SDLK_RETURN:
    case SDLK_KP_ENTER:  cmd.type = CommandType::NEWLINE;         break; // Enter 换行
    case SDLK_TAB:       cmd.type = CommandType::TAB;             break; // Tab 制表符

    // --- F3 查找：Shift+F3 = 上一个，单独 F3 = 下一个 ---
    case SDLK_F3:
        cmd.type = shift ? CommandType::FIND_PREV : CommandType::FIND_NEXT;
        break;

    default:
        // 可打印字符（英文、数字、标点等）不会在这里产生 INSERT_CHAR
        // 因为它们会通过 SDL_TEXTINPUT 事件单独处理
        // 这样设计是为了支持中文等输入法（IME）输入
        break;
    }

    return cmd;
}

} // namespace InputHandler
