#ifndef X76C_STYLE_TOKEN_ID_H
#define X76C_STYLE_TOKEN_ID_H

#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <functional>
#include <limits>

namespace x76c::style
{
namespace detail
{
struct TokenIdLiteral;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
using TokenHash = uint;
#else
using TokenHash = std::size_t;
#endif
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

    /** 按完整 UTF-16 文本创建标识，不裁剪或规范化。失败只交付一条错误，偏移按代码单元计。 */
    [[nodiscard]] static Result<TokenId> parse(const QString &text);

    /** 按完整字节序列创建标识，内嵌零也参与检查。失败只交付一条错误，偏移按字节计。 */
    [[nodiscard]] static Result<TokenId> parse(const QByteArray &bytes);

    /** 必须显式提供长度，不能隐式扫描终止符。 */
    static Result<TokenId> parse(const char *) = delete;

    /** 按值返回完整名称，修改返回值不影响标识。 */
    [[nodiscard]] QString toString() const;

    /** 按值返回原始 ASCII 名称，不含末尾终止符。 */
    [[nodiscard]] QByteArray toByteArray() const;

    /** 按区分大小写的完整名称判等，不区分创建入口。 */
    bool operator==(const TokenId &other) const noexcept;

    /** 完整名称不同时返回真。 */
    bool operator!=(const TokenId &other) const noexcept;

    /** 按完整名称的 ASCII 字典序排序，点号参与比较，公共前缀相同时短者在前。 */
    bool operator<(const TokenId &other) const noexcept;

private:
    friend struct detail::TokenIdLiteral;
    friend X76C_STYLECORE_EXPORT detail::TokenHash qHash(const TokenId &id, detail::TokenHash seed) noexcept;
    TokenId(const char *name, QByteArray::size_type length);

    QByteArray m_name;
};

/** 使用 Qt 的种子散列完整名称。同一种子下等值标识的哈希相同，不可用哈希值代替标识或持久化。 */
X76C_STYLECORE_EXPORT detail::TokenHash qHash(const TokenId &id, detail::TokenHash seed = 0) noexcept;

namespace detail
{
// 首期 x64：Qt 5.15 / 6.5 的连续存储块分别预留 24 / 16 字节管理空间。
// 同一名称还必须能导出 QString，UTF-16 数据及其终止符比 ASCII 存储更严格。
constexpr std::size_t tokenCapacity(std::size_t blockBytes)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    constexpr std::size_t header = 24;
#else
    constexpr std::size_t header = 16;
#endif
    return blockBytes < header + sizeof(QChar) ? 0 : (blockBytes - header) / sizeof(QChar) - 1;
}

constexpr std::size_t TOKEN_CAPACITY = tokenCapacity((std::numeric_limits<QByteArray::size_type>::max)());

struct TokenSyntax
{
    enum Status
    {
        Valid,
        Empty,
        MissingSegment,
        Invalid
    } m_status;

    std::size_t m_offset = 0;
    quint32 m_unit = 0;
};

constexpr bool isSegmentCharacter(quint32 ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
}

template <typename Read> constexpr TokenSyntax checkTokenSyntax(std::size_t size, Read read)
{
    if (size == 0)
    {
        return {TokenSyntax::Empty};
    }
    bool emptySegment = true;
    for (std::size_t i = 0; i < size; ++i)
    {
        const quint32 ch = read(i);
        if (ch == '.')
        {
            if (emptySegment)
            {
                return {TokenSyntax::MissingSegment, i};
            }
            emptySegment = true;
        }
        else if (isSegmentCharacter(ch))
        {
            emptySegment = false;
        }
        else
        {
            return {TokenSyntax::Invalid, i, ch};
        }
    }
    return {emptySegment ? TokenSyntax::MissingSegment : TokenSyntax::Valid, size};
}

template <std::size_t N> constexpr bool isValidTokenIdLiteral(const char (&name)[N])
{
    return name[N - 1] == '\0' && N - 1 <= TOKEN_CAPACITY &&
           checkTokenSyntax(N - 1, [&name](std::size_t i) { return static_cast<unsigned char>(name[i]); }).m_status ==
               TokenSyntax::Valid;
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

/** 供标准库无序容器使用的 Token 标识哈希，不保证与 Qt 哈希值一致。 */
template <> struct std::hash<x76c::style::TokenId>
{
    /** 相等标识得到相同结果，碰撞时仍须比较完整标识。 */
    std::size_t operator()(const x76c::style::TokenId &id) const noexcept
    {
        return x76c::style::qHash(id);
    }
};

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
