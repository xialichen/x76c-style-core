#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <QVector>
#include <QtGlobal>

#include <functional>
#include <typeindex>
#include <vector>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace
{
using namespace x76c::style;
const TokenId ACCENT = X76C_TOKEN_ID("color.accent");
const TokenId TEXT = X76C_TOKEN_ID("color.text");
const TokenId WIDTH = X76C_TOKEN_ID("border.width");

DesignType builtIn(const QString &name)
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("x76c.style"), name);
    const Result<DesignType> type = TypeRegistry{}.find(id.value());
    return type.value();
}

const DesignType COLOR = builtIn(QStringLiteral("Color"));
const DesignType DIMENSION = builtIn(QStringLiteral("Dimension"));
const TokenDefinition BLUE = TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR.id());
const TokenDefinition WHITE = TokenDefinition::literal(QStringLiteral("#ffffff"), COLOR.id());
const std::vector<ConsumerRequirement> OUTLINE{{ACCENT, COLOR}, {TEXT, COLOR}, {WIDTH, DIMENSION}};

QString argument(const Diagnostic &diagnostic, const QString &name)
{
    const DiagnosticArgumentValue *value = diagnostic.arguments().find(name);
    CHECK(value && value->getIf<QString>());
    return *value->getIf<QString>();
}

void sharedColorsDoNotRequireWidth()
{
    const ThemeSnapshot snapshot =
        ThemePreparation::prepareDeclarations({{ACCENT, BLUE}, {TEXT, WHITE}}).snapshot().value();
    CHECK(ConsumerCheck::evaluate(snapshot, {{ACCENT, COLOR}, {TEXT, COLOR}}).satisfied());
    const ConsumerCheck check = ConsumerCheck::evaluate(snapshot, OUTLINE);
    CHECK(!check.satisfied());
    const QVector<Diagnostic> problems = check.diagnostics();
    CHECK(!problems.isEmpty());
    for (const Diagnostic &problem : problems)
    {
        CHECK(problem.id() == ConsumerDiagnostics::missingValue());
        CHECK(problem.id().domain() == QStringLiteral("x76c.style.consumer"));
        CHECK(problem.id().code() == QStringLiteral("MissingValue"));
        CHECK(argument(problem, QStringLiteral("tokenId")) == QStringLiteral("border.width"));
        CHECK(argument(problem, QStringLiteral("expectedNamespace")) == QStringLiteral("x76c.style"));
        CHECK(argument(problem, QStringLiteral("expectedLocalName")) == QStringLiteral("Dimension"));
        CHECK(!problem.arguments().find(QStringLiteral("actualNativeType")));
        CHECK(!problem.arguments().find(QStringLiteral("actualNamespace")));
        CHECK(!problem.arguments().find(QStringLiteral("actualLocalName")));
    }
}

void checkBothProblems(const ConsumerCheck &check)
{
    CHECK(!check.satisfied());
    bool missingText = false;
    bool wrongWidth = false;
    for (const Diagnostic &problem : check.diagnostics())
    {
        CHECK(problem.severity() == DiagnosticSeverity::Error);
        CHECK(argument(problem, QStringLiteral("expectedNamespace")) == QStringLiteral("x76c.style"));
        if (problem.id() == ConsumerDiagnostics::missingValue())
        {
            CHECK(argument(problem, QStringLiteral("tokenId")) == QStringLiteral("color.text"));
            CHECK(argument(problem, QStringLiteral("expectedLocalName")) == QStringLiteral("Color"));
            missingText = true;
        }
        else
        {
            CHECK(problem.id() == ConsumerDiagnostics::typeMismatch());
            CHECK(problem.id().domain() == QStringLiteral("x76c.style.consumer"));
            CHECK(problem.id().code() == QStringLiteral("TypeMismatch"));
            CHECK(argument(problem, QStringLiteral("tokenId")) == QStringLiteral("border.width"));
            CHECK(argument(problem, QStringLiteral("expectedLocalName")) == QStringLiteral("Dimension"));
            CHECK(argument(problem, QStringLiteral("actualNamespace")) == QStringLiteral("x76c.style"));
            CHECK(argument(problem, QStringLiteral("actualLocalName")) == QStringLiteral("Duration"));
            wrongWidth = true;
        }
    }
    CHECK(missingText && wrongWidth);
}

ConsumerCheck checkIncomplete(const std::vector<ConsumerRequirement> &requirements)
{
    const TokenDefinition duration = TokenDefinition::literal(4, builtIn(QStringLiteral("Duration")).id());
    const ThemePreparationResult prepared = ThemePreparation::prepareDeclarations({{ACCENT, BLUE}, {WIDTH, duration}});
    CHECK(prepared.succeeded());
    return ConsumerCheck::evaluate(prepared.snapshot().value(), requirements);
}

void independentProblemsSurviveCorrection()
{
    const ConsumerCheck original = checkIncomplete(OUTLINE);
    checkBothProblems(original);
    checkBothProblems(checkIncomplete({OUTLINE.rbegin(), OUTLINE.rend()}));
    const ThemeSnapshot corrected =
        ThemePreparation::prepareDeclarations(
            {{ACCENT, BLUE}, {TEXT, WHITE}, {WIDTH, TokenDefinition::literal(4, DIMENSION.id())}})
            .snapshot()
            .value();
    CHECK(ConsumerCheck::evaluate(corrected, OUTLINE).satisfied());
    checkBothProblems(original);
}

DesignType newDefinition(const TypeId &id)
{
    const Result<DesignType> definition =
        DesignType::custom<int, int>(id, [](int value) { return Result<int>::success(value); }, std::equal_to<int>{});
    return definition.value();
}

Diagnostic requireTypeMismatch(const ConsumerCheck &check)
{
    CHECK(!check.satisfied());
    const QVector<Diagnostic> problems = check.diagnostics();
    CHECK(!problems.isEmpty());
    for (const Diagnostic &problem : problems)
    {
        CHECK(problem.id() == ConsumerDiagnostics::typeMismatch());
    }
    return problems.first();
}

void equalNamesDoNotProveIdentity()
{
    const TokenId stroke = X76C_TOKEN_ID("brand.stroke");
    const Result<TypeId> id = TypeId::create(QStringLiteral("vendor"), QStringLiteral("Stroke"));
    const DesignType original = newDefinition(id.value());
    TypeRegistryBuilder registry;
    CHECK(registry.registerType(original).hasValue());
    const ThemeSnapshot snapshot =
        ThemePreparation::prepareDeclarations({{stroke, TokenDefinition::literal(2, id.value())}}, {}, registry.build())
            .snapshot()
            .value();
    CHECK(ConsumerCheck::evaluate(snapshot, {{stroke, original}}).satisfied());
    const ConsumerCheck check = ConsumerCheck::evaluate(snapshot, {{stroke, newDefinition(id.value())}});
    const Diagnostic problem = requireTypeMismatch(check);
    CHECK(argument(problem, QStringLiteral("actualNamespace")) == QStringLiteral("vendor"));
    CHECK(argument(problem, QStringLiteral("actualLocalName")) == QStringLiteral("Stroke"));
}

void nativeIntegerIsNotADimension()
{
    const ThemeSnapshot snapshot =
        ThemePreparation::prepareDeclarations({{WIDTH, TokenDefinition::literal(4)}}).snapshot().value();
    const ConsumerCheck check = ConsumerCheck::evaluate(snapshot, {{WIDTH, DIMENSION}});
    const Diagnostic problem = requireTypeMismatch(check);
    CHECK(argument(problem, QStringLiteral("actualNativeType")) == QStringLiteral("int"));
    CHECK(!problem.arguments().find(QStringLiteral("actualNamespace")));
    CHECK(!problem.arguments().find(QStringLiteral("actualLocalName")));
    const ThemeSnapshot floating =
        ThemePreparation::prepareDeclarations({{WIDTH, TokenDefinition::literal(4.0)}}).snapshot().value();
    const ConsumerCheck other = ConsumerCheck::evaluate(floating, {{WIDTH, DIMENSION}});
    CHECK(argument(requireTypeMismatch(other), QStringLiteral("actualNativeType")) == QStringLiteral("double"));
}

struct CustomWidth
{
    int m_value;
};

void nativeIdentityOutlivesSnapshot()
{
    const ConsumerCheck check = ConsumerCheck::evaluate(
        ThemePreparation::prepareDeclarations(
            {{WIDTH, TokenDefinition::literal(CustomWidth{4})}, {TEXT, TokenDefinition::literal(4.0)}, {ACCENT, BLUE}})
            .snapshot()
            .value(),
        OUTLINE);
    bool customReported = false;
    for (const Diagnostic &problem : check.diagnostics())
    {
        CHECK(problem.id() == ConsumerDiagnostics::typeMismatch());
        if (argument(problem, QStringLiteral("tokenId")) == WIDTH.toString())
        {
            CHECK(argument(problem, QStringLiteral("actualNativeType")) == QStringLiteral("other"));
            customReported = true;
        }
    }
    CHECK(customReported);
    CHECK(check.actualNativeType(WIDTH) == std::type_index(typeid(CustomWidth)));
    CHECK(check.actualNativeType(TEXT) == std::type_index(typeid(double)));
    CHECK(!check.actualNativeType(ACCENT));
    CHECK(!check.actualNativeType(X76C_TOKEN_ID("unrelated")));
}
} // namespace

int main()
{
    sharedColorsDoNotRequireWidth();
    independentProblemsSurviveCorrection();
    equalNamesDoNotProveIdentity();
    nativeIntegerIsNotADimension();
    nativeIdentityOutlivesSnapshot();
    return 0;
}
