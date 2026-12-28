#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include <algorithm>
#include <functional>
#include <optional>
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
const TokenId SPACING = X76C_TOKEN_ID("spacing.small");
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TokenId DELAY = X76C_TOKEN_ID("animation.delay");

TypeId builtIn(const QString &name)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
    return type.value();
}

const TypeId DIMENSION = builtIn(QStringLiteral("Dimension"));
const TypeId DURATION = builtIn(QStringLiteral("Duration"));

void checkMismatch(const ThemePreparationResult &result,
                   const TokenId &source,
                   const TokenId &target,
                   const TypeId &expected)
{
    CHECK(!result.succeeded() && !result.snapshot() && result.definition());
    const DiagnosticId mismatch =
        DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceTypeMismatch")).value();
    CHECK(mismatch == ThemeDiagnostics::referenceTypeMismatch());
    bool found = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(ThemeDiagnostics::unsupportedExpressionDetails(report) != source);
        if (report.id() == mismatch)
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const std::optional<ThemeDiagnostics::ReferenceTypeMismatchDetails> details =
                ThemeDiagnostics::referenceTypeMismatchDetails(report);
            CHECK(details);
            found |=
                details->m_tokenId == source && details->m_referenceTarget == target && details->m_expected == expected;
        }
    }
    CHECK(found);
}

void contractRejectsDimensionAsDuration()
{
    TokenContract contract;
    contract.m_items.emplace(DELAY, TokenContract::Item{DURATION});
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{SPACING, TokenDefinition::literal(8, DIMENSION)}, {DELAY, TokenDefinition::reference(SPACING)}},
        {},
        {},
        {{}, contract});
    CHECK(result.compatibility() == ContractCompatibility::Incompatible);
    checkMismatch(result, DELAY, SPACING, DURATION);
}

void declarationRejectsDimensionAsDuration()
{
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{SPACING, TokenDefinition::literal(8, DIMENSION)}, {DELAY, TokenDefinition::reference(SPACING, DURATION)}});
    checkMismatch(result, DELAY, SPACING, DURATION);
    CHECK(result.compatibility() == ContractCompatibility::NotProvided);
}
enum class Requirement
{
    Declaration,
    Contract
};

std::optional<TypeId> requireType(Requirement source, TokenContract &contract, const TokenId &id, const TypeId &type)
{
    if (source == Requirement::Declaration)
    {
        return type;
    }
    contract.m_items.emplace(id, TokenContract::Item{type});
    return std::nullopt;
}

void checkDimensions(const ThemePreparationResult &result)
{
    CHECK(result.succeeded());
    const ThemeSnapshot snapshot = result.snapshot().value();
    for (const TokenId &id : {SPACING, RADIUS})
    {
        CHECK(snapshot.designValue(id).value().asDimension().value().pixels() == 8);
    }
}

void matchingTypePreservesTheReference(Requirement source)
{
    TokenContract contract;
    const std::optional<TypeId> declared = requireType(source, contract, RADIUS, DIMENSION);
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{SPACING, TokenDefinition::literal(8, DIMENSION)}, {RADIUS, TokenDefinition::reference(SPACING, declared)}},
        {},
        {},
        {{}, contract});
    checkDimensions(result);
    CHECK(result.compatibility() == ContractCompatibility::Compatible);
    const TokenDefinition link = result.definition().value().find(RADIUS).value();
    CHECK(link.referenceTarget() == SPACING && link.declaredType() == declared);
}

void onlyTargetRequirementsCanTypeAnOverride(Requirement source)
{
    TokenContract contract;
    const std::optional<TypeId> declared = requireType(source, contract, RADIUS, DIMENSION);
    const Result<ThemeDefinition> base = ThemeDefinition::create(
        {{SPACING, TokenDefinition::literal(6, DIMENSION)}, {RADIUS, TokenDefinition::reference(SPACING, declared)}});
    const Result<ThemeLayer> layer = ThemeLayer::create({{SPACING, TokenDefinition::literal(8)}});
    const auto prepare = [&]() { return ThemePreparation::prepare(base.value(), {layer.value()}, {}, {{}, contract}); };
    const ThemePreparationResult raw = prepare();
    checkMismatch(raw, RADIUS, SPACING, DIMENSION);
    const EffectiveThemeDefinition effective = raw.definition().value();
    CHECK(!effective.find(SPACING).value().declaredType() && effective.find(SPACING).value().literalValue<int>() == 8);
    CHECK(effective.find(RADIUS).value().referenceTarget() == SPACING);
    CHECK(effective.find(RADIUS).value().declaredType() == declared);
    if (source == Requirement::Contract)
    {
        CHECK(raw.compatibility() == ContractCompatibility::Incompatible);
        for (const Diagnostic &report : raw.diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::unsupportedExpression());
        }
    }
    else
    {
        CHECK(raw.compatibility() == ContractCompatibility::Compatible);
    }
    const ThemePreparationResult direct = ThemePreparation::prepareDeclarations(
        {{RADIUS, TokenDefinition::literal(8, declared)}}, {}, {}, {{}, contract});
    CHECK(direct.snapshot().value().designValue(RADIUS).value().asDimension().value().pixels() == 8);
    contract.m_items.emplace(SPACING, TokenContract::Item{DIMENSION});
    const ThemePreparationResult typed = prepare();
    checkDimensions(typed);
    CHECK(typed.compatibility() == ContractCompatibility::Compatible);
    CHECK(!typed.definition().value().find(SPACING).value().declaredType());
    contract.m_items.erase(SPACING);
    checkMismatch(prepare(), RADIUS, SPACING, DIMENSION);
    checkDimensions(typed);
}

void colorRequiresResolvedColorAtDirectTarget(Requirement source)
{
    const TokenId raw = X76C_TOKEN_ID("raw.white");
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId upstream = X76C_TOKEN_ID("panel.background");
    const TypeId color = builtIn(QStringLiteral("Color"));
    TokenContract contract;
    const std::optional<TypeId> declared = requireType(source, contract, background, color);
    contract.m_items.emplace(upstream, TokenContract::Item{DIMENSION});
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{raw, TokenDefinition::literal(QStringLiteral("#FFFFFF"))},
                                               {background, TokenDefinition::reference(raw, declared)},
                                               {upstream, TokenDefinition::reference(background)}},
                                              {},
                                              {},
                                              {{}, contract});
    checkMismatch(result, background, raw, color);
    CHECK(result.compatibility() == (source == Requirement::Contract ? ContractCompatibility::Incompatible
                                                                     : ContractCompatibility::Undetermined));
    const TokenDefinition target = result.definition().value().find(raw).value();
    CHECK(!target.declaredType() && target.literalValue<QString>() == QStringLiteral("#FFFFFF"));
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<ThemeDiagnostics::ReferenceTypeMismatchDetails> details =
            ThemeDiagnostics::referenceTypeMismatchDetails(report);
        CHECK(!details || details->m_tokenId != upstream);
        CHECK(ThemeDiagnostics::unsupportedExpressionDetails(report) != upstream);
    }
}

void sharedIntegerCannotSatisfyEitherRequirement(Requirement source,
                                                 const TypeId &radiusType,
                                                 const TypeId &animationType)
{
    const TokenId shared = X76C_TOKEN_ID("shared.value");
    const TokenId animation = X76C_TOKEN_ID("animation.duration");
    TokenContract contract;
    const std::optional<TypeId> radiusRequirement = requireType(source, contract, RADIUS, radiusType);
    const std::optional<TypeId> animationRequirement = requireType(source, contract, animation, animationType);
    std::vector<ThemeDefinition::Entry> entries{{RADIUS, TokenDefinition::reference(shared, radiusRequirement)},
                                                {animation, TokenDefinition::reference(shared, animationRequirement)},
                                                {shared, TokenDefinition::literal(150)}};
    for (int order = 0; order < 2; ++order)
    {
        const ThemePreparationResult result = ThemePreparation::prepareDeclarations(entries, {}, {}, {{}, contract});
        checkMismatch(result, RADIUS, shared, radiusType);
        checkMismatch(result, animation, shared, animationType);
        const TokenDefinition target = result.definition().value().find(shared).value();
        CHECK(!target.declaredType() && target.literalValue<int>() == 150);
        std::reverse(entries.begin(), entries.end());
    }
}

void sameLocalNameAndStorageDoNotAuthorizeReparsing()
{
    struct UnexpectedParse
    {
    };

    const Result<TypeId> actual = TypeId::create(QStringLiteral("first"), QStringLiteral("Length"));
    const Result<TypeId> expected = TypeId::create(QStringLiteral("second"), QStringLiteral("Length"));
    const Result<DesignType> first = DesignType::custom<int, int>(
        actual.value(), [](int input) { return Result<int>::success(input); }, std::equal_to<int>{});
    const Result<DesignType> second = DesignType::custom<int, int>(
        expected.value(), [](int) -> Result<int> { throw UnexpectedParse{}; }, std::equal_to<int>{});
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(first.value()).hasValue());
    CHECK(builder.registerType(second.value()).hasValue());
    const TypeRegistry registry = builder.build();
    const TokenId alias = X76C_TOKEN_ID("shape.small");
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{SPACING, TokenDefinition::literal(8, actual.value())},
                                               {alias, TokenDefinition::reference(SPACING)},
                                               {RADIUS, TokenDefinition::reference(alias, expected.value())}},
                                              {},
                                              registry);
    checkMismatch(result, RADIUS, alias, expected.value());
    try
    {
        (void)ThemePreparation::prepareDeclarations({{SPACING, TokenDefinition::literal(8, expected.value())},
                                                     {RADIUS, TokenDefinition::reference(SPACING, expected.value())}},
                                                    {},
                                                    registry);
        CHECK(false);
    }
    catch (const UnexpectedParse &)
    {
    }
}

void unresolvedTargetsDoNotProveTypeMismatch()
{
    TokenContract contract;
    contract.m_items.emplace(DELAY, TokenContract::Item{DURATION, true});
    const Result<TypeId> unknown = TypeId::create(QStringLiteral("example"), QStringLiteral("Length"));
    for (const TypeId &type : {unknown.value(), DIMENSION})
    {
        contract.m_items.insert_or_assign(SPACING, TokenContract::Item{type});
        const TokenDefinition target = TokenDefinition::literal(QStringLiteral("bad"));
        const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
            {{SPACING, target}, {DELAY, TokenDefinition::reference(SPACING)}}, {}, {}, {{}, contract});
        CHECK(!result.succeeded() && result.definition() && !result.snapshot());
        CHECK(result.compatibility() == ContractCompatibility::Undetermined);
        for (const Diagnostic &report : result.diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::referenceTypeMismatch());
            CHECK(report.id() != ThemeDiagnostics::unsupportedExpression());
        }
    }
}

void mismatchRequiresCompleteIdentityAndArguments()
{
    using namespace ThemeDiagnostics;
    const DiagnosticId id = referenceTypeMismatch();
    const QVector<DiagnosticArgumentEntry> fields{{QStringLiteral("tokenId"), DELAY.toString()},
                                                  {QStringLiteral("referenceTarget"), SPACING.toString()},
                                                  {QStringLiteral("expectedNamespace"), DURATION.nameSpace()},
                                                  {QStringLiteral("expectedLocalName"), DURATION.localName()}};
    const auto read = [](const DiagnosticId &reason, const QVector<DiagnosticArgumentEntry> &entries)
    {
        const DiagnosticArgumentsCreationResult args = DiagnosticArguments::create(entries);
        CHECK(args.valueOrNull());
        const Diagnostic report =
            Diagnostic::create(reason, DiagnosticSeverity::Error, QStringLiteral("Test."), *args.valueOrNull()).value();
        return referenceTypeMismatchDetails(report);
    };
    const std::optional<ReferenceTypeMismatchDetails> details = read(id, fields);
    CHECK(details && details->m_tokenId == DELAY && details->m_referenceTarget == SPACING &&
          details->m_expected == DURATION);
    CHECK(!read(DiagnosticId::create(QStringLiteral("other"), id.code()).value(), fields));
    CHECK(!read(referenceCycle(), fields));
    for (int i = 0; i < fields.size(); ++i)
    {
        QVector<DiagnosticArgumentEntry> damaged = fields;
        damaged[i] = {fields[i].name(), quint64{8}};
        CHECK(!read(id, damaged));
        damaged[i] = {fields[i].name(), i < 2 ? QStringLiteral("bad..id") : QString{}};
        CHECK(!read(id, damaged));
        damaged.removeAt(i);
        CHECK(!read(id, damaged));
    }
    QVector<DiagnosticArgumentEntry> self = fields;
    self[1] = {fields[1].name(), DELAY.toString()};
    CHECK(!read(id, self));
}
} // namespace

int main()
{
    contractRejectsDimensionAsDuration();
    declarationRejectsDimensionAsDuration();
    mismatchRequiresCompleteIdentityAndArguments();
    sameLocalNameAndStorageDoNotAuthorizeReparsing();
    unresolvedTargetsDoNotProveTypeMismatch();
    for (const Requirement source : {Requirement::Declaration, Requirement::Contract})
    {
        matchingTypePreservesTheReference(source);
        onlyTargetRequirementsCanTypeAnOverride(source);
        colorRequiresResolvedColorAtDirectTarget(source);
        sharedIntegerCannotSatisfyEitherRequirement(source, DIMENSION, DURATION);
        sharedIntegerCannotSatisfyEitherRequirement(source, DURATION, DIMENSION);
    }
    return 0;
}
