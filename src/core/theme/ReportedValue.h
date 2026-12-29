#ifndef X76C_STYLE_REPORTEDVALUE_H
#define X76C_STYLE_REPORTEDVALUE_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>

#include <optional>

namespace x76c::style::detail
{
template <typename T> const T *argument(const Diagnostic &report, const QString &key)
{
    const DiagnosticArgumentValue *value = report.arguments().find(key);
    return value ? value->getIf<T>() : nullptr;
}

inline std::optional<TokenId> reportedToken(const Diagnostic &report, const QString &key = QStringLiteral("tokenId"))
{
    if (const QString *text = argument<QString>(report, key))
    {
        const Result<TokenId> id = TokenId::parse(*text);
        if (id.hasValue())
        {
            return id.value();
        }
    }
    return std::nullopt;
}

inline std::optional<TypeId> reportedType(const Diagnostic &report, const QString &namespaceKey, const QString &nameKey)
{
    const QString *space = argument<QString>(report, namespaceKey);
    const QString *name = argument<QString>(report, nameKey);
    if (space && name)
    {
        const Result<TypeId> type = TypeId::create(*space, *name);
        if (type.hasValue())
        {
            return type.value();
        }
    }
    return std::nullopt;
}
} // namespace x76c::style::detail

#endif // X76C_STYLE_REPORTEDVALUE_H
