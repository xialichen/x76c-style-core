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
/** @brief 可独立保留的只读主题快照，副本共享不可变的值。
 *  安全交接后可并发枚举和查询同一份快照。全部访问结束后，可在任意线程释放最后一份持有。
 *  扩展值须支持并发只读和任意线程销毁，相关类型实现须保持可用直到值清理完毕。
 */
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
        return find(id) != nullptr;
    }

    /** @brief 实际值类型：原生存储类型或完整设计类型标识。标识相同不保证设计类型身份相同。 */
    using ActualType = std::variant<std::type_index, TypeId>;

    /** @brief 按完整 Token 标识查询解析后的实际值类型。引用沿用目标类型，无可用值时返回空。 */
    [[nodiscard]] std::optional<ActualType> actualType(const TokenId &id) const
    {
        const Values::mapped_type *entry = find(id);
        if (!entry)
        {
            return std::nullopt;
        }
        if (const DesignValue *value = std::get_if<DesignValue>(entry))
        {
            return value->type().id();
        }
        return std::type_index(std::get<Native>(*entry)->type());
    }

    /** @brief 完整标识下没有可用值，不区分缺值原因。 */
    struct Missing final
    {
    };

    /** @brief 已有值，但无法确认满足预期类型。 */
    struct TypeMismatch final
    {
    };

    /** @brief 严格查询结果：缺值、类型不匹配或独立持有的值。不回退、补值或记录日志。
     *  若 T 本身是结果标记类型，按索引 0、1、2 区分三种结果。从结果借用的引用仅在该结果有效且未改变时可用。
     */
    template <typename T> using LookupResult = std::variant<Missing, TypeMismatch, T>;

    /** @brief 按完整标识查询原生值，仅存储类型严格匹配 T 时复制，不转换。复制异常原样传播。 */
    template <typename T> [[nodiscard]] LookupResult<T> lookupNative(const TokenId &id) const
    {
        const Values::mapped_type *entry = find(id);
        if (!entry)
        {
            return LookupResult<T>(std::in_place_index<0>);
        }
        if (const Native *native = std::get_if<Native>(entry))
        {
            // 扩展的复制构造可能释放快照，复制期间独立保留载荷。
            const Native owner = *native;
            if (const T *value = std::any_cast<T>(owner.get()))
            {
                return LookupResult<T>(std::in_place_index<2>, *value);
            }
        }
        return LookupResult<T>(std::in_place_index<1>);
    }

    /** @brief 按完整标识及预期设计类型查询设计值副本。仅类型身份一致时匹配，不按名称或底层表示推断。 */
    [[nodiscard]] LookupResult<DesignValue> lookupDesign(const TokenId &id, const DesignType &expected) const
    {
        const Values::mapped_type *entry = find(id);
        if (!entry)
        {
            return Missing{};
        }
        const DesignValue *value = std::get_if<DesignValue>(entry);
        if (value && value->type().sameIdentity(expected))
        {
            return *value;
        }
        return TypeMismatch{};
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
    friend class ThemeChangeSet;
    using Native = std::shared_ptr<const std::any>;
    using Values = std::map<TokenId, std::variant<Native, DesignValue>>;

    const Values::mapped_type *find(const TokenId &id) const
    {
        const Values::const_iterator found = m_values->find(id);
        return found == m_values->end() ? nullptr : &found->second;
    }

    template <typename T> const T *find(const TokenId &id) const
    {
        return std::get_if<T>(find(id));
    }

    explicit ThemeSnapshot(Values values) : m_values(std::make_shared<const Values>(std::move(values))) {}

    std::shared_ptr<const Values> m_values;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMESNAPSHOT_H
