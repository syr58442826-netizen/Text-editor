/**
 * cursor.h - 光标管理
 *
 * 管理文本编辑器中的光标位置，支持：
 * - 基本方向移动（上下左右）
 * - 行首/行尾跳转
 * - 翻页
 * - 按词移动（Ctrl+方向键）
 * - 期望列追踪（在不等宽文本中保持视觉位置）
 */

#ifndef CURSOR_H
#define CURSOR_H

#include "config.h"
#include "text_buffer.h" // 需要查询行数和行长度
#include <string>

namespace Cursor {

/**
 * 光标类 - 维护编辑位置
 *
 * 使用 0-based 的行号和列号。
 * "期望列" (desiredCol) 用于在垂直移动时保持用户的预期水平位置，
 * 即使目标行比当前行短，移动到下一行时也能恢复到原列位置。
 */
class Caret {
public:
    Caret();

    // ========== 位置访问 ==========

    /** 获取当前光标位置 */
    CursorPos position() const;

    /** 设置光标位置（直接跳转） */
    void setPosition(int line, int col);

    /** 获取当前列号 */
    int line() const;

    /** 获取当前行号 */
    int col() const;

    // ========== 基本移动（参数为缓冲区引用，用于边界检查） ==========

    /** 光标左移一个字符 */
    void moveLeft(const TextBuffer::Buffer& buf);

    /** 光标右移一个字符 */
    void moveRight(const TextBuffer::Buffer& buf);

    /** 光标上移一行 */
    void moveUp(const TextBuffer::Buffer& buf);

    /** 光标下移一行 */
    void moveDown(const TextBuffer::Buffer& buf);

    /** 移动到行首 */
    void moveHome();

    /** 移动到行尾 */
    void moveEnd(const TextBuffer::Buffer& buf);

    /** 上翻一页 */
    void movePageUp(const TextBuffer::Buffer& buf, int pageLines);

    /** 下翻一页 */
    void movePageDown(const TextBuffer::Buffer& buf, int pageLines);

    /** 移动到文档开头 */
    void moveDocStart();

    /** 移动到文档结尾 */
    void moveDocEnd(const TextBuffer::Buffer& buf);

    // ========== 高级移动 ==========

    /** 左移一个词（按空白字符和标点分词） */
    void moveWordLeft(const TextBuffer::Buffer& buf);

    /** 右移一个词 */
    void moveWordRight(const TextBuffer::Buffer& buf);

    // ========== 边界保证 ==========

    /** 确保光标位置在缓冲区范围内 */
    void clamp(const TextBuffer::Buffer& buf);

    /** 更新期望列（在垂直移动后调用） */
    void updateDesiredCol();

private:
    CursorPos m_pos;          // 当前光标位置
    int       m_desiredCol;   // 期望列号（用于垂直移动时保持位置）

    /** 判断字符是否为词分隔符 */
    static bool isWordSeparator(wchar_t ch);
};

} // namespace Cursor

#endif // CURSOR_H
