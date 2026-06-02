/**
 * selection.cpp - 文本选择管理实现
 *
 * 锚点-光标模型：锚点是选择开始的固定位置，光标端是当前移动位置。
 * getOrderedRange 保证返回 (min, max) 的有序范围。
 */

#include "selection.h"
#include <algorithm>

namespace Selection {

// ==================== 构造 ====================

Manager::Manager() : m_anchor{0, 0}, m_cursor{0, 0}, m_active(false) {}

// ==================== 选择状态 ====================

bool Manager::hasSelection() const {
    if (!m_active) return false;
    return !(m_anchor == m_cursor);
}

void Manager::clear() {
    m_active = false;
}

CursorPos Manager::anchor() const {
    return m_anchor;
}

// ==================== 选择操作 ====================

void Manager::start(const CursorPos& pos) {
    m_anchor = pos;
    m_cursor = pos;
    m_active = true;
}

void Manager::extend(const CursorPos& pos) {
    if (!m_active) {
        start(pos);
        return;
    }
    m_cursor = pos;
}

void Manager::selectAll(const TextBuffer::Buffer& buf) {
    m_anchor.line = 0;
    m_anchor.col  = 0;
    m_cursor.line = buf.lineCount() - 1;
    m_cursor.col  = buf.lineLength(m_cursor.line);
    m_active = true;
}

// ==================== 范围查询 ====================

void Manager::getOrderedRange(CursorPos& start, CursorPos& end) const {
    if (!m_active) {
        start = m_anchor;
        end   = m_anchor;
        return;
    }

    if (m_anchor.line < m_cursor.line ||
        (m_anchor.line == m_cursor.line && m_anchor.col <= m_cursor.col)) {
        start = m_anchor;
        end   = m_cursor;
    } else {
        start = m_cursor;
        end   = m_anchor;
    }
}

std::wstring Manager::getSelectedText(const TextBuffer::Buffer& buf) const {
    if (!hasSelection()) return L"";

    CursorPos start, end;
    getOrderedRange(start, end);
    return buf.getRange(start, end);
}

void Manager::deleteSelected(TextBuffer::Buffer& buf) {
    if (!hasSelection()) return;

    CursorPos start, end;
    getOrderedRange(start, end);
    buf.deleteRange(start, end);
    clear();
}

// ==================== 命中测试 ====================

bool Manager::contains(int line, int col) const {
    if (!hasSelection()) return false;

    CursorPos start, end;
    getOrderedRange(start, end);

    if (line < start.line || line > end.line) return false;
    if (line == start.line && col < start.col) return false;
    if (line == end.line && col >= end.col) return false;
    return true;
}

bool Manager::overlaps(int line, int startCol, int endCol) const {
    if (!hasSelection()) return false;

    CursorPos selStart, selEnd;
    getOrderedRange(selStart, selEnd);

    if (line < selStart.line || line > selEnd.line) return false;

    int s = (line == selStart.line) ? selStart.col : 0;
    int e = (line == selEnd.line) ? selEnd.col : 999999; // 大数代表行尾

    // 两个区间 [s, e) 和 [startCol, endCol) 是否有交集
    return s < endCol && e > startCol;
}

void Manager::getSelectionForLine(int line, int& selStart, int& selEnd) const {
    selStart = -1;
    selEnd   = -1;

    if (!hasSelection()) return;

    CursorPos start, end;
    getOrderedRange(start, end);

    if (line < start.line || line > end.line) return;

    if (line == start.line) selStart = start.col;
    else                     selStart = 0;

    if (line == end.line) selEnd = end.col;
    else                  selEnd = 999999; // 代表行尾
}

} // namespace Selection
