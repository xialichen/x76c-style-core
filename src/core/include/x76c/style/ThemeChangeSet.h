#ifndef X76C_STYLE_THEMECHANGESET_H
#define X76C_STYLE_THEMECHANGESET_H

#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/TokenId.h>

#include <optional>
#include <utility>
#include <vector>

namespace x76c::style
{
class ThemeSnapshot;

/** @brief 独立只读的主题变更集。仅保留变化标识和类别，不持有快照、值或类型实现。
 *  安全交接后，多个线程可对同一份变更集并发判空、枚举和查询。
 *  所有访问结束后，可在非创建线程释放最后一份变更集。
 */
class ThemeChangeSet final
{
public:
    /** @brief 从起点到终点的变化类别。 */
    enum class Kind
    {
        Added,   ///< 仅终点有可用值。
        Removed, ///< 仅起点有可用值。
        Modified ///< 两端都有值，但不同或无法确认相等。
    };

    /** @brief 一条记录：完整 Token 标识及其变化类别。 */
    using Entry = std::pair<TokenId, Kind>;

    /** @brief 直接比较两份就绪快照的解析值，无需提交。自比较始终为空。
     *  只比较指定端点，按区分大小写的完整标识匹配，不累计中间变化，不依赖声明或枚举顺序。
     *  更名记为移除旧标识和新增新标识。后续比较不改变已返回的变更集。
     *  按快照保留的定义判等。无法确认设计类型身份一致时记为修改，不调用双方比较器。
     *  安全交接后可并发比较同一对快照。自定义比较器须支持并发调用，其异常原样传播。
     */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemeChangeSet compare(const ThemeSnapshot &from,
                                                                      const ThemeSnapshot &to);

    /** @brief 是否没有变化记录。 */
    [[nodiscard]] bool isEmpty() const noexcept
    {
        return m_entries.empty();
    }

    /** @brief 返回全部变化记录的副本。每个变化标识仅出现一次，顺序不保证。 */
    [[nodiscard]] std::vector<Entry> entries() const
    {
        return m_entries;
    }

    /** @brief 按完整标识查询类别。未变化或两端均无值时均返回空，不插入记录。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT std::optional<Kind> kind(const TokenId &id) const;

private:
    ThemeChangeSet() = default;

    std::vector<Entry> m_entries;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMECHANGESET_H
