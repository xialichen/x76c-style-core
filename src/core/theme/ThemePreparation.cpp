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
Diagnostic tokenError(const DiagnosticId &reason, const TokenId &id, const QString &message)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()}});
    return Diagnostic::create(reason, DiagnosticSeverity::Error, message, *arguments.valueOrNull()).value();
}

Diagnostic unavailable(const TokenId &id, const TypeId &type, const Diagnostic &reason, bool required)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()},
                                     {QStringLiteral("namespace"), type.nameSpace()},
                                     {QStringLiteral("localName"), type.localName()},
                                     {QStringLiteral("causeDomain"), reason.id().domain()},
                                     {QStringLiteral("causeCode"), reason.id().code()},
                                     {QStringLiteral("required"), required}});
    return Diagnostic::create(ThemeDiagnostics::unavailableType(),
                              required ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning,
                              QStringLiteral("No implementation for the declared design type."),
                              *arguments.valueOrNull())
        .value();
}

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
                                                 TypeRegistry registry,
                                                 ThemePreparationOptions options)
{
    return finish(EffectiveThemeDefinition::composeSelected(
                      base, layers, registry, EffectiveThemeDefinition::MergeFailure::CollectIndependent),
                  registry,
                  options);
}

ThemePreparationResult ThemePreparation::prepareDeclarations(std::vector<ThemeDefinition::Entry> base,
                                                             std::vector<std::vector<ThemeLayer::Entry>> layers,
                                                             TypeRegistry registry,
                                                             ThemePreparationOptions options)
{
    return finish(EffectiveThemeDefinition::composeEntries(
                      base, layers, registry, EffectiveThemeDefinition::MergeFailure::CollectIndependent),
                  registry,
                  options);
}

ThemePreparationResult ThemePreparation::finish(const Result<EffectiveThemeDefinition> &composed,
                                                const TypeRegistry &registry,
                                                const ThemePreparationOptions &options)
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
                const bool required = options.m_requiredTokens.count(id) != 0;
                result.m_diagnostics.append(unavailable(id, *declared, *type.failureReason(), required));
                if (required)
                {
                    complete = false;
                }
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
        result.m_diagnostics.append(
            tokenError(ThemeDiagnostics::unsupportedExpression(), id, QStringLiteral("Unsupported theme expression.")));
    }
    for (const TokenId &id : options.m_requiredTokens)
    {
        if (composed.value().entries().count(id) == 0)
        {
            complete = false;
            result.m_diagnostics.append(tokenError(
                ThemeDiagnostics::missingRequiredToken(), id, QStringLiteral("Required token has no definition.")));
        }
    }
    if (complete)
    {
        result.m_snapshot = ThemeSnapshot(std::move(values));
    }
    return result;
}
} // namespace x76c::style
