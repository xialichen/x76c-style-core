#ifndef X76C_STYLE_TOKEN_ID_H
#define X76C_STYLE_TOKEN_ID_H

#include <x76c/style/StyleCoreExport.h>

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <limits>

namespace x76c::style
{
namespace detail
{
struct TokenIdLiteral;
} // namespace detail

/**
 * 区分大小写的完整 Token 标识。标识合法不代表已有对应的定义。
 * 复制或移动后，源和目标均保留源标识的原始名称。自移动赋值也不改变名称。
 */
class X76C_STYLECORE_EXPORT TokenId final
{
public:
    // 只声明复制操作，让右值也共享原名称，不移空或交换源对象的存储。
    TokenId(const TokenId &) = default;
    TokenId &operator=(const TokenId &) = default;

    /** 按值返回完整名称，修改返回值不影响标识。 */
    [[nodiscard]] QString toString() const;

    /** 按值返回原始 ASCII 名称，不含末尾终止符。 */
    [[nodiscard]] QByteArray toByteArray() const;

private:
    friend struct detail::TokenIdLiteral;
    TokenId(const char *name, QByteArray::size_type length);

    QByteArray m_name;
};

namespace detail
{
template <std::size_t N> constexpr bool isValidTokenIdLiteral(const char (&name)[N])
{
    if (name[N - 1] != '\0' || N - 1 > static_cast<std::size_t>((std::numeric_limits<QByteArray::size_type>::max)()))
    {
        return false;
    }

    bool emptySegment = true;
    for (std::size_t i = 0; i < N - 1; ++i)
    {
        const char ch = name[i];
        if (ch == '.')
        {
            if (emptySegment)
            {
                return false;
            }
            emptySegment = true;
        }
        else if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' ||
                 ch == '-')
        {
            emptySegment = false;
        }
        else
        {
            return false;
        }
    }
    return !emptySegment;
}

struct TokenIdLiteral
{
    template <const auto &name> static TokenId make()
    {
        static_assert(isValidTokenIdLiteral(name), "X76C_TOKEN_ID: invalid literal");
        return TokenId(name, static_cast<QByteArray::size_type>(sizeof(name) - 1));
    }
};
} // namespace detail
} // namespace x76c::style

/**
 * 编译期检查非空的 ASCII 点分段名称，按值生成 TokenId。分段只允许字母、数字、下划线和连字符。
 * 只接受直接初始化字符数组的字符串字面量。显式写入的零字节也参与检查。
 */
#define X76C_TOKEN_ID(text)                                                                                            \
    []                                                                                                                 \
    {                                                                                                                  \
        static constexpr char tokenIdName[] = {"" text ""};                                                            \
        return ::x76c::style::detail::TokenIdLiteral::make<tokenIdName>();                                             \
    }()

#endif // X76C_STYLE_TOKEN_ID_H
