/**
 * word_wrap.cpp - 自动换行计算实现
 *
 * 断行策略：
 * 1. 测量累积字符宽度，找到像素极限位置
 * 2. 从极限位置回退寻找最佳断点：
 *    - 空格后断行（英文单词边界）
 *    - CJK 字符前或后断行（中文可在任意位置断行）
 *    - 如无更优断点，在极限位置硬断行
 */

#include "word_wrap.h"

namespace WordWrap {

// ==================== 构造 ====================

Engine::Engine() = default;

// ==================== 重新计算 ====================

void Engine::recompute(const TextBuffer::Buffer& buf,
                       const FontManager::Manager& fontMgr,
                       int maxWidthPx) {
    m_visLines.clear();
    m_maxWidth = maxWidthPx;

    if (maxWidthPx <= 0) return;

    for (int i = 0; i < buf.lineCount(); ++i) {
        const std::wstring& line = buf.getLine(i);

        if (line.empty()) {
            // 空行占一个视觉行
            m_visLines.push_back({i, 0, 0});
            continue;
        }

        int pos = 0;
        int lineLen = static_cast<int>(line.size());

        while (pos < lineLen) {
            int count = fitChars(line, pos, maxWidthPx, fontMgr);
            if (count <= 0) count = 1; // 至少一个字，防止死循环
            m_visLines.push_back({i, pos, count});
            pos += count;
        }
    }
}

// ==================== 查询 ====================

int Engine::visualLineCount() const {
    return static_cast<int>(m_visLines.size());
}

const VisualLine& Engine::getVisualLine(int visLine) const {
    // 静态空行作为越界返回值
    static VisualLine emptyVL;
    if (visLine < 0 || visLine >= static_cast<int>(m_visLines.size())) {
        return emptyVL;
    }
    return m_visLines[visLine];
}

int Engine::logicalToVisual(int line, int col) const {
    // 遍历视觉行，找到包含 (line, col) 的那一行
    for (int i = 0; i < static_cast<int>(m_visLines.size()); ++i) {
        const auto& vl = m_visLines[i];
        if (vl.srcLine == line) {
            if (col >= vl.startCol && col <= vl.startCol + vl.charCount) {
                return i;
            }
        }
        // 如果逻辑行匹配但列在之后，继续找（可能是该行的后续视觉行）
        // 如果已经超过了目标行，就返回该行的第一个视觉行
        if (vl.srcLine > line) {
            return i > 0 ? i - 1 : 0;
        }
    }
    return visualLineCount() - 1;
}

CursorPos Engine::visualToLogical(int visLine, int col) const {
    CursorPos pos{0, 0};
    if (visLine < 0 || visLine >= static_cast<int>(m_visLines.size())) {
        return pos;
    }

    const auto& vl = m_visLines[visLine];
    pos.line = vl.srcLine;

    if (col < 0) col = 0;
    if (col > vl.charCount) col = vl.charCount;
    pos.col = vl.startCol + col;

    return pos;
}

int Engine::firstVisualLine(int logicalLine) const {
    for (int i = 0; i < static_cast<int>(m_visLines.size()); ++i) {
        if (m_visLines[i].srcLine >= logicalLine) return i;
    }
    return visualLineCount() - 1;
}

int Engine::lastVisualLine(int logicalLine) const {
    int last = -1;
    for (int i = 0; i < static_cast<int>(m_visLines.size()); ++i) {
        if (m_visLines[i].srcLine == logicalLine) last = i;
        if (m_visLines[i].srcLine > logicalLine) break;
    }
    return last;
}

// ==================== 内部辅助 ====================

int Engine::fitChars(const std::wstring& line, int startPos, int maxWidthPx,
                     const FontManager::Manager& fontMgr) const {
    int lineLen = static_cast<int>(line.size());
    if (startPos >= lineLen) return 0;

    int cumWidth = 0;
    int breakPos = startPos;
    int lastSpace = -1; // 最后一个空格的位置

    for (int i = startPos; i < lineLen; ++i) {
        int charW = fontMgr.measureCharWidth(line[i]);
        cumWidth += charW;

        if (line[i] == L' ' || line[i] == L'\t') {
            lastSpace = i;
        }

        if (cumWidth > maxWidthPx) {
            // 超过了可用宽度
            if (lastSpace >= startPos) {
                // 有空格：在空格后断行
                breakPos = lastSpace + 1;
            } else {
                // 无空格：在当前字符处断行（CJK 友好）
                breakPos = i;
            }
            break;
        }
        breakPos = i + 1;
    }

    int count = breakPos - startPos;
    return (count > 0) ? count : 1;
}

} // namespace WordWrap
