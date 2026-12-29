#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/ThemeSnapshot.h>

#include "ReportedValue.h"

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
struct ReportedRequirement
{
    TokenId m_token;
    TypeId m_expected;
};

std::optional<ReportedRequirement> reportedRequirement(const Diagnostic &report)
{
    const std::optional<TokenId> token = detail::reportedToken(report);
    const std::optional<TypeId> expected =
        detail::reportedType(report, QStringLiteral("expectedNamespace"), QStringLiteral("expectedLocalName"));
    if (!token || !expected)
    {
        return std::nullopt;
    }
    return ReportedRequirement{*token, *expected};
}

bool hasReportedDesignType(const Diagnostic &report)
{
    return report.arguments().find(QStringLiteral("actualNamespace")) ||
           report.arguments().find(QStringLiteral("actualLocalName"));
}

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

std::optional<ConsumerDiagnostics::NativeType> nativeType(const QString &name)
{
    if (name == QStringLiteral("int"))
    {
        return ConsumerDiagnostics::NativeType::Int;
    }
    if (name == QStringLiteral("double"))
    {
        return ConsumerDiagnostics::NativeType::Double;
    }
    if (name == QStringLiteral("other"))
    {
        return ConsumerDiagnostics::NativeType::Other;
    }
    return std::nullopt;
}
} // namespace

void ConsumerCheck::reportProblem(const ThemeSnapshot &snapshot, const ConsumerRequirement &requirement)
{
    const std::optional<ThemeSnapshot::ActualType> actual = snapshot.actualType(requirement.m_token);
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
        const std::type_index type = std::get<std::type_index>(*actual);
        m_nativeTypes.emplace(requirement.m_token, type);
        entries.append({QStringLiteral("actualNativeType"), nativeTypeName(type)});
    }
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(entries);
    m_diagnostics.append(
        Diagnostic::create(actual ? ConsumerDiagnostics::typeMismatch() : ConsumerDiagnostics::missingValue(),
                           DiagnosticSeverity::Error,
                           actual ? QStringLiteral("Value does not match the required design type.")
                                  : QStringLiteral("No value available for a required token."),
                           *arguments.valueOrNull())
            .value());
}

std::optional<ConsumerDiagnostics::MissingValueDetails> ConsumerDiagnostics::missingValueDetails(
    const Diagnostic &report)
{
    if (report.id() != missingValue() || report.arguments().find(QStringLiteral("actualNativeType")) ||
        hasReportedDesignType(report))
    {
        return std::nullopt;
    }
    const std::optional<ReportedRequirement> required = reportedRequirement(report);
    if (!required)
    {
        return std::nullopt;
    }
    return MissingValueDetails{required->m_token, required->m_expected};
}

std::optional<ConsumerDiagnostics::TypeMismatchDetails> ConsumerDiagnostics::typeMismatchDetails(
    const Diagnostic &report)
{
    if (report.id() != typeMismatch())
    {
        return std::nullopt;
    }
    const std::optional<ReportedRequirement> required = reportedRequirement(report);
    if (!required)
    {
        return std::nullopt;
    }
    if (const DiagnosticArgumentValue *parameter = report.arguments().find(QStringLiteral("actualNativeType")))
    {
        const QString *name = parameter->getIf<QString>();
        if (!name || hasReportedDesignType(report))
        {
            return std::nullopt;
        }
        const std::optional<NativeType> kind = nativeType(*name);
        if (kind)
        {
            return TypeMismatchDetails{required->m_token, required->m_expected, *kind};
        }
        return std::nullopt;
    }
    const std::optional<TypeId> actual =
        detail::reportedType(report, QStringLiteral("actualNamespace"), QStringLiteral("actualLocalName"));
    if (!actual)
    {
        return std::nullopt;
    }
    return TypeMismatchDetails{required->m_token, required->m_expected, *actual};
}

ConsumerCheck ConsumerCheck::evaluate(const ThemeSnapshot &snapshot,
                                      const std::vector<ConsumerRequirement> &requirements)
{
    ConsumerCheck result;
    for (const ConsumerRequirement &requirement : requirements)
    {
        if (!std::holds_alternative<DesignValue>(snapshot.lookupDesign(requirement.m_token, requirement.m_expected)))
        {
            result.reportProblem(snapshot, requirement);
        }
    }
    return result;
}
} // namespace x76c::style
