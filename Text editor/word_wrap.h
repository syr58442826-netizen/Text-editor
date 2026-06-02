/**
 * word_wrap.h - 自动换行计算
 *
 * 将逻辑行（TextBuffer 中的行）映射为视觉行（屏幕上显示的行）。
 * 当窗口宽度变化或文本内容变化时重新计算。
 * 中文可在任意字符间断行，英文在单词边界断行。
 */

#ifndef WORD_WRAP_H
#define WORD_WRAP_H

#include "config.h"
#include "font_manager.h"
#include "text_buffer.h"
#include <vector>

namespace WordWrap {

/**
 * 自动换行引擎
 *
 * 维护一个视觉行数组，每个视觉行指向来源逻辑行的一段字符范围。
 * 一个逻辑行可能对应 0 个（空行）或多个视觉行（折行）。
 */
class Engine {
public:
    Engine();

    // ========== 重新计算 ==========

    /**
     * 根据文本缓冲区和可用像素宽度重新计算所有视觉行
     * @param buf       文本缓冲区
     * @param fontMgr   字体管理器（用于测量文本宽度）
     * @param maxWidthPx 文本区域可用像素宽度
     */
    void recompute(const TextBuffer::Buffer& buf,
                   const FontManager::Manager& fontMgr,
                   int maxWidthPx);

    // ========== 查询 ==========

    /** 视觉行总数 */
    int visualLineCount() const;

    /** 获取第 visLine 个视觉行的信息 */
    const VisualLine& getVisualLine(int visLine) const;

    /** 将逻辑位置转换为视觉行索引 */
    int logicalToVisual(int line, int col) const;

    /** 将视觉行索引转换为逻辑位置 */
    CursorPos visualToLogical(int visLine, int col) const;

    /** 获取指定逻辑行的第一个视觉行索引 */
    int firstVisualLine(int logicalLine) const;

    /** 获取指定逻辑行的最后一个视觉行索引 */
    int lastVisualLine(int logicalLine) const;

private:
    std::vector<VisualLine> m_visLines;   // 所有视觉行
    int m_maxWidth = 0;                   // 上次计算的可用宽度

    /**
     * 计算从 startPos 开始能放入 maxWidthPx 的字符数
     * 优先在英文单词边界断行，中文可任意断行
     */
    int fitChars(const std::wstring& line, int startPos, int maxWidthPx,
                 const FontManager::Manager& fontMgr) const;
};

} // namespace WordWrap

#endif // WORD_WRAP_H
