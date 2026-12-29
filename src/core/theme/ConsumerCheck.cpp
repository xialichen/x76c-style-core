#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QString>

#include <optional>
#include <typeindex>
#include <variant>

namespace x76c::style
{
DiagnosticId ConsumerDiagnostics::missingValue()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.consumer"), QStringLiteral("MissingValue")).value();
}

DiagnosticId ConsumerDiagnostics::typeMismatch()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.consumer"), QStringLiteral("TypeMismatch")).value();
}

namespace
{
QString nativeTypeName(std::type_index type)
{
    if (type == typeid(int))
    {
        return QStringLiteral("int");
    }
    if (type == typeid(double))
    {
        return QStringLiteral("double");
    }
    return QStringLiteral("other");
}

Diagnostic problem(const ConsumerRequirement &requirement, const std::optional<ThemeSnapshot::ActualType> &actual)
{
    const TypeId expected = requirement.m_expected.id();
    QVector<DiagnosticArgumentEntry> entries{{QStringLiteral("tokenId"), requirement.m_token.toString()},
                                             {QStringLiteral("expectedNamespace"), expected.nameSpace()},
                                             {QStringLiteral("expectedLocalName"), expected.localName()}};
    if (actual && std::holds_alternative<TypeId>(*actual))
    {
        const TypeId &type = std::get<TypeId>(*actual);
        entries.append({QStringLiteral("actualNamespace"), type.nameSpace()});
        entries.append({QStringLiteral("actualLocalName"), type.localName()});
    }
    else if (actual)
    {
        entries.append({QStringLiteral("actualNativeType"), nativeTypeName(std::get<std::type_index>(*actual))});
    }
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(entries);
    return Diagnostic::create(actual ? ConsumerDiagnostics::typeMismatch() : ConsumerDiagnostics::missingValue(),
                              DiagnosticSeverity::Error,
                              actual ? QStringLiteral("Value does not match the required design type.")
                                     : QStringLiteral("No value available for a required token."),
                              *arguments.valueOrNull())
        .value();
}
} // namespace

ConsumerCheck ConsumerCheck::evaluate(const ThemeSnapshot &snapshot,
                                      const std::vector<ConsumerRequirement> &requirements)
{
    ConsumerCheck result;
    for (const ConsumerRequirement &requirement : requirements)
    {
        if (!std::holds_alternative<DesignValue>(snapshot.lookupDesign(requirement.m_token, requirement.m_expected)))
        {
            const std::optional<ThemeSnapshot::ActualType> actual = snapshot.actualType(requirement.m_token);
            result.m_diagnostics.append(problem(requirement, actual));
            if (actual && std::holds_alternative<std::type_index>(*actual))
            {
                result.m_nativeTypes.emplace(requirement.m_token, std::get<std::type_index>(*actual));
            }
        }
    }
    return result;
}
} // namespace x76c::style
