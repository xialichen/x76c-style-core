#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include <algorithm>
#include <functional>
#include <optional>
#include <typeindex>
#include <variant>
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
const TokenId PRIMARY_TEXT = X76C_TOKEN_ID("text.primary");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TokenId ANIMATION = X76C_TOKEN_ID("animation.duration");
const TokenId MATERIAL = X76C_TOKEN_ID("window.material");

TypeId builtIn(const QString &name)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
    return type.value();
}

const TypeId COLOR = builtIn(QStringLiteral("Color"));
const TypeId DIMENSION = builtIn(QStringLiteral("Dimension"));
const TokenDefinition BLUE = TokenDefinition::literal(QStringLiteral("#0000ff"), COLOR);

std::vector<ThemeDefinition::Entry> baselineDeclarations()
{
    const Result<Dimension> radius = Dimension::fromPixels(8);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    const tests::AcrylicInput input{radius.value(), tint.value(), 9};
    return {{ACCENT, BLUE},
            {PRIMARY_TEXT, TokenDefinition::literal(QStringLiteral("#ffffff"), COLOR)},
            {BACKGROUND, TokenDefinition::reference(ACCENT)},
            {RADIUS, TokenDefinition::literal(8, DIMENSION)},
            {ANIMATION, TokenDefinition::literal(100, builtIn(QStringLiteral("Duration")))},
            {MATERIAL, TokenDefinition::literal(input, tests::acrylicId())}};
}

void checkIds(const std::vector<TokenId> &actual, const std::vector<TokenId> &expected)
{
    CHECK(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
}

void unavailableValuesAreMissing(const ThemeSnapshot &snapshot)
{
    const Result<DesignType> color = TypeRegistry{}.find(COLOR);
    for (const TokenId &id : {X76C_TOKEN_ID("undefined"), MATERIAL})
    {
        CHECK(std::holds_alternative<ThemeSnapshot::Missing>(snapshot.lookupNative<int>(id)));
        CHECK(std::holds_alternative<ThemeSnapshot::Missing>(snapshot.lookupDesign(id, color.value())));
    }
}

void listsEveryAvailableToken(const ThemeSnapshot &snapshot)
{
    checkIds(snapshot.tokenIds(), {ACCENT, PRIMARY_TEXT, BACKGROUND, RADIUS, ANIMATION});
}

void reorderingDeclarationsPreservesSnapshot(const ThemeSnapshot &original,
                                             std::vector<ThemeDefinition::Entry> declarations)
{
    std::reverse(declarations.begin(), declarations.end());
    const Result<ThemeDefinition> theme = ThemeDefinition::create(declarations);
    const ThemeSnapshot reordered = ThemePreparation::prepare(theme.value()).snapshot().value();
    listsEveryAvailableToken(reordered);
    const ThemeChangeSet changes = ThemeChangeSet::compare(original, reordered);
    CHECK(changes.isEmpty() && changes.entries().empty());
}

void emptySnapshotIsDistinctFromFailure()
{
    const ThemePreparationResult empty = ThemePreparation::prepareDeclarations({});
    CHECK(empty.succeeded() && empty.snapshot());
    CHECK(empty.snapshot().value().tokenIds().empty());

    ThemePreparationOptions options;
    options.m_requiredTokens = {ACCENT};
    const ThemePreparationResult rejected = ThemePreparation::prepareDeclarations({}, {}, {}, options);
    CHECK(!rejected.succeeded() && !rejected.snapshot());
}

void requiringOnlyAccentKeepsOtherValues(const ThemeDefinition &theme)
{
    ThemePreparationOptions options;
    options.m_requiredTokens = {ACCENT};
    const ThemePreparationResult result = ThemePreparation::prepare(theme, {}, {}, options);
    CHECK(result.succeeded() && result.snapshot());
    listsEveryAvailableToken(result.snapshot().value());
}

void contractKeepsExtrasWithoutOptionalPlaceholders(const ThemeDefinition &theme)
{
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{ACCENT, {COLOR, true}},
                                            {PRIMARY_TEXT, {COLOR, true}},
                                            {BACKGROUND, {COLOR, true}},
                                            {X76C_TOKEN_ID("border.width"), {DIMENSION, false}}};
    const ThemePreparationResult result = ThemePreparation::prepare(theme, {}, {}, options);
    CHECK(result.succeeded() && result.snapshot());
    listsEveryAvailableToken(result.snapshot().value());
}

void equalReferenceValuesKeepAllIds()
{
    const TokenId action = X76C_TOKEN_ID("action.primary");
    const TokenId blue = X76C_TOKEN_ID("color.blue.500");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{BACKGROUND, TokenDefinition::reference(action)}, {action, TokenDefinition::reference(blue)}, {blue, BLUE}});
    CHECK(result.succeeded() && result.snapshot());
    checkIds(result.snapshot().value().tokenIds(), {BACKGROUND, action, blue});
}

void caseDistinguishesIds()
{
    const TokenId other = X76C_TOKEN_ID("Accent");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations({{ACCENT, BLUE}, {other, BLUE}});
    CHECK(result.succeeded() && result.snapshot());
    checkIds(result.snapshot().value().tokenIds(), {ACCENT, other});
}

void prefixIsNotAnEntry()
{
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(8, DIMENSION)}});
    CHECK(result.succeeded() && result.snapshot());
    checkIds(result.snapshot().value().tokenIds(), {RADIUS});
}

void queriesAgreeWithEnumeration(const ThemeSnapshot &snapshot)
{
    const std::vector<TokenId> ids = snapshot.tokenIds();
    for (const TokenId &id : ids)
    {
        CHECK(snapshot.contains(id) && snapshot.designValue(id));
    }
    for (const TokenId &id : {X76C_TOKEN_ID("missing.color"), MATERIAL})
    {
        CHECK(!snapshot.contains(id) && !snapshot.designValue(id) && !snapshot.storageType(id));
    }
    checkIds(snapshot.tokenIds(), ids);
}

void colorTypeIsIndependentOfDeclarationSource(const ThemeSnapshot &explicitColor)
{
    CHECK(explicitColor.actualType(ACCENT) == ThemeSnapshot::ActualType{COLOR});
    ThemePreparationOptions options;
    const TokenId missing = X76C_TOKEN_ID("missing.color");
    options.m_contract.emplace().m_items = {{ACCENT, {COLOR, true}}, {missing, {COLOR, false}}};
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}}, {}, {}, options);
    CHECK(result.succeeded() && result.snapshot());
    CHECK(result.snapshot().value().actualType(ACCENT) == ThemeSnapshot::ActualType{COLOR});
    CHECK(!result.snapshot().value().actualType(missing));
}

void equalNumbersKeepDistinctDesignTypes()
{
    const TypeId duration = builtIn(QStringLiteral("Duration"));
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{RADIUS, TokenDefinition::literal(150, DIMENSION)}, {ANIMATION, TokenDefinition::literal(150, duration)}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.actualType(RADIUS) == ThemeSnapshot::ActualType{DIMENSION});
    CHECK(snapshot.actualType(ANIMATION) == ThemeSnapshot::ActualType{duration});
}

void radiusNameDoesNotImplyDimension()
{
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(150)}});
    CHECK(result.succeeded() && result.snapshot());
    CHECK(result.snapshot().value().actualType(RADIUS) == ThemeSnapshot::ActualType{typeid(int)});
    const ThemePreparationResult text =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(QStringLiteral("150"))}});
    CHECK(text.succeeded() && text.snapshot());
    CHECK(text.snapshot().value().actualType(RADIUS) == ThemeSnapshot::ActualType{typeid(QString)});
}

void strictNativeLookup()
{
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(6)},
                                               {ANIMATION, TokenDefinition::literal(6.0)},
                                               {PRIMARY_TEXT, TokenDefinition::literal(QStringLiteral("6"))}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    const ThemeSnapshot::LookupResult<int> number = snapshot.lookupNative<int>(RADIUS);
    CHECK(std::get<int>(number) == 6);
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<double>(RADIUS)));
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<int>(ANIMATION)));
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<int>(PRIMARY_TEXT)));
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<double>(PRIMARY_TEXT)));
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<QString>(RADIUS)));
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<QString>(ANIMATION)));
    const Result<DesignType> dimension = TypeRegistry{}.find(DIMENSION);
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupDesign(RADIUS, dimension.value())));
}

void lookupMarkersAsNativeValues()
{
    using Missing = ThemeSnapshot::Missing;
    using TypeMismatch = ThemeSnapshot::TypeMismatch;
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{RADIUS, TokenDefinition::literal(Missing{})}, {ANIMATION, TokenDefinition::literal(TypeMismatch{})}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.lookupNative<Missing>(MATERIAL).index() == 0);
    CHECK(snapshot.lookupNative<Missing>(ANIMATION).index() == 1);
    CHECK(snapshot.lookupNative<Missing>(RADIUS).index() == 2);
    CHECK(snapshot.lookupNative<TypeMismatch>(MATERIAL).index() == 0);
    CHECK(snapshot.lookupNative<TypeMismatch>(RADIUS).index() == 1);
    CHECK(snapshot.lookupNative<TypeMismatch>(ANIMATION).index() == 2);
}

void independentDesignLookups()
{
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(6, DIMENSION)}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<int>(RADIUS)));
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<double>(RADIUS)));
    const Result<DesignType> dimension = TypeRegistry{}.find(DIMENSION);
    const auto readRadius = [&snapshot, &dimension]()
    {
        const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(RADIUS, dimension.value());
        CHECK(std::get<DesignValue>(lookup).asDimension().value().pixels() == 6);
    };
    const Result<DesignType> duration = TypeRegistry{}.find(builtIn(QStringLiteral("Duration")));
    const auto readDuration = [&snapshot, &duration]()
    {
        const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(RADIUS, duration.value());
        CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(lookup));
    };
    static bool logged = false;
    const QtMessageHandler previous =
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &) { logged = true; });
    readRadius();
    readDuration();
    readDuration();
    readRadius();
    CHECK(std::holds_alternative<ThemeSnapshot::Missing>(snapshot.lookupDesign(MATERIAL, dimension.value())));
    qInstallMessageHandler(previous);
    CHECK(!logged);
    CHECK(snapshot.actualType(RADIUS) == ThemeSnapshot::ActualType{DIMENSION});
}

void zeroValuesAreAvailableAcrossRegistries()
{
    const TypeRegistry source;
    const TypeRegistry consumer;
    const ColorInput<ColorInteger> transparentRed{255, 0, 0, 0};
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(transparentRed, COLOR)},
                                               {RADIUS, TokenDefinition::literal(0, DIMENSION)},
                                               {PRIMARY_TEXT, TokenDefinition::literal(QStringLiteral(""))}},
                                              {},
                                              source);
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    const Result<DesignType> color = consumer.find(COLOR);
    const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(ACCENT, color.value());
    const Color actual = std::get<DesignValue>(lookup).asColor().value();
    CHECK(actual.red() == 65535 && actual.green() == 0 && actual.blue() == 0 && actual.alpha() == 0);
    const Result<DesignType> dimension = consumer.find(DIMENSION);
    const ThemeSnapshot::LookupResult<DesignValue> radius = snapshot.lookupDesign(RADIUS, dimension.value());
    CHECK(std::get<DesignValue>(radius).asDimension().value().pixels() == 0);
    const ThemeSnapshot::LookupResult<QString> text = snapshot.lookupNative<QString>(PRIMARY_TEXT);
    CHECK(std::get<QString>(text).isEmpty());
}

void checkRadiusReference(const TokenDefinition &target, const ThemeSnapshot::ActualType &expected)
{
    const TokenId spacing = X76C_TOKEN_ID("spacing.small");
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::reference(spacing)}, {spacing, target}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.actualType(spacing) == expected);
    CHECK(snapshot.actualType(RADIUS) == expected);
}

tests::AcrylicInput rawMaterial(const ThemePreparationResult &result)
{
    const TokenDefinition literal = result.definition().value().find(MATERIAL).value();
    CHECK(literal.declaredType() == tests::acrylicId());
    const tests::AcrylicInput input = literal.literalValue<tests::AcrylicInput>().value();
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    CHECK(input.m_tint == tint.value());
    CHECK(input.m_noise == 9);
    return input;
}

void checkMaterialDiagnostic(const ThemePreparationResult &result, bool required)
{
    bool found = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<ThemeDiagnostics::UnavailableTypeDetails> details =
            ThemeDiagnostics::unavailableTypeDetails(report);
        if (details && details->m_tokenId == MATERIAL)
        {
            CHECK(report.id() == ThemeDiagnostics::unavailableType());
            CHECK(report.severity() == (required ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning));
            CHECK(details->m_required == required);
            CHECK(details->m_type == tests::acrylicId() && details->m_cause == TypeDiagnostics::unknownType());
            found = true;
        }
    }
    CHECK(found);
}

void checkUnavailableOptionalMaterial(const ThemePreparationResult &result, double expectedPixels = 8)
{
    CHECK(result.succeeded() && result.snapshot());
    CHECK(!result.snapshot().value().actualType(MATERIAL));
    CHECK(rawMaterial(result).m_radius.value().pixels() == expectedPixels);
    checkMaterialDiagnostic(result, false);
}

void changingUnavailableRadiusKeepsSnapshot(const ThemeDefinition &theme,
                                            const ThemeLayer &chain,
                                            const ThemePreparationResult &original)
{
    tests::AcrylicInput input = rawMaterial(original);
    const Result<Dimension> blur = Dimension::fromPixels(12);
    input.m_radius = blur.value();
    const Result<ThemeLayer> edit =
        ThemeLayer::create({{MATERIAL, TokenDefinition::literal(input, tests::acrylicId())}});
    const ThemePreparationResult edited = ThemePreparation::prepare(theme, {chain, edit.value()});
    checkUnavailableOptionalMaterial(edited, 12);
    CHECK(rawMaterial(original).m_radius.value().pixels() == 8);
    listsEveryAvailableToken(edited.snapshot().value());
    CHECK(ThemeChangeSet::compare(original.snapshot().value(), edited.snapshot().value()).isEmpty());
}

void requirementsPreserveAvailableValues(const ThemeDefinition &theme, const ThemeSnapshot &baseline)
{
    const ThemePreparationResult colorsAndRadius =
        ThemePreparation::prepare(theme, {}, {}, {{ACCENT, PRIMARY_TEXT, BACKGROUND, RADIUS}});
    const ThemePreparationResult colors =
        ThemePreparation::prepare(theme, {}, {}, {{ACCENT, PRIMARY_TEXT, BACKGROUND}});
    TokenContract contract;
    contract.m_items = {{ACCENT, {COLOR, true}}, {PRIMARY_TEXT, {COLOR, true}}, {BACKGROUND, {COLOR, true}}};
    const ThemePreparationResult contracted = ThemePreparation::prepare(theme, {}, {}, {{}, contract});
    CHECK(colorsAndRadius.compatibility() == ContractCompatibility::NotProvided);
    CHECK(colors.compatibility() == ContractCompatibility::NotProvided);
    CHECK(contracted.compatibility() == ContractCompatibility::Compatible);
    for (const ThemePreparationResult *result : {&colorsAndRadius, &colors, &contracted})
    {
        checkUnavailableOptionalMaterial(*result);
        const ThemeSnapshot snapshot = result->snapshot().value();
        listsEveryAvailableToken(snapshot);
        CHECK(snapshot.designValue(RADIUS).value().asDimension().value().pixels() == 8);
        CHECK(snapshot.designValue(ANIMATION).value().asDuration().value().milliseconds() == 100);
        CHECK(ThemeChangeSet::compare(baseline, snapshot).isEmpty());
    }
    CHECK(ThemeChangeSet::compare(colorsAndRadius.snapshot().value(), colors.snapshot().value()).isEmpty());
}

void requiringUnavailableMaterialRejectsWholeSnapshot(const ThemeDefinition &theme)
{
    TokenContract contract;
    contract.m_items = {{MATERIAL, {tests::acrylicId(), true}}};
    const ThemePreparationResult caller = ThemePreparation::prepare(theme, {}, {}, {{MATERIAL}});
    const ThemePreparationResult contracted = ThemePreparation::prepare(theme, {}, {}, {{}, contract});
    for (const ThemePreparationResult *result : {&caller, &contracted})
    {
        CHECK(!result->succeeded() && !result->snapshot());
        checkMaterialDiagnostic(*result, true);
        CHECK(rawMaterial(*result).m_radius.value().pixels() == 8);
    }
}

std::vector<TokenId> listAsColorConsumer(const ThemeSnapshot &snapshot)
{
    for (const TokenId &id : {ACCENT, PRIMARY_TEXT, BACKGROUND})
    {
        CHECK(snapshot.designValue(id).value().asColor());
    }
    return snapshot.tokenIds();
}

void materialTypes(const ThemeDefinition &theme)
{
    const TokenId surface = X76C_TOKEN_ID("surface.material");
    const TokenId panel = X76C_TOKEN_ID("panel.material");
    const Result<ThemeLayer> layer = ThemeLayer::create(
        {{panel, TokenDefinition::reference(surface)}, {surface, TokenDefinition::reference(MATERIAL)}});
    const ThemePreparationResult unavailable = ThemePreparation::prepare(theme, {layer.value()});
    checkUnavailableOptionalMaterial(unavailable);
    for (const TokenId &id : {surface, panel})
    {
        CHECK(!unavailable.snapshot().value().actualType(id));
    }
    listsEveryAvailableToken(unavailable.snapshot().value());
    changingUnavailableRadiusKeepsSnapshot(theme, layer.value(), unavailable);

    TypeRegistryBuilder builder;
    const Result<DesignType> acrylic = tests::acrylicType();
    CHECK(builder.registerType(acrylic.value()).hasValue());
    const ThemePreparationResult result = ThemePreparation::prepare(theme, {layer.value()}, builder.build());
    CHECK(result.succeeded() && result.snapshot());
    CHECK(result.snapshot().value().actualType(MATERIAL) == ThemeSnapshot::ActualType{tests::acrylicId()});

    CHECK(rawMaterial(result).m_radius.value().pixels() == 8);
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::unavailableType());
    }
    const ThemeSnapshot restored = result.snapshot().value();
    checkIds(listAsColorConsumer(restored),
             {ACCENT, PRIMARY_TEXT, BACKGROUND, RADIUS, ANIMATION, MATERIAL, surface, panel});
    const ThemeSnapshot original = unavailable.snapshot().value();
    const ThemeChangeSet added = ThemeChangeSet::compare(original, restored);
    const ThemeChangeSet removed = ThemeChangeSet::compare(restored, original);
    CHECK(added.entries().size() == 3 && removed.entries().size() == 3);
    for (const TokenId &id : {MATERIAL, surface, panel})
    {
        CHECK(added.kind(id) == ThemeChangeSet::Kind::Added);
        CHECK(removed.kind(id) == ThemeChangeSet::Kind::Removed);
    }
    listsEveryAvailableToken(original);
    checkUnavailableOptionalMaterial(unavailable);
    const EffectiveThemeDefinition definition = unavailable.definition().value();
    CHECK(definition.find(panel).value().referenceTarget() == surface);
    CHECK(definition.find(surface).value().referenceTarget() == MATERIAL);

    TypeRegistryBuilder consumer;
    CHECK(consumer.registerType(acrylic.value()).hasValue());
    const Result<DesignType> expected = consumer.build().find(tests::acrylicId());
    const ThemeSnapshot::LookupResult<DesignValue> lookup =
        result.snapshot().value().lookupDesign(MATERIAL, expected.value());
    const std::optional<tests::AcrylicMaterial> material =
        std::get<DesignValue>(lookup).asCustom<tests::AcrylicMaterial>(expected.value());
    CHECK(material.has_value());
    const Result<Dimension> radius = Dimension::fromPixels(8);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    CHECK(material->m_radius == radius.value());
    CHECK(material->m_tint == tint.value());
    CHECK(material->m_noise == 9);
}

void namespacesDistinguishElevations()
{
    TypeRegistryBuilder builder;
    const auto registerElevation = [&builder](const QString &nameSpace)
    {
        const Result<TypeId> id = TypeId::create(nameSpace, QStringLiteral("Elevation"));
        const Result<DesignType> type = DesignType::custom<int, int>(
            id.value(), [](int level) { return Result<int>::success(level); }, std::equal_to<int>{});
        CHECK(builder.registerType(type.value()).hasValue());
        return id.value();
    };
    const TypeId modern = registerElevation(QStringLiteral("modern"));
    const TypeId fluent = registerElevation(QStringLiteral("fluent"));
    const TokenId card = X76C_TOKEN_ID("card.elevation");
    const TokenId panel = X76C_TOKEN_ID("panel.elevation");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{card, TokenDefinition::literal(1, modern)}, {panel, TokenDefinition::literal(1, fluent)}},
        {},
        builder.build());
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.actualType(card) == ThemeSnapshot::ActualType{modern});
    CHECK(snapshot.actualType(panel) == ThemeSnapshot::ActualType{fluent});
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<int>(card)));
    const Result<DesignType> elevation = builder.build().find(modern);
    const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(card, elevation.value());
    CHECK(std::get<DesignValue>(lookup).asCustom<int>(elevation.value()) == 1);
}

void oldElevationRequiresOriginalIdentity()
{
    const TokenId panel = X76C_TOKEN_ID("panel.elevation");
    const Result<TypeId> elevation = TypeId::create(QStringLiteral("modern"), QStringLiteral("Elevation"));
    const auto levelRegistry = [&elevation]()
    {
        TypeRegistryBuilder builder;
        const Result<DesignType> type = DesignType::custom<int, int>(
            elevation.value(), [](int level) { return Result<int>::success(level); }, std::equal_to<int>{});
        CHECK(builder.registerType(type.value()).hasValue());
        return builder.build();
    };
    TypeRegistry current = levelRegistry();
    const Result<DesignType> original = current.find(elevation.value());
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{panel, TokenDefinition::literal(3, elevation.value())}}, {}, current);
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.actualType(panel) == ThemeSnapshot::ActualType{elevation.value()});

    struct Shadow
    {
        int m_offset;
        int m_blur;
    };

    const Result<DesignType> shadow = DesignType::custom<Shadow, Shadow>(
        elevation.value(),
        [](const Shadow &input) { return Result<Shadow>::success(input); },
        [](const Shadow &left, const Shadow &right)
        { return left.m_offset == right.m_offset && left.m_blur == right.m_blur; });
    TypeRegistryBuilder shadows;
    CHECK(shadows.registerType(shadow.value()).hasValue());
    current = shadows.build();
    const Result<DesignType> expected = current.find(elevation.value());
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupDesign(panel, expected.value())));
    const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(panel, original.value());
    CHECK(std::get<DesignValue>(lookup).asCustom<int>(original.value()) == 3);

    // 同名、同表示且都接受 3，仍不足以确认两次独立定义的身份一致。
    current = levelRegistry();
    const Result<DesignType> independent = current.find(elevation.value());
    CHECK(independent.value().parseCustom(3).hasValue());
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupDesign(panel, independent.value())));
}

void nativeLookupCopiesOnlyOnMatch()
{
    struct CopyFailure
    {
    };

    static int copies = -1;

    struct CopyOnly
    {
        CopyOnly() = default;
        CopyOnly(CopyOnly &&) = delete;

        CopyOnly(const CopyOnly &)
        {
            if (copies >= 0 && ++copies > 1)
            {
                throw CopyFailure{};
            }
        }
    };

    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(CopyOnly{})}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    copies = 0;
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<int>(RADIUS)));
    CHECK(std::holds_alternative<CopyOnly>(snapshot.lookupNative<CopyOnly>(RADIUS)));
    CHECK(copies == 1);
    try
    {
        (void)snapshot.lookupNative<CopyOnly>(RADIUS);
        CHECK(false);
    }
    catch (const CopyFailure &)
    {
        CHECK(snapshot.actualType(RADIUS) == ThemeSnapshot::ActualType{typeid(CopyOnly)});
    }
}

void typeQueryDoesNotCopyNativePayload()
{
    struct CopyFailure
    {
    };

    static bool rejectCopies = false;

    struct Payload
    {
        Payload() = default;

        Payload(const Payload &)
        {
            if (rejectCopies)
            {
                throw CopyFailure{};
            }
        }
    };

    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{RADIUS, TokenDefinition::literal(Payload{})}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    rejectCopies = true;
    try
    {
        (void)snapshot.nativeValue<Payload>(RADIUS);
        CHECK(false);
    }
    catch (const CopyFailure &)
    {
        CHECK(snapshot.actualType(RADIUS) == ThemeSnapshot::ActualType{typeid(Payload)});
    }
    rejectCopies = false;
}
} // namespace

int main()
{
    const std::vector<ThemeDefinition::Entry> declarations = baselineDeclarations();
    const Result<ThemeDefinition> definition = ThemeDefinition::create(declarations);
    const ThemeDefinition &theme = definition.value();
    const ThemePreparationResult result = ThemePreparation::prepare(theme);
    CHECK(result.succeeded() && result.snapshot());
    listsEveryAvailableToken(result.snapshot().value());
    reorderingDeclarationsPreservesSnapshot(result.snapshot().value(), declarations);
    unavailableValuesAreMissing(result.snapshot().value());
    emptySnapshotIsDistinctFromFailure();
    CHECK(result.compatibility() == ContractCompatibility::NotProvided);
    checkUnavailableOptionalMaterial(result);
    requirementsPreserveAvailableValues(theme, result.snapshot().value());
    requiringUnavailableMaterialRejectsWholeSnapshot(theme);
    requiringOnlyAccentKeepsOtherValues(theme);
    contractKeepsExtrasWithoutOptionalPlaceholders(theme);
    equalReferenceValuesKeepAllIds();
    caseDistinguishesIds();
    prefixIsNotAnEntry();
    queriesAgreeWithEnumeration(result.snapshot().value());
    colorTypeIsIndependentOfDeclarationSource(result.snapshot().value());
    equalNumbersKeepDistinctDesignTypes();
    radiusNameDoesNotImplyDimension();
    strictNativeLookup();
    lookupMarkersAsNativeValues();
    independentDesignLookups();
    zeroValuesAreAvailableAcrossRegistries();
    checkRadiusReference(TokenDefinition::literal(6, DIMENSION), DIMENSION);
    checkRadiusReference(TokenDefinition::literal(6.0, DIMENSION), DIMENSION);
    checkRadiusReference(TokenDefinition::literal(6), std::type_index(typeid(int)));
    materialTypes(theme);
    namespacesDistinguishElevations();
    oldElevationRequiresOriginalIdentity();
    typeQueryDoesNotCopyNativePayload();
    nativeLookupCopiesOnlyOnMatch();
    return 0;
}
