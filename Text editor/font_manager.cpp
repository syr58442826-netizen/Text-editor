/**
 * font_manager.cpp - 字体管理器实现
 *
 * 封装 TTF_Font 的使用，提供简便的加载、测量、字号调整接口。
 * 文本测量使用 TTF_SizeUNICODE 获取 UTF-16 字符串的像素尺寸。
 */

#include "font_manager.h"
#include <stdexcept>

namespace FontManager {

// ==================== 构造/析构 ====================

Manager::Manager(const std::string& fontPath, int fontSize)
    : m_fontPath(fontPath), m_fontSize(fontSize) {
    m_font = TTF_OpenFont(fontPath.c_str(), fontSize);
    if (!m_font) {
        throw std::runtime_error("无法加载字体: " + fontPath +
                                 " - " + std::string(TTF_GetError()));
    }
    m_lineHeight = TTF_FontHeight(m_font) + Config::LINE_SPACING;
}

Manager::~Manager() {
    if (m_font) {
        TTF_CloseFont(m_font);
        m_font = nullptr;
    }
}

Manager::Manager(Manager&& other) noexcept
    : m_font(other.m_font)
    , m_fontPath(std::move(other.m_fontPath))
    , m_fontSize(other.m_fontSize)
    , m_lineHeight(other.m_lineHeight) {
    other.m_font = nullptr;
}

Manager& Manager::operator=(Manager&& other) noexcept {
    if (this != &other) {
        if (m_font) TTF_CloseFont(m_font);
        m_font       = other.m_font;
        m_fontPath   = std::move(other.m_fontPath);
        m_fontSize   = other.m_fontSize;
        m_lineHeight = other.m_lineHeight;
        other.m_font = nullptr;
    }
    return *this;
}

// ==================== 字体操作 ====================

TTF_Font* Manager::getFont() const {
    return m_font;
}

int Manager::getFontSize() const {
    return m_fontSize;
}

void Manager::setFontSize(int newSize) {
    if (newSize == m_fontSize || newSize < Config::MIN_FONT_SIZE ||
        newSize > Config::MAX_FONT_SIZE) {
        return;
    }

    TTF_Font* newFont = TTF_OpenFont(m_fontPath.c_str(), newSize);
    if (!newFont) return;

    if (m_font) TTF_CloseFont(m_font);
    m_font       = newFont;
    m_fontSize   = newSize;
    m_lineHeight = TTF_FontHeight(m_font) + Config::LINE_SPACING;
}

int Manager::getLineHeight() const {
    return m_lineHeight;
}

int Manager::getAscent() const {
    if (!m_font) return 0;
    return TTF_FontAscent(m_font);
}

// ==================== 文本测量 ====================

int Manager::measureTextWidth(const std::wstring& text) const {
    if (!m_font || text.empty()) return 0;
    int w = 0, h = 0;
    // TTF_SizeUNICODE 接受 UTF-16 编码的 uint16_t 数组
    TTF_SizeUNICODE(m_font, reinterpret_cast<const Uint16*>(text.c_str()),
                    &w, &h);
    return w;
}

int Manager::measureCharWidth(wchar_t ch) const {
    return measureTextWidth(std::wstring(1, ch));
}

void Manager::measureTextSize(const std::wstring& text, int& w, int& h) const {
    if (!m_font || text.empty()) {
        w = 0; h = 0;
        return;
    }
    TTF_SizeUNICODE(m_font, reinterpret_cast<const Uint16*>(text.c_str()),
                    &w, &h);
}

// ==================== 查询 ====================

bool Manager::isLoaded() const {
    return m_font != nullptr;
}

} // namespace FontManager
