/**
 * font_manager.h - 字体管理器
 *
 * 使用 RAII 管理 TTF_Font 资源的生命周期。
 * 支持字号调整和色彩设置。
 * 提供文本测量功能（像素宽度、高度）。
 */

#ifndef FONT_MANAGER_H
#define FONT_MANAGER_H

#include "config.h"
#include <SDL2/SDL_ttf.h>
#include <string>

namespace FontManager {

/**
 * 字体管理器 - TTF_Font 的 RAII 封装
 *
 * 一个 Manager 实例对应一个字号的一种字体。
 * 负责字体的加载、关闭和文本尺寸测量。
 */
class Manager {
public:
    /** 构造函数：加载指定路径的字体文件 */
    Manager(const std::string& fontPath, int fontSize);

    /** 析构函数：自动释放字体资源 */
    ~Manager();

    // 禁止拷贝（TTF_Font 不可共享）
    Manager(const Manager&) = delete;
    Manager& operator=(const Manager&) = delete;

    // 允许移动
    Manager(Manager&& other) noexcept;
    Manager& operator=(Manager&& other) noexcept;

    // ========== 字体操作 ==========

    /** 获取底层 TTF_Font 指针（供渲染使用） */
    TTF_Font* getFont() const;

    /** 获取当前字号 */
    int getFontSize() const;

    /** 更改字号（关闭旧字体，加载同路径的新字号） */
    void setFontSize(int newSize);

    /** 获取字体行高（含行间距） */
    int getLineHeight() const;

    /** 获取字体上沿高度（用于基线计算） */
    int getAscent() const;

    // ========== 文本测量 ==========

    /** 测量宽字符串的像素宽度 */
    int measureTextWidth(const std::wstring& text) const;

    /** 测量单个字符的像素宽度 */
    int measureCharWidth(wchar_t ch) const;

    /** 测量宽字符串的像素尺寸（宽+高） */
    void measureTextSize(const std::wstring& text, int& w, int& h) const;

    // ========== 查询 ==========

    /** 字体是否加载成功 */
    bool isLoaded() const;

private:
    TTF_Font*   m_font      = nullptr;  // SDL_ttf 字体对象
    std::string m_fontPath;             // 字体文件路径
    int         m_fontSize  = 0;        // 当前字号
    int         m_lineHeight = 0;       // 缓存的行高
};

} // namespace FontManager

#endif // FONT_MANAGER_H
