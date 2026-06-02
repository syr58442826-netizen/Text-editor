/**
 * input_handler.h - 输入处理器
 *
 * 将 SDL 事件转换为与 UI 无关的 Command 结构体。
 * 不持有状态，不直接修改模型。
 * 支持键盘（含修饰键）、鼠标（点击、拖拽、滚轮）和 IME 输入。
 */

#ifndef INPUT_HANDLER_H
#define INPUT_HANDLER_H

#include "config.h"
#include <SDL2/SDL.h>
#include <string>

namespace InputHandler {

/**
 * 输入处理器 - 纯函数式的事件转换器
 *
 * 职责：SDL_Event → Command 的映射
 * 不涉及任何业务逻辑，只做事件识别和转换。
 */
class Processor {
public:
    Processor();

    /**
     * 将 SDL 事件转换为编辑器命令
     * @param event SDL 事件
     * @return 对应的命令（NONE 表示无需处理）
     */
    Command translate(const SDL_Event& event);

    // ========== 文本输入 ==========

    /** 处理 SDL_TEXTINPUT 事件（IME 组合输入） */
    std::wstring handleTextInput(const SDL_TextInputEvent& event);

    /** 处理 SDL_TEXTEDITING 事件（IME 正在组合） */
    std::wstring handleTextEditing(const SDL_TextEditingEvent& event);

    // ========== 鼠标位置转换 ==========

    /** 从 SDL_MouseButtonEvent 获取点击坐标 */
    void getMouseClickPos(const SDL_MouseButtonEvent& event, int& x, int& y);

    /** 从 SDL_MouseMotionEvent 获取移动坐标 */
    void getMouseMotionPos(const SDL_MouseMotionEvent& event, int& x, int& y);

    /** 从 SDL_MouseWheelEvent 获取滚轮方向和量 */
    int getWheelDelta(const SDL_MouseWheelEvent& event);

private:
    /** 判断按键是否可打印 */
    static bool isPrintableKey(SDL_Keycode key);

    /** 将按键和修饰键转换为宽字符 */
    static wchar_t keyToWchar(SDL_Keycode key, Uint16 mod);

    /** 按键映射表：SDL 按键 → 命令类型 */
    Command translateKeyDown(const SDL_KeyboardEvent& event);
};

} // namespace InputHandler

#endif // INPUT_HANDLER_H
