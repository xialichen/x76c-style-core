#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QJsonObject>
#include <QtGlobal>

#include <functional>
#include <optional>
#include <set>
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

ThemePreparationOptions accentAndOptionalWidth()
{
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{ACCENT, {COLOR, true}}, {WIDTH, {DIMENSION, false}}};
    return options;
}

bool hasTokenDiagnostic(const ThemePreparationResult &result,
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

void checkDimension(const ThemeSnapshot &snapshot, const TokenId &id, int pixels)
{
    const std::optional<DesignValue> value = snapshot.designValue(id);
    CHECK(value);
    const std::optional<Dimension> dimension = value->asDimension();
    CHECK(dimension);
    CHECK(dimension->pixels() == pixels);
}

const TokenId OUTLINE = X76C_TOKEN_ID("outline.width");

ThemePreparationResult prepareWithOutline(const ThemePreparationOptions &options)
{
    return ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR)},
                                                  {WIDTH, TokenDefinition::literal(2, DIMENSION)},
                                                  {OUTLINE, TokenDefinition::literal(3, DIMENSION)}},
                                                 {},
                                                 {},
                                                 options);
}

void allowedExtrasRemainReadableWithoutWarnings()
{
    ThemePreparationOptions options = accentAndOptionalWidth();
    options.m_requiredTokens.insert(OUTLINE);
    const ThemePreparationResult implicit = prepareWithOutline(options);
    options.m_contract->m_extraTokenPolicy = ExtraTokenPolicy::Allow;
    const ThemePreparationResult allowed = prepareWithOutline(options);
    options.m_contract.reset();
    const ThemePreparationResult plain = prepareWithOutline(options);
    for (const ThemePreparationResult *result : {&implicit, &allowed, &plain})
    {
        CHECK(result->succeeded());
        CHECK(result->compatibility() ==
              (result == &plain ? ContractCompatibility::NotProvided : ContractCompatibility::Compatible));
        checkDimension(result->snapshot().value(), OUTLINE, 3);
        for (const Diagnostic &report : result->diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::extraToken());
            CHECK(report.severity() != DiagnosticSeverity::Warning);
        }
    }
}

void checkExtra(const ThemePreparationResult &result, const TokenId &expected, DiagnosticSeverity severity)
{
    bool found = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::extraToken())
        {
            CHECK(ThemeDiagnostics::extraTokenDetails(report) == expected);
            CHECK(report.severity() == severity);
            found = true;
        }
    }
    CHECK(found);
}

void warningsKeepRequiredAndUnrequestedExtras()
{
    ThemePreparationOptions options = accentAndOptionalWidth();
    options.m_requiredTokens.insert(OUTLINE);
    options.m_contract->m_extraTokenPolicy = ExtraTokenPolicy::Warn;
    const ThemePreparationResult required = prepareWithOutline(options);
    CHECK(required.succeeded() && required.compatibility() == ContractCompatibility::Compatible);
    checkDimension(required.snapshot().value(), OUTLINE, 3);
    checkExtra(required, OUTLINE, DiagnosticSeverity::Warning);

    options.m_requiredTokens.clear();
    options.m_contract->m_items.erase(WIDTH);
    const ThemePreparationResult border =
        ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}},
                                              {{{WIDTH, TokenDefinition::literal(2, DIMENSION)}}},
                                              {},
                                              options);
    CHECK(border.succeeded() && border.compatibility() == ContractCompatibility::Compatible);
    CHECK(border.definition()->find(ACCENT) && border.definition()->find(WIDTH));
    CHECK(border.snapshot()->contains(ACCENT));
    checkDimension(border.snapshot().value(), WIDTH, 2);
    checkExtra(border, WIDTH, DiagnosticSeverity::Warning);
}

void rejectionDependsOnDeclarationsNotRequirements()
{
    ThemePreparationOptions options = accentAndOptionalWidth();
    options.m_requiredTokens.insert(OUTLINE);
    options.m_contract->m_extraTokenPolicy = ExtraTokenPolicy::Reject;
    const ThemePreparationResult rejected = prepareWithOutline(options);
    CHECK(!rejected.succeeded() && !rejected.snapshot());
    CHECK(rejected.compatibility() == ContractCompatibility::Incompatible);
    CHECK(rejected.definition()->find(OUTLINE));
    checkExtra(rejected, OUTLINE, DiagnosticSeverity::Error);
    options.m_contract->m_items[OUTLINE] = {};
    const ThemePreparationResult declared = prepareWithOutline(options);
    CHECK(declared.succeeded() && declared.compatibility() == ContractCompatibility::Compatible);
    checkDimension(declared.snapshot().value(), WIDTH, 2);
    checkDimension(declared.snapshot().value(), OUTLINE, 3);
}

const TokenId BACKGROUND = X76C_TOKEN_ID("navigation.sidebar.item.selected.background");

const TokenId BLUE = X76C_TOKEN_ID("color.blue.500");
const TokenId BUTTON = X76C_TOKEN_ID("button.background");
const TokenDefinition BLUE_LITERAL = TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR);

const TokenId ACTION = X76C_TOKEN_ID("action.primary");

void checkForbiddenEdge(const ThemePreparationResult &result, const TokenId &source, const TokenId &target)
{
    using namespace ThemeDiagnostics;
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    CHECK(result.compatibility() == ContractCompatibility::Incompatible);
    CHECK(result.definition().value().find(source).value().referenceTarget() == target);
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(report.id() != missingReferenceTarget());
        if (report.id() == referenceTargetForbidden())
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const std::optional<ReferenceTargetForbiddenDetails> edge = referenceTargetForbiddenDetails(report);
            CHECK(edge && edge->m_tokenId == source && edge->m_referenceTarget == target);
            located = true;
        }
    }
    CHECK(located);
}

void onlyEffectiveDirectTargetsNeedPermission()
{
    const std::vector<ThemeDefinition::Entry> shortcut{
        {BLUE, BLUE_LITERAL}, {ACTION, TokenDefinition::reference(BLUE)}, {BUTTON, TokenDefinition::reference(BLUE)}};
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_items = {{BLUE, {COLOR, true}}, {ACTION, {COLOR, true}}, {BUTTON, {COLOR, true}}};
    TokenContract::Permissions &button = contract.m_items[BUTTON].m_permissions;
    const ThemePreparationResult allowed = ThemePreparation::prepareDeclarations(shortcut, {}, {}, options);
    CHECK(allowed.succeeded() && allowed.compatibility() == ContractCompatibility::Compatible);
    button.m_allowedTargets = std::set<TokenId>{ACTION, BUTTON};
    checkForbiddenEdge(ThemePreparation::prepareDeclarations(shortcut, {}, {}, options), BUTTON, BLUE);
    const ThemePreparationResult repaired =
        ThemePreparation::prepareDeclarations(shortcut, {{{BUTTON, TokenDefinition::reference(ACTION)}}}, {}, options);
    CHECK(repaired.succeeded() && repaired.compatibility() == ContractCompatibility::Compatible);
    CHECK(repaired.definition().value().find(BUTTON).value().referenceTarget() == ACTION);
    CHECK(allowed.definition().value().find(BUTTON).value().referenceTarget() == BLUE);
    CHECK(shortcut.back().second.referenceTarget() == BLUE);
    button.m_allowedTargets.emplace();
    checkForbiddenEdge(ThemePreparation::prepareDeclarations(shortcut, {}, {}, options), BUTTON, BLUE);
}

void designLayersCheckEachLinkIndependently()
{
    const QString raw = QStringLiteral("palette");
    const QString semantic = QStringLiteral("roles");
    const QString components = QStringLiteral("controls");
    const TokenId alternate = X76C_TOKEN_ID("action.alt");
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_items = {{BLUE, {COLOR, true, {}, raw}},
                        {ACTION, {COLOR, true, {}, semantic}},
                        {alternate, {COLOR, false, {}, semantic}},
                        {BUTTON, {COLOR, true, {}, components}}};
    contract.m_layerPermissions[raw].m_allowReference = false;
    contract.m_layerPermissions[semantic].m_allowLiteral = false;
    contract.m_layerPermissions[semantic].m_allowedTargetLayers = std::set<QString>{raw};
    TokenContract::Permissions &controls = contract.m_layerPermissions[components];
    controls.m_allowLiteral = false;
    controls.m_allowedTargetLayers = std::set<QString>{semantic};
    const ThemeDefinition::Entry source{BLUE, BLUE_LITERAL};
    const ThemeDefinition::Entry middle{ACTION, TokenDefinition::reference(BLUE)};
    const ThemeDefinition::Entry button{BUTTON, TokenDefinition::reference(ACTION)};
    const std::vector<ThemeDefinition::Entry> base{source, middle, button};
    const ThemePreparationResult linked = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(linked.succeeded() && linked.compatibility() == ContractCompatibility::Compatible);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    for (const TokenId &id : {BLUE, ACTION, BUTTON})
    {
        CHECK(linked.snapshot().value().designValue(id).value().asColor() == blue.value());
    }
    const ThemeDefinition::Entry shortcut{BUTTON, TokenDefinition::reference(BLUE)};
    checkForbiddenEdge(
        ThemePreparation::prepareDeclarations({source, middle, shortcut}, {}, {}, options), BUTTON, BLUE);
    for (const ThemeDefinition::Entry &lower : {shortcut, ThemeDefinition::Entry{BUTTON, BLUE_LITERAL}})
    {
        const ThemePreparationResult repaired =
            ThemePreparation::prepareDeclarations({source, middle, lower}, {{button}}, {}, options);
        CHECK(repaired.succeeded() && repaired.compatibility() == ContractCompatibility::Compatible);
        CHECK(repaired.definition().value().find(BUTTON).value().referenceTarget() == ACTION);
    }
    const ThemePreparationResult detour = ThemePreparation::prepareDeclarations(
        base,
        {{{ACTION, TokenDefinition::reference(alternate)}, {alternate, TokenDefinition::reference(BLUE)}}},
        {},
        options);
    checkForbiddenEdge(detour, ACTION, alternate);
}

void targetPermissionsIntersectEvenBeforeResolution()
{
    const QString controls = QStringLiteral("controls");
    const QString palette = QStringLiteral("palette");
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_items[BUTTON].m_layer = controls;
    TokenContract::Permissions &item = contract.m_items[BUTTON].m_permissions;
    TokenContract::Permissions &layer = contract.m_layerPermissions[controls];
    item.m_allowedTargets = std::set<TokenId>{BLUE};
    layer.m_allowedTargetLayers = std::set<QString>{palette};
    const std::vector<ThemeDefinition::Entry> base{{BLUE, BLUE_LITERAL}, {BUTTON, TokenDefinition::reference(BLUE)}};
    checkForbiddenEdge(ThemePreparation::prepareDeclarations(base, {}, {}, options), BUTTON, BLUE);
    contract.m_items[BLUE].m_layer = std::nullopt;
    checkForbiddenEdge(ThemePreparation::prepareDeclarations(base, {}, {}, options), BUTTON, BLUE);
    contract.m_items[BLUE].m_layer = palette;
    CHECK(ThemePreparation::prepareDeclarations(base, {}, {}, options).succeeded());
    const ThemePreparationResult missing = ThemePreparation::prepareDeclarations({base.back()}, {}, {}, options);
    CHECK(!missing.succeeded() && missing.definition() && !missing.snapshot());
    CHECK(!missing.definition().value().find(BLUE));
    bool located = false;
    for (const Diagnostic &report : missing.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::referenceTargetForbidden());
        const std::optional<ThemeDiagnostics::MissingReferenceTargetDetails> edge =
            ThemeDiagnostics::missingReferenceTargetDetails(report);
        located |= edge && edge->m_tokenId == BUTTON && edge->m_referenceTarget == BLUE;
    }
    CHECK(located);
    item.m_allowedTargets.emplace();
    checkForbiddenEdge(ThemePreparation::prepareDeclarations(base, {}, {}, options), BUTTON, BLUE);
    item.m_allowedTargets.reset();
    layer.m_allowedTargetLayers.emplace();
    checkForbiddenEdge(ThemePreparation::prepareDeclarations(base, {}, {}, options), BUTTON, BLUE);
    const ThemePreparationResult self =
        ThemePreparation::prepareDeclarations({{BUTTON, TokenDefinition::reference(BUTTON)}}, {}, {}, options);
    checkForbiddenEdge(self, BUTTON, BUTTON);
}

void equalColorsDoNotExcuseForbiddenLiterals()
{
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_items[BLUE] = {COLOR, true};
    contract.m_items[BLUE].m_permissions.m_allowLiteral = true;
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const ThemeDefinition::Entry source{BLUE, BLUE_LITERAL};
    const ThemePreparationResult plain = ThemePreparation::prepareDeclarations({source}, {}, {}, options);
    CHECK(plain.succeeded() && plain.compatibility() == ContractCompatibility::Compatible);
    CHECK(plain.snapshot().value().designValue(BLUE).value().asColor() == blue.value());

    contract.m_items[BUTTON] = {COLOR, false};
    contract.m_items[BUTTON].m_permissions.m_allowLiteral = false;
    const ThemePreparationResult linked =
        ThemePreparation::prepareDeclarations({source, {BUTTON, TokenDefinition::reference(BLUE)}}, {}, {}, options);
    CHECK(linked.succeeded() && linked.compatibility() == ContractCompatibility::Compatible);
    CHECK(linked.snapshot().value().designValue(BUTTON).value().asColor() == blue.value());
    const ThemePreparationResult fixed =
        ThemePreparation::prepareDeclarations({source, {BUTTON, BLUE_LITERAL}}, {}, {}, options);
    CHECK(!fixed.succeeded() && fixed.definition() && !fixed.snapshot());
    CHECK(fixed.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(fixed, BUTTON, ThemeDiagnostics::literalForbiddenDetails));
    for (const Diagnostic &report : fixed.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::invalidDesignValue() && report.id() != ThemeDiagnostics::invalidInput());
    }
}

void customLayerChecksOnlyEffectiveExpressions()
{
    const TokenId action = X76C_TOKEN_ID("action.primary");
    const QString links = QStringLiteral("UI links");
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_items = {{BLUE, {COLOR, true}}, {action, {COLOR, true}}, {BUTTON, {COLOR, true}}};
    contract.m_items[action].m_layer = links;
    contract.m_items[BUTTON].m_layer = links;
    contract.m_layerPermissions[links].m_allowLiteral = false;
    const ThemeDefinition::Entry source{BLUE, BLUE_LITERAL};
    const ThemeDefinition::Entry middle{action, TokenDefinition::reference(BLUE)};
    const ThemeDefinition::Entry button{BUTTON, TokenDefinition::reference(action)};
    const std::vector<ThemeDefinition::Entry> base{source, middle, button};
    const ThemePreparationResult linked = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(linked.succeeded());
    const ThemePreparationResult fixed =
        ThemePreparation::prepareDeclarations(base, {{{action, BLUE_LITERAL}}}, {}, options);
    CHECK(!fixed.succeeded() && !fixed.snapshot() && fixed.definition());
    CHECK(fixed.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(fixed, action, ThemeDiagnostics::literalForbiddenDetails));
    CHECK(!hasTokenDiagnostic(fixed, BUTTON, ThemeDiagnostics::literalForbiddenDetails));
    CHECK(linked.definition().value().find(action).value().referenceTarget() == BLUE);
    CHECK(!fixed.definition().value().find(action).value().referenceTarget());

    const ThemePreparationResult repaired =
        ThemePreparation::prepareDeclarations({source, middle, {BUTTON, BLUE_LITERAL}}, {{button}}, {}, options);
    CHECK(repaired.succeeded());
    const TokenDefinition bad = TokenDefinition::literal(QStringLiteral("#gg0000"), COLOR);
    const ThemePreparationResult invalid =
        ThemePreparation::prepareDeclarations({source, middle, {BUTTON, bad}}, {{button}}, {}, options);
    CHECK(!invalid.succeeded() && !invalid.definition() && !invalid.snapshot());
    CHECK(invalid.compatibility() == ContractCompatibility::Undetermined);
    bool located = false;
    for (const Diagnostic &report : invalid.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::literalForbidden());
        const std::optional<ThemeDiagnostics::InvalidInputDetails> details =
            ThemeDiagnostics::invalidInputDetails(report);
        if (details && details->m_inputIndex == 0 && details->m_tokenId == BUTTON && details->m_type == COLOR)
        {
            located = true;
        }
    }
    CHECK(located);
}

void neitherPermissionCanOverrideADenial()
{
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    const QString layer = QStringLiteral("swatches");
    contract.m_items[BUTTON].m_layer = layer;
    const ThemeDefinition::Entry source{BLUE, BLUE_LITERAL};
    const ThemeDefinition::Entry link{BUTTON, TokenDefinition::reference(BLUE)};
    const ThemePreparationResult unmatched = ThemePreparation::prepareDeclarations({source, link}, {}, {}, options);
    CHECK(unmatched.succeeded());
    contract.m_layerPermissions[layer].m_allowReference = false;
    contract.m_items[BUTTON].m_permissions.m_allowLiteral = false;
    const ThemePreparationResult linked = ThemePreparation::prepareDeclarations({source, link}, {}, {}, options);
    CHECK(linked.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(linked, BUTTON, ThemeDiagnostics::referenceForbiddenDetails));
    const ThemePreparationResult fixed =
        ThemePreparation::prepareDeclarations({source, {BUTTON, BLUE_LITERAL}}, {}, {}, options);
    CHECK(fixed.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(fixed, BUTTON, ThemeDiagnostics::literalForbiddenDetails));
    CHECK(ThemePreparation::prepareDeclarations({source}, {}, {}, options).succeeded());
}

void segmentLimitBelongsToTheContract()
{
    const TokenId four = X76C_TOKEN_ID("navigation.sidebar.item.background");
    const ThemeDefinition::Entry shortName{four, TokenDefinition::literal(1)};
    const ThemeLayer::Entry longName{BACKGROUND, TokenDefinition::literal(2)};
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items[BACKGROUND] = {};
    const ThemePreparationResult unrestricted =
        ThemePreparation::prepareDeclarations({shortName}, {{longName}}, {}, options);
    CHECK(unrestricted.succeeded() && unrestricted.snapshot()->nativeValue<int>(BACKGROUND) == 2);
    options.m_contract->m_maxTokenSegments = 4;
    const ThemePreparationResult boundary = ThemePreparation::prepareDeclarations({shortName}, {}, {}, options);
    CHECK(boundary.succeeded() && boundary.snapshot()->contains(four));
    const ThemePreparationResult limited =
        ThemePreparation::prepareDeclarations({shortName}, {{longName}}, {}, options);
    CHECK(limited.compatibility() == ContractCompatibility::Incompatible);
    CHECK(!limited.snapshot() && limited.definition()->find(BACKGROUND));
    for (const Diagnostic &report : limited.diagnostics())
    {
        CHECK(report.id() != TokenDiagnostics::emptyIdentifier() && report.id() != TokenDiagnostics::emptySegment());
        CHECK(report.id() != TokenDiagnostics::invalidCharacter() &&
              report.id() != TokenDiagnostics::unrepresentableIdentifier());
    }
}

void misspellingsCannotSupplyRequiredTokens()
{
    const TokenId typo = X76C_TOKEN_ID("acccent");
    const ThemeDefinition::Entry entry{typo, TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR)};
    ThemePreparationOptions options = accentAndOptionalWidth();
    for (const ExtraTokenPolicy policy : {ExtraTokenPolicy::Allow, ExtraTokenPolicy::Warn, ExtraTokenPolicy::Reject})
    {
        options.m_contract->m_extraTokenPolicy = policy;
        const ThemePreparationResult result = ThemePreparation::prepareDeclarations({entry}, {}, {}, options);
        CHECK(!result.snapshot() && result.compatibility() == ContractCompatibility::Incompatible);
        CHECK(result.definition()->find(typo) && !result.definition()->find(ACCENT));
        CHECK(hasTokenDiagnostic(result, ACCENT, ThemeDiagnostics::missingContractTokenDetails));
        if (policy != ExtraTokenPolicy::Allow)
        {
            checkExtra(result,
                       typo,
                       policy == ExtraTokenPolicy::Warn ? DiagnosticSeverity::Warning : DiagnosticSeverity::Error);
        }
    }
}

void callerRequirementsAreLocalToOnePreparation()
{
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}});
    const ThemeDefinition &theme = base.value();
    const TypeRegistry registry;
    ThemePreparationOptions options = accentAndOptionalWidth();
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
    CHECK(hasTokenDiagnostic(missing, WIDTH, ThemeDiagnostics::missingRequiredTokenDetails));
    CHECK(!hasTokenDiagnostic(missing, WIDTH, ThemeDiagnostics::missingContractTokenDetails));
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
    checkDimension(snapshot, RADIUS, 8);
    CHECK(snapshot.designValue(ANIMATION_DURATION)->asDuration() == duration.value());
    CHECK(conflict.compatibility() == ContractCompatibility::Incompatible && !onlyColors.snapshot()->contains(RADIUS));
}

Diagnostic diagnosticWith(const DiagnosticId &id, const QVector<DiagnosticArgumentEntry> &fields)
{
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(fields);
    CHECK(arguments.valueOrNull());
    return Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Test."), *arguments.valueOrNull()).value();
}

void aNameViolationKeepsIndependentWarnings()
{
    using namespace ThemeDiagnostics;
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_maxTokenSegments = 4;
    contract.m_extraTokenPolicy = ExtraTokenPolicy::Warn;
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{BACKGROUND, TokenDefinition::literal(QJsonObject{}, tests::acrylicId())}}, {}, {}, options);
    CHECK(!result.snapshot() && result.compatibility() == ContractCompatibility::Incompatible);
    checkExtra(result, BACKGROUND, DiagnosticSeverity::Warning);
    bool located = false;
    bool unavailable = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<UnavailableTypeDetails> type = unavailableTypeDetails(report);
        unavailable |= type && type->m_tokenId == BACKGROUND && !type->m_required;
        if (report.id() == tokenSegmentLimitExceeded())
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const std::optional<TokenSegmentLimitDetails> details = tokenSegmentLimitExceededDetails(report);
            CHECK(details && details->m_tokenId == BACKGROUND && details->m_maxSegments == 4);
            located = true;
        }
    }
    CHECK(located && unavailable);
}

void rawColorCannotDelegateToAnotherBlue()
{
    const TokenId brand = X76C_TOKEN_ID("color.brand");
    ThemePreparationOptions options;
    TokenContract &contract = options.m_contract.emplace();
    contract.m_items = {{BLUE, {COLOR, true}}, {brand, {COLOR, true}}};
    contract.m_items[BLUE].m_permissions.m_allowReference = false;
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{BLUE, TokenDefinition::reference(brand)}, {brand, BLUE_LITERAL}}, {}, {}, options);
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    CHECK(result.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(result, BLUE, ThemeDiagnostics::referenceForbiddenDetails));
}

void targetDiagnosticsRequireBothEnds()
{
    using namespace ThemeDiagnostics;
    const DiagnosticId id = referenceTargetForbidden();
    CHECK(id ==
          DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceTargetForbidden")).value());
    const DiagnosticArgumentEntry source(QStringLiteral("tokenId"), BUTTON.toString());
    const DiagnosticArgumentEntry target(QStringLiteral("referenceTarget"), BLUE.toString());
    const std::optional<ReferenceTargetForbiddenDetails> edge =
        referenceTargetForbiddenDetails(diagnosticWith(id, {source, target}));
    CHECK(edge && edge->m_tokenId == BUTTON && edge->m_referenceTarget == BLUE);
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(missingReferenceTarget(), {source, target})));
    CHECK(!referenceTargetForbiddenDetails(
        diagnosticWith(DiagnosticId::create(QStringLiteral("other"), id.code()).value(), {source, target})));
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(id, {source})));
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(id, {target})));
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(id, {source, {target.name(), false}})));
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(id, {{source.name(), false}, target})));
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(id, {source, {target.name(), QStringLiteral("a..b")}})));
    CHECK(!referenceTargetForbiddenDetails(diagnosticWith(id, {{source.name(), QStringLiteral("a..b")}, target})));
}

void expressionDiagnosticsRequireExactIdsAndValidTokens()
{
    using namespace ThemeDiagnostics;
    const QString domain = QStringLiteral("x76c.style.theme");
    CHECK(literalForbidden() == DiagnosticId::create(domain, QStringLiteral("LiteralForbidden")).value());
    CHECK(referenceForbidden() == DiagnosticId::create(domain, QStringLiteral("ReferenceForbidden")).value());
    const DiagnosticArgumentEntry token(QStringLiteral("tokenId"), BUTTON.toString());
    for (const DiagnosticId &id : {literalForbidden(), referenceForbidden()})
    {
        const bool literal = id == literalForbidden();
        const auto read = literal ? literalForbiddenDetails : referenceForbiddenDetails;
        CHECK(read(diagnosticWith(id, {token})) == BUTTON);
        CHECK(!read(diagnosticWith(literal ? referenceForbidden() : literalForbidden(), {token})));
        CHECK(!read(diagnosticWith(DiagnosticId::create(QStringLiteral("other"), id.code()).value(), {token})));
        CHECK(!read(diagnosticWith(id, {})));
        CHECK(!read(diagnosticWith(id, {{token.name(), false}})));
        CHECK(!read(diagnosticWith(id, {{token.name(), QStringLiteral("a..b")}})));
    }
}

void policyDiagnosticsRequireCompleteAndConsistentArguments()
{
    using namespace ThemeDiagnostics;
    const DiagnosticId extra = extraToken();
    const DiagnosticId limit = tokenSegmentLimitExceeded();
    const QString domain = QStringLiteral("x76c.style.theme");
    CHECK(extra == DiagnosticId::create(domain, QStringLiteral("ExtraToken")).value());
    CHECK(limit == DiagnosticId::create(domain, QStringLiteral("TokenSegmentLimitExceeded")).value());
    const DiagnosticArgumentEntry token(QStringLiteral("tokenId"), BACKGROUND.toString());
    const DiagnosticArgumentEntry maximum(QStringLiteral("maxSegments"), quint64{4});
    CHECK(extraTokenDetails(diagnosticWith(extra, {token})) == BACKGROUND);
    CHECK(tokenSegmentLimitExceededDetails(diagnosticWith(limit, {token, maximum})).value().m_maxSegments == 4);
    CHECK(!extraTokenDetails(diagnosticWith(limit, {token, maximum})));
    CHECK(!tokenSegmentLimitExceededDetails(diagnosticWith(extra, {token, maximum})));
    CHECK(!extraTokenDetails(
        diagnosticWith(DiagnosticId::create(QStringLiteral("other"), extra.code()).value(), {token})));
    CHECK(!tokenSegmentLimitExceededDetails(
        diagnosticWith(DiagnosticId::create(QStringLiteral("other"), limit.code()).value(), {token, maximum})));
    CHECK(!extraTokenDetails(diagnosticWith(extra, {})));
    CHECK(!tokenSegmentLimitExceededDetails(diagnosticWith(limit, {maximum})));
    for (const DiagnosticArgumentEntry &bad :
         QVector<DiagnosticArgumentEntry>{{token.name(), false}, {token.name(), QStringLiteral("a..b")}})
    {
        CHECK(!extraTokenDetails(diagnosticWith(extra, {bad})));
        CHECK(!tokenSegmentLimitExceededDetails(diagnosticWith(limit, {bad, maximum})));
    }
    CHECK(!tokenSegmentLimitExceededDetails(diagnosticWith(limit, {token})));
    CHECK(!tokenSegmentLimitExceededDetails(diagnosticWith(limit, {token, {maximum.name(), qint64{4}}})));
    CHECK(!tokenSegmentLimitExceededDetails(diagnosticWith(limit, {token, {maximum.name(), quint64{5}}})));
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

void unknownMaterialIsExtraOnlyAfterRemovingItsDeclaration()
{
    ThemePreparationOptions options = materialContract();
    options.m_contract->m_extraTokenPolicy = ExtraTokenPolicy::Reject;
    std::vector<ThemeDefinition::Entry> base = colors();
    base.emplace_back(MATERIAL, TokenDefinition::literal(QJsonObject{}, tests::acrylicId()));
    const ThemePreparationResult declared = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(declared.succeeded() && !declared.snapshot()->contains(MATERIAL));
    for (const Diagnostic &report : declared.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::extraToken());
    }
    options.m_contract->m_items.erase(MATERIAL);
    const ThemePreparationResult rejected = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(!rejected.snapshot() && rejected.compatibility() == ContractCompatibility::Incompatible);
    checkExtra(rejected, MATERIAL, DiagnosticSeverity::Error);
    options.m_contract->m_extraTokenPolicy = ExtraTokenPolicy::Warn;
    const ThemePreparationResult warned = ThemePreparation::prepareDeclarations(base, {}, {}, options);
    CHECK(warned.succeeded() && !warned.snapshot()->contains(MATERIAL));
    checkExtra(warned, MATERIAL, DiagnosticSeverity::Warning);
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
    CHECK(hasTokenDiagnostic(both, RADIUS, ThemeDiagnostics::missingContractTokenDetails));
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
    ThemePreparationOptions options = accentAndOptionalWidth();
    options.m_requiredTokens.insert(ACCENT);
    const ThemeDefinition::Entry unresolved{ACCENT, TokenDefinition::reference(X76C_TOKEN_ID("missing.color"))};
    const ThemePreparationResult blocked = ThemePreparation::prepareDeclarations({unresolved}, {}, {}, options);
    CHECK(!blocked.snapshot() && blocked.compatibility() == ContractCompatibility::Undetermined);
    options.m_contract->m_items.at(WIDTH).m_required = true;
    const ThemePreparationResult both = ThemePreparation::prepareDeclarations({unresolved}, {}, {}, options);
    CHECK(!both.succeeded() && both.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(both, WIDTH, ThemeDiagnostics::missingContractTokenDetails));
    const ThemePreparationResult repaired = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR)}}, {}, {}, options);
    CHECK(!repaired.snapshot() && repaired.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(repaired, WIDTH, ThemeDiagnostics::missingContractTokenDetails));
    CHECK(!hasTokenDiagnostic(repaired, WIDTH, ThemeDiagnostics::missingRequiredTokenDetails));
}

void contractRequirementsCannotBeWeakened()
{
    using namespace ThemeDiagnostics;
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{ACCENT, {{}, true}}, {WIDTH, {{}, true}}};
    const ThemePreparationResult empty = ThemePreparation::prepareDeclarations({}, {}, {}, options);
    CHECK(empty.definition() && !empty.definition()->find(ACCENT) && !empty.snapshot());
    CHECK(empty.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(empty, ACCENT, missingContractTokenDetails));
    CHECK(hasTokenDiagnostic(empty, WIDTH, missingContractTokenDetails));
    CHECK(!hasTokenDiagnostic(empty, WIDTH, missingRequiredTokenDetails));
    options.m_requiredTokens.insert(ACCENT);
    const ThemePreparationResult partial = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}}, {}, {}, options);
    CHECK(!partial.succeeded() && partial.definition()->find(ACCENT));
    CHECK(partial.compatibility() == ContractCompatibility::Incompatible);
    CHECK(hasTokenDiagnostic(partial, WIDTH, missingContractTokenDetails));
    CHECK(!hasTokenDiagnostic(partial, ACCENT, missingContractTokenDetails));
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
    allowedExtrasRemainReadableWithoutWarnings();
    warningsKeepRequiredAndUnrequestedExtras();
    rejectionDependsOnDeclarationsNotRequirements();
    targetDiagnosticsRequireBothEnds();
    expressionDiagnosticsRequireExactIdsAndValidTokens();
    rawColorCannotDelegateToAnotherBlue();
    neitherPermissionCanOverrideADenial();
    customLayerChecksOnlyEffectiveExpressions();
    onlyEffectiveDirectTargetsNeedPermission();
    designLayersCheckEachLinkIndependently();
    targetPermissionsIntersectEvenBeforeResolution();
    equalColorsDoNotExcuseForbiddenLiterals();
    segmentLimitBelongsToTheContract();
    misspellingsCannotSupplyRequiredTokens();
    compatibilityNeedsAContractAndCompleteComposition();
    contractRequirementsCannotBeWeakened();
    callerRequirementsAreLocalToOnePreparation();
    explicitTypeConflictIsNotAnInvalidDimension();
    aNameViolationKeepsIndependentWarnings();
    policyDiagnosticsRequireCompleteAndConsistentArguments();
    damagedContractReportsAreRejected();
    unknownMaterialIsExtraOnlyAfterRemovingItsDeclaration();
    unknownMaterialNeedsAnImplementationOnlyWhenRequired();
    optionalMaterialUsesCompleteParsing();
    incompleteChecksDoNotMaskKnownViolations();
}
