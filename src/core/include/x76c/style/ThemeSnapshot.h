#ifndef X76C_STYLE_THEMESNAPSHOT_H
#define X76C_STYLE_THEMESNAPSHOT_H

#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <any>
#include <map>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>

namespace x76c::style
{
/** @brief 可独立保留的只读主题快照，副本共享不可变的值。 */
class ThemeSnapshot final
{
public:
    /** @brief 是否未收录任何可用值。 */
    [[nodiscard]] bool isEmpty() const noexcept
    {
        return m_values->empty();
    }

    /** @brief 返回全部可用值的完整 Token 标识副本，每个标识恰好出现一次，顺序不保证。
     *  不按必需项或契约声明筛选；引用方与目标分别列出。空快照返回空列表。
     */
    [[nodiscard]] std::vector<TokenId> tokenIds() const
    {
        std::vector<TokenId> ids;
        ids.reserve(m_values->size());
        for (const Values::value_type &entry : *m_values)
        {
            ids.push_back(entry.first);
        }
        return ids;
    }

    /** @brief 是否收录此完整标识的可用值，与预期类型无关。 */
    [[nodiscard]] bool contains(const TokenId &id) const
    {
        return m_values->find(id) != m_values->end();
    }

    /** @brief 实际值类型：原生存储类型或完整设计类型标识。标识相同不保证设计类型身份相同。 */
    using ActualType = std::variant<std::type_index, TypeId>;

    /** @brief 按完整 Token 标识查询解析后的实际值类型。引用沿用目标类型，无可用值时返回空。 */
    [[nodiscard]] std::optional<ActualType> actualType(const TokenId &id) const
    {
        const Values::const_iterator found = m_values->find(id);
        if (found == m_values->end())
        {
            return std::nullopt;
        }
        if (const DesignValue *value = std::get_if<DesignValue>(&found->second))
        {
            return value->type().id();
        }
        return std::type_index(std::get<Native>(found->second)->type());
    }

    /** @brief 按完整标识取得保留注册类型身份的设计值副本；原生值或未收录时返回空。 */
    [[nodiscard]] std::optional<DesignValue> designValue(const TokenId &id) const
    {
        if (const DesignValue *value = find<DesignValue>(id))
        {
            return *value;
        }
        return std::nullopt;
    }

    /** @brief 返回该项的实际原生存储类型，无原生值时返回空。 */
    [[nodiscard]] std::optional<std::type_index> storageType(const TokenId &id) const
    {
        const Native *value = find<Native>(id);
        if (!value)
        {
            return std::nullopt;
        }
        return (*value)->type();
    }

    /** @brief 仅在原生存储类型严格匹配 T 时返回副本，不作转换。
     *  返回空时，contains(id) 为真表示类型不匹配，否则表示未收录。T 的复制构造异常原样传播。
     */
    template <typename T> [[nodiscard]] std::optional<T> nativeValue(const TokenId &id) const
    {
        if (const Native *native = find<Native>(id))
        {
            const Native owner = *native;
            if (const T *value = std::any_cast<T>(owner.get()))
            {
                return std::optional<T>(std::in_place, *value);
            }
        }
        return std::nullopt;
    }

    ThemeSnapshot(const ThemeSnapshot &) = default;
    ThemeSnapshot &operator=(const ThemeSnapshot &) = default;

private:
    friend class ThemePreparation;
    using Native = std::shared_ptr<const std::any>;
    using Values = std::map<TokenId, std::variant<Native, DesignValue>>;

    template <typename T> const T *find(const TokenId &id) const
    {
        const auto found = m_values->find(id);
        return found == m_values->end() ? nullptr : std::get_if<T>(&found->second);
    }

    explicit ThemeSnapshot(Values values) : m_values(std::make_shared<const Values>(std::move(values))) {}

    std::shared_ptr<const Values> m_values;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMESNAPSHOT_H
