/**
 * search_engine.h - 查找/替换引擎
 *
 * 使用 KMP (Knuth-Morris-Pratt) 算法实现高效的子字符串搜索。
 * 支持：
 * - 全文档搜索（返回所有匹配位置）
 * - 查找下一个/上一个（游标导航）
 * - 逐个替换和全部替换
 * - 大小写敏感/不敏感搜索
 */

#ifndef SEARCH_ENGINE_H
#define SEARCH_ENGINE_H

#include "config.h"
#include "text_buffer.h"
#include <string>
#include <vector>

namespace SearchEngine {

/**
 * KMP 搜索引擎
 *
 * 算法特点：
 * - 预处理模式串，构建 LPS（最长公共前后缀）数组
 * - O(n+m) 时间复杂度（n=文本长度, m=模式长度）
 * - 无回溯扫描，适合大文本
 */
class Engine {
public:
    Engine();

    // ========== 搜索 ==========

    /**
     * 在整个缓冲区中搜索所有匹配
     * @param buf       文本缓冲区
     * @param pattern   搜索模式串
     * @param caseSensitive 是否大小写敏感
     * @return 所有匹配结果列表
     */
    std::vector<SearchResult> findAll(const TextBuffer::Buffer& buf,
                                       const std::wstring& pattern,
                                       bool caseSensitive = true);

    /** 检查模式串是否有效（非空） */
    bool hasPattern() const;

    /** 获取当前模式串 */
    const std::wstring& getPattern() const;

    /** 获取匹配结果总数 */
    int resultCount() const;

    /** 获取当前高亮的匹配索引 */
    int currentIndex() const;

    // ========== 导航 ==========

    /**
     * 跳转到下一个匹配
     * @param cursorPos 当前光标位置（用于确定"下一个"的方向）
     * @return 下一个匹配的索引，或 -1
     */
    int findNext(const CursorPos& cursorPos);

    /**
     * 跳转到上一个匹配
     * @param cursorPos 当前光标位置
     * @return 上一个匹配的索引，或 -1
     */
    int findPrev(const CursorPos& cursorPos);

    /** 根据全局索引获取匹配结果 */
    const SearchResult& getResult(int index) const;

    /** 获取所有匹配结果 */
    const std::vector<SearchResult>& getResults() const;

    // ========== 替换 ==========

    /**
     * 替换当前高亮的匹配
     * @param buf         文本缓冲区
     * @param replacement 替换文本
     * @return 替换后的新光标位置
     */
    CursorPos replaceCurrent(TextBuffer::Buffer& buf,
                              const std::wstring& replacement);

    /**
     * 替换所有匹配
     * @param buf         文本缓冲区
     * @param replacement 替换文本
     * @return 替换次数
     */
    int replaceAll(TextBuffer::Buffer& buf,
                   const std::wstring& replacement);

    // ========== 设置 ==========

    /** 设置搜索模式串（重新搜索） */
    void setPattern(const TextBuffer::Buffer& buf,
                    const std::wstring& pattern,
                    bool caseSensitive = true);

    /** 清除搜索结果 */
    void clear();

private:
    std::wstring              m_pattern;       // 当前搜索模式
    std::vector<SearchResult> m_results;       // 所有匹配结果
    int                       m_currentIndex;  // 当前高亮的匹配索引
    bool                      m_caseSensitive; // 是否大小写敏感

    /** 计算 KMP 的 LPS 数组 */
    static std::vector<int> computeLPS(const std::wstring& pattern);

    /** 在单行中搜索所有匹配（KMP 算法） */
    static std::vector<int> kmpSearch(const std::wstring& text,
                                       const std::wstring& pattern,
                                       const std::vector<int>& lps);

    /** 忽略大小写的字符串比较 */
    static bool equalsIgnoreCase(wchar_t a, wchar_t b);
};

} // namespace SearchEngine

#endif // SEARCH_ENGINE_H
