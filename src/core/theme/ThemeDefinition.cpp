#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/DiagnosticArguments.h>

namespace x76c::style
{
DiagnosticId ThemeDiagnostics::duplicateToken()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("DuplicateToken")).value();
}

Result<ThemeDefinition> ThemeDefinition::create(const std::vector<Entry> &entries)
{
    ThemeDefinition definition;
    for (const Entry &entry : entries)
    {
        if (!definition.m_entries.insert(entry).second)
        {
            const DiagnosticArgumentsCreationResult arguments =
                DiagnosticArguments::create({{QStringLiteral("tokenId"), entry.first.toString()}});
            return Result<ThemeDefinition>::failure(Diagnostic::create(ThemeDiagnostics::duplicateToken(),
                                                                       DiagnosticSeverity::Error,
                                                                       QStringLiteral("Duplicate token declaration."),
                                                                       *arguments.valueOrNull())
                                                        .value());
        }
    }
    return Result<ThemeDefinition>::success(definition);
}

std::optional<TokenDefinition> ThemeDefinition::find(const TokenId &id) const
{
    const auto entry = m_entries.find(id);
    if (entry == m_entries.end())
    {
        return std::nullopt;
    }
    return entry->second;
}
} // namespace x76c::style
