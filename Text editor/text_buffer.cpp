/**
 * text_buffer.cpp - 文本缓冲区实现
 *
 * 核心数据模型：使用 vector<wstring> 按行存储文本。
 * 所有编辑操作返回后，缓冲区保持一致性。
 */

#include "text_buffer.h"
#include <algorithm>

namespace TextBuffer {

// ==================== 构造 ====================

Buffer::Buffer() {
    // 保证缓冲区至少有一行（空行），简化边界处理
    m_lines.push_back(L"");
}

// ==================== 基本查询 ====================

int Buffer::lineCount() const {
    return static_cast<int>(m_lines.size());
}

int Buffer::lineLength(int line) const {
    if (line < 0 || line >= static_cast<int>(m_lines.size())) return 0;
    return static_cast<int>(m_lines[line].size());
}

const std::wstring& Buffer::getLine(int line) const {
    ensureLine(line);
    return m_lines[line];
}

wchar_t Buffer::getChar(int line, int col) const {
    if (line < 0 || line >= static_cast<int>(m_lines.size())) return L'\0';
    if (col < 0 || col >= static_cast<int>(m_lines[line].size())) return L'\0';
    return m_lines[line][col];
}

bool Buffer::isEmpty() const {
    return m_lines.size() == 1 && m_lines[0].empty();
}

int Buffer::totalChars() const {
    int count = 0;
    for (const auto& line : m_lines) {
        count += static_cast<int>(line.size());
    }
    // 每个换行符也算一个字符
    count += static_cast<int>(m_lines.size()) - 1;
    return count;
}

// ==================== 修改标记 ====================

bool Buffer::isModified() const {
    return m_modified;
}

void Buffer::setModified(bool modified) {
    m_modified = modified;
}

// ==================== 编辑操作 ====================

void Buffer::insertChar(int line, int col, wchar_t ch) {
    ensureLine(line);

    if (ch == L'\r') return; // 忽略回车符

    if (col < 0) col = 0;
    if (col > static_cast<int>(m_lines[line].size())) {
        col = static_cast<int>(m_lines[line].size());
    }

    m_lines[line].insert(col, 1, ch);
    m_modified = true;
}

void Buffer::deleteForward(int line, int col) {
    if (line < 0 || line >= static_cast<int>(m_lines.size())) return;

    if (col >= 0 && col < static_cast<int>(m_lines[line].size())) {
        // 删除行内字符
        m_lines[line].erase(col, 1);
        m_modified = true;
    } else if (col >= static_cast<int>(m_lines[line].size()) &&
               line + 1 < static_cast<int>(m_lines.size())) {
        // 光标在行尾：删除换行符（与下一行合并）
        deleteNewline(line);
    }
}

void Buffer::deleteBackward(int line, int col) {
    if (line < 0 || line >= static_cast<int>(m_lines.size())) return;

    if (col > 0) {
        // 删除行内前一个字符
        m_lines[line].erase(col - 1, 1);
        m_modified = true;
    } else if (line > 0) {
        // 光标在行首：删除前一个换行符（与上一行合并）
        int prevLen = static_cast<int>(m_lines[line - 1].size());
        m_lines[line - 1] += m_lines[line];
        m_lines.erase(m_lines.begin() + line);
        m_modified = true;
    }
}

void Buffer::insertNewline(int line, int col) {
    ensureLine(line);

    if (col < 0) col = 0;
    if (col > static_cast<int>(m_lines[line].size())) {
        col = static_cast<int>(m_lines[line].size());
    }

    // 将当前行从 col 处拆分为两行
    std::wstring tail = m_lines[line].substr(col);
    m_lines[line].erase(col);
    m_lines.insert(m_lines.begin() + line + 1, tail);
    m_modified = true;
}

void Buffer::deleteNewline(int line) {
    // 将 line 和 line+1 合并
    if (line < 0 || line + 1 >= static_cast<int>(m_lines.size())) return;

    m_lines[line] += m_lines[line + 1];
    m_lines.erase(m_lines.begin() + line + 1);
    m_modified = true;
}

void Buffer::deleteRange(const CursorPos& start, const CursorPos& end) {
    if (start.line == end.line) {
        // 同一行内的删除
        if (start.line >= 0 && start.line < static_cast<int>(m_lines.size())) {
            int len = end.col - start.col;
            if (len > 0) {
                m_lines[start.line].erase(start.col, len);
                m_modified = true;
            }
        }
    } else {
        // 跨行删除
        int sLine = start.line;
        int eLine = end.line;

        // 保留起始行的前半部分和结束行的后半部分
        if (sLine >= 0 && sLine < static_cast<int>(m_lines.size())) {
            m_lines[sLine].erase(start.col);
        }
        if (eLine >= 0 && eLine < static_cast<int>(m_lines.size())) {
            m_lines[sLine] += m_lines[eLine].substr(end.col);
        }

        // 删除中间所有行
        if (eLine >= sLine) {
            m_lines.erase(m_lines.begin() + sLine + 1,
                          m_lines.begin() + eLine + 1);
        }
        m_modified = true;
    }
}

void Buffer::insertText(int line, int col, const std::wstring& text) {
    if (text.empty()) return;

    // 将文本按换行符分割
    std::vector<std::wstring> newLines;
    std::wstring currentLine;
    for (wchar_t ch : text) {
        if (ch == L'\n') {
            newLines.push_back(currentLine);
            currentLine.clear();
        } else if (ch != L'\r') {
            currentLine += ch;
        }
    }
    newLines.push_back(currentLine);

    if (newLines.size() == 1) {
        // 单行插入：直接插入到当前行
        ensureLine(line);
        if (col < 0) col = 0;
        if (col > static_cast<int>(m_lines[line].size())) {
            col = static_cast<int>(m_lines[line].size());
        }
        m_lines[line].insert(col, newLines[0]);
    } else {
        // 多行插入：拆分当前行，插入新行
        ensureLine(line);
        if (col < 0) col = 0;
        if (col > static_cast<int>(m_lines[line].size())) {
            col = static_cast<int>(m_lines[line].size());
        }

        std::wstring tail = m_lines[line].substr(col);
        m_lines[line].erase(col);

        // 第一行追加到当前行后半部分
        newLines[0] = m_lines[line] + newLines[0];
        // 最后一行加上原行后半部分
        newLines.back() += tail;

        // 替换当前行并插入其余行
        m_lines[line] = newLines[0];
        for (size_t i = 1; i < newLines.size(); ++i) {
            m_lines.insert(m_lines.begin() + line + static_cast<int>(i),
                           newLines[i]);
        }
    }
    m_modified = true;
}

std::wstring Buffer::getRange(const CursorPos& start, const CursorPos& end) const {
    if (start.line == end.line) {
        // 同行范围
        if (start.line >= 0 && start.line < static_cast<int>(m_lines.size())) {
            int len = end.col - start.col;
            if (len > 0) {
                return m_lines[start.line].substr(start.col, len);
            }
        }
        return L"";
    }

    // 跨行范围
    std::wstring result;
    for (int i = start.line; i <= end.line; ++i) {
        if (i < 0 || i >= static_cast<int>(m_lines.size())) break;

        int beginCol = (i == start.line) ? start.col : 0;
        int endCol = (i == end.line) ? end.col
                                     : static_cast<int>(m_lines[i].size());

        if (beginCol < endCol) {
            result += m_lines[i].substr(beginCol, endCol - beginCol);
        }
        if (i < end.line) {
            result += L'\n';
        }
    }
    return result;
}

// ==================== 全文操作 ====================

void Buffer::clear() {
    m_lines.clear();
    m_lines.push_back(L"");
    m_modified = false;
}

void Buffer::setLines(const std::vector<std::wstring>& lines) {
    m_lines = lines;
    if (m_lines.empty()) {
        m_lines.push_back(L"");
    }
    m_modified = false;
}

const std::vector<std::wstring>& Buffer::getLines() const {
    return m_lines;
}

// ==================== 行操作 ====================

std::wstring Buffer::getLineTail(int line, int col) const {
    if (line < 0 || line >= static_cast<int>(m_lines.size())) return L"";
    if (col < 0 || col > static_cast<int>(m_lines[line].size())) return L"";
    return m_lines[line].substr(col);
}

void Buffer::setLine(int line, const std::wstring& text) {
    ensureLine(line);
    m_lines[line] = text;
    m_modified = true;
}

// ==================== 内部辅助 ====================

void Buffer::ensureLine(int line) const {
    // const_cast 用于内部便利：允许 const 查询方法也能调用 ensureLine
    // 实际上只会在非 const 方法中调用，但声明为 const 是为了在 getLine 中使用
    while (line >= static_cast<int>(m_lines.size())) {
        const_cast<std::vector<std::wstring>&>(m_lines).push_back(L"");
    }
}

} // namespace TextBuffer
