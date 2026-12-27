#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/DiagnosticArguments.h>

namespace x76c::style
{
InputValidation DesignType::validateCustomLiteral(const TokenDefinition &definition) const
{
    const TokenDefinition::Literal *literal = std::get_if<TokenDefinition::Literal>(&definition.m_expression);
    if (!m_custom || !literal)
    {
        return InputValidation::failure(unexpectedInput());
    }
    // 扩展回调可能重入替换原始定义，借用期间保留字面值。
    const TokenDefinition::Literal owner = *literal;
    return m_custom->m_validateLiteral(*this, *owner);
}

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

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::compose(
    const ThemeDefinition &base, const std::vector<std::reference_wrapper<const ThemeLayer>> &layers)
{
    std::shared_ptr<ThemeDefinition> definition = std::make_shared<ThemeDefinition>(base);
    for (const ThemeLayer &layer : layers)
    {
        for (const auto &[id, item] : layer.m_entries)
        {
            definition->m_entries.insert_or_assign(id, item);
        }
    }
    return Result<EffectiveThemeDefinition>::success(EffectiveThemeDefinition(std::move(definition)));
}
} // namespace x76c::style
