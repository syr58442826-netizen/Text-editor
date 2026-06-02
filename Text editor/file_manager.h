/**
 * file_manager.h - 文件管理器
 *
 * 负责文本文件的读写操作，支持多种编码格式：
 * - UTF-8（默认，带 BOM 检测）
 * - GBK/GB2312（中文 Windows 传统编码）
 * - ANSI（系统本地编码）
 *
 * 提供编码自动检测功能：通过扫描文件开头的字节序列判断编码。
 */

#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include "config.h"
#include <string>
#include <vector>

namespace FileManager {

/**
 * 文件管理器 - 处理所有文件 I/O
 *
 * 所有读取操作返回 vector<wstring>（内部格式）。
 * 所有写入操作接受 vector<wstring> 并按指定编码写出。
 */
class Manager {
public:
    Manager();

    // ========== 文件操作 ==========

    /**
     * 从文件读取文本内容
     * @param path 文件路径
     * @param detectedEncoding [out] 检测到的编码
     * @return 文本行数组（失败返回空 vector）
     */
    std::vector<std::wstring> openFile(const std::string& path,
                                        Encoding& detectedEncoding);

    /**
     * 保存文本到文件
     * @param path     文件路径
     * @param lines    文本行数组
     * @param encoding 目标编码
     * @return 是否成功
     */
    bool saveFile(const std::string& path,
                  const std::vector<std::wstring>& lines,
                  Encoding encoding = Encoding::UTF8);

    // ========== 查询 ==========

    /** 获取当前文件路径 */
    const std::string& getCurrentPath() const;

    /** 设置当前文件路径 */
    void setCurrentPath(const std::string& path);

    /** 是否有当前文件路径 */
    bool hasPath() const;

    /** 获取当前编码 */
    Encoding getCurrentEncoding() const;

    /** 获取指定编码的显示名称 */
    static std::string encodingName(Encoding enc);

private:
    std::string      m_currentPath;      // 当前文件路径
    Encoding m_currentEncoding;  // 当前文件编码

    /** 检测文件的编码类型 */
    Encoding detectEncoding(const std::vector<char>& rawData) const;

    /** 将 UTF-8 原始字节转为 wstring 行 */
    std::vector<std::wstring> decodeUTF8(const std::vector<char>& rawData) const;

    /** 将 GBK 原始字节转为 wstring 行 */
    std::vector<std::wstring> decodeGBK(const std::vector<char>& rawData) const;

    /** 将 wstring 行编码为 UTF-8 字节 */
    std::vector<char> encodeUTF8(const std::vector<std::wstring>& lines) const;

    /** 将 wstring 行编码为 GBK 字节 */
    std::vector<char> encodeGBK(const std::vector<std::wstring>& lines) const;
};

} // namespace FileManager

#endif // FILE_MANAGER_H
