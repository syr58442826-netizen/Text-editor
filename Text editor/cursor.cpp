/**
 * cursor.cpp - 光标管理实现
 *
 * 所有移动操作都会先计算目标位置，然后边界检查 (clamp) 确保有效性。
 * 垂直移动时维护期望列，使用户体验更自然。
 *
 * 核心功能：
 * 1. 管理光标在文本缓冲区中的坐标（行、列）
 * 2. 实现所有光标移动逻辑（上下左右、翻页、词跳转、首尾跳转）
 * 3. 维护“期望列”，让上下移动时光标尽量保持同一水平位置
 * 4. 自动边界检查，防止光标跑到文本外
 */

// 包含光标类的头文件声明
#include "cursor.h"

// 光标功能全部放在 Cursor 命名空间，避免命名冲突
namespace Cursor
{

    // ==================== 构造函数 ====================
    /**
     * @brief 光标构造函数
     * 初始化：光标位置在 (0,0)，期望列 = 0
     */
    Caret::Caret() : m_pos{0, 0}, m_desiredCol(0) {}

    // ==================== 位置访问（Getter / Setter） ====================

    /**
     * @brief 获取当前光标完整位置（行+列）
     * @return CursorPos 结构体
     */
    CursorPos Caret::position() const { return m_pos; }

    /**
     * @brief 直接设置光标位置
     * @param line 目标行
     * @param col  目标列
     * 设置后自动更新“期望列”
     */
    void Caret::setPosition(int line, int col)
    {
        m_pos.line = line;
        m_pos.col = col;
        updateDesiredCol(); // 同步期望列
    }

    /** 获取当前光标所在行 */
    int Caret::line() const { return m_pos.line; }

    /** 获取当前光标所在列 */
    int Caret::col() const { return m_pos.col; }

    // ==================== 基本移动：上下左右、行首行尾 ====================

    /**
     * @brief 光标左移一格
     * @param buf 文本缓冲区（用于获取行长度）
     * 逻辑：
     * 1. 如果不在行首 → 列-1
     * 2. 如果在行首且不是第一行 → 跳到上一行的行尾
     */
    void Caret::moveLeft(const TextBuffer::Buffer &buf)
    {
        // 不在行首：直接左移
        if (m_pos.col > 0)
        {
            m_pos.col--;
        }
        // 在行首，但不是第一行：跳上一行末尾
        else if (m_pos.line > 0)
        {
            m_pos.line--;
            m_pos.col = buf.lineLength(m_pos.line);
        }
        updateDesiredCol(); // 移动后更新期望列
    }

    /**
     * @brief 光标右移一格
     * @param buf 文本缓冲区
     * 逻辑：
     * 1. 如果不在行尾 → 列+1
     * 2. 如果在行尾且不是最后一行 → 跳到下一行行首
     */
    void Caret::moveRight(const TextBuffer::Buffer &buf)
    {
        int len = buf.lineLength(m_pos.line);
        // 不在行尾：直接右移
        if (m_pos.col < len)
        {
            m_pos.col++;
        }
        // 行尾，且不是最后一行：跳下行行首
        else if (m_pos.line + 1 < buf.lineCount())
        {
            m_pos.line++;
            m_pos.col = 0;
        }
        updateDesiredCol();
    }

    /**
     * @brief 光标上移一行
     * @param buf 文本缓冲区
     * 核心特性：保持“期望列”，让光标尽量对齐
     * 逻辑：
     * 1. 行号-1
     * 2. 列 = 期望列（如果上一行够长），否则 = 上一行长度
     */
    void Caret::moveUp(const TextBuffer::Buffer &buf)
    {
        if (m_pos.line > 0)
        {
            m_pos.line--;
            int len = buf.lineLength(m_pos.line);
            // 关键：优先使用期望列，保证上下移动对齐
            m_pos.col = (m_desiredCol < len) ? m_desiredCol : len;
        }
        // 已经在第一行：不做处理
    }

    /**
     * @brief 光标下移一行
     * @param buf 文本缓冲区
     * 逻辑与上移完全一致：保持期望列
     */
    void Caret::moveDown(const TextBuffer::Buffer &buf)
    {
        if (m_pos.line + 1 < buf.lineCount())
        {
            m_pos.line++;
            int len = buf.lineLength(m_pos.line);
            m_pos.col = (m_desiredCol < len) ? m_desiredCol : len;
        }
    }

    /** 光标跳到当前行首（列=0） */
    void Caret::moveHome()
    {
        m_pos.col = 0;
        updateDesiredCol();
    }

    /** 光标跳到当前行尾 */
    void Caret::moveEnd(const TextBuffer::Buffer &buf)
    {
        m_pos.col = buf.lineLength(m_pos.line);
        updateDesiredCol();
    }

    /**
     * @brief 向上翻一页
     * @param buf 文本缓冲区
     * @param pageLines 一页显示多少行
     * 逻辑：行号 -= 一页行数 → 边界检查 → 保持期望列
     */
    void Caret::movePageUp(const TextBuffer::Buffer &buf, int pageLines)
    {
        m_pos.line -= pageLines;
        clamp(buf); // 强制把光标拉回有效范围
        int len = buf.lineLength(m_pos.line);
        m_pos.col = (m_desiredCol < len) ? m_desiredCol : len;
    }

    /**
     * @brief 向下翻一页
     * 逻辑同上
     */
    void Caret::movePageDown(const TextBuffer::Buffer &buf, int pageLines)
    {
        m_pos.line += pageLines;
        clamp(buf);
        int len = buf.lineLength(m_pos.line);
        m_pos.col = (m_desiredCol < len) ? m_desiredCol : len;
    }

    /** 跳到文档最开头 */
    void Caret::moveDocStart()
    {
        m_pos.line = 0;
        m_pos.col = 0;
        updateDesiredCol();
    }

    /** 跳到文档最后一行的末尾 */
    void Caret::moveDocEnd(const TextBuffer::Buffer &buf)
    {
        m_pos.line = buf.lineCount() - 1;
        m_pos.col = buf.lineLength(m_pos.line);
        updateDesiredCol();
    }

    // ==================== 高级移动：按单词跳转 ====================

    /**
     * @brief 判断一个字符是否是“单词分隔符”
     * 用于 Ctrl+左/右 按词跳转
     * @return true = 分隔符（空格、标点、符号）
     */
    bool Caret::isWordSeparator(wchar_t ch)
    {
        // 1. 空白字符
        if (ch == L' ' || ch == L'\t')
            return true;

        // 2. 英文常见标点符号
        if (ch == L'.' || ch == L',' || ch == L';' || ch == L':' ||
            ch == L'!' || ch == L'?' || ch == L'(' || ch == L')' ||
            ch == L'[' || ch == L']' || ch == L'{' || ch == L'}' ||
            ch == L'"' || ch == L'\'' || ch == L'<' || ch == L'>' ||
            ch == L'/' || ch == L'\\' || ch == L'|' || ch == L'@' ||
            ch == L'#' || ch == L'$' || ch == L'%' || ch == L'^' ||
            ch == L'&' || ch == L'*' || ch == L'+' || ch == L'-' ||
            ch == L'=' || ch == L'~' || ch == L'`')
        {
            return true;
        }

        // 3. 中文标点符号（CJK 标点）
        if (ch >= 0x3000 && ch <= 0x303F)
            return true;

        // 4. 全角符号
        if (ch >= 0xFF00 && ch <= 0xFFEF)
            return true;

        // 其他：字母、数字、中文 → 不是分隔符
        return false;
    }

    /**
     * @brief 光标向左跳一个单词（Ctrl+←）
     * 逻辑：
     * 1. 先跳过所有分隔符（空格/标点）
     * 2. 再跳过整个单词，停在单词开头
     * 3. 支持跨行跳转
     */
    void Caret::moveWordLeft(const TextBuffer::Buffer &buf)
    {
        // 第一步：跳过当前词后面的所有分隔符（空格、标点）
        while (m_pos.col > 0 || m_pos.line > 0)
        {
            if (m_pos.col > 0)
            {
                m_pos.col--;
            }
            else
            {
                m_pos.line--;
                m_pos.col = buf.lineLength(m_pos.line);
            }
            // 遇到非分隔符 → 停止
            if (!isWordSeparator(buf.getChar(m_pos.line, m_pos.col)))
                break;
        }

        // 第二步：向左跳过整个单词，停在单词开头
        while (m_pos.col > 0 || m_pos.line > 0)
        {
            if (m_pos.col > 0)
            {
                // 前一个字符是分隔符 → 到达词首
                if (isWordSeparator(buf.getChar(m_pos.line, m_pos.col - 1)))
                    break;
                m_pos.col--;
            }
            else
            {
                // 行首，上一行结尾是分隔符 → 停止
                if (m_pos.line > 0 &&
                    isWordSeparator(buf.getChar(m_pos.line - 1,
                                                buf.lineLength(m_pos.line - 1) - 1)))
                    break;
                // 否则跳上一行末尾
                m_pos.line--;
                m_pos.col = buf.lineLength(m_pos.line);
            }
        }

        updateDesiredCol();
    }

    /**
     * @brief 光标向右跳一个单词（Ctrl+→）
     * 逻辑：
     * 1. 先跳过当前单词
     * 2. 再跳过所有分隔符
     * 3. 停在下一个单词开头
     */
    void Caret::moveWordRight(const TextBuffer::Buffer &buf)
    {
        int totalLines = buf.lineCount();

        // 第一步：跳过当前整个单词
        while (m_pos.line < totalLines)
        {
            int len = buf.lineLength(m_pos.line);
            if (m_pos.col < len)
            {
                // 遇到分隔符 → 单词结束
                if (isWordSeparator(buf.getChar(m_pos.line, m_pos.col)))
                    break;
                m_pos.col++;
            }
            else
            {
                break; // 行尾退出
            }
        }

        // 第二步：跳过所有分隔符，停在下一个单词开头
        while (m_pos.line < totalLines)
        {
            int len = buf.lineLength(m_pos.line);
            if (m_pos.col < len)
            {
                // 遇到非分隔符 → 到达下一个单词开头
                if (!isWordSeparator(buf.getChar(m_pos.line, m_pos.col)))
                    break;
                m_pos.col++;
            }
            // 行尾，跳下行行首
            else if (m_pos.line + 1 < totalLines)
            {
                m_pos.line++;
                m_pos.col = 0;
            }
            else
            {
                break;
            }
        }

        clamp(buf);         // 边界检查
        updateDesiredCol(); // 更新期望列
    }

    // ==================== 边界检查（核心保障） ====================

    /**
     * @brief 强制把光标限制在文本有效范围内
     * 作用：防止光标跑到：
     * - 第一行之上
     * - 最后一行之下
     * - 某行行首之前
     * - 某行行尾之后
     */
    void Caret::clamp(const TextBuffer::Buffer &buf)
    {
        // 行范围：0 ~ 总行数-1
        if (m_pos.line < 0)
            m_pos.line = 0;
        int maxLine = buf.lineCount() - 1;
        if (m_pos.line > maxLine)
            m_pos.line = maxLine;

        // 列范围：0 ~ 当前行长度
        if (m_pos.col < 0)
            m_pos.col = 0;
        int maxCol = buf.lineLength(m_pos.line);
        if (m_pos.col > maxCol)
            m_pos.col = maxCol;

        updateDesiredCol();
    }

    /**
     * @brief 更新“期望列”
     * 作用：水平移动/行首尾跳转时，记录当前列
     * 上下移动时，优先回到这个列，让光标对齐
     */
    void Caret::updateDesiredCol()
    {
        m_desiredCol = m_pos.col;
    }

} // namespace Cursor 结束
