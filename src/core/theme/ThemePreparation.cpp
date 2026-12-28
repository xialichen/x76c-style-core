#include <x76c/style/ThemePreparation.h>

#include <utility>

namespace x76c::style
{
ThemePreparationResult ThemePreparation::prepare(const ThemeDefinition &base,
                                                 const std::vector<std::reference_wrapper<const ThemeLayer>> &layers,
                                                 TypeRegistry registry)
{
    return finish(EffectiveThemeDefinition::composeSelected(
        base, layers, registry, EffectiveThemeDefinition::MergeFailure::CollectIndependent));
}

ThemePreparationResult ThemePreparation::prepareDeclarations(std::vector<ThemeDefinition::Entry> base,
                                                             std::vector<std::vector<ThemeLayer::Entry>> layers,
                                                             TypeRegistry registry)
{
    return finish(EffectiveThemeDefinition::composeEntries(
        base, layers, registry, EffectiveThemeDefinition::MergeFailure::CollectIndependent));
}

ThemePreparationResult ThemePreparation::finish(const Result<EffectiveThemeDefinition> &composed)
{
    ThemePreparationResult result;
    result.m_diagnostics = composed.diagnostics();
    if (!composed.hasValue())
    {
        return result;
    }

    result.m_definition = composed.value();
    ThemeSnapshot::Values values;
    bool complete = true;
    for (const auto &[id, token] : composed.value().entries())
    {
        const auto *literal = std::get_if<TokenDefinition::Literal>(&token.m_expression);
        if (!literal || token.declaredType())
        {
            complete = false;
            const DiagnosticArgumentsCreationResult arguments =
                DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()}});
            result.m_diagnostics.append(
                Diagnostic::create(ThemeDiagnostics::unsupportedExpression(),
                                   DiagnosticSeverity::Error,
                                   QStringLiteral("Preparation supports only untyped literals."),
                                   *arguments.valueOrNull())
                    .value());
            continue;
        }
        values.emplace(id, *literal);
    }
    if (complete)
    {
        result.m_snapshot = ThemeSnapshot(std::move(values));
    }
    return result;
}
} // namespace x76c::style
