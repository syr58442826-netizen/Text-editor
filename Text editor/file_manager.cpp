/**
 * file_manager.cpp - 文件管理器实现
 *
 * 编码检测策略：
 * 1. UTF-8 BOM (EF BB BF) → UTF-8
 * 2. 扫描前 4KB，尝试按 UTF-8 解码（验证多字节序列合法性）
 * 3. 如果 UTF-8 验证失败 → 假定为 GBK/ANSI
 *
 * Windows API 使用：
 * - MultiByteToWideChar: 多字节编码 → UTF-16 (wstring)
 * - WideCharToMultiByte: UTF-16 (wstring) → 多字节编码
 */

#include "file_manager.h" // 引入文件管理器头文件
#include <fstream>        // 文件读写（C++标准库）
#include <windows.h>      // Windows系统API（编码转换）

// 文件管理器所有功能都放在这个命名空间里，避免名字冲突
namespace FileManager
{

    // ==================== 构造函数 ====================
    // 构造函数：初始化默认编码为 UTF-8
    Manager::Manager() : m_currentEncoding(Encoding::UTF8) {}

    // ==================== 文件打开（核心） ====================
    /**
     * @brief 打开文件并自动识别编码，转换为程序内部使用的宽字符串（wstring）
     * @param path 文件路径
     * @param detectedEncoding 输出参数：返回检测到的文件编码
     * @return 按行拆分的文本内容（vector<wstring>）
     */
    std::vector<std::wstring> Manager::openFile(const std::string &path,
                                                Encoding &detectedEncoding)
    {
        // 以【二进制模式】打开文件，并直接跳到文件末尾
        // ios::binary：二进制模式（不自动处理换行）
        // ios::ate：打开后直接跳到文件尾
        std::ifstream file(path, std::ios::binary | std::ios::ate);

        // 如果文件打开失败，返回空内容
        if (!file.is_open())
            return {};

        // 获取文件总大小（因为已经在文件尾，tellg()就是文件大小）
        std::streamsize size = file.tellg();
        // 把文件指针移回文件开头，准备读取
        file.seekg(0, std::ios::beg);

        // 如果是空文件
        if (size <= 0)
        {
            m_currentPath = path;              // 记录文件路径
            detectedEncoding = Encoding::UTF8; // 默认编码UTF-8
            m_currentEncoding = Encoding::UTF8;
            return {L""}; // 返回一行空内容
        }

        // 创建缓冲区，把整个文件读进内存
        std::vector<char> rawData(static_cast<size_t>(size));
        file.read(rawData.data(), size); // 读取全部字节
        file.close();                    // 关闭文件

        // 自动检测文件编码（UTF-8 / GBK）
        Encoding enc = detectEncoding(rawData);
        detectedEncoding = enc;  // 输出检测结果
        m_currentEncoding = enc; // 保存当前编码
        m_currentPath = path;    // 保存当前文件路径

        // 根据检测到的编码，把【原始字节】解码成【程序能显示的文字】
        switch (enc)
        {
        case Encoding::UTF8:
            return decodeUTF8(rawData); // UTF-8 解码
        case Encoding::GBK:
        case Encoding::ANSI:
            return decodeGBK(rawData); // GBK 解码
        default:
            return {L""}; // 不支持的编码，返回空
        }
    }

    // ==================== 文件保存（核心） ====================
    /**
     * @brief 把编辑好的内容保存到文件
     * @param path 保存路径
     * @param lines 文本内容（按行）
     * @param encoding 要保存的编码格式
     * @return 保存成功返回 true，失败 false
     */
    bool Manager::saveFile(const std::string &path,
                           const std::vector<std::wstring> &lines,
                           Encoding encoding)
    {
        std::vector<char> data; // 最终要写入文件的字节数据

        // 根据指定编码，把文本转换成字节
        switch (encoding)
        {
        case Encoding::UTF8:
            data = encodeUTF8(lines); // 转成 UTF-8 字节
            break;
        case Encoding::GBK:
        case Encoding::ANSI:
            data = encodeGBK(lines); // 转成 GBK 字节
            break;
        default:
            return false; // 不支持的编码
        }

        // 以二进制模式打开文件，准备写入
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open())
            return false;

        // 把字节数据写入文件
        file.write(data.data(), data.size());
        file.close();

        // 更新当前文件信息
        m_currentPath = path;
        m_currentEncoding = encoding;
        return true;
    }

    // ==================== 信息查询接口 ====================
    // 获取当前文件路径
    const std::string &Manager::getCurrentPath() const
    {
        return m_currentPath;
    }

    // 设置当前文件路径
    void Manager::setCurrentPath(const std::string &path)
    {
        m_currentPath = path;
    }

    // 判断是否已经打开/保存过文件（是否有路径）
    bool Manager::hasPath() const
    {
        return !m_currentPath.empty();
    }

    // 获取当前文件编码
    Encoding Manager::getCurrentEncoding() const
    {
        return m_currentEncoding;
    }

    // 把编码枚举转成可读的名字（UTF-8 / GBK / ANSI）
    std::string Manager::encodingName(Encoding enc)
    {
        switch (enc)
        {
        case Encoding::UTF8:
            return "UTF-8";
        case Encoding::GBK:
            return "GBK";
        case Encoding::ANSI:
            return "ANSI";
        default:
            return "Unknown";
        }
    }

    // ==================== 编码自动检测（核心算法） ====================
    /**
     * @brief 根据文件原始字节，自动判断是 UTF-8 还是 GBK
     * @param rawData 文件原始字节
     * @return 检测出的编码
     */
    Encoding Manager::detectEncoding(const std::vector<char> &rawData) const
    {
        if (rawData.empty())
            return Encoding::UTF8;

        // 1. 检查是否有 UTF-8 BOM 头：EF BB BF
        // BOM = 文件开头标记，用来明确表示这是UTF-8
        if (rawData.size() >= 3 &&
            static_cast<unsigned char>(rawData[0]) == 0xEF &&
            static_cast<unsigned char>(rawData[1]) == 0xBB &&
            static_cast<unsigned char>(rawData[2]) == 0xBF)
        {
            return Encoding::UTF8;
        }

        // 2. 检查 UTF-16 LE BOM（这里简化处理为UTF-8）
        if (rawData.size() >= 2 &&
            static_cast<unsigned char>(rawData[0]) == 0xFF &&
            static_cast<unsigned char>(rawData[1]) == 0xFE)
        {
            return Encoding::UTF8;
        }

        // 3. 扫描前 4KB 数据，验证是否符合 UTF-8 编码规则
        bool isUtf8 = true;
        size_t i = 0;
        size_t scanLen = std::min(rawData.size(), size_t(4096)); // 最多扫描4KB

        // 逐字节检查 UTF-8 格式是否合法
        while (i < scanLen)
        {
            unsigned char c = static_cast<unsigned char>(rawData[i]);

            if (c < 0x80)
            {
                // ASCII 字符（英文、数字），合法
                ++i;
            }
            else if (c < 0xC0)
            {
                // 非法：单独出现 UTF-8 续接字节
                isUtf8 = false;
                break;
            }
            else if (c < 0xE0)
            {
                // 2字节 UTF-8 字符（中文常用）
                if (i + 1 >= scanLen ||
                    (static_cast<unsigned char>(rawData[i + 1]) & 0xC0) != 0x80)
                {
                    isUtf8 = false;
                    break;
                }
                i += 2;
            }
            else if (c < 0xF0)
            {
                // 3字节 UTF-8 字符
                if (i + 2 >= scanLen ||
                    (static_cast<unsigned char>(rawData[i + 1]) & 0xC0) != 0x80 ||
                    (static_cast<unsigned char>(rawData[i + 2]) & 0xC0) != 0x80)
                {
                    isUtf8 = false;
                    break;
                }
                i += 3;
            }
            else if (c < 0xF8)
            {
                // 4字节 UTF-8 字符（表情等）
                if (i + 3 >= scanLen ||
                    (static_cast<unsigned char>(rawData[i + 1]) & 0xC0) != 0x80 ||
                    (static_cast<unsigned char>(rawData[i + 2]) & 0xC0) != 0x80 ||
                    (static_cast<unsigned char>(rawData[i + 3]) & 0xC0) != 0x80)
                {
                    isUtf8 = false;
                    break;
                }
                i += 4;
            }
            else
            {
                // 不属于 UTF-8 范围
                isUtf8 = false;
                break;
            }
        }

        // 合法 = UTF-8，不合法 = GBK
        return isUtf8 ? Encoding::UTF8 : Encoding::GBK;
    }

    // ==================== 解码：字节 → 程序内部文字 ====================
    /**
     * @brief UTF-8 字节 → 程序内部 wstring（宽字符）
     */
    std::vector<std::wstring> Manager::decodeUTF8(const std::vector<char> &rawData) const
    {
        std::vector<std::wstring> lines;

        if (rawData.empty())
        {
            lines.push_back(L"");
            return lines;
        }

        // 跳过 UTF-8 BOM 头（EF BB BF）
        size_t offset = 0;
        if (rawData.size() >= 3 &&
            static_cast<unsigned char>(rawData[0]) == 0xEF &&
            static_cast<unsigned char>(rawData[1]) == 0xBB &&
            static_cast<unsigned char>(rawData[2]) == 0xBF)
        {
            offset = 3;
        }

        const char *data = rawData.data() + offset;
        size_t len = rawData.size() - offset;

        // Windows API：UTF-8 → UTF-16（wstring）
        // 先获取需要的宽字符长度
        int wlen = MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len),
                                       nullptr, 0);
        if (wlen <= 0)
        {
            lines.push_back(L"");
            return lines;
        }

        // 分配空间并执行转换
        std::wstring allText(wlen, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len),
                            &allText[0], wlen);

        // 把完整文本按换行符 \n 拆分成多行
        std::wstring currentLine;
        for (wchar_t ch : allText)
        {
            if (ch == L'\n')
            {
                lines.push_back(currentLine);
                currentLine.clear();
            }
            else if (ch != L'\r')
            {
                // 忽略 \r，只保留 \n 作为换行标志
                currentLine += ch;
            }
        }
        lines.push_back(currentLine); // 加入最后一行

        return lines;
    }

    /**
     * @brief GBK 字节 → 程序内部 wstring（宽字符）
     */
    std::vector<std::wstring> Manager::decodeGBK(const std::vector<char> &rawData) const
    {
        std::vector<std::wstring> lines;

        if (rawData.empty())
        {
            lines.push_back(L"");
            return lines;
        }

        const char *data = rawData.data();
        int len = static_cast<int>(rawData.size());

        // Windows API：GBK(CP936) → UTF-16
        int wlen = MultiByteToWideChar(936, 0, data, len, nullptr, 0);
        if (wlen <= 0)
        {
            lines.push_back(L"");
            return lines;
        }

        std::wstring allText(wlen, L'\0');
        MultiByteToWideChar(936, 0, data, len, &allText[0], wlen);

        // 按换行符分行（和UTF8逻辑一样）
        std::wstring currentLine;
        for (wchar_t ch : allText)
        {
            if (ch == L'\n')
            {
                lines.push_back(currentLine);
                currentLine.clear();
            }
            else if (ch != L'\r')
            {
                currentLine += ch;
            }
        }
        lines.push_back(currentLine);

        return lines;
    }

    // ==================== 编码：程序文字 → 文件字节 ====================
    /**
     * @brief 程序内部文字 → UTF-8 字节（带BOM）
     */
    std::vector<char> Manager::encodeUTF8(const std::vector<std::wstring> &lines) const
    {
        std::vector<char> result;

        // 写入 UTF-8 BOM 头（让其他编辑器识别为UTF-8）
        result.push_back(static_cast<char>(0xEF));
        result.push_back(static_cast<char>(0xBB));
        result.push_back(static_cast<char>(0xBF));

        // 逐行转换
        for (size_t li = 0; li < lines.size(); ++li)
        {
            const std::wstring &line = lines[li];

            if (!line.empty())
            {
                // 宽字符串 → UTF-8 字节
                int utf8Len = WideCharToMultiByte(CP_UTF8, 0, line.c_str(),
                                                  static_cast<int>(line.size()), nullptr, 0, nullptr, nullptr);
                if (utf8Len > 0)
                {
                    std::vector<char> utf8Buf(utf8Len);
                    WideCharToMultiByte(CP_UTF8, 0, line.c_str(),
                                        static_cast<int>(line.size()),
                                        utf8Buf.data(), utf8Len, nullptr, nullptr);
                    // 追加到结果
                    result.insert(result.end(), utf8Buf.begin(), utf8Buf.end());
                }
            }

            // 行之间加入 Windows 换行符 \r\n
            if (li < lines.size() - 1)
            {
                result.push_back('\r');
                result.push_back('\n');
            }
        }

        return result;
    }

    /**
     * @brief 程序内部文字 → GBK 字节
     */
    std::vector<char> Manager::encodeGBK(const std::vector<std::wstring> &lines) const
    {
        std::vector<char> result;

        for (size_t li = 0; li < lines.size(); ++li)
        {
            const std::wstring &line = lines[li];

            if (!line.empty())
            {
                // 宽字符串 → GBK 字节
                int gbkLen = WideCharToMultiByte(936, 0, line.c_str(),
                                                 static_cast<int>(line.size()), nullptr, 0, nullptr, nullptr);
                if (gbkLen > 0)
                {
                    std::vector<char> gbkBuf(gbkLen);
                    WideCharToMultiByte(936, 0, line.c_str(),
                                        static_cast<int>(line.size()),
                                        gbkBuf.data(), gbkLen, nullptr, nullptr);
                    result.insert(result.end(), gbkBuf.begin(), gbkBuf.end());
                }
            }

            // Windows 换行符 \r\n
            if (li < lines.size() - 1)
            {
                result.push_back('\r');
                result.push_back('\n');
            }
        }

        return result;
    }

} // namespace FileManager