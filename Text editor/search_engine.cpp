/**
 * search_engine.cpp - KMP 查找/替换引擎实现
 *
 * KMP 算法核心：
 * 1. computeLPS(): 计算 LPS 数组，lps[i] = pattern[0..i] 的最长真前缀且为后缀的长度
 * 2. kmpSearch():  使用 LPS 数组在文本中无回溯地搜索所有匹配
 */

#include "search_engine.h"

namespace SearchEngine {

// ==================== 构造 ====================

Engine::Engine() : m_currentIndex(-1), m_caseSensitive(true) {}

// ==================== 搜索 ====================

std::vector<SearchResult> Engine::findAll(const TextBuffer::Buffer& buf,
                                           const std::wstring& pattern,
                                           bool caseSensitive) {
    m_results.clear();
    m_currentIndex = -1;
    m_pattern      = pattern;
    m_caseSensitive = caseSensitive;

    if (pattern.empty()) return m_results;

    // 如果不区分大小写，将模式转为小写
    std::wstring searchPattern = pattern;
    if (!caseSensitive) {
        for (auto& ch : searchPattern) {
            ch = static_cast<wchar_t>(towlower(static_cast<wint_t>(ch)));
        }
    }

    std::vector<int> lps = computeLPS(searchPattern);

    // 逐行搜索
    for (int line = 0; line < buf.lineCount(); ++line) {
        std::wstring lineText = buf.getLine(line);
        if (!caseSensitive) {
            for (auto& ch : lineText) {
                ch = static_cast<wchar_t>(towlower(static_cast<wint_t>(ch)));
            }
        }

        std::vector<int> matches = kmpSearch(lineText, searchPattern, lps);
        for (int col : matches) {
            m_results.push_back({line, col, static_cast<int>(pattern.size())});
        }
    }

    return m_results;
}

bool Engine::hasPattern() const {
    return !m_pattern.empty();
}

const std::wstring& Engine::getPattern() const {
    return m_pattern;
}

int Engine::resultCount() const {
    return static_cast<int>(m_results.size());
}

int Engine::currentIndex() const {
    return m_currentIndex;
}

// ==================== 导航 ====================

int Engine::findNext(const CursorPos& cursorPos) {
    if (m_results.empty()) return -1;

    // 找到第一个在光标位置之后的匹配
    for (int i = 0; i < static_cast<int>(m_results.size()); ++i) {
        const auto& r = m_results[i];
        if (r.line > cursorPos.line ||
            (r.line == cursorPos.line && r.col >= cursorPos.col)) {
            m_currentIndex = i;
            return i;
        }
    }

    // 循环到开头
    if (!m_results.empty()) {
        m_currentIndex = 0;
        return 0;
    }
    return -1;
}

int Engine::findPrev(const CursorPos& cursorPos) {
    if (m_results.empty()) return -1;

    // 从后往前找第一个在光标位置之前的匹配
    for (int i = static_cast<int>(m_results.size()) - 1; i >= 0; --i) {
        const auto& r = m_results[i];
        CursorPos matchEnd{r.line, r.col + r.length};
        if (matchEnd.line < cursorPos.line ||
            (matchEnd.line == cursorPos.line && matchEnd.col <= cursorPos.col)) {
            m_currentIndex = i;
            return i;
        }
    }

    // 循环到末尾
    if (!m_results.empty()) {
        m_currentIndex = static_cast<int>(m_results.size()) - 1;
        return m_currentIndex;
    }
    return -1;
}

const SearchResult& Engine::getResult(int index) const {
    static SearchResult empty;
    if (index < 0 || index >= static_cast<int>(m_results.size())) return empty;
    return m_results[index];
}

const std::vector<SearchResult>& Engine::getResults() const {
    return m_results;
}

// ==================== 替换 ====================

CursorPos Engine::replaceCurrent(TextBuffer::Buffer& buf,
                                  const std::wstring& replacement) {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_results.size())) {
        return {0, 0};
    }

    const SearchResult& sr = m_results[m_currentIndex];

    // 删除原文本，插入替换文本
    CursorPos start{sr.line, sr.col};
    CursorPos end{sr.line, sr.col + sr.length};
    buf.deleteRange(start, end);
    buf.insertText(sr.line, sr.col, replacement);

    // 更新后续匹配的位置（因为行可能已经改变）
    int oldLen = sr.length;
    int newLen = static_cast<int>(replacement.size());
    int delta   = newLen - oldLen;

    // 更新当前结果
    m_results[m_currentIndex].length = newLen;

    // 更新后续同行的结果偏移
    for (size_t i = m_currentIndex + 1; i < m_results.size(); ++i) {
        if (m_results[i].line == sr.line) {
            m_results[i].col += delta;
        }
    }

    CursorPos newPos{sr.line, sr.col + newLen};
    return newPos;
}

int Engine::replaceAll(TextBuffer::Buffer& buf,
                        const std::wstring& replacement) {
    if (m_results.empty()) return 0;

    int count = 0;
    // 从后往前替换，避免位置偏移问题
    for (int i = static_cast<int>(m_results.size()) - 1; i >= 0; --i) {
        const SearchResult& sr = m_results[i];
        CursorPos start{sr.line, sr.col};
        CursorPos end{sr.line, sr.col + sr.length};
        buf.deleteRange(start, end);
        buf.insertText(sr.line, sr.col, replacement);
        ++count;
    }

    // 重新搜索以更新结果
    findAll(buf, m_pattern, m_caseSensitive);
    return count;
}

// ==================== 设置 ====================

void Engine::setPattern(const TextBuffer::Buffer& buf,
                         const std::wstring& pattern,
                         bool caseSensitive) {
    findAll(buf, pattern, caseSensitive);
}

void Engine::clear() {
    m_pattern.clear();
    m_results.clear();
    m_currentIndex = -1;
}

// ==================== KMP 算法核心 ====================

std::vector<int> Engine::computeLPS(const std::wstring& pattern) {
    int m = static_cast<int>(pattern.size());
    std::vector<int> lps(m, 0);

    int len = 0; // 当前最长公共前后缀长度
    int i   = 1;

    while (i < m) {
        if (pattern[i] == pattern[len]) {
            lps[i++] = ++len;
        } else if (len != 0) {
            len = lps[len - 1]; // 回退到前一个可能的匹配长度
        } else {
            lps[i++] = 0;
        }
    }

    return lps;
}

std::vector<int> Engine::kmpSearch(const std::wstring& text,
                                    const std::wstring& pattern,
                                    const std::vector<int>& lps) {
    std::vector<int> matches;
    int n = static_cast<int>(text.size());
    int m = static_cast<int>(pattern.size());

    if (m == 0) return matches;

    int i = 0; // text 索引
    int j = 0; // pattern 索引

    while (i < n) {
        if (text[i] == pattern[j]) {
            ++i;
            ++j;
        }

        if (j == m) {
            // 找到一个匹配
            matches.push_back(i - j);
            j = lps[j - 1];
        } else if (i < n && text[i] != pattern[j]) {
            if (j != 0) {
                j = lps[j - 1];
            } else {
                ++i;
            }
        }
    }

    return matches;
}

bool Engine::equalsIgnoreCase(wchar_t a, wchar_t b) {
    return towlower(static_cast<wint_t>(a)) == towlower(static_cast<wint_t>(b));
}

} // namespace SearchEngine
