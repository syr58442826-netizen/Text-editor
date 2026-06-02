/**
 * renderer.h - 文本渲染器
 *
 * 负责所有屏幕绘制工作：
 * - 背景、行号栏、文本内容
 * - 选择高亮、搜索高亮
 * - 光标闪烁
 * - 滚动条
 * - 十六进制模式
 * - 搜索/替换输入框
 */

#ifndef RENDERER_H
#define RENDERER_H

#include "config.h"
#include "cursor.h"
#include "font_manager.h"
#include "selection.h"
#include "text_buffer.h"
#include "word_wrap.h"
#include <SDL2/SDL.h>
#include <string>

namespace Renderer {

/**
 * 渲染器 - 将所有模型状态绘制到屏幕上
 *
 * 不持有任何模型数据，通过参数接收需要的状态。
 * 每帧调用 render() 完成一次完整的屏幕绘制。
 */
class View {
public:
    /** 构造函数：接收 SDL 渲染器和窗口指针 */
    View(SDL_Renderer* renderer, SDL_Window* window);

    // ========== 主渲染入口 ==========

    /**
     * 渲染完整的一帧
     * @param buf           文本缓冲区
     * @param cursor        光标
     * @param selection     选择管理器
     * @param wordWrap      自动换行引擎
     * @param fontMgr       字体管理器
     * @param searchResults 搜索结果列表
     * @param currentSearch 当前高亮的搜索索引
     * @param scrollY       垂直滚动偏移（像素）
     * @param scrollX       水平滚动偏移（像素）
     * @param mode          编辑器模式（文本/十六进制）
     * @param encoding      当前文件编码
     * @param wordCount     字数统计
     * @param showSearchInput  是否显示搜索输入框
     * @param searchInputText  搜索输入框内容
     * @param statusText    状态栏文本
     */
    void render(const TextBuffer::Buffer& buf,
                const Cursor::Caret& cursor,
                const Selection::Manager& selection,
                const WordWrap::Engine& wordWrap,
                const FontManager::Manager& fontMgr,
                const std::vector<SearchResult>& searchResults,
                int currentSearch,
                int scrollY, int scrollX,
                int cursorPixelX,
                EditorMode mode,
                Encoding encoding,
                int wordCount,
                int totalChars,
                bool showSearchInput,
                const std::wstring& searchInputText,
                const std::string& statusText,
                const std::wstring& imeComposition = L"",
                const std::vector<std::wstring>& candidateList = {},
                int candidateSel = 0,
                int candidatePageStart = 0);

    // ========== 查询 ==========

    /** 获取文本区域可用宽度（窗口宽 - 行号栏 - 滚动条） */
    int getTextAreaWidth() const;

    /** 获取文本区域可用高度（窗口高 - 状态栏） */
    int getTextAreaHeight() const;

    /** 获取当前窗口宽度 */
    int getWindowWidth() const;

    /** 获取当前窗口高度 */
    int getWindowHeight() const;

    /** 获取一页能显示的行数 */
    int getPageLines(const FontManager::Manager& fontMgr) const;

    /** 强制光标闪烁可见（任何操作后重置） */
    void resetCursorBlink();

    /** 设置文字颜色 */
    void setTextColor(SDL_Color color);

    /** 设置背景颜色 */
    void setBackgroundColor(SDL_Color color);

private:
    SDL_Renderer* m_renderer;
    SDL_Window*   m_window;

    // 文字颜色配置
    SDL_Color m_textColor   = COLOR_TEXT;
    SDL_Color m_bgColor     = COLOR_BG;

    // --- 绘制子步骤 ---
    void drawBackground();
    void drawLineNumbers(const WordWrap::Engine& wordWrap,
                         const FontManager::Manager& fontMgr,
                         int scrollY);
    void drawTextContent(const TextBuffer::Buffer& buf,
                         const WordWrap::Engine& wordWrap,
                         const FontManager::Manager& fontMgr,
                         const Selection::Manager& selection,
                         const std::vector<SearchResult>& searchResults,
                         int currentSearch,
                         int scrollY, int scrollX);
    void drawCursor(const Cursor::Caret& cursor,
                    const WordWrap::Engine& wordWrap,
                    const FontManager::Manager& fontMgr,
                    int cursorPixelX,
                    int scrollY, int scrollX);
    void drawScrollBar(const WordWrap::Engine& wordWrap,
                       const FontManager::Manager& fontMgr,
                       int scrollY, int scrollX, int maxScrollX);
    void drawStatusBar(const std::string& statusText,
                       const FontManager::Manager& fontMgr);
    void drawSearchInput(const std::wstring& searchInputText,
                         const FontManager::Manager& fontMgr);
    void drawHexView(const TextBuffer::Buffer& buf,
                     const FontManager::Manager& fontMgr,
                     int scrollY);

    // --- 辅助 ---
    int pixelXToCol(const std::wstring& line, int pixelX,
                    const FontManager::Manager& fontMgr) const;
    int getMaxScrollY(const WordWrap::Engine& wordWrap,
                      const FontManager::Manager& fontMgr) const;
};

} // namespace Renderer

#endif // RENDERER_H
