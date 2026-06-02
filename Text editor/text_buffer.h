/**
 * text_buffer.h - 文本缓冲区
 *
 * 使用 std::vector<std::wstring> 按行存储文本内容。
 * wstring (UTF-16) 提供 O(1) 随机字符访问，适合中文编辑。
 * 所有编辑操作（增删改插）都通过此类的公开接口完成。
 */

#ifndef TEXT_BUFFER_H
#define TEXT_BUFFER_H

#include "config.h"
#include <string>
#include <vector>

namespace TextBuffer {

/**
 * 文本缓冲区 - 编辑器的数据模型
 *
 * 以行为单位存储文本，支持：
 * - 字符级插入、删除
 * - 行级插入（换行）、删除（合并行）
 * - 范围选择和删除
 * - 全文获取和设置
 */
class Buffer {
public:
    Buffer();

    // ========== 基本查询 ==========

    /** 获取逻辑行总数 */
    int lineCount() const;

    /** 获取指定行的长度（字符数） */
    int lineLength(int line) const;

    /** 获取指定行的只读引用 */
    const std::wstring& getLine(int line) const;

    /** 获取指定行指定位置的字符 */
    wchar_t getChar(int line, int col) const;

    /** 检查缓冲区是否为空 */
    bool isEmpty() const;

    /** 获取总字符数 */
    int totalChars() const;

    // ========== 修改标记 ==========

    /** 是否已被修改（自上次保存以来） */
    bool isModified() const;

    /** 设置修改标记 */
    void setModified(bool modified);

    // ========== 编辑操作 ==========

    /** 在指定位置插入一个字符 */
    void insertChar(int line, int col, wchar_t ch);

    /** 删除指定位置的一个字符（Delete 键） */
    void deleteForward(int line, int col);

    /** 删除指定位置前的一个字符（Backspace 键） */
    void deleteBackward(int line, int col);

    /** 在指定位置换行（拆分当前行） */
    void insertNewline(int line, int col);

    /** 删除换行符（将当前行与下一行合并） */
    void deleteNewline(int line);

    /** 删除指定范围内的文本 */
    void deleteRange(const CursorPos& start, const CursorPos& end);

    /** 在指定位置插入一段文本（可包含换行符） */
    void insertText(int line, int col, const std::wstring& text);

    /** 获取指定范围内的文本 */
    std::wstring getRange(const CursorPos& start, const CursorPos& end) const;

    // ========== 全文操作 ==========

    /** 清空整个缓冲区 */
    void clear();

    /** 从字符串数组替换整个缓冲区内容 */
    void setLines(const std::vector<std::wstring>& lines);

    /** 获取所有行的只读引用 */
    const std::vector<std::wstring>& getLines() const;

    // ========== 行操作 ==========

    /** 获取指定行从某列开始到行尾的字符串 */
    std::wstring getLineTail(int line, int col) const;

    /** 设置指定行的内容 */
    void setLine(int line, const std::wstring& text);

private:
    std::vector<std::wstring> m_lines;  // 文本行数组，每行一个 wstring
    bool m_modified = false;            // 修改标记

    /** 内部：确保行索引有效（自动扩展空行） */
    void ensureLine(int line) const;
};

} // namespace TextBuffer

#endif // TEXT_BUFFER_H
