#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include <algorithm>
#include <functional>
#include <typeindex>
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

ThemeDefinition baseline()
{
    const Result<Dimension> radius = Dimension::fromPixels(8);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    const tests::AcrylicInput input{radius.value(), tint.value(), 9};
    const Result<ThemeDefinition> theme =
        ThemeDefinition::create({{ACCENT, BLUE},
                                 {PRIMARY_TEXT, TokenDefinition::literal(QStringLiteral("#ffffff"), COLOR)},
                                 {BACKGROUND, TokenDefinition::reference(ACCENT)},
                                 {RADIUS, TokenDefinition::literal(8, DIMENSION)},
                                 {ANIMATION, TokenDefinition::literal(100, builtIn(QStringLiteral("Duration")))},
                                 {MATERIAL, TokenDefinition::literal(input, tests::acrylicId())}});
    return theme.value();
}

void checkIds(const std::vector<TokenId> &actual, const std::vector<TokenId> &expected)
{
    CHECK(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
}

void listsEveryAvailableToken(const ThemeSnapshot &snapshot)
{
    checkIds(snapshot.tokenIds(), {ACCENT, PRIMARY_TEXT, BACKGROUND, RADIUS, ANIMATION});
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

void materialTypes(const ThemeDefinition &theme)
{
    const TokenId surface = X76C_TOKEN_ID("surface.material");
    const TokenId panel = X76C_TOKEN_ID("panel.material");
    const Result<ThemeLayer> layer = ThemeLayer::create(
        {{panel, TokenDefinition::reference(surface)}, {surface, TokenDefinition::reference(MATERIAL)}});
    TypeRegistryBuilder builder;
    const Result<DesignType> acrylic = tests::acrylicType();
    CHECK(builder.registerType(acrylic.value()).hasValue());
    const ThemePreparationResult result = ThemePreparation::prepare(theme, {layer.value()}, builder.build());
    CHECK(result.succeeded() && result.snapshot());
    CHECK(result.snapshot().value().actualType(MATERIAL) == ThemeSnapshot::ActualType{tests::acrylicId()});
    const ThemePreparationResult unavailable = ThemePreparation::prepare(theme, {layer.value()});
    CHECK(unavailable.succeeded() && unavailable.snapshot());
    for (const TokenId &id : {MATERIAL, surface, panel})
    {
        CHECK(!unavailable.snapshot().value().actualType(id));
    }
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
    const ThemeDefinition theme = baseline();
    const ThemePreparationResult result = ThemePreparation::prepare(theme);
    CHECK(result.succeeded() && result.snapshot());
    listsEveryAvailableToken(result.snapshot().value());
    emptySnapshotIsDistinctFromFailure();
    requiringOnlyAccentKeepsOtherValues(theme);
    contractKeepsExtrasWithoutOptionalPlaceholders(theme);
    equalReferenceValuesKeepAllIds();
    caseDistinguishesIds();
    prefixIsNotAnEntry();
    queriesAgreeWithEnumeration(result.snapshot().value());
    colorTypeIsIndependentOfDeclarationSource(result.snapshot().value());
    equalNumbersKeepDistinctDesignTypes();
    radiusNameDoesNotImplyDimension();
    checkRadiusReference(TokenDefinition::literal(6, DIMENSION), DIMENSION);
    checkRadiusReference(TokenDefinition::literal(6.0, DIMENSION), DIMENSION);
    checkRadiusReference(TokenDefinition::literal(6), std::type_index(typeid(int)));
    materialTypes(theme);
    namespacesDistinguishElevations();
    typeQueryDoesNotCopyNativePayload();
    return 0;
}
