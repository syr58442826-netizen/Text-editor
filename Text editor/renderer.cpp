/**
 * renderer.cpp - 文本渲染器实现
 *
 * 完整的绘制管线：背景 → 行号 → 文本(含选择和搜索高亮) → 光标 → 滚动条 → 状态栏。
 * 每帧重绘全部内容，不使用纹理缓存。
 */

#include "renderer.h"
#include <windows.h> // Windows API：宽字符转UTF8、系统功能
#include <algorithm>
#include <cstdio>  // C 标准IO：snprintf 格式化字符串
#include <sstream> // 字符串流（本文件未直接使用，保留依赖）

// 所有渲染功能都放在 Renderer 命名空间，避免命名冲突
namespace Renderer
{

    // ==================== 构造函数 ====================
    // 构造函数：初始化渲染器指针和窗口指针
    View::View(SDL_Renderer *r, SDL_Window *w) : m_renderer(r), m_window(w) {}

    // ==================== 主渲染入口 ====================
    /**
     * @brief 编辑器一帧的完整渲染流程（每帧调用一次）
     * 按照固定层级绘制：背景→行号→文本→光标→滚动条→状态栏→搜索框
     * @param buf 文本缓冲区（存储所有文本内容）
     * @param cursor 光标对象
     * @param selection 文本选择管理器
     * @param wordWrap 自动换行引擎（处理视觉行）
     * @param fontMgr 字体管理器
     * @param searchResults 搜索结果列表
     * @param currentSearch 当前选中的搜索结果索引
     * @param scrollY 垂直滚动像素偏移
     * @param scrollX 水平滚动像素偏移
     * @param cursorPixelX 光标像素X坐标
     * @param mode 编辑器模式（普通文本/十六进制）
     * @param encoding 编码（未使用）
     * @param wordCount 单词数（未使用）
     * @param totalChars 总字符数（未使用）
     * @param showSearchInput 是否显示搜索输入框
     * @param searchInputText 搜索框输入的文字
     * @param statusText 状态栏显示文字
     */
    void View::render(const TextBuffer::Buffer &buf,
                      const Cursor::Caret &cursor,
                      const Selection::Manager &selection,
                      const WordWrap::Engine &wordWrap,
                      const FontManager::Manager &fontMgr,
                      const std::vector<SearchResult> &searchResults,
                      int currentSearch,
                      int scrollY, int scrollX,
                      int cursorPixelX,
                      EditorMode mode,
                      Encoding /*encoding*/,
                      int /*wordCount*/,
                      int /*totalChars*/,
                      bool showSearchInput,
                      const std::wstring &searchInputText,
                      const std::string &statusText,
                      const std::wstring &imeComposition,
                      const std::vector<std::wstring> &candidateList,
                      int candidateSel,
                      int /*candidatePageStart*/)
    {

        // 1. 绘制纯色背景（清空上一帧画面）
        drawBackground();

        // 2. 判断模式：十六进制视图 / 普通文本视图
        if (mode == EditorMode::HEX)
        {
            // 绘制十六进制编辑器界面
            drawHexView(buf, fontMgr, scrollY);
        }
        else
        {
            // 计算最大水平滚动距离（用于水平滚动条）
            int textAreaW = getTextAreaWidth();
            int maxLineW = 0;
            // 遍历所有逻辑行，找到像素宽度最大的行
            for (int i = 0; i < buf.lineCount(); ++i) {
                int w = fontMgr.measureTextWidth(buf.getLine(i));
                if (w > maxLineW) maxLineW = w;
            }
            int maxScrollX = (maxLineW > textAreaW) ? (maxLineW - textAreaW) : 0;

            // 普通文本模式：按顺序绘制所有元素
            // drawLineNumbers(wordWrap, fontMgr, scrollY);    // 行号（已禁用）
            drawTextContent(buf, wordWrap, fontMgr, selection, // 文本内容+高亮
                            searchResults, currentSearch, scrollY, scrollX);
            // 如果有 IME 组合文字（中文输入法拼音阶段），绘制下划线预览
            if (!imeComposition.empty()) {
                int lineH = fontMgr.getLineHeight();
                int visLine = wordWrap.logicalToVisual(cursor.line(), cursor.col());
                int screenY = visLine * lineH - scrollY;
                int textX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT - scrollX;

                // 宽字符 → UTF8
                int utf8Len = WideCharToMultiByte(CP_UTF8, 0, imeComposition.c_str(), -1,
                                                  nullptr, 0, nullptr, nullptr);
                std::string utf8Comp(utf8Len > 0 ? utf8Len - 1 : 0, '\0');
                if (utf8Len > 1) {
                    WideCharToMultiByte(CP_UTF8, 0, imeComposition.c_str(), -1,
                                        &utf8Comp[0], utf8Len, nullptr, nullptr);
                    utf8Comp.resize(utf8Len - 1);
                }

                // 绘制组合文字（用淡色/下划线表示还在输入中）
                SDL_Color compColor = {180, 180, 250, 255}; // 浅蓝紫色
                SDL_Surface* surf = TTF_RenderUTF8_Blended(fontMgr.getFont(), utf8Comp.c_str(), compColor);
                if (surf) {
                    SDL_Texture* tex = SDL_CreateTextureFromSurface(m_renderer, surf);
                    int compX = textX + (cursorPixelX - Config::LINE_NUMBER_WIDTH - Config::TEXT_MARGIN_LEFT);
                    SDL_Rect dst = {compX, screenY, surf->w, surf->h};
                    SDL_RenderCopy(m_renderer, tex, nullptr, &dst);

                    // 在组合文字下方画一条细线（表示 IME 组合中的状态）
                    SDL_SetRenderDrawColor(m_renderer, 180, 180, 250, 255);
                    SDL_RenderDrawLine(m_renderer, compX, screenY + surf->h - 1,
                                       compX + surf->w, screenY + surf->h - 1);

                    SDL_DestroyTexture(tex);
                    SDL_FreeSurface(surf);
                }

                // ========== 绘制 IME 候选字列表 ==========
                // 自己从 Windows IME 读取候选字并绘制，不依赖 SDL2（SDL2 候选窗口有 bug）
                if (!candidateList.empty()) {
                    // 候选框位置：光标下方一行
                    int boxY = screenY + lineH + 2;
                    int textX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT - scrollX;
                    int boxX = textX + (cursorPixelX - Config::LINE_NUMBER_WIDTH - Config::TEXT_MARGIN_LEFT);

                    // 先计算候选框总宽度
                    int totalW = 12; // 左右 padding
                    for (size_t i = 0; i < candidateList.size(); ++i) {
                        int w = 0, h = 0;
                        // 候选字前加序号
                        std::wstring numStr = std::to_wstring(i + 1) + L".";
                        fontMgr.measureTextSize(numStr + candidateList[i], w, h);
                        totalW += w + 10; // 每个候选字之间 10px 间距
                    }

                    // 候选框高度
                    int boxH = lineH + 8;

                    // 如果候选框超出窗口右边界，向左移
                    int winW = getWindowWidth();
                    if (boxX + totalW > winW - 10) {
                        boxX = winW - totalW - 10;
                    }
                    if (boxX < 5) boxX = 5;

                    // 绘制候选框背景（深色半透明）
                    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
                    SDL_SetRenderDrawColor(m_renderer, 40, 40, 50, 230);
                    SDL_Rect boxBg = {boxX, boxY, totalW, boxH};
                    SDL_RenderFillRect(m_renderer, &boxBg);

                    // 绘制候选框边框
                    SDL_SetRenderDrawColor(m_renderer, 100, 100, 140, 255);
                    SDL_RenderDrawRect(m_renderer, &boxBg);

                    // 逐个绘制候选字
                    int curX = boxX + 6;
                    for (size_t i = 0; i < candidateList.size(); ++i) {
                        std::wstring numStr = std::to_wstring(i + 1) + L".";
                        std::wstring displayStr = numStr + candidateList[i];

                        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, displayStr.c_str(), -1,
                                                          nullptr, 0, nullptr, nullptr);
                        std::string utf8Disp(utf8Len > 0 ? utf8Len - 1 : 0, '\0');
                        if (utf8Len > 1) {
                            WideCharToMultiByte(CP_UTF8, 0, displayStr.c_str(), -1,
                                                &utf8Disp[0], utf8Len, nullptr, nullptr);
                            utf8Disp.resize(utf8Len - 1);
                        }

                        // 当前选中的候选字用高亮色
                        SDL_Color candColor = ((int)i == candidateSel)
                            ? Config::MakeColor(255, 255, 100, 255)   // 选中：亮黄色
                            : Config::MakeColor(220, 220, 240, 255);  // 未选中：浅灰白

                        SDL_Surface* cs = TTF_RenderUTF8_Blended(fontMgr.getFont(), utf8Disp.c_str(), candColor);
                        if (cs) {
                            SDL_Texture* ct = SDL_CreateTextureFromSurface(m_renderer, cs);
                            SDL_Rect cd = {curX, boxY + 4, cs->w, cs->h};
                            SDL_RenderCopy(m_renderer, ct, nullptr, &cd);
                            curX += cs->w + 10; // 下一个候选字 x 偏移
                            SDL_DestroyTexture(ct);
                            SDL_FreeSurface(cs);
                        }
                    }
                }
            }

            drawCursor(cursor, wordWrap, fontMgr, // 闪烁光标
                       cursorPixelX, scrollY, scrollX);
            drawScrollBar(wordWrap, fontMgr, scrollY, scrollX, maxScrollX); // 右侧+底部滚动条
        }

        // 3. 底部状态栏（无论什么模式都显示）
        drawStatusBar(statusText, fontMgr);

        // 4. 如果正在搜索，绘制顶部搜索输入框
        if (showSearchInput)
        {
            drawSearchInput(searchInputText, fontMgr);
        }

        // 5. 提交所有绘制指令到屏幕（真正显示出来）
        SDL_RenderPresent(m_renderer);
    }

    // ==================== 尺寸查询工具函数 ====================

    /**
     * @brief 获取文本编辑区域宽度（总宽 - 行号区 - 边距 - 滚动条）
     */
    int View::getTextAreaWidth() const
    {
        int w = 0, h = 0;
        SDL_GetWindowSize(m_window, &w, &h); // 获取窗口实际宽高
        return w - Config::LINE_NUMBER_WIDTH - Config::TEXT_MARGIN_LEFT - Config::SCROLL_BAR_WIDTH;
    }

    /**
     * @brief 获取文本区域高度（总高 - 状态栏高度）
     */
    int View::getTextAreaHeight() const
    {
        int w = 0, h = 0;
        SDL_GetWindowSize(m_window, &w, &h);
        return h - Config::STATUS_BAR_HEIGHT;
    }

    /**
     * @brief 获取窗口总宽度
     */
    int View::getWindowWidth() const
    {
        int w = 0, h = 0;
        SDL_GetWindowSize(m_window, &w, &h);
        return w;
    }

    /**
     * @brief 获取窗口总高度
     */
    int View::getWindowHeight() const
    {
        int w = 0, h = 0;
        SDL_GetWindowSize(m_window, &w, &h);
        return h;
    }

    /**
     * @brief 计算一屏能显示多少行文本
     */
    int View::getPageLines(const FontManager::Manager &fontMgr) const
    {
        int areaH = getTextAreaHeight();
        int lineH = fontMgr.getLineHeight();
        if (lineH <= 0)
            return 20; // 防止除零
        return areaH / lineH;
    }

    /**
     * @brief 重置光标闪烁（空实现，预留扩展）
     */
    void View::resetCursorBlink() {}

    // 设置文字颜色
    void View::setTextColor(SDL_Color c) { m_textColor = c; }
    // 设置背景颜色
    void View::setBackgroundColor(SDL_Color c) { m_bgColor = c; }

    // ==================== 绘制子步骤 ====================

    /**
     * @brief 绘制背景：用背景色清空整个窗口
     */
    void View::drawBackground()
    {
        // 设置渲染颜色为背景色
        SDL_SetRenderDrawColor(m_renderer, m_bgColor.r, m_bgColor.g,
                               m_bgColor.b, m_bgColor.a);
        // 清空渲染目标（全屏填充背景色）
        SDL_RenderClear(m_renderer);
    }

    /**
     * @brief 绘制左侧行号
     * 只在“逻辑行的第一行视觉行”显示行号，自动换行的后续行不显示
     */
    void View::drawLineNumbers(const WordWrap::Engine &wordWrap,
                               const FontManager::Manager &fontMgr,
                               int scrollY)
    {
        int lineH = fontMgr.getLineHeight();      // 单行高度
        int areaH = getTextAreaHeight();          // 文本区域高度
        int startV = scrollY / lineH;             // 屏幕显示的起始视觉行
        int endV = (scrollY + areaH) / lineH + 1; // 结束视觉行（多画一行防截断）
        int totalV = wordWrap.visualLineCount();  // 总视觉行数
        if (endV > totalV)
            endV = totalV; // 不超过总行数

        SDL_Color lnColor = COLOR_LINE_NUM; // 行号颜色（配置中定义）

        // 遍历所有可见视觉行
        for (int vi = startV; vi < endV; ++vi)
        {
            const VisualLine &vl = wordWrap.getVisualLine(vi);

            // 只在【逻辑行的第一行视觉行】显示行号
            // 自动换行产生的后续视觉行跳过
            bool isFirstVL = (vi == 0) ||
                             (wordWrap.getVisualLine(vi - 1).srcLine != vl.srcLine);
            if (!isFirstVL)
                continue;

            // 计算该行在屏幕上的Y坐标（减去滚动偏移）
            int screenY = vi * lineH - scrollY;
            if (screenY < 0 || screenY > areaH)
                continue;

            // 格式化行号字符串（行号从1开始）
            char buf[16];
            snprintf(buf, sizeof(buf), "%d", vl.srcLine + 1);
            std::string numStr(buf);

            // 使用字体渲染行号文字（抗锯齿混合模式）
            SDL_Surface *surf = TTF_RenderUTF8_Blended(
                fontMgr.getFont(), numStr.c_str(), lnColor);
            if (surf)
            {
                // 创建纹理
                SDL_Texture *tex = SDL_CreateTextureFromSurface(m_renderer, surf);
                // 行号靠右显示：行号区宽度 - 文字宽度 - 右边距
                SDL_Rect dst = {
                    Config::LINE_NUMBER_WIDTH - surf->w - 4,
                    screenY,
                    surf->w, surf->h};
                // 将纹理复制到渲染目标
                SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
                // 释放资源（避免内存泄漏）
                SDL_DestroyTexture(tex);
                SDL_FreeSurface(surf);
            }
        }
    }

    /**
     * @brief 绘制文本主体内容（核心）
     * 包含：文本绘制、选区高亮、搜索结果高亮
     */
    void View::drawTextContent(const TextBuffer::Buffer &buf,
                               const WordWrap::Engine &wordWrap,
                               const FontManager::Manager &fontMgr,
                               const Selection::Manager &selection,
                               const std::vector<SearchResult> &searchResults,
                               int currentSearch,
                               int scrollY, int scrollX)
    {
        int lineH = fontMgr.getLineHeight();
        int areaH = getTextAreaHeight();
        int startV = scrollY / lineH;
        int endV = (scrollY + areaH) / lineH + 1;
        int totalV = wordWrap.visualLineCount();
        if (endV > totalV)
            endV = totalV;

        // 文本起始X坐标 = 行号宽度 + 左边距 - 水平滚动偏移
        int textX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT - scrollX;

        // 遍历所有可见视觉行
        for (int vi = startV; vi < endV; ++vi)
        {
            const VisualLine &vl = wordWrap.getVisualLine(vi);
            const std::wstring &fullLine = buf.getLine(vl.srcLine);
            int screenY = vi * lineH - scrollY;

            // 超出屏幕范围直接跳过
            if (screenY < -lineH || screenY > areaH)
                continue;

            // 提取当前视觉行对应的文本片段
            if (vl.charCount <= 0)
                continue;
            std::wstring segText = fullLine.substr(vl.startCol, vl.charCount);

            // ==================== 宽字符字符串 → UTF8（SDL_ttf 只支持UTF8）====================
            int utf8Len = WideCharToMultiByte(CP_UTF8, 0, segText.c_str(), -1,
                                              nullptr, 0, nullptr, nullptr);
            std::string utf8Str(utf8Len > 0 ? utf8Len - 1 : 0, '\0');
            if (utf8Len > 1)
            {
                WideCharToMultiByte(CP_UTF8, 0, segText.c_str(), -1,
                                    &utf8Str[0], utf8Len, nullptr, nullptr);
                utf8Str.resize(utf8Len - 1);
            }

            // ==================== 绘制【选区高亮】背景 ====================
            if (selection.hasSelection())
            {
                int selStartC = -1, selEndC = -1;
                // 获取当前行的选区起止列
                selection.getSelectionForLine(vl.srcLine, selStartC, selEndC);

                int segEnd = vl.startCol + vl.charCount;
                // 计算当前视觉行与选区重叠的部分
                int hlStart = std::max(vl.startCol, selStartC);
                int hlEnd = std::min(segEnd,
                                     (selEndC == 999999 || selEndC < 0) ? segEnd : selEndC);

                if (hlStart < hlEnd)
                {
                    // 计算高亮区域的X坐标和宽度
                    std::wstring beforeSeg = fullLine.substr(vl.startCol,
                                                             hlStart - vl.startCol);
                    int hlX = textX + fontMgr.measureTextWidth(beforeSeg);
                    std::wstring hlSeg = fullLine.substr(hlStart, hlEnd - hlStart);
                    int hlW = fontMgr.measureTextWidth(hlSeg);

                    // 绘制半透明高亮矩形
                    SDL_Rect selRect = {hlX, screenY, hlW, lineH};
                    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
                    SDL_SetRenderDrawColor(m_renderer,
                                           COLOR_SELECTION.r, COLOR_SELECTION.g,
                                           COLOR_SELECTION.b, COLOR_SELECTION.a);
                    SDL_RenderFillRect(m_renderer, &selRect);
                }
            }

            // ==================== 绘制【搜索高亮】背景 ====================
            for (size_t si = 0; si < searchResults.size(); ++si)
            {
                const auto &sr = searchResults[si];
                if (sr.line != vl.srcLine)
                    continue; // 不在当前行，跳过

                int matchStart = sr.col;
                int matchEnd = sr.col + sr.length;
                int segEnd = vl.startCol + vl.charCount;

                // 检查是否与当前视觉行重叠
                if (matchEnd > vl.startCol && matchStart < segEnd)
                {
                    int hlStart = std::max(vl.startCol, matchStart);
                    int hlEnd = std::min(segEnd, matchEnd);

                    if (hlStart < hlEnd)
                    {
                        // 计算高亮位置
                        std::wstring before = fullLine.substr(vl.startCol,
                                                              hlStart - vl.startCol);
                        int hlX = textX + fontMgr.measureTextWidth(before);
                        std::wstring hlText = fullLine.substr(hlStart,
                                                              hlEnd - hlStart);
                        int hlW = fontMgr.measureTextWidth(hlText);

                        // 当前选中的搜索结果用橙色，其他用黄色
                        SDL_Color hlColor = COLOR_SEARCH_HL;
                        if (static_cast<int>(si) == currentSearch)
                        {
                            hlColor = {255, 180, 0, 160};
                        }

                        // 绘制高亮矩形
                        SDL_Rect hlRect = {hlX, screenY, hlW, lineH};
                        SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
                        SDL_SetRenderDrawColor(m_renderer,
                                               hlColor.r, hlColor.g, hlColor.b, hlColor.a);
                        SDL_RenderFillRect(m_renderer, &hlRect);
                    }
                }
            }

            // ==================== 绘制【文字本身】====================
            if (!utf8Str.empty())
            {
                SDL_Surface *surf = TTF_RenderUTF8_Blended(
                    fontMgr.getFont(), utf8Str.c_str(), m_textColor);
                if (surf)
                {
                    SDL_Texture *tex = SDL_CreateTextureFromSurface(m_renderer, surf);
                    SDL_Rect dst = {textX, screenY, surf->w, surf->h};
                    SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
                    SDL_DestroyTexture(tex);
                    SDL_FreeSurface(surf);
                }
            }
        }
    }

    /**
     * @brief 绘制闪烁的文本光标
     */
    void View::drawCursor(const Cursor::Caret &cursor,
                          const WordWrap::Engine &wordWrap,
                          const FontManager::Manager &fontMgr,
                          int cursorPixelX,
                          int scrollY, int scrollX)
    {
        // 闪烁逻辑：时间取模，一半时间显示，一半隐藏
        Uint32 now = SDL_GetTicks();
        bool visible = ((now % (Config::CURSOR_BLINK_RATE_MS * 2)) < Config::CURSOR_BLINK_RATE_MS);
        if (!visible)
            return; // 隐藏阶段，不绘制

        int lineH = fontMgr.getLineHeight();
        int areaH = getTextAreaHeight();

        // 逻辑行列 → 视觉行
        int visLine = wordWrap.logicalToVisual(cursor.line(), cursor.col());
        if (visLine < 0 || visLine >= wordWrap.visualLineCount())
            return;

        // 计算光标屏幕坐标
        int screenY = visLine * lineH - scrollY;
        int textX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT - scrollX;
        int cursorX = textX + (cursorPixelX - Config::LINE_NUMBER_WIDTH - Config::TEXT_MARGIN_LEFT);

        if (screenY < 0 || screenY > areaH)
            return;

        // 绘制光标矩形
        SDL_Rect cursorRect = {cursorX, screenY, Config::CURSOR_WIDTH, lineH};
        SDL_SetRenderDrawColor(m_renderer,
                               COLOR_CURSOR.r, COLOR_CURSOR.g,
                               COLOR_CURSOR.b, COLOR_CURSOR.a);
        SDL_RenderFillRect(m_renderer, &cursorRect);
    }

    /**
     * @brief 绘制滚动条（右侧垂直 + 底部水平）
     * @param wordWrap   自动换行引擎
     * @param fontMgr    字体管理器
     * @param scrollY    当前垂直滚动偏移（像素）
     * @param scrollX    当前水平滚动偏移（像素）
     * @param maxScrollX 水平方向最大可滚动像素数
     */
    void View::drawScrollBar(const WordWrap::Engine &wordWrap,
                             const FontManager::Manager &fontMgr,
                             int scrollY, int scrollX, int maxScrollX)
    {
        int totalV = wordWrap.visualLineCount();
        int winW = 0, winH = 0;
        SDL_GetWindowSize(m_window, &winW, &winH);

        int barX = winW - Config::SCROLL_BAR_WIDTH;                         // 垂直滚动条 X
        int hBarY = winH - Config::STATUS_BAR_HEIGHT - Config::SCROLL_BAR_WIDTH; // 水平滚动条 Y（状态栏上方）
        int vBarH = hBarY;                                                 // 垂直滚动条高度（到水平滚动条为止）
        int hBarW = winW - Config::SCROLL_BAR_WIDTH;                      // 水平滚动条宽度（不含垂直滚动条）

        // ======== 右侧垂直滚动条 ========
        SDL_SetRenderDrawColor(m_renderer,
                               COLOR_SCROLL_BG.r, COLOR_SCROLL_BG.g,
                               COLOR_SCROLL_BG.b, COLOR_SCROLL_BG.a);
        SDL_Rect vBgRect = {barX, 0, Config::SCROLL_BAR_WIDTH, vBarH};
        SDL_RenderFillRect(m_renderer, &vBgRect);

        if (totalV > 0) {
            int visibleLines = vBarH / fontMgr.getLineHeight();
            int maxScrollY = getMaxScrollY(wordWrap, fontMgr);

            if (visibleLines < totalV && maxScrollY > 0) {
                // 滑块高度 = 可见比例 * 滚动条高度
                int thumbH = (visibleLines * vBarH) / totalV;
                if (thumbH < 20) thumbH = 20;   // 最小 20 像素，防止太小无法拖动

                // 滑块 Y = 滚动比例 * (滚动条高度 - 滑块高度)
                int thumbY = (scrollY * (vBarH - thumbH)) / maxScrollY;

                SDL_SetRenderDrawColor(m_renderer,
                                       COLOR_SCROLL_FG.r, COLOR_SCROLL_FG.g,
                                       COLOR_SCROLL_FG.b, COLOR_SCROLL_FG.a);
                SDL_Rect vThumbRect = {barX + 2, thumbY,
                                       Config::SCROLL_BAR_WIDTH - 4, thumbH};
                SDL_RenderFillRect(m_renderer, &vThumbRect);
            }
        }

        // ======== 底部水平滚动条 ========
        SDL_SetRenderDrawColor(m_renderer,
                               COLOR_SCROLL_BG.r, COLOR_SCROLL_BG.g,
                               COLOR_SCROLL_BG.b, COLOR_SCROLL_BG.a);
        SDL_Rect hBgRect = {0, hBarY, hBarW, Config::SCROLL_BAR_WIDTH};
        SDL_RenderFillRect(m_renderer, &hBgRect);

        // 右下角交叉方块（垂直和水平滚动条交汇处）
        SDL_Rect cornerRect = {barX, hBarY, Config::SCROLL_BAR_WIDTH, Config::SCROLL_BAR_WIDTH};
        SDL_SetRenderDrawColor(m_renderer, 40, 40, 36, 255);
        SDL_RenderFillRect(m_renderer, &cornerRect);

        // 当有水平溢出内容时绘制水平滑块
        if (maxScrollX > 0) {
            int textAreaW = getTextAreaWidth();
            // 滑块宽度 = 可见比例 * 滚动条宽度
            int thumbW = (textAreaW * hBarW) / (textAreaW + maxScrollX);
            if (thumbW < 20) thumbW = 20;   // 最小宽度 20 像素

            // 滑块 X = 滚动比例 * (滚动条宽度 - 滑块宽度)
            int thumbX = 0;
            if (maxScrollX > 0) {
                thumbX = (scrollX * (hBarW - thumbW)) / maxScrollX;
            }

            SDL_SetRenderDrawColor(m_renderer,
                                   COLOR_SCROLL_FG.r, COLOR_SCROLL_FG.g,
                                   COLOR_SCROLL_FG.b, COLOR_SCROLL_FG.a);
            SDL_Rect hThumbRect = {thumbX, hBarY + 2,
                                   thumbW, Config::SCROLL_BAR_WIDTH - 4};
            SDL_RenderFillRect(m_renderer, &hThumbRect);
        }
    }

    /**
     * @brief 绘制底部状态栏（背景+分隔线+文字）
     */
    void View::drawStatusBar(const std::string &statusText,
                             const FontManager::Manager &fontMgr)
    {
        int winW = 0, winH = 0;
        SDL_GetWindowSize(m_window, &winW, &winH);
        int barY = winH - Config::STATUS_BAR_HEIGHT; // 状态栏Y坐标

        // 绘制状态栏背景
        SDL_SetRenderDrawColor(m_renderer,
                               COLOR_STATUS_BG.r, COLOR_STATUS_BG.g,
                               COLOR_STATUS_BG.b, COLOR_STATUS_BG.a);
        SDL_Rect bgRect = {0, barY, winW, Config::STATUS_BAR_HEIGHT};
        SDL_RenderFillRect(m_renderer, &bgRect);

        // 绘制顶部灰色分隔线
        SDL_SetRenderDrawColor(m_renderer, 80, 80, 78, 255);
        SDL_RenderDrawLine(m_renderer, 0, barY, winW, barY);

        // 绘制状态文字
        if (statusText.empty())
            return;

        SDL_Surface *surf = TTF_RenderUTF8_Blended(
            fontMgr.getFont(), statusText.c_str(), COLOR_STATUS_TEXT);
        if (surf)
        {
            SDL_Texture *tex = SDL_CreateTextureFromSurface(m_renderer, surf);
            // 文字垂直居中
            int textY = barY + (Config::STATUS_BAR_HEIGHT - surf->h) / 2;
            SDL_Rect dst = {8, textY, surf->w, surf->h};
            SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
            SDL_DestroyTexture(tex);
            SDL_FreeSurface(surf);
        }
    }

    /**
     * @brief 绘制搜索输入框（按Ctrl+F时显示）
     */
    void View::drawSearchInput(const std::wstring &searchInputText,
                               const FontManager::Manager &fontMgr)
    {
        int winW = 0, winH = 0;
        SDL_GetWindowSize(m_window, &winW, &winH);

        // 搜索框位置：状态栏上方
        int inputY = winH - Config::STATUS_BAR_HEIGHT - 30;
        int inputH = 28;

        // 绘制深褐色背景
        SDL_SetRenderDrawColor(m_renderer, 50, 50, 45, 255);
        SDL_Rect bgRect = {0, inputY, winW, inputH};
        SDL_RenderFillRect(m_renderer, &bgRect);

        // 提示文字
        std::string prompt = "Find: ";

        // 宽字符搜索内容 → UTF8
        std::string utf8Input;
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, searchInputText.c_str(), -1,
                                          nullptr, 0, nullptr, nullptr);
        if (utf8Len > 1)
        {
            utf8Input.resize(utf8Len - 1);
            WideCharToMultiByte(CP_UTF8, 0, searchInputText.c_str(), -1,
                                &utf8Input[0], utf8Len, nullptr, nullptr);
        }

        // 拼接显示文字：Find: 输入内容_
        std::string displayText = prompt + utf8Input + "_";

        // 渲染文字
        SDL_Surface *surf = TTF_RenderUTF8_Blended(
            fontMgr.getFont(), displayText.c_str(), COLOR_TEXT);
        if (surf)
        {
            SDL_Texture *tex = SDL_CreateTextureFromSurface(m_renderer, surf);
            SDL_Rect dst = {8, inputY + 4, surf->w, surf->h};
            SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
            SDL_DestroyTexture(tex);
            SDL_FreeSurface(surf);
        }

        // 搜索框闪烁光标
        Uint32 now = SDL_GetTicks();
        if ((now % (Config::CURSOR_BLINK_RATE_MS * 2)) < Config::CURSOR_BLINK_RATE_MS)
        {
            // 计算光标位置
            std::wstring promptW = L"Find: ";
            int cursorX = 8 + fontMgr.measureTextWidth(promptW + searchInputText);
            SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255);
            SDL_Rect cursorRect = {cursorX, inputY + 4, 2, inputH - 8};
            SDL_RenderFillRect(m_renderer, &cursorRect);
        }
    }

    /**
     * @brief 绘制十六进制视图（HEX模式）
     * 显示格式：地址 | 十六进制字节 | ASCII 可视字符
     */
    void View::drawHexView(const TextBuffer::Buffer &buf,
                           const FontManager::Manager &fontMgr,
                           int scrollY)
    {
        int lineH = fontMgr.getLineHeight();
        int areaH = getTextAreaHeight();
        int bytesPerLine = Config::HEX_BYTES_PER_LINE; // 每行显示16字节

        // 把所有文本转换为 UTF8 原始字节流
        std::string rawBytes;
        for (int i = 0; i < buf.lineCount(); ++i)
        {
            const std::wstring &line = buf.getLine(i);
            int utf8Len = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), -1,
                                              nullptr, 0, nullptr, nullptr);
            if (utf8Len > 1)
            {
                std::string utf8Line(utf8Len - 1, '\0');
                WideCharToMultiByte(CP_UTF8, 0, line.c_str(), -1,
                                    &utf8Line[0], utf8Len, nullptr, nullptr);
                rawBytes += utf8Line;
            }
            if (i < buf.lineCount() - 1)
                rawBytes += '\n';
        }

        int totalBytes = static_cast<int>(rawBytes.size());
        // 计算总行数
        int totalHexLines = (totalBytes + bytesPerLine - 1) / bytesPerLine;
        if (totalHexLines == 0)
            totalHexLines = 1;
        int startLine = scrollY / lineH;
        int endLine = std::min((scrollY + areaH) / lineH + 1, totalHexLines);

        int xOffset = Config::TEXT_MARGIN_LEFT;
        SDL_Color byteColor = COLOR_HEX_BYTES;

        // 遍历每一行十六进制
        for (int i = startLine; i < endLine; ++i)
        {
            int screenY = i * lineH - scrollY;

            // 行地址（8位十六进制）
            char lineBuf[256];
            snprintf(lineBuf, sizeof(lineBuf), "%08X  ", i * bytesPerLine);

            std::string hexStr, asciiStr;
            // 逐个字节生成十六进制和ASCII
            for (int b = 0; b < bytesPerLine; ++b)
            {
                int byteIdx = i * bytesPerLine + b;
                if (byteIdx < totalBytes)
                {
                    unsigned char byte =
                        static_cast<unsigned char>(rawBytes[byteIdx]);
                    char hexBuf[4];
                    snprintf(hexBuf, sizeof(hexBuf), "%02X ", byte);
                    hexStr += hexBuf;
                    // 可打印字符显示原文，否则显示.
                    asciiStr += (byte >= 32 && byte < 127)
                                    ? static_cast<char>(byte)
                                    : '.';
                }
                else
                {
                    hexStr += "   "; // 不足补空格
                    asciiStr += ' ';
                }
                if (b == 7)
                    hexStr += ' '; // 中间加空格分隔
            }

            // 拼接整行：地址 + 十六进制 + ASCII
            std::string fullLine = std::string(lineBuf) + hexStr + " |" + asciiStr + "|";

            // 渲染并显示
            SDL_Surface *surf = TTF_RenderUTF8_Blended(
                fontMgr.getFont(), fullLine.c_str(), byteColor);
            if (surf)
            {
                SDL_Texture *tex = SDL_CreateTextureFromSurface(m_renderer, surf);
                SDL_Rect dst = {xOffset, screenY, surf->w, surf->h};
                SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
                SDL_DestroyTexture(tex);
                SDL_FreeSurface(surf);
            }
        }
    }

    // ==================== 辅助工具函数 ====================

    /**
     * @brief 像素X坐标 → 文本列号（用于鼠标点击定位光标）
     * 点击字符左半选前一个，右半选后一个
     */
    int View::pixelXToCol(const std::wstring &line, int pixelX,
                          const FontManager::Manager &fontMgr) const
    {
        int cumW = 0;
        for (int i = 0; i < static_cast<int>(line.size()); ++i)
        {
            int charW = fontMgr.measureCharWidth(line[i]);
            if (cumW + charW / 2 > pixelX)
                return i;
            cumW += charW;
        }
        return static_cast<int>(line.size());
    }

    /**
     * @brief 获取最大可滚动Y值
     */
    int View::getMaxScrollY(const WordWrap::Engine &wordWrap,
                            const FontManager::Manager &fontMgr) const
    {
        int totalV = wordWrap.visualLineCount();
        int areaH = getTextAreaHeight();
        int lineH = fontMgr.getLineHeight();
        int maxScroll = totalV * lineH - areaH;
        return (maxScroll > 0) ? maxScroll : 0;
    }

} // namespace Renderer
