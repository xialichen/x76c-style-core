#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QJsonObject>
#include <QtGlobal>

#include <functional>
#include <optional>
#include <vector>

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
const TokenId WIDTH = X76C_TOKEN_ID("border.width");

TypeId builtIn(const QString &name)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
    return type.value();
}

const TypeId COLOR = builtIn(QStringLiteral("Color"));
const TypeId DIMENSION = builtIn(QStringLiteral("Dimension"));

ThemePreparationOptions example()
{
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{ACCENT, {COLOR, true}}, {WIDTH, {DIMENSION, false}}};
    return options;
}

bool hasMissing(const ThemePreparationResult &result,
                const TokenId &token,
                std::optional<TokenId> (*read)(const Diagnostic &))
{
    for (const Diagnostic &report : result.diagnostics())
    {
        if (read(report) == token)
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            return true;
        }
    }
    return false;
}

void callerRequirementsAreLocalToOnePreparation()
{
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}});
    const ThemeDefinition &theme = base.value();
    const TypeRegistry registry;
    ThemePreparationOptions options = example();
    const ThemePreparationResult first = ThemePreparation::prepare(theme, {}, registry, options);
    CHECK(first.succeeded() && first.compatibility() == ContractCompatibility::Compatible);
    CHECK(!first.snapshot()->contains(WIDTH) && !first.definition()->find(WIDTH));
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    CHECK(first.snapshot()->designValue(ACCENT) && first.snapshot()->designValue(ACCENT)->asColor() == blue.value());
    CHECK(!first.definition()->find(ACCENT)->declaredType());
    options.m_requiredTokens.insert(WIDTH);
    const ThemePreparationResult missing = ThemePreparation::prepare(theme, {}, registry, options);
    CHECK(!missing.succeeded() && !missing.snapshot() && missing.compatibility() == ContractCompatibility::Compatible);
    CHECK(missing.definition()->find(ACCENT) && !missing.definition()->find(WIDTH));
    CHECK(hasMissing(missing, WIDTH, ThemeDiagnostics::missingRequiredTokenDetails));
    CHECK(!hasMissing(missing, WIDTH, ThemeDiagnostics::missingContractTokenDetails));
    options.m_requiredTokens.clear();
    const ThemePreparationResult retry = ThemePreparation::prepare(theme, {}, registry, options);
    CHECK(retry.succeeded() && retry.compatibility() == ContractCompatibility::Compatible);
    options.m_requiredTokens.insert(ACCENT);
    const ThemePreparationResult shared = ThemePreparation::prepare(theme, {}, registry, options);
    CHECK(shared.succeeded() && shared.compatibility() == ContractCompatibility::Compatible);
    CHECK(!options.m_contract->m_items.at(WIDTH).m_required && !theme.find(ACCENT)->declaredType());
}

const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TokenId ANIMATION_DURATION = X76C_TOKEN_ID("animation.duration");
const TokenId PRIMARY_TEXT = X76C_TOKEN_ID("text.primary");
const TokenId MATERIAL = X76C_TOKEN_ID("window.material");
const TypeId DURATION = builtIn(QStringLiteral("Duration"));

ThemePreparationOptions materialContract()
{
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{ACCENT, {COLOR, true}},
                                            {PRIMARY_TEXT, {COLOR, true}},
                                            {RADIUS, {DIMENSION, false}},
                                            {ANIMATION_DURATION, {DURATION, false}},
                                            {MATERIAL, {tests::acrylicId(), false}}};
    return options;
}

std::vector<ThemeDefinition::Entry> colors()
{
    return {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))},
            {PRIMARY_TEXT, TokenDefinition::literal(QStringLiteral("#ffffff"), COLOR)}};
}

void explicitTypeConflictIsNotAnInvalidDimension()
{
    const ThemePreparationOptions options = materialContract();
    std::vector<ThemeDefinition::Entry> base = colors();
    const ThemePreparationResult onlyColors = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(onlyColors.succeeded() && !onlyColors.snapshot()->contains(RADIUS));
    const Result<Duration> duration = Duration::fromMilliseconds(100);
    base.emplace_back(RADIUS, TokenDefinition::literal(duration.value(), DURATION));
    const ThemePreparationResult conflict = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(conflict.compatibility() == ContractCompatibility::Incompatible && !conflict.snapshot());
    CHECK(conflict.definition()->find(RADIUS)->declaredType() == DURATION);
    bool found = false;
    for (const Diagnostic &report : conflict.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::invalidDesignValue() && report.id() != TypeDiagnostics::invalidInput());
        const std::optional<ThemeDiagnostics::ContractTypeConflictDetails> details =
            ThemeDiagnostics::contractTypeConflictDetails(report);
        if (details && details->m_tokenId == RADIUS)
        {
            CHECK(report.id() == ThemeDiagnostics::contractTypeConflict() &&
                  report.severity() == DiagnosticSeverity::Error);
            CHECK(details->m_declared == DURATION && details->m_expected == DIMENSION);
            found = true;
        }
    }
    CHECK(found);
    const ThemePreparationResult corrected = ThemePreparation::prepareDeclarations(
        base,
        {{{RADIUS, TokenDefinition::literal(8)}, {ANIMATION_DURATION, TokenDefinition::literal(100)}}},
        {},
        options);
    CHECK(corrected.succeeded() && corrected.compatibility() == ContractCompatibility::Compatible);
    const ThemeSnapshot snapshot = corrected.snapshot().value();
    CHECK(snapshot.designValue(ACCENT)->asColor() && snapshot.designValue(PRIMARY_TEXT)->asColor());
    CHECK(snapshot.designValue(RADIUS)->asDimension()->pixels() == 8);
    CHECK(snapshot.designValue(ANIMATION_DURATION)->asDuration() == duration.value());
    CHECK(conflict.compatibility() == ContractCompatibility::Incompatible && !onlyColors.snapshot()->contains(RADIUS));
}

Diagnostic diagnosticWith(const DiagnosticId &id, const QVector<DiagnosticArgumentEntry> &fields)
{
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(fields);
    CHECK(arguments.valueOrNull());
    return Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Test."), *arguments.valueOrNull()).value();
}

void damagedContractReportsAreRejected()
{
    using namespace ThemeDiagnostics;
    const DiagnosticArgumentEntry token(QStringLiteral("tokenId"), RADIUS.toString());
    const DiagnosticId missing = missingContractToken();
    const DiagnosticId conflict = contractTypeConflict();
    const DiagnosticId foreign = DiagnosticId::create(QStringLiteral("other"), missing.code()).value();
    CHECK(missingContractTokenDetails(diagnosticWith(missing, {token})) == RADIUS);
    CHECK(!missingContractTokenDetails(diagnosticWith(foreign, {token})));
    CHECK(!missingContractTokenDetails(diagnosticWith(conflict, {token})));
    CHECK(!missingContractTokenDetails(diagnosticWith(missing, {})));
    CHECK(!missingContractTokenDetails(diagnosticWith(missing, {{token.name(), true}})));
    CHECK(!missingContractTokenDetails(diagnosticWith(missing, {{token.name(), QStringLiteral("a..b")}})));
    QVector<DiagnosticArgumentEntry> fields{token,
                                            {QStringLiteral("declaredNamespace"), QStringLiteral("other")},
                                            {QStringLiteral("declaredLocalName"), DIMENSION.localName()},
                                            {QStringLiteral("expectedNamespace"), DIMENSION.nameSpace()},
                                            {QStringLiteral("expectedLocalName"), DIMENSION.localName()}};
    CHECK(contractTypeConflictDetails(diagnosticWith(conflict, fields)).value().m_expected == DIMENSION);
    CHECK(!contractTypeConflictDetails(diagnosticWith(missing, fields)));
    CHECK(!contractTypeConflictDetails(
        diagnosticWith(DiagnosticId::create(QStringLiteral("other"), conflict.code()).value(), fields)));
    for (int i = 0; i < fields.size(); ++i)
    {
        QVector<DiagnosticArgumentEntry> broken = fields;
        broken.removeAt(i);
        CHECK(!contractTypeConflictDetails(diagnosticWith(conflict, broken)));
        broken.append({fields.at(i).name(), false});
        CHECK(!contractTypeConflictDetails(diagnosticWith(conflict, broken)));
        broken.last() = {fields.at(i).name(), QString{}};
        CHECK(!contractTypeConflictDetails(diagnosticWith(conflict, broken)));
    }
    fields[1] = {QStringLiteral("declaredNamespace"), DIMENSION.nameSpace()};
    CHECK(!contractTypeConflictDetails(diagnosticWith(conflict, fields)));
}

void unknownMaterialNeedsAnImplementationOnlyWhenRequired()
{
    ThemePreparationOptions options = materialContract();
    std::vector<ThemeDefinition::Entry> base = colors();
    const QJsonObject raw{{QStringLiteral("radius"), -1}};
    base.emplace_back(MATERIAL, TokenDefinition::literal(raw, tests::acrylicId()));
    const ThemePreparationResult optional = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(optional.succeeded() && optional.compatibility() == ContractCompatibility::Compatible);
    CHECK(optional.definition()->find(MATERIAL)->declaredType() == tests::acrylicId());
    CHECK(optional.definition()->find(MATERIAL)->literalValue<QJsonObject>() == raw);
    CHECK(!optional.snapshot()->contains(MATERIAL) && optional.snapshot()->contains(ACCENT) &&
          optional.snapshot()->contains(PRIMARY_TEXT));
    options.m_requiredTokens.insert(MATERIAL);
    const ThemePreparationResult caller = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(!caller.snapshot() && caller.compatibility() == ContractCompatibility::Compatible);
    options.m_requiredTokens.clear();
    options.m_contract->m_items.at(MATERIAL).m_required = true;
    const ThemePreparationResult required = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(!required.snapshot() && required.compatibility() == ContractCompatibility::Undetermined);
    for (const ThemePreparationResult *result : {&optional, &caller, &required})
    {
        bool found = false;
        for (const Diagnostic &report : result->diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::invalidDesignValue());
            CHECK(report.id() != ThemeDiagnostics::missingContractToken());
            const std::optional<ThemeDiagnostics::UnavailableTypeDetails> details =
                ThemeDiagnostics::unavailableTypeDetails(report);
            if (details && details->m_tokenId == MATERIAL && details->m_type == tests::acrylicId())
            {
                CHECK(details->m_required == (result != &optional));
                found = true;
            }
        }
        CHECK(found);
    }
}

void optionalMaterialUsesCompleteParsing()
{
    struct Interrupted
    {
    };

    const Result<DesignType> type = DesignType::custom<QJsonObject, int>(
        tests::acrylicId(),
        [](const QJsonObject &raw) -> Result<int>
        {
            if (!raw.contains(QStringLiteral("radius")))
            {
                throw Interrupted{};
            }
            const int radius = raw.value(QStringLiteral("radius")).toInt(-1);
            if (radius < 0)
            {
                return Result<int>::failure(tests::acrylicError(QStringLiteral("NegativeRadius")));
            }
            return Result<int>::success(radius);
        },
        std::equal_to<int>{});
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(type.value()).hasValue());
    const TypeRegistry registry = builder.build();
    ThemePreparationOptions options = materialContract();
    const auto prepare = [&registry, &options](const QJsonObject &raw)
    {
        std::vector<ThemeDefinition::Entry> base = colors();
        base.emplace_back(MATERIAL, TokenDefinition::literal(raw));
        return ThemePreparation::prepareDeclarations(base, {}, registry, options);
    };
    const ThemePreparationResult good = prepare({{QStringLiteral("radius"), 6}});
    CHECK(good.succeeded() && good.snapshot()->designValue(MATERIAL)->asCustom<int>(type.value()) == 6);
    const QJsonObject negative{{QStringLiteral("radius"), -1}};
    const ThemePreparationResult bad = prepare(negative);
    CHECK(!bad.snapshot() && bad.definition()->find(MATERIAL)->literalValue<QJsonObject>() == negative);
    CHECK(bad.compatibility() == ContractCompatibility::Undetermined);
    options.m_contract->m_items.at(RADIUS).m_required = true;
    const ThemePreparationResult both = prepare(negative);
    CHECK(!both.snapshot() && both.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasMissing(both, RADIUS, ThemeDiagnostics::missingContractTokenDetails));
    for (const ThemePreparationResult *result : {&bad, &both})
    {
        bool found = false;
        for (const Diagnostic &report : result->diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::unavailableType());
            const std::optional<ThemeDiagnostics::InvalidDesignValueDetails> details =
                ThemeDiagnostics::invalidDesignValueDetails(report);
            if (details && details->m_tokenId == MATERIAL && details->m_type == tests::acrylicId())
            {
                const Diagnostic cause = tests::acrylicError(QStringLiteral("NegativeRadius"));
                found |= details->m_cause == cause.id();
            }
        }
        CHECK(found);
    }
    try
    {
        prepare({});
        qFatal("Parser exception not propagated");
    }
    catch (const Interrupted &)
    {
        CHECK(good.snapshot()->designValue(MATERIAL)->asCustom<int>(type.value()) == 6);
    }
}

void incompleteChecksDoNotMaskKnownViolations()
{
    ThemePreparationOptions options = example();
    options.m_requiredTokens.insert(ACCENT);
    const ThemeDefinition::Entry unresolved{ACCENT, TokenDefinition::reference(X76C_TOKEN_ID("missing.color"))};
    const ThemePreparationResult blocked = ThemePreparation::prepareDeclarations({unresolved}, {}, {}, options);
    CHECK(!blocked.snapshot() && blocked.compatibility() == ContractCompatibility::Undetermined);
    options.m_contract->m_items.at(WIDTH).m_required = true;
    const ThemePreparationResult both = ThemePreparation::prepareDeclarations({unresolved}, {}, {}, options);
    CHECK(!both.succeeded() && both.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasMissing(both, WIDTH, ThemeDiagnostics::missingContractTokenDetails));
    const ThemePreparationResult repaired = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR)}}, {}, {}, options);
    CHECK(!repaired.snapshot() && repaired.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasMissing(repaired, WIDTH, ThemeDiagnostics::missingContractTokenDetails));
    CHECK(!hasMissing(repaired, WIDTH, ThemeDiagnostics::missingRequiredTokenDetails));
}

void contractRequirementsCannotBeWeakened()
{
    using namespace ThemeDiagnostics;
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{ACCENT, {{}, true}}, {WIDTH, {{}, true}}};
    const ThemePreparationResult empty = ThemePreparation::prepareDeclarations({}, {}, {}, options);
    CHECK(empty.definition() && !empty.definition()->find(ACCENT) && !empty.snapshot());
    CHECK(empty.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasMissing(empty, ACCENT, missingContractTokenDetails));
    CHECK(hasMissing(empty, WIDTH, missingContractTokenDetails));
    CHECK(!hasMissing(empty, WIDTH, missingRequiredTokenDetails));
    options.m_requiredTokens.insert(ACCENT);
    const ThemePreparationResult partial = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}}, {}, {}, options);
    CHECK(!partial.succeeded() && partial.definition()->find(ACCENT));
    CHECK(partial.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasMissing(partial, WIDTH, missingContractTokenDetails));
    CHECK(!hasMissing(partial, ACCENT, missingContractTokenDetails));
}

void compatibilityNeedsAContractAndCompleteComposition()
{
    const ThemePreparationResult plain = ThemePreparation::prepareDeclarations({});
    CHECK(plain.succeeded() && plain.snapshot()->isEmpty() && plain.definition() && !plain.definition()->find(ACCENT));
    CHECK(plain.compatibility() == ContractCompatibility::NotProvided);
    ThemePreparationOptions options;
    options.m_contract.emplace();
    const ThemePreparationResult empty = ThemePreparation::prepareDeclarations({}, {}, {}, options);
    CHECK(empty.succeeded() && empty.compatibility() == ContractCompatibility::Compatible);
    const ThemeLayer::Entry entry{ACCENT, TokenDefinition::literal(1)};
    const ThemePreparationResult duplicate = ThemePreparation::prepareDeclarations({}, {{entry, entry}}, {}, options);
    CHECK(!duplicate.succeeded() && !duplicate.definition() && !duplicate.snapshot());
    CHECK(duplicate.compatibility() == ContractCompatibility::Undetermined);
    for (const Diagnostic &report : duplicate.diagnostics())
    {
        if (ThemeDiagnostics::duplicateTokenDetails(report) == ACCENT)
        {
            return;
        }
    }
    qFatal("Missing duplicate token");
}
} // namespace

int main()
{
    compatibilityNeedsAContractAndCompleteComposition();
    contractRequirementsCannotBeWeakened();
    callerRequirementsAreLocalToOnePreparation();
    explicitTypeConflictIsNotAnInvalidDimension();
    damagedContractReportsAreRejected();
    unknownMaterialNeedsAnImplementationOnlyWhenRequired();
    optionalMaterialUsesCompleteParsing();
    incompleteChecksDoNotMaskKnownViolations();
}
