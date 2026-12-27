#include <x76c/style/TokenId.h>

#include <cstdio>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using x76c::style::TokenId;

decltype(auto) PRIMARY = X76C_TOKEN_ID("color.primary");
static_assert(std::is_same_v<decltype(PRIMARY), TokenId>);
static_assert(!std::is_default_constructible_v<TokenId>);
static_assert(std::is_same_v<decltype(PRIMARY.toString()), QString>);
static_assert(std::is_same_v<decltype(PRIMARY.toByteArray()), QByteArray>);
static_assert(!std::is_convertible_v<QString, TokenId> && !std::is_convertible_v<TokenId, QString>);
static_assert(!std::is_convertible_v<QByteArray, TokenId> && !std::is_convertible_v<TokenId, QByteArray>);
static_assert(!std::is_convertible_v<TokenId, const char *>);

bool hasName(const TokenId &id, const QByteArray &expected)
{
    return id.toByteArray() == expected && id.toString() == QString::fromLatin1(expected);
}

bool preservesLiteralNames()
{
    decltype(auto) primary = X76C_TOKEN_ID("color.primary");
    static_assert(std::is_same_v<decltype(primary), TokenId>);
    std::optional<TokenId> optionalId;
    if (optionalId)
    {
        return false;
    }
    optionalId = X76C_TOKEN_ID("default");
    return hasName(*optionalId, "default") && hasName(PRIMARY, "color.primary") && hasName(primary, "color.primary") &&
           hasName(X76C_TOKEN_ID("accent"), "accent") && hasName(X76C_TOKEN_ID("2xl.a-b_C.500"), "2xl.a-b_C.500");
}

bool returnsIndependentNames()
{
    const TokenId id = X76C_TOKEN_ID("Color.Primary");
    QByteArray bytes = id.toByteArray();
    QString text = id.toString();
    bytes[0] = 'x';
    text[0] = QLatin1Char('y');
    return hasName(id, "Color.Primary") && bytes == "xolor.Primary" && text == QStringLiteral("yolor.Primary");
}

// ADR 0106 要求移动后仍能读取源标识，这里特意验证该公开保证。
// NOLINTBEGIN(bugprone-use-after-move)
bool preservesSourceAndCopies()
{
    TokenId source = X76C_TOKEN_ID("color.primary");
    TokenId copied(source);
    TokenId moved(std::move(source));
    if (!hasName(source, "color.primary") || !hasName(copied, "color.primary") || !hasName(moved, "color.primary"))
    {
        return false;
    }

    copied = X76C_TOKEN_ID("color.secondary");
    moved = X76C_TOKEN_ID("color.secondary");
    copied = source;
    moved = std::move(source);
    if (!hasName(source, "color.primary") || !hasName(copied, "color.primary") || !hasName(moved, "color.primary"))
    {
        return false;
    }

    copied = X76C_TOKEN_ID("other");
    moved = X76C_TOKEN_ID("other");
    source = std::move(source);
    std::vector<TokenId> ids;
    ids.push_back(std::move(source));
    ids.reserve(ids.capacity() + 1);
    return hasName(source, "color.primary") && hasName(ids.front(), "color.primary");
}

// NOLINTEND(bugprone-use-after-move)
} // namespace

int main()
{
    if (!preservesLiteralNames())
    {
        std::fputs("TokenId did not preserve the literal name\n", stderr);
        return 1;
    }
    if (!returnsIndependentNames())
    {
        std::fputs("Changing an exported name changed the original TokenId\n", stderr);
        return 1;
    }
    if (!preservesSourceAndCopies())
    {
        std::fputs("Copy, move or relocation changed a TokenId\n", stderr);
        return 1;
    }
    return 0;
}
