#include <x76c/style/ThemePreparation.h>

#include <utility>

namespace x76c::style
{
DiagnosticId ThemeDiagnostics::invalidDesignValue()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("InvalidDesignValue")).value();
}

namespace
{
Diagnostic invalidValue(const TokenId &id, const TypeId &type, const Diagnostic &reason, bool primary)
{
    QVector<DiagnosticArgumentEntry> entries{{QStringLiteral("tokenId"), id.toString()},
                                             {QStringLiteral("namespace"), type.nameSpace()},
                                             {QStringLiteral("localName"), type.localName()},
                                             {QStringLiteral("causeDomain"), reason.id().domain()},
                                             {QStringLiteral("causeCode"), reason.id().code()},
                                             {QStringLiteral("primary"), primary}};
    for (const DiagnosticArgumentEntry &argument : reason.arguments())
    {
        entries.append({QStringLiteral("cause.") + argument.name(), argument.value()});
    }
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(entries);
    return Diagnostic::create(ThemeDiagnostics::invalidDesignValue(),
                              DiagnosticSeverity::Error,
                              QStringLiteral("Failed to parse the complete design value."),
                              *arguments.valueOrNull())
        .value();
}

void collectReports(QVector<Diagnostic> &reports,
                    const Result<DesignValue> &parsed,
                    const TokenId &id,
                    const TypeId &type)
{
    const Diagnostic *reason = parsed.failureReason();
    for (const Diagnostic &report : parsed.diagnostics())
    {
        reports.append(report);
        if (reason && (&report == reason || report.severity() == DiagnosticSeverity::Error))
        {
            reports.append(invalidValue(id, type, report, &report == reason));
        }
    }
}
} // namespace

ThemePreparationResult ThemePreparation::prepare(const ThemeDefinition &base,
                                                 const std::vector<std::reference_wrapper<const ThemeLayer>> &layers,
                                                 TypeRegistry registry)
{
    return finish(EffectiveThemeDefinition::composeSelected(
                      base, layers, registry, EffectiveThemeDefinition::MergeFailure::CollectIndependent),
                  registry);
}

ThemePreparationResult ThemePreparation::prepareDeclarations(std::vector<ThemeDefinition::Entry> base,
                                                             std::vector<std::vector<ThemeLayer::Entry>> layers,
                                                             TypeRegistry registry)
{
    return finish(EffectiveThemeDefinition::composeEntries(
                      base, layers, registry, EffectiveThemeDefinition::MergeFailure::CollectIndependent),
                  registry);
}

ThemePreparationResult ThemePreparation::finish(const Result<EffectiveThemeDefinition> &composed,
                                                const TypeRegistry &registry)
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
        const TokenDefinition::Literal *literal = token.literalPayload();
        const std::optional<TypeId> declared = token.declaredType();
        if (literal && !declared)
        {
            values.emplace(id, *literal);
            continue;
        }
        if (literal)
        {
            const Result<DesignType> type = registry.find(*declared);
            if (!type.hasValue())
            {
                result.m_diagnostics += type.diagnostics();
                complete = false;
                continue;
            }
            const Result<DesignValue> parsed = type.value().parseLiteral(token);
            collectReports(result.m_diagnostics, parsed, id, *declared);
            if (parsed.hasValue())
            {
                values.emplace(id, parsed.value());
            }
            else
            {
                complete = false;
            }
            continue;
        }
        complete = false;
        const DiagnosticArgumentsCreationResult arguments =
            DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()}});
        result.m_diagnostics.append(Diagnostic::create(ThemeDiagnostics::unsupportedExpression(),
                                                       DiagnosticSeverity::Error,
                                                       QStringLiteral("Unsupported theme expression."),
                                                       *arguments.valueOrNull())
                                        .value());
    }
    if (complete)
    {
        result.m_snapshot = ThemeSnapshot(std::move(values));
    }
    return result;
}
} // namespace x76c::style
