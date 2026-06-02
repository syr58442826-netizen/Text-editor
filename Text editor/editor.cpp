/**
 * editor.cpp - 编辑器主协调器实现
 *
 * 完整的编辑器生命周期管理：
 * 初始化 → 事件循环（输入→命令→执行→渲染）→ 清理
 */

#include "editor.h"
#include <algorithm>
#include <cstdio>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <imm.h>            // ImmGetContext, ImmSetOpenStatus（输入法 API）
#include <SDL2/SDL_syswm.h> // SDL_SysWMinfo（获取窗口原生句柄）
#endif

// ==================== 构造函数（初始化） ====================
/**
 * @brief 编辑器构造函数：初始化所有模块（SDL、窗口、字体、渲染器...）
 */
Editor::Editor()
    : m_fontMgr(nullptr), m_rendererView(nullptr, nullptr)
{
    // 1. 初始化 SDL 视频系统
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        throw std::runtime_error(std::string("SDL 初始化失败: ") + SDL_GetError());
    }

    // 2. 初始化 SDL_ttf 字体引擎
    if (TTF_Init() == -1)
    {
        SDL_Quit();
        throw std::runtime_error(std::string("SDL_ttf 初始化失败: ") + TTF_GetError());
    }

    // 3. 创建主窗口（可调整大小，居中显示）
    m_window = SDL_CreateWindow(
        "自研文本编辑器 - Untitled",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        Config::DEFAULT_WINDOW_W, Config::DEFAULT_WINDOW_H,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);

    if (!m_window)
    {
        TTF_Quit();
        SDL_Quit();
        throw std::runtime_error(std::string("窗口创建失败: ") + SDL_GetError());
    }

    // 4. 创建硬件加速渲染器
    m_renderer = SDL_CreateRenderer(m_window, -1,
                                    SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!m_renderer)
    {
        SDL_DestroyWindow(m_window);
        TTF_Quit();
        SDL_Quit();
        throw std::runtime_error(std::string("渲染器创建失败: ") + SDL_GetError());
    }

    // 4.5. Windows 原生 IME 初始化
    // 获取 SDL 窗口的原生 HWND，用于 IMM32 API 查询候选字列表
    // 并关联输入法上下文
#ifdef _WIN32
    {
        SDL_SysWMinfo wmInfo;
        SDL_VERSION(&wmInfo.version);
        if (SDL_GetWindowWMInfo(m_window, &wmInfo)) {
            m_nativeHwnd = wmInfo.info.win.window;   // 保存原生句柄
            HIMC himc = ImmGetContext((HWND)m_nativeHwnd);
            if (himc) {
                ImmSetOpenStatus(himc, TRUE);
                ImmReleaseContext((HWND)m_nativeHwnd, himc);
            }
        }
    }
#endif

    // 5. 初始化字体管理器（加载 simhei.ttf 黑体）
    m_fontMgr = new FontManager::Manager("simhei.ttf", Config::DEFAULT_FONT_SIZE);

    // 6. 配置中文输入法（IME）支持
    // SDL_HINT_IME_INTERNAL_EDITING 已在 main.cpp 中于 SDL_Init 之前设置为 "0"
    // 这确保 SDL 使用系统原生 IME，候选窗口由操作系统管理
    SDL_StartTextInput();            // 启用文本输入事件
    updateIMERect();                  // 设置输入法候选窗口初始位置

    // 7. 初始化渲染视图
    m_rendererView = Renderer::View(m_renderer, m_window);

    // 8. 初始化自动换行计算
    updateWordWrap();
}

// ==================== 析构函数（清理） ====================
Editor::~Editor()
{
    SDL_StopTextInput();             // 关闭输入法
    delete m_fontMgr;                // 释放字体
    SDL_DestroyRenderer(m_renderer); // 销毁渲染器
    SDL_DestroyWindow(m_window);     // 销毁窗口
    TTF_Quit();                      // 退出字体库
    SDL_Quit();                      // 退出SDL
}

// ==================== 主循环（程序运行核心） ====================
/**
 * @brief 启动编辑器主循环：不断处理事件 -> 更新 -> 渲染
 */
void Editor::run()
{
    SDL_Event event;
    Uint32 lastTime = SDL_GetTicks();

    while (m_running)
    {
        // 1. 处理所有输入事件（键盘、鼠标、窗口）
        while (SDL_PollEvent(&event))
        {
            handleEvent(event);
            if (!m_running)
                break;
        }

        if (!m_running)
            break;

        // 2. 窗口大小变化时，重新计算换行
        static int lastW = 0, lastH = 0;
        int curW = 0, curH = 0;
        SDL_GetWindowSize(m_window, &curW, &curH);
        if (curW != lastW || curH != lastH)
        {
            lastW = curW;
            lastH = curH;
            updateWordWrap();
            ensureCursorVisible();
        }

        // 3. 绘制一帧画面
        render();

        // 4. 控制帧率在 60 FPS 左右
        Uint32 elapsed = SDL_GetTicks() - lastTime;
        int frameDelay = 16; // 1000ms / 60帧 ≈ 16ms
        if (elapsed < static_cast<Uint32>(frameDelay))
        {
            SDL_Delay(frameDelay - elapsed);
        }
        lastTime = SDL_GetTicks();
    }
}

// ==================== 事件分发处理 ====================
/**
 * @brief 处理SDL传来的所有事件
 */
void Editor::handleEvent(const SDL_Event &event)
{
    switch (event.type)
    {
    // 关闭窗口
    case SDL_QUIT:
        if (checkUnsavedChanges())
        {
            m_running = false;
        }
        break;

    // 键盘按下
    case SDL_KEYDOWN:
    {
        // 如果正在搜索，优先处理搜索框逻辑
        if (m_searchMode || m_replaceMode)
        {
            SDL_Keycode key = event.key.keysym.sym;
            if (key == SDLK_ESCAPE)
            {
                // ESC 退出搜索
                m_searchMode = false;
                m_replaceMode = false;
                m_searchInput.clear();
            }
            else if (key == SDLK_RETURN)
            {
                // 回车执行搜索
                performSearch();
            }
            else if (key == SDLK_BACKSPACE)
            {
                // 退格删除搜索文字
                if (!m_searchInput.empty())
                    m_searchInput.pop_back();
            }
            return;
        }

        // 普通模式：将按键翻译为命令（如：按下左箭头 -> 生成 MOVE_LEFT 命令）
        Command cmd = m_input.translate(event);
        executeCommand(cmd); // 执行命令
        break;
    }

    // 文本输入（中文输入法确认候选字后触发）
    case SDL_TEXTINPUT:
    {
        // 中文确认后清除组合预览文本和候选列表
        m_imeComposition.clear();
        m_candidateList.clear();

        if (m_searchMode)
        {
            // 搜索模式：文字输入到搜索框
            std::wstring text = m_input.handleTextInput(event.text);
            m_searchInput += text;
        }
        else
        {
            // 编辑模式：文字插入到文档
            std::wstring text = m_input.handleTextInput(event.text);
            for (wchar_t ch : text)
            {
                executeCommand({CommandType::INSERT_CHAR, ch});
            }
        }
        // 输入文字后更新 IME 候选窗口位置
        updateIMERect();
        break;
    }

    // IME 组合输入中（中文输入法正在拼写但尚未确认）
    case SDL_TEXTEDITING:
    {
        // 保存组合文本（拼音），用于下划线预览
        m_imeComposition = m_input.handleTextEditing(event.edit);
        // 从系统 IME 读取候选字列表（自己画，不依赖 SDL2）
        updateCandidateList();
        // 更新输入法候选窗口位置
        updateIMERect();
        break;
    }

    // 鼠标滚轮
    case SDL_MOUSEWHEEL:
        handleMouseWheel(event.wheel);
        break;

    // 鼠标按下
    case SDL_MOUSEBUTTONDOWN:
        handleMouseDown(event.button);
        break;

    // 鼠标移动
    case SDL_MOUSEMOTION:
        handleMouseMotion(event.motion);
        break;

    default:
        break;
    }
}

// ==================== 命令执行（大脑） ====================
/**
 * @brief 执行具体的编辑命令（增删改查、移动、文件操作）
 */
void Editor::executeCommand(const Command &cmd)
{
    switch (cmd.type)
    {

    // --- 字符操作 ---
    case CommandType::INSERT_CHAR: // 插入字符
        m_buffer.insertChar(m_cursor.line(), m_cursor.col(), cmd.ch);
        m_cursor.moveRight(m_buffer);
        updateWordWrap(); // 文字变了，重新算换行
        break;

    case CommandType::DELETE_BACKWARD: // 退格删除
        m_cursor.moveLeft(m_buffer);
        m_buffer.deleteForward(m_cursor.line(), m_cursor.col());
        updateWordWrap();
        break;

    case CommandType::DELETE_FORWARD: // Delete 删除
        m_buffer.deleteForward(m_cursor.line(), m_cursor.col());
        updateWordWrap();
        break;

    case CommandType::NEWLINE: // 回车换行
        m_buffer.insertNewline(m_cursor.line(), m_cursor.col());
        m_cursor.setPosition(m_cursor.line() + 1, 0);
        updateWordWrap();
        break;

    // --- 光标移动 ---
    case CommandType::MOVE_LEFT:
        m_cursor.moveLeft(m_buffer);
        break;
    case CommandType::MOVE_RIGHT:
        m_cursor.moveRight(m_buffer);
        break;
    case CommandType::MOVE_UP:
        m_cursor.moveUp(m_buffer);
        break;
    case CommandType::MOVE_DOWN:
        m_cursor.moveDown(m_buffer);
        break;
    case CommandType::MOVE_HOME:
        m_cursor.moveHome();
        break;
    case CommandType::MOVE_END:
        m_cursor.moveEnd(m_buffer);
        break;

    // --- 选择、复制、粘贴 ---
    case CommandType::SELECT_ALL:
        m_selection.selectAll(m_buffer);
        break;
    case CommandType::COPY:
        copyToClipboard();
        break;
    case CommandType::CUT:
        cutToClipboard();
        break;
    case CommandType::PASTE:
        pasteFromClipboard();
        break;

    // --- 查找 ---
    case CommandType::FIND:
        m_searchMode = true;
        m_searchInput.clear();
        break;

    // --- 文件操作 ---
    case CommandType::FILE_NEW:
        newFile();
        break;
    case CommandType::FILE_LOAD:
        openFile();
        break;
    case CommandType::FILE_SAVE:
        saveFile();
        break;
    case CommandType::FILE_SAVE_AS:
        saveFileAs();
        break;

    // --- 退出 ---
    case CommandType::QUIT:
        if (checkUnsavedChanges())
            m_running = false;
        break;

    default:
        break;
    }

    // 移动光标后，确保光标在屏幕可见区域内
    ensureCursorVisible();
}

// ==================== 鼠标交互 ====================

/**
 * @brief 将屏幕坐标(X,Y) 转换为文本光标位置
 */
CursorPos Editor::screenToCursor(int screenX, int screenY)
{
    int lineH = m_fontMgr->getLineHeight();
    int visLine = (screenY + m_scrollY) / lineH; // 计算点击的视觉行

    // 视觉行转逻辑行
    CursorPos pos = m_wordWrap.visualToLogical(visLine, 0);
    const VisualLine &vl = m_wordWrap.getVisualLine(visLine);
    const std::wstring &logicalLine = m_buffer.getLine(vl.srcLine);

    // 计算点击的字符列
    int relX = screenX - (Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT - m_scrollX);
    int cumW = 0;
    for (int i = 0; i < vl.charCount; ++i)
    {
        int charW = m_fontMgr->measureCharWidth(logicalLine[vl.startCol + i]);
        if (cumW + charW / 2 > relX)
        { // 点在字符中间，定位到该字符
            pos.col = vl.startCol + i;
            return pos;
        }
        cumW += charW;
    }

    pos.col = vl.startCol + vl.charCount;
    return pos;
}

// 鼠标滚轮滚动
void Editor::handleMouseWheel(const SDL_MouseWheelEvent &event)
{
    // 按住 Shift 键 + 滚轮 = 水平滚动
    // 普通滚轮 = 垂直滚动
    SDL_Keymod mod = SDL_GetModState();
    if (mod & KMOD_SHIFT)
    {
        // Shift+滚轮：水平滚动，每个字符宽度约 10 像素
        m_scrollX -= event.y * m_fontMgr->getLineHeight() * 3;
        if (m_scrollX < 0) m_scrollX = 0;
        int maxSX = getMaxScrollX();
        if (m_scrollX > maxSX) m_scrollX = maxSX;
    }
    else
    {
        // 普通滚轮：垂直滚动
        m_scrollY -= event.y * m_fontMgr->getLineHeight() * 3;
        if (m_scrollY < 0)
            m_scrollY = 0;
        int maxSY = getMaxScrollY();
        if (m_scrollY > maxSY) m_scrollY = maxSY;
    }
}

// 鼠标左键点击
void Editor::handleMouseDown(const SDL_MouseButtonEvent &event)
{
    if (event.button == SDL_BUTTON_LEFT)
    {
        CursorPos pos = screenToCursor(event.x, event.y);
        m_cursor.setPosition(pos.line, pos.col); // 移动光标
        m_selection.start(m_cursor.position());  // 开始选区
    }
}

// 鼠标拖拽选中
void Editor::handleMouseMotion(const SDL_MouseMotionEvent &event)
{
    if (event.state & SDL_BUTTON_LMASK)
    {
        CursorPos pos = screenToCursor(event.x, event.y);
        m_cursor.setPosition(pos.line, pos.col);
        m_selection.extend(m_cursor.position()); // 扩展选区
    }
}

// ==================== 渲染 ====================
/**
 * @brief 调用渲染器绘制整个界面
 *
 * 每帧调用一次（约 60 次/秒），画面按以下层级从底到顶绘制：
 *   1. 背景（深灰色底色）
 *   2. 行号（左侧灰色数字）
 *   3. 文本内容（含选区高亮、搜索高亮）
 *   4. 闪烁光标
 *   5. 滚动条（右侧垂直 + 底部水平）
 *   6. 状态栏（底部信息栏）
 *   7. 搜索输入框（Ctrl+F 时显示在顶部）
 *
 * 所有绘制完成后调用 SDL_RenderPresent 一次性提交到屏幕。
 */
void Editor::render()
{
    updateStatusText(); // 更新底部状态栏信息

    // 调用渲染器的 render 方法绘制所有元素
    m_rendererView.render(
        m_buffer,              // 文本内容
        m_cursor,              // 光标
        m_selection,           // 选区
        m_wordWrap,            // 换行信息
        *m_fontMgr,            // 字体
        m_search.getResults(), // 搜索结果
        m_search.currentIndex(),
        m_scrollY, m_scrollX,
        cursorPixelX(),
        EditorMode::TEXT,
        m_fileMgr.getCurrentEncoding(),
        0, 0,
        m_searchMode,
        m_searchInput,
        m_statusText,          // 状态栏文字
        m_imeComposition,     // IME 组合文字（拼音预览）
        m_candidateList,      // IME 候选字列表
        m_candidateSel,       // 当前选中的候选字索引
        m_candidatePageStart);// 候选列表页起始索引
}

// 重新计算自动换行
void Editor::updateWordWrap()
{
    int textW = m_rendererView.getTextAreaWidth();
    m_wordWrap.recompute(m_buffer, *m_fontMgr, textW);
}

// 更新状态栏显示内容（行、列、字数、编码...）
void Editor::updateStatusText()
{
    std::ostringstream ss;
    ss << "行 " << (m_cursor.line() + 1)
       << " 列 " << (m_cursor.col() + 1)
       << " | 共 " << m_buffer.lineCount() << " 行"
       << " | 编码: " << FileManager::Manager::encodingName(m_fileMgr.getCurrentEncoding());
    m_statusText = ss.str();
}

// ==================== 滚动控制 ====================
/**
 * @brief 确保光标始终在屏幕可见区域内（垂直+水平双向）
 * 核心逻辑：
 * - 垂直：如果光标视觉行超出屏幕上下边界 → 调整 m_scrollY
 * - 水平：如果光标像素X超出文本区域左右边界 → 调整 m_scrollX
 * 此函数在每次光标移动后自动调用，保证光标永远可见
 */
void Editor::ensureCursorVisible()
{
    int lineH = m_fontMgr->getLineHeight();
    int areaH = m_rendererView.getTextAreaHeight();
    int areaW = m_rendererView.getTextAreaWidth();

    // ======== 垂直方向滚动检查 ========
    // 获取光标所在视觉行（逻辑行 → 视觉行，因为自动换行可能产生折行）
    int visLine = m_wordWrap.logicalToVisual(m_cursor.line(), m_cursor.col());
    int cursorY = visLine * lineH - m_scrollY;

    // 光标滚出屏幕上方时，将滚动位置调整到该行
    if (cursorY < 0)
    {
        m_scrollY = visLine * lineH;
    }
    // 光标滚出屏幕下方时，将滚动位置调整到显示该行
    else if (cursorY + lineH > areaH)
    {
        m_scrollY = visLine * lineH - areaH + lineH;
    }

    // 防止滚动过头（不能滚到负值）
    if (m_scrollY < 0) m_scrollY = 0;
    int maxSY = getMaxScrollY();
    if (m_scrollY > maxSY) m_scrollY = maxSY;

    // ======== 水平方向滚动检查 ========
    // 计算光标在屏幕上的像素 X 坐标
    int cursorScreenX = cursorPixelX();
    // 光标实际在屏幕上的 X = 行号宽 + 左边距 + 光标距行首的像素 - 水平滚动
    int actualX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT
                  + (cursorScreenX - Config::LINE_NUMBER_WIDTH - Config::TEXT_MARGIN_LEFT)
                  - m_scrollX;

    // 获取文本区域宽度
    int minVisibleX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT;
    int maxVisibleX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT + areaW;

    // 光标滚出屏幕左侧 → 向右滚动，让光标可见
    if (cursorScreenX - m_scrollX < minVisibleX)
    {
        m_scrollX = cursorScreenX - minVisibleX;
        if (m_scrollX < 0) m_scrollX = 0;
    }
    // 光标滚出屏幕右侧 → 向左滚动，让光标可见
    else if (cursorScreenX - m_scrollX > maxVisibleX - Config::CURSOR_WIDTH)
    {
        m_scrollX = cursorScreenX - maxVisibleX + Config::CURSOR_WIDTH;
    }

    // 防止水平滚动过头
    if (m_scrollX < 0) m_scrollX = 0;
    int maxSX = getMaxScrollX();
    if (m_scrollX > maxSX) m_scrollX = maxSX;

    // 更新 IME 输入法候选窗口位置（始终跟随光标）
    updateIMERect();
}

/**
 * @brief 获取最大水平滚动偏移
 * 计算方式：最长行的像素宽度 - 文本区域可见宽度
 * 如果没有超出屏幕的行，返回 0（不需要水平滚动）
 */
int Editor::getMaxScrollX() const
{
    if (!m_fontMgr) return 0;

    int areaW = m_rendererView.getTextAreaWidth();
    if (areaW <= 0) return 0;

    // 遍历所有行，找到最宽的行
    int maxLineW = 0;
    for (int i = 0; i < m_buffer.lineCount(); ++i)
    {
        int w = m_fontMgr->measureTextWidth(m_buffer.getLine(i));
        if (w > maxLineW) maxLineW = w;
    }

    // 最大水平滚动 = 最长行宽 - 可见区域宽
    int maxScroll = maxLineW - areaW;
    return (maxScroll > 0) ? maxScroll : 0;
}

/**
 * @brief 获取最大垂直滚动偏移
 * 计算方式：总视觉行数 × 行高 - 文本区域可见高度
 * 如果内容不超出屏幕，返回 0（不需要垂直滚动）
 */
int Editor::getMaxScrollY() const
{
    if (!m_fontMgr) return 0;

    int areaH = m_rendererView.getTextAreaHeight();
    int lineH = m_fontMgr->getLineHeight();
    if (lineH <= 0) return 0;

    int totalV = m_wordWrap.visualLineCount();
    int maxScroll = totalV * lineH - areaH;
    return (maxScroll > 0) ? maxScroll : 0;
}

/**
 * @brief 更新 IME 输入法候选窗口位置
 * 将 IME 候选窗口定位到当前光标所在位置
 * 这是解决中文输入时候选窗口不跟随光标的关键函数
 */
void Editor::updateIMERect()
{
    int lineH = m_fontMgr->getLineHeight();
    int visLine = m_wordWrap.logicalToVisual(m_cursor.line(), m_cursor.col());

    // 光标在屏幕上的像素位置
    int screenY = visLine * lineH - m_scrollY;
    int textX = Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT - m_scrollX;
    int cursorX = textX + (cursorPixelX() - Config::LINE_NUMBER_WIDTH - Config::TEXT_MARGIN_LEFT);

    // 设置 IME 候选窗口的屏幕矩形区域
    // SDL 会把这个位置传给操作系统输入法框架
    SDL_Rect imeRect;
    imeRect.x = cursorX;
    imeRect.y = screenY;
    imeRect.w = Config::CURSOR_WIDTH;  // 宽度：光标宽度
    imeRect.h = lineH;                  // 高度：一个行高
    SDL_SetTextInputRect(&imeRect);
}

/**
 * @brief 从 Windows IME 读取候选字列表
 * 使用 IMM32 API 直接获取当前输入法的候选字
 * 这是解决 SDL2 候选窗口不显示问题的最终方案：不依赖 SDL，自己画
 */
void Editor::updateCandidateList()
{
    m_candidateList.clear();
#ifdef _WIN32
    if (!m_nativeHwnd) return;

    HWND hwnd = (HWND)m_nativeHwnd;
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) return;

    // 获取候选列表大小
    DWORD size = ImmGetCandidateListW(himc, 0, NULL, 0);
    if (size > 0) {
        std::vector<BYTE> buf(size);
        LPCANDIDATELIST candList = (LPCANDIDATELIST)buf.data();
        DWORD ret = ImmGetCandidateListW(himc, 0, candList, size);

        if (ret > 0 && candList->dwCount > 0) {
            // 读取候选字字符串（每个候选字以 \0 分隔）
            for (DWORD i = 0; i < candList->dwCount; ++i) {
                DWORD offset = candList->dwOffset[i];
                const wchar_t* candStr = (const wchar_t*)(buf.data() + offset);
                m_candidateList.push_back(candStr);
            }
            // 当前选中的候选字和页起始
            m_candidateSel = (int)candList->dwSelection;
            m_candidatePageStart = (int)candList->dwPageStart;
        }
    }
    ImmReleaseContext(hwnd, himc);
#endif
}

/**
 * @brief 计算光标在屏幕上的像素 X 坐标
 * 用于渲染光标、定位 IME 输入法窗口、水平滚动计算
 *
 * 计算逻辑：
 * 1. 获取光标当前行的完整文本
 * 2. 测量光标列之前所有字符的像素宽度
 * 3. 返回 = 行号栏宽 + 左边距 + 光标前文本的像素宽度
 */
int Editor::cursorPixelX() const
{
    if (!m_fontMgr) return Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT;

    // 获取光标所在行的文本
    const std::wstring& lineText = m_buffer.getLine(m_cursor.line());

    // 测量光标列之前所有字符的累计像素宽度
    int col = m_cursor.col();
    int textWidth = 0;
    for (int i = 0; i < col && i < static_cast<int>(lineText.size()); ++i) {
        textWidth += m_fontMgr->measureCharWidth(lineText[i]);
    }

    return Config::LINE_NUMBER_WIDTH + Config::TEXT_MARGIN_LEFT + textWidth;
}

// ==================== 搜索/替换 ====================

/**
 * @brief 执行搜索操作
 * 当用户在搜索框中按下回车时调用
 * 调用搜索引擎在当前缓冲区中查找匹配项
 */
void Editor::performSearch()
{
    // 调用搜索引擎，在缓冲区中搜索 m_searchInput 中的文字
    m_search.setPattern(m_buffer, m_searchInput, true);
}

/**
 * @brief 导航到指定的搜索结果
 * @param index 搜索结果的索引（0-based）
 * 将光标移动到匹配项位置并确保其在屏幕上可见
 */
void Editor::navigateToSearchResult(int index)
{
    if (m_search.resultCount() == 0) return;
    if (index < 0 || index >= m_search.resultCount()) return;

    const auto& sr = m_search.getResult(index);
    m_cursor.setPosition(sr.line, sr.col);
    ensureCursorVisible();
}

// ==================== 文件操作 ====================
void Editor::newFile()
{
    m_buffer.clear();                   // 清空文本
    m_cursor.setPosition(0, 0);         // 光标复位
    m_fileMgr = FileManager::Manager(); // 重置文件管理器
}

void Editor::openFile()
{
    // 这里是打开文件逻辑，通常调用系统文件选择对话框
}

void Editor::saveFile()
{
    // 保存文件到磁盘
    m_fileMgr.saveFile(m_fileMgr.getCurrentPath(),
                       m_buffer.getLines(),
                       m_fileMgr.getCurrentEncoding());
}

void Editor::saveFileAs()
{
    // 另存为逻辑
}

// 检查文件是否未保存
bool Editor::checkUnsavedChanges()
{
    return true; // 简化处理，实际应弹出确认框
}

// ==================== 剪贴板 ====================
void Editor::copyToClipboard()
{
    std::wstring text = m_selection.getSelectedText(m_buffer);
    std::string utf8 = wideToUtf8(text);
    SDL_SetClipboardText(utf8.c_str());
}

void Editor::cutToClipboard()
{
    copyToClipboard();
    m_selection.deleteSelected(m_buffer);
}

void Editor::pasteFromClipboard()
{
    char *clipText = SDL_GetClipboardText();
    std::wstring text = utf8ToWide(std::string(clipText));
    SDL_free(clipText);

    m_buffer.insertText(m_cursor.line(), m_cursor.col(), text);
}

// ==================== 编码转换辅助 ====================
// UTF-8 转 宽字符
std::wstring Editor::utf8ToWide(const std::string &utf8)
{
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring result(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &result[0], wlen);
    return result;
}

// 宽字符 转 UTF-8
std::string Editor::wideToUtf8(const std::wstring &ws)
{
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string result(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, &result[0], len, nullptr, nullptr);
    return result;
}
