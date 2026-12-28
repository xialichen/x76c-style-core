#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include "AcrylicMaterial.h"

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

const TokenId ACCENT = X76C_TOKEN_ID("accent");

void emptyThemeProducesBothArtifacts()
{
    const Result<ThemeDefinition> empty = ThemeDefinition::create({});
    const ThemePreparationResult result = ThemePreparation::prepare(empty.value(), {}, TypeRegistry{});
    CHECK(result.succeeded());
    CHECK(result.definition() && !result.definition()->find(ACCENT));
    CHECK(result.snapshot() && result.snapshot()->isEmpty());
    CHECK(result.diagnostics().isEmpty());
}

void selectedLayersPreserveNativeValues()
{
    const TokenId label = X76C_TOKEN_ID("button.label");
    const TokenId enabled = X76C_TOKEN_ID("button.enabled");
    const Result<ThemeDefinition> base = ThemeDefinition::create(
        {{ACCENT, TokenDefinition::literal(1)}, {label, TokenDefinition::literal(QStringLiteral("8"))}});
    const ThemeSnapshot snapshot = [&base, &enabled]()
    {
        const Result<ThemeLayer> first =
            ThemeLayer::create({{ACCENT, TokenDefinition::literal(2)}, {enabled, TokenDefinition::literal(false)}});
        const Result<ThemeLayer> last = ThemeLayer::create({{ACCENT, TokenDefinition::literal(8)}});
        const ThemePreparationResult selected = ThemePreparation::prepare(base.value(), {first.value(), last.value()});
        CHECK(selected.succeeded());
        CHECK(selected.definition()->find(ACCENT)->literalValue<int>() == 8);
        return selected.snapshot().value();
    }();
    CHECK(!snapshot.isEmpty() && snapshot.contains(ACCENT));
    CHECK(snapshot.storageType(ACCENT) == typeid(int));
    CHECK(snapshot.storageType(label) == typeid(QString));
    CHECK(snapshot.storageType(enabled) == typeid(bool));
    CHECK(snapshot.nativeValue<int>(ACCENT) == 8);
    CHECK(!snapshot.nativeValue<bool>(ACCENT));
    CHECK(!snapshot.nativeValue<double>(ACCENT));
    CHECK(snapshot.nativeValue<QString>(label) == QStringLiteral("8"));
    CHECK(!snapshot.nativeValue<int>(label));
    CHECK(snapshot.contains(enabled) && snapshot.nativeValue<bool>(enabled) == false);
    CHECK(!snapshot.nativeValue<int>(enabled));
    const ThemeSnapshot original = ThemePreparation::prepare(base.value()).snapshot().value();
    CHECK(original.nativeValue<int>(ACCENT) == 1);
    CHECK(!original.contains(enabled) && !original.nativeValue<bool>(enabled));
    CHECK(!original.storageType(enabled));
    CHECK(snapshot.nativeValue<int>(ACCENT) == 8);
}

void checkRejected(const ThemePreparationResult &result,
                   quint64 index,
                   const TokenId &token,
                   const DiagnosticId &cause,
                   std::optional<TypeId> type = {})
{
    CHECK(!result.succeeded() && !result.definition() && !result.snapshot());
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<ThemeDiagnostics::InvalidInputDetails> details =
            ThemeDiagnostics::invalidInputDetails(report);
        if (details && details->m_inputIndex == index && details->m_tokenId == token && details->m_cause == cause &&
            details->m_type == type)
        {
            return;
        }
    }
    qFatal("Missing diagnostic for selected input");
}

TypeId colorType()
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    return type.value();
}

void failedCompositionNeverPublishesPartialResults()
{
    const ThemeDefinition::Entry accent{ACCENT, TokenDefinition::literal(8)};
    const ThemeDefinition::Entry link{X76C_TOKEN_ID("button.background"),
                                      TokenDefinition::reference(X76C_TOKEN_ID("missing.color"))};
    checkRejected(ThemePreparation::prepareDeclarations({accent}, {{accent, accent}}),
                  1,
                  ACCENT,
                  ThemeDiagnostics::duplicateToken());

    const TokenId border = X76C_TOKEN_ID("border.color");
    const TypeId color = colorType();
    const ThemePreparationResult invalid = ThemePreparation::prepareDeclarations(
        {accent, accent}, {{link, {border, TokenDefinition::literal(QStringLiteral("not-a-color"), color)}}});
    checkRejected(invalid, 0, ACCENT, ThemeDiagnostics::duplicateToken());
    checkRejected(invalid, 1, border, TypeDiagnostics::invalidInput(), color);
    for (const Diagnostic &report : invalid.diagnostics())
    {
        CHECK(report.id() == ThemeDiagnostics::invalidInput() || report.id() == ThemeDiagnostics::duplicateToken() ||
              report.id() == TypeDiagnostics::invalidInput());
    }
}

void mergeRejectionOrExceptionDoesNotFallBack()
{
    using namespace x76c::style::tests;
    const TypeId color = colorType();
    const TokenId material = X76C_TOKEN_ID("window.material");
    const Diagnostic refusal = acrylicError(QStringLiteral("Refused"));

    struct Interrupted
    {
    };

    const auto merge = [refusal](const AcrylicInput &, const AcrylicInput &upper) -> Result<AcrylicInput>
    {
        if (upper.m_noise == 42)
        {
            throw Interrupted{};
        }
        return Result<AcrylicInput>::failure(refusal);
    };
    TypeRegistryBuilder builder;
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parseAcrylic, equalAcrylic, merge, validateAcrylicInput);
    CHECK(builder.registerType(type.value()).hasValue());
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const Result<Dimension> radius = Dimension::fromPixels(8);
    const auto entry = [&material, &radius, &blue](int noise)
    {
        return ThemeLayer::Entry{
            material, TokenDefinition::literal(AcrylicInput{radius.value(), blue.value(), noise}, acrylicId())};
    };
    const auto prepare = [&entry, &blue, &color, &builder](int noise)
    {
        return ThemePreparation::prepareDeclarations(
            {entry(1), {ACCENT, TokenDefinition::literal(blue.value(), color)}}, {{entry(noise)}}, builder.build());
    };
    checkRejected(prepare(2), 1, material, refusal.id(), acrylicId());
    // 第一项失败后不能再合并同一项（42 会抛出），但另一项的独立失败仍应被报告。
    const TokenId other = X76C_TOKEN_ID("panel.material");
    const ThemePreparationResult independent = ThemePreparation::prepareDeclarations(
        {entry(1), {other, entry(1).second}}, {{entry(2)}, {{other, entry(3).second}, entry(42)}}, builder.build());
    checkRejected(independent, 1, material, refusal.id(), acrylicId());
    checkRejected(independent, 2, other, refusal.id(), acrylicId());
    const ThemePreparationResult restarted = ThemePreparation::prepareDeclarations(
        {entry(1)},
        {{entry(2)}, {{material, TokenDefinition::reference(ACCENT)}}, {entry(3)}, {entry(4)}},
        builder.build());
    checkRejected(restarted, 1, material, refusal.id(), acrylicId());
    checkRejected(restarted, 4, material, refusal.id(), acrylicId());
    try
    {
        (void)prepare(42);
        CHECK(false);
    }
    catch (const Interrupted &)
    {
    }
}

void unsupportedExpressionsNeverBecomeNativeValues()
{
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const TokenId link = X76C_TOKEN_ID("button.background");
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(1)},
                                               {radius, TokenDefinition::literal(8, dimension.value())},
                                               {link, TokenDefinition::reference(ACCENT)}});
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    CHECK(result.definition()->find(radius)->declaredType() == dimension.value());
    CHECK(result.definition()->find(link)->referenceTarget() == ACCENT);
    bool foundRadius = false;
    bool foundLink = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id().domain() == QStringLiteral("x76c.style.theme") &&
            report.id().code() == QStringLiteral("UnsupportedExpression"))
        {
            CHECK(report.id() == ThemeDiagnostics::unsupportedExpression());
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const DiagnosticArgumentValue *argument = report.arguments().find(QStringLiteral("tokenId"));
            CHECK(argument && argument->getIf<QString>());
            const QString token = *argument->getIf<QString>();
            const std::optional<TokenId> id = ThemeDiagnostics::unsupportedExpressionDetails(report);
            CHECK(id && id->toString() == token);
            foundRadius |= token == radius.toString();
            foundLink |= token == link.toString();
        }
    }
    CHECK(foundRadius && foundLink);
    const Diagnostic incomplete = Diagnostic::create(ThemeDiagnostics::unsupportedExpression(),
                                                     DiagnosticSeverity::Error,
                                                     QStringLiteral("Missing token."))
                                      .value();
    CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(incomplete));
}
} // namespace

int main()
{
    emptyThemeProducesBothArtifacts();
    selectedLayersPreserveNativeValues();
    failedCompositionNeverPublishesPartialResults();
    mergeRejectionOrExceptionDoesNotFallBack();
    unsupportedExpressionsNeverBecomeNativeValues();
}
