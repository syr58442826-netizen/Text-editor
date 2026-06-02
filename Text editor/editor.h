/**
 * editor.h - 编辑器顶层协调器
 *
 * 拥有所有子系统，协调事件→命令→执行→渲染的完整管线。
 * 是程序的主控制器，连接模型层和视图层。
 */

#ifndef EDITOR_H
#define EDITOR_H

#include "config.h"
#include "text_buffer.h"
#include "cursor.h"
#include "selection.h"
#include "font_manager.h"
#include "word_wrap.h"
#include "renderer.h"
#include "input_handler.h"
#include "search_engine.h"
#include "file_manager.h"
#include <SDL2/SDL.h>
#include <string>

/**
 * 编辑器主类 - 程序的顶层协调器
 *
 * 拥有所有子系统并管理它们之间的交互。
 * 构造函数负责 SDL 初始化，析构函数负责清理。
 */
class Editor {
public:
    /** 构造函数：初始化 SDL、字体、窗口、所有子系统 */
    Editor();

    /** 析构函数：按逆序清理所有资源 */
    ~Editor();

    // 禁止拷贝
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    // ========== 主循环 ==========

    /** 运行编辑器主循环（事件轮询 + 渲染） */
    void run();

private:
    // ========== SDL 资源 ==========
    SDL_Window*   m_window   = nullptr;
    SDL_Renderer* m_renderer = nullptr;

    // ========== 子系统 ==========
    TextBuffer::Buffer    m_buffer;       // 文本模型
    Cursor::Caret         m_cursor;       // 光标
    Selection::Manager    m_selection;    // 选择管理器
    FontManager::Manager* m_fontMgr;      // 字体管理器（指针，SDL 初始化后创建）
    WordWrap::Engine      m_wordWrap;     // 自动换行
    Renderer::View        m_rendererView; // 渲染器
    InputHandler::Processor m_input;      // 输入处理器
    SearchEngine::Engine  m_search;       // 搜索引擎
    FileManager::Manager  m_fileMgr;      // 文件管理器

    // ========== 状态 ==========
    int  m_scrollY = 0;    // 垂直滚动偏移（像素）
    int  m_scrollX = 0;    // 水平滚动偏移（像素）
    bool m_running = true; // 主循环控制

    // 搜索/替换状态
    bool         m_searchMode   = false;  // 是否在搜索模式
    bool         m_replaceMode  = false;  // 是否在替换模式
    std::wstring m_searchInput;           // 搜索/替换输入文本
    std::wstring m_replaceInput;          // 替换文本
    int          m_searchInputPhase = 0;  // 0=输入搜索词, 1=输入替换词

    // IME 输入法状态
    std::wstring m_imeComposition;        // IME 正在组合的文字（拼音未转汉字前的中间状态）
    int          m_imeCursor = 0;         // IME 组合光标位置
    // 候选字列表（从系统 IME 读取，自己绘制）
    std::vector<std::wstring> m_candidateList;  // 候选字列表
    int          m_candidateSel = 0;       // 当前选中的候选字索引（0-based）
    int          m_candidatePageStart = 0; // 候选列表当前页起始索引

    // Windows 原生窗口句柄（用于 IMM32 API 查询输入法）
    void* m_nativeHwnd = nullptr;

    /** 从系统 IME 读取候选字列表 */
    void updateCandidateList();

    // 状态栏文本（缓存）
    std::string m_statusText;

    // ========== 事件处理 ==========

    /** 处理单个 SDL 事件 */
    void handleEvent(const SDL_Event& event);

    /** 执行编辑器命令 */
    void executeCommand(const Command& cmd);

    // ========== 鼠标处理 ==========

    /** 将屏幕像素坐标转换为光标位置 */
    CursorPos screenToCursor(int screenX, int screenY);

    /** 处理鼠标滚轮 */
    void handleMouseWheel(const SDL_MouseWheelEvent& event);

    /** 处理鼠标按下 */
    void handleMouseDown(const SDL_MouseButtonEvent& event);

    /** 处理鼠标移动（拖拽选择） */
    void handleMouseMotion(const SDL_MouseMotionEvent& event);

    // ========== 渲染 ==========

    /** 渲染完整一帧 */
    void render();

    /** 更新自动换行计算 */
    void updateWordWrap();

    /** 更新状态栏文本 */
    void updateStatusText();

    // ========== 滚动 ==========

    /** 确保光标在可见区域内（水平和垂直双向） */
    void ensureCursorVisible();

    /** 获取最大垂直滚动偏移 */
    int getMaxScrollY() const;

    /** 获取最大水平滚动偏移 */
    int getMaxScrollX() const;

    /** 更新 IME 输入法候选窗口位置（跟随光标） */
    void updateIMERect();

    // ========== 搜索/替换 ==========

    /** 执行搜索 */
    void performSearch();

    /** 导航到指定搜索结果 */
    void navigateToSearchResult(int index);

    // ========== 文件操作 ==========

    /** 新建文件 */
    void newFile();

    /** 打开文件 */
    void openFile();

    /** 保存文件 */
    void saveFile();

    /** 另存为 */
    void saveFileAs();

    /** 检查是否有未保存的更改 */
    bool checkUnsavedChanges();

    // ========== 剪贴板 ==========

    /** 复制选中文字到系统剪贴板 */
    void copyToClipboard();

    /** 剪切选中文字到系统剪贴板 */
    void cutToClipboard();

    /** 从系统剪贴板粘贴文字 */
    void pasteFromClipboard();

    // ========== 辅助 ==========

    /** 计算光标在屏幕上的像素 X 坐标 */
    int cursorPixelX() const;

    /** UTF-8 转 wstring */
    static std::wstring utf8ToWide(const std::string& utf8);

    /** wstring 转 UTF-8 */
    static std::string wideToUtf8(const std::wstring& ws);
};

#endif // EDITOR_H
