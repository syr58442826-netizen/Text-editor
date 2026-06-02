/**
 * selection.h - 文本选择管理
 *
 * 管理文本选择范围，采用"锚点-光标"模型：
 * - 锚点 (anchor)：选择开始的固定位置
 * - 光标 (cursor)：选择扩展的动态位置
 * - 两者之间的文本即为选中区域
 */

#ifndef SELECTION_H
#define SELECTION_H

#include "config.h"
#include "text_buffer.h"
#include <string>

namespace Selection {

/**
 * 选择管理器 - 追踪选择范围
 *
 * 使用锚点-光标模型：
 * - start() 设置锚点
 * - extend() 扩展选择到新位置
 * - 提供有序范围访问（较小的位置为 start，较大的为 end）
 */
class Manager {
public:
    Manager();

    // ========== 选择状态 ==========

    /** 是否有活动的选择 */
    bool hasSelection() const;

    /** 清除选择 */
    void clear();

    /** 获取锚点位置 */
    CursorPos anchor() const;

    // ========== 选择操作 ==========

    /** 开始选择（设置锚点） */
    void start(const CursorPos& pos);

    /** 扩展选择（更新光标端） */
    void extend(const CursorPos& pos);

    /** 全选 */
    void selectAll(const TextBuffer::Buffer& buf);

    // ========== 范围查询 ==========

    /** 获取有序范围（start < end 保证成立） */
    void getOrderedRange(CursorPos& start, CursorPos& end) const;

    /** 获取选中的文本内容 */
    std::wstring getSelectedText(const TextBuffer::Buffer& buf) const;

    /** 删除选中的文本并清除选择 */
    void deleteSelected(TextBuffer::Buffer& buf);

    // ========== 命中测试 ==========

    /** 判断指定位置是否在选中范围内 */
    bool contains(int line, int col) const;

    /** 判断指定行的某段范围是否与选择有交集 */
    bool overlaps(int line, int startCol, int endCol) const;

    /** 获取指定行中选中部分的起止列号 */
    void getSelectionForLine(int line, int& selStart, int& selEnd) const;

private:
    CursorPos m_anchor;  // 选择锚点（固定端）
    CursorPos m_cursor;  // 选择光标端（可移动端）
    bool      m_active;  // 选择是否活动
};

} // namespace Selection

#endif // SELECTION_H
