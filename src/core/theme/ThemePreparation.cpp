#include <x76c/style/ThemePreparation.h>

#include <cstddef>
#include <map>
#include <utility>
#include <variant>
#include <vector>

namespace x76c::style
{
DiagnosticId ThemeDiagnostics::invalidDesignValue()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("InvalidDesignValue")).value();
}

namespace
{
Diagnostic tokenReport(const DiagnosticId &reason,
                       const TokenId &id,
                       const QString &message,
                       DiagnosticSeverity severity = DiagnosticSeverity::Error)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()}});
    return Diagnostic::create(reason, severity, message, *arguments.valueOrNull()).value();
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

Diagnostic referenceMismatch(const TokenId &id, const TokenId &target, const TypeId &expected)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()},
                                     {QStringLiteral("referenceTarget"), target.toString()},
                                     {QStringLiteral("expectedNamespace"), expected.nameSpace()},
                                     {QStringLiteral("expectedLocalName"), expected.localName()}});
    return Diagnostic::create(ThemeDiagnostics::referenceTypeMismatch(),
                              DiagnosticSeverity::Error,
                              QStringLiteral("Resolved target does not match the required reference type."),
                              *arguments.valueOrNull())
        .value();
}

Diagnostic typeConflict(const TokenId &id, const TypeId &declared, const TypeId &expected)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()},
                                     {QStringLiteral("declaredNamespace"), declared.nameSpace()},
                                     {QStringLiteral("declaredLocalName"), declared.localName()},
                                     {QStringLiteral("expectedNamespace"), expected.nameSpace()},
                                     {QStringLiteral("expectedLocalName"), expected.localName()}});
    return Diagnostic::create(ThemeDiagnostics::contractTypeConflict(),
                              DiagnosticSeverity::Error,
                              QStringLiteral("Declared type differs from contract type."),
                              *arguments.valueOrNull())
        .value();
}

template <typename Predicate>
bool permitted(const TokenContract &contract, const TokenContract::Item &item, Predicate allows)
{
    if (!allows(item.m_permissions))
    {
        return false;
    }
    if (!item.m_layer)
    {
        return true;
    }
    const std::map<QString, TokenContract::Permissions>::const_iterator layer =
        contract.m_layerPermissions.find(*item.m_layer);
    return layer == contract.m_layerPermissions.end() || allows(layer->second);
}

bool allowsTarget(const TokenContract &contract, const TokenContract::Permissions &rules, const TokenId &target)
{
    if (rules.m_allowedTargets && rules.m_allowedTargets->count(target) == 0)
    {
        return false;
    }
    if (!rules.m_allowedTargetLayers)
    {
        return true;
    }
    const std::map<TokenId, TokenContract::Item>::const_iterator entry = contract.m_items.find(target);
    return entry != contract.m_items.end() && entry->second.m_layer &&
           rules.m_allowedTargetLayers->count(*entry->second.m_layer) != 0;
}

bool checkContract(const TokenContract &contract,
                   const EffectiveThemeDefinition &definition,
                   QVector<Diagnostic> &reports)
{
    bool satisfied = true;
    for (const auto &[id, item] : contract.m_items)
    {
        const std::optional<TokenDefinition> token = definition.find(id);
        const std::optional<TokenId> target = token ? token->referenceTarget() : std::nullopt;
        const bool reference = target.has_value();
        if (token && !permitted(contract,
                                item,
                                [reference](const TokenContract::Permissions &rules)
                                { return reference ? rules.m_allowReference : rules.m_allowLiteral; }))
        {
            reports.append(
                tokenReport(reference ? ThemeDiagnostics::referenceForbidden() : ThemeDiagnostics::literalForbidden(),
                            id,
                            reference ? QStringLiteral("Contract forbids a reference.")
                                      : QStringLiteral("Contract forbids a literal.")));
            satisfied = false;
        }
        if (target && !permitted(contract,
                                 item,
                                 [&contract, &target](const TokenContract::Permissions &rules)
                                 { return allowsTarget(contract, rules, *target); }))
        {
            const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(
                {{QStringLiteral("tokenId"), id.toString()}, {QStringLiteral("referenceTarget"), target->toString()}});
            reports.append(Diagnostic::create(ThemeDiagnostics::referenceTargetForbidden(),
                                              DiagnosticSeverity::Error,
                                              QStringLiteral("Contract forbids this direct reference target."),
                                              *arguments.valueOrNull())
                               .value());
            satisfied = false;
        }
        const std::optional<TypeId> declared = token ? token->declaredType() : std::nullopt;
        if (declared && item.m_type && declared != item.m_type)
        {
            reports.append(typeConflict(id, *declared, *item.m_type));
            satisfied = false;
        }
        else if (item.m_required && !token)
        {
            reports.append(tokenReport(
                ThemeDiagnostics::missingContractToken(), id, QStringLiteral("Contract token has no definition.")));
            satisfied = false;
        }
    }
    return satisfied;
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

struct ThemePreparation::Resolution
{
    TokenContract::Item checkItem(const TokenId &id)
    {
        if (!m_options.m_contract)
        {
            return {};
        }
        const TokenContract &contract = *m_options.m_contract;
        if (contract.m_maxTokenSegments &&
            static_cast<quint64>(id.toString().count(QLatin1Char('.'))) + 1 > *contract.m_maxTokenSegments)
        {
            m_contractViolated = true;
            const DiagnosticArgumentsCreationResult arguments =
                DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()},
                                             {QStringLiteral("maxSegments"), *contract.m_maxTokenSegments}});
            m_reports.append(Diagnostic::create(ThemeDiagnostics::tokenSegmentLimitExceeded(),
                                                DiagnosticSeverity::Error,
                                                QStringLiteral("Token name exceeds the contract segment limit."),
                                                *arguments.valueOrNull())
                                 .value());
        }
        const std::map<TokenId, TokenContract::Item>::const_iterator entry = contract.m_items.find(id);
        if (entry != contract.m_items.end())
        {
            return entry->second;
        }
        if (contract.m_extraTokenPolicy != ExtraTokenPolicy::Allow)
        {
            const bool reject = contract.m_extraTokenPolicy == ExtraTokenPolicy::Reject;
            m_contractViolated |= reject;
            m_reports.append(tokenReport(ThemeDiagnostics::extraToken(),
                                         id,
                                         QStringLiteral("Token is not declared in the contract."),
                                         reject ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning));
        }
        return {};
    }

    void rejectValue(const TokenContract::Item &item)
    {
        m_complete = false;
        m_contractBlocked |= item.m_required || item.m_type.has_value();
    }

    void resolve(const TokenId &id, const TokenDefinition &token)
    {
        const TokenContract::Item item = checkItem(id);
        const std::optional<TypeId> declared = token.declaredType();
        // 声明冲突由契约检查报告；仍按主题自身的类型独立校验数据。
        const std::optional<TypeId> type = declared ? declared : item.m_type;
        const TokenDefinition::Literal *literal = token.literalPayload();
        if (!literal)
        {
            m_references.emplace(id, Reference{token.referenceTarget().value(), type, item});
            return;
        }
        if (!type)
        {
            m_values.emplace(id, *literal);
            return;
        }
        parse(id, token, *type, item);
    }

    struct Reference
    {
        TokenId m_target;
        std::optional<TypeId> m_expected;
        TokenContract::Item m_item;
    };

    using References = std::map<TokenId, Reference>;

    void resolveReferences()
    {
        // 从待处理集合取出整条链，遇到已取出的节点即停止（包括环）。逆序回填后，其他链可复用结果。
        std::vector<References::node_type> path;
        while (!m_references.empty())
        {
            References::iterator next = m_references.begin();
            while (next != m_references.end())
            {
                path.push_back(m_references.extract(next));
                next = m_references.find(path.back().mapped().m_target);
            }
            // 末端目标只有回到本链时才成环；从被指回的成员起，后缀上的每条边都属于该环。
            std::size_t cycleStart = 0;
            while (cycleStart < path.size() && path[cycleStart].key() != path.back().mapped().m_target)
            {
                ++cycleStart;
            }
            while (!path.empty())
            {
                resolveReference(path.back().key(), path.back().mapped(), path.size() > cycleStart);
                path.pop_back();
            }
        }
        for (const MissingImplementation &cause : m_causes)
        {
            m_reports.append(unavailable(cause.m_id, cause.m_type, cause.m_reason, cause.m_required));
        }
    }

    void resolveReference(const TokenId &id, const Reference &link, bool cycle)
    {
        const ThemeSnapshot::Values::const_iterator target = m_values.find(link.m_target);
        if (target != m_values.end())
        {
            const DesignValue *value = std::get_if<DesignValue>(&target->second);
            if (!link.m_expected || (value && value->type().id() == *link.m_expected))
            {
                m_values.emplace(id, target->second);
                return;
            }
            rejectValue(link.m_item);
            m_reports.append(referenceMismatch(id, link.m_target, *link.m_expected));
            if (link.m_item.m_type)
            {
                m_contractViolated = true;
            }
            return;
        }
        const std::map<TokenId, std::size_t>::const_iterator cause = m_unavailable.find(link.m_target);
        if (cause != m_unavailable.end())
        {
            markUnavailable(id, link.m_item, cause->second);
            return;
        }
        rejectValue(link.m_item);
        if (cycle || m_definition.entries().count(link.m_target) == 0)
        {
            const DiagnosticArgumentsCreationResult arguments =
                DiagnosticArguments::create({{QStringLiteral("tokenId"), id.toString()},
                                             {QStringLiteral("referenceTarget"), link.m_target.toString()}});
            m_reports.append(Diagnostic::create(cycle ? ThemeDiagnostics::referenceCycle()
                                                      : ThemeDiagnostics::missingReferenceTarget(),
                                                DiagnosticSeverity::Error,
                                                cycle ? QStringLiteral("Reference forms a cycle.")
                                                      : QStringLiteral("Reference target has no definition."),
                                                *arguments.valueOrNull())
                                 .value());
        }
    }

    struct MissingImplementation
    {
        TokenId m_id;
        TypeId m_type;
        Diagnostic m_reason;
        bool m_required = false;
    };

    // 同一断点的引用方共享原因，待全部路径回填后才能确定诊断的严重程度。
    void markUnavailable(const TokenId &id, const TokenContract::Item &item, std::size_t cause)
    {
        m_unavailable.emplace(id, cause);
        if (item.m_required || m_options.m_requiredTokens.count(id) != 0)
        {
            m_causes[cause].m_required = true;
            m_complete = false;
            m_contractBlocked |= item.m_required;
        }
    }

    void parse(const TokenId &id, const TokenDefinition &token, const TypeId &typeId, const TokenContract::Item &item)
    {
        const Result<DesignType> type = m_registry.find(typeId);
        if (!type.hasValue())
        {
            m_reports += type.diagnostics();
            m_causes.push_back({id, typeId, *type.failureReason()});
            markUnavailable(id, item, m_causes.size() - 1);
            return;
        }
        const Result<DesignValue> parsed = type.value().parseLiteral(token);
        collectReports(m_reports, parsed, id, typeId);
        if (parsed.hasValue())
        {
            m_values.emplace(id, parsed.value());
        }
        else
        {
            rejectValue(item);
        }
    }

    void checkCallerRequirements()
    {
        for (const TokenId &id : m_options.m_requiredTokens)
        {
            if (m_definition.entries().count(id) == 0)
            {
                m_complete = false;
                m_reports.append(tokenReport(
                    ThemeDiagnostics::missingRequiredToken(), id, QStringLiteral("Required token has no definition.")));
            }
        }
    }

    const EffectiveThemeDefinition &m_definition;
    const TypeRegistry &m_registry;
    const ThemePreparationOptions &m_options;
    QVector<Diagnostic> &m_reports;
    ThemeSnapshot::Values m_values{};
    References m_references{};
    std::vector<MissingImplementation> m_causes{};
    std::map<TokenId, std::size_t> m_unavailable{};
    bool m_complete = true;
    bool m_contractBlocked = false;
    bool m_contractViolated = false;
};

ThemePreparationResult ThemePreparation::finish(const Result<EffectiveThemeDefinition> &composed,
                                                const TypeRegistry &registry,
                                                const ThemePreparationOptions &options)
{
    ThemePreparationResult result;
    result.m_diagnostics = composed.diagnostics();

    if (!composed.hasValue())
    {
        if (options.m_contract)
        {
            result.m_compatibility = ContractCompatibility::Undetermined;
        }
        return result;
    }

    result.m_definition = composed.value();
    Resolution resolution{composed.value(), registry, options, result.m_diagnostics};
    for (const auto &[id, token] : composed.value().entries())
    {
        resolution.resolve(id, token);
    }
    resolution.resolveReferences();
    resolution.checkCallerRequirements();
    if (options.m_contract)
    {
        if (!checkContract(*options.m_contract, composed.value(), result.m_diagnostics) ||
            resolution.m_contractViolated)
        {
            result.m_compatibility = ContractCompatibility::Incompatible;
            return result;
        }
        result.m_compatibility =
            resolution.m_contractBlocked ? ContractCompatibility::Undetermined : ContractCompatibility::Compatible;
    }
    if (resolution.m_complete)
    {
        result.m_snapshot = ThemeSnapshot(std::move(resolution.m_values));
    }
    return result;
}
} // namespace x76c::style
