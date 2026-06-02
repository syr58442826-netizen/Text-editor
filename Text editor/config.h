// 防止头文件被重复包含（标准C++头文件保护）
#ifndef CONFIG_H
#define CONFIG_H

// 引入SDL2图形库核心头文件（用于窗口、渲染、颜色等）
#include <SDL2/SDL.h>
// 引入C++标准字符串库（用于文本、文件名存储）
#include <string>
// 引入C++标准动态数组库（用于存储多行文本、搜索结果等）
#include <vector>

// ==================== 枚举类型（全局可用） ====================
// 枚举：给一组相关常量命名，代码更易读、更安全

/**
 * @brief 编辑器工作模式
 * 编辑器支持两种核心显示/编辑模式
 */
enum class EditorMode
{
    TEXT, // 普通文本模式（默认，显示文字、正常编辑）
    HEX   // 十六进制模式（显示文件原始字节数据）
};

/**
 * @brief 文件字符编码格式
 * 用于标识当前打开文件的编码，决定文本渲染方式
 */
enum class Encoding
{
    UTF8, // UTF-8编码（最常用，支持多语言）
    GBK,  // GBK编码（中文Windows默认编码）
    ANSI  // ANSI编码（系统默认编码，兼容旧文件）
};

/**
 * @brief 编辑器支持的所有命令类型
 * 键盘、菜单、按钮操作最终都会转换为对应的命令执行
 */
enum class CommandType
{
    NONE, // 无任何命令（初始状态）

    // 文本编辑基础命令
    INSERT_CHAR,     // 插入字符
    DELETE_FORWARD,  // 向前删除（Delete键）
    DELETE_BACKWARD, // 向后删除（Backspace键）
    NEWLINE,         // 换行（Enter键）
    TAB,             // 插入Tab/缩进

    // 光标移动命令
    MOVE_LEFT,       // 光标左移
    MOVE_RIGHT,      // 光标右移
    MOVE_UP,         // 光标上移
    MOVE_DOWN,       // 光标下移
    MOVE_HOME,       // 光标移到行首
    MOVE_END,        // 光标移到行尾
    MOVE_PAGE_UP,    // 向上翻页
    MOVE_PAGE_DOWN,  // 向下翻页
    MOVE_WORD_LEFT,  // 光标向左跳一个单词
    MOVE_WORD_RIGHT, // 光标向右跳一个单词

    // 文本选择与剪贴板命令
    SELECT_ALL, // 全选文本
    COPY,       // 复制
    CUT,        // 剪切
    PASTE,      // 粘贴

    // 查找替换命令
    FIND,        // 打开查找
    FIND_NEXT,   // 查找下一个
    FIND_PREV,   // 查找上一个
    REPLACE,     // 替换
    REPLACE_ALL, // 全部替换

    // 文件操作命令
    FILE_NEW,     // 新建文件
    FILE_LOAD,    // 打开文件
    FILE_SAVE,    // 保存文件
    FILE_SAVE_AS, // 另存为

    // 界面格式命令
    FORMAT_FONT_INC, // 增大字体
    FORMAT_FONT_DEC, // 减小字体

    // 程序控制命令
    TOGGLE_HEX_MODE, // 切换文本/十六进制模式
    QUIT             // 退出编辑器
};

// ==================== 结构体类型（全局可用） ====================
// 结构体：用于封装一组相关数据，描述编辑器中的核心对象

/**
 * @brief 光标位置结构体
 * 存储光标在文本中的 行号 + 列号
 */
struct CursorPos
{
    int line = 0; // 行号（从0开始计数）
    int col = 0;  // 列号（从0开始计数）

    // 重载 == 运算符：判断两个光标位置是否相同
    bool operator==(const CursorPos &o) const
    {
        return line == o.line && col == o.col;
    }

    // 重载 != 运算符：判断两个光标位置是否不同
    bool operator!=(const CursorPos &o) const
    {
        return !(*this == o);
    }

    // 重载 < 运算符：用于比较光标位置先后（用于选区、排序等）
    bool operator<(const CursorPos &o) const
    {
        // 先比较行号，行小则位置靠前；行相同则比较列号
        if (line != o.line)
            return line < o.line;
        return col < o.col;
    }
};

/**
 * @brief 搜索结果结构体
 * 存储查找到的文本位置和长度，用于高亮显示
 */
struct SearchResult
{
    int line = 0;   // 匹配结果所在行
    int col = 0;    // 匹配结果起始列
    int length = 0; // 匹配文本长度
};

/**
 * @brief 视觉行结构体（自动换行用）
 * 当一行文本过长时，会自动折成多行显示，每一行就是一个VisualLine
 */
struct VisualLine
{
    int srcLine = 0;   // 原始文本行号（对应真实文本的第几行）
    int startCol = 0;  // 本行在原始文本中的起始列
    int charCount = 0; // 本行显示的字符数量
};

/**
 * @brief 编辑器命令结构体
 * 封装一个完整的操作命令：类型+参数+组合键
 */
struct Command
{
    CommandType type = CommandType::NONE; // 命令类型（必选）
    wchar_t ch = 0;                       // 插入的字符（仅插入命令使用）
    bool shift = false;                   // 是否按下Shift键
    bool ctrl = false;                    // 是否按下Ctrl键
};

// ==================== 配置常量命名空间 ====================
// 命名空间Config：把所有配置常量打包，避免全局命名冲突
namespace Config
{

    // ==================== 字体与界面布局常量 ====================
    constexpr int DEFAULT_FONT_SIZE = 18;     // 默认字体大小
    constexpr int MIN_FONT_SIZE = 8;          // 最小允许字体大小
    constexpr int MAX_FONT_SIZE = 72;         // 最大允许字体大小
    constexpr int LINE_SPACING = 2;           // 文本行间距（像素）
    constexpr int LINE_NUMBER_WIDTH = 0;      // 行号区域宽度（像素），行号已禁用，仅保留最小左边距
    constexpr int TEXT_MARGIN_LEFT = 8;       // 文本左侧边距（像素）
    constexpr int SCROLL_BAR_WIDTH = 14;      // 滚动条宽度（像素）
    constexpr int CURSOR_BLINK_RATE_MS = 530; // 光标闪烁间隔（毫秒）
    constexpr int STATUS_BAR_HEIGHT = 24;     // 底部状态栏高度（像素）
    constexpr int SCROLL_LINES_PER_WHEEL = 3; // 鼠标滚轮滚动一次的行数
    constexpr int CURSOR_WIDTH = 2;           // 光标宽度（像素）
    constexpr int HEX_BYTES_PER_LINE = 16;    // 十六进制模式每行显示16字节
    constexpr int DEFAULT_WINDOW_W = 1024;    // 窗口默认宽度
    constexpr int DEFAULT_WINDOW_H = 768;     // 窗口默认高度

    // ==================== 颜色工具函数 ====================
    /**
     * @brief 创建SDL颜色（内联函数）
     * @param r 红(0-255) g 绿(0-255) b 蓝(0-255) a 透明度(0-255)
     * @return 标准SDL_Color颜色值
     * 注：constexpr不能直接初始化SDL_Color，所以用inline函数
     */
    inline SDL_Color MakeColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a)
    {
        SDL_Color c = {r, g, b, a};
        return c;
    }

} // namespace Config结束

// ==================== 全局颜色宏定义 ====================
// 宏定义：全局直接使用，快速获取界面各元素颜色
#define COLOR_BG Config::MakeColor(39, 40, 34, 255)             // 主背景色
#define COLOR_TEXT Config::MakeColor(248, 248, 242, 255)        // 普通文本色
#define COLOR_CURSOR Config::MakeColor(255, 255, 255, 255)      // 光标颜色
#define COLOR_SELECTION Config::MakeColor(73, 72, 62, 180)      // 文本选区背景色
#define COLOR_SEARCH_HL Config::MakeColor(255, 255, 0, 100)     // 搜索高亮色
#define COLOR_LINE_NUM Config::MakeColor(117, 113, 94, 255)     // 行号文本色
#define COLOR_STATUS_BG Config::MakeColor(30, 30, 28, 255)      // 状态栏背景色
#define COLOR_STATUS_TEXT Config::MakeColor(166, 166, 162, 255) // 状态栏文本色
#define COLOR_SCROLL_BG Config::MakeColor(50, 50, 46, 255)      // 滚动条背景色
#define COLOR_SCROLL_FG Config::MakeColor(100, 100, 96, 255)    // 滚动条滑块色
#define COLOR_HEX_OFFSET Config::MakeColor(117, 113, 94, 255)   // 十六进制偏移地址色
#define COLOR_HEX_BYTES Config::MakeColor(102, 217, 239, 255)   // 十六进制字节颜色
#define COLOR_HEX_ASCII Config::MakeColor(248, 248, 242, 255)   // 十六进制ASCII字符颜色

#endif // CONFIG_H  头文件保护结束