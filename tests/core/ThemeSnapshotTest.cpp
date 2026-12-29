#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include <algorithm>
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
    return 0;
}
