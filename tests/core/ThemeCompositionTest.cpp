#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Color.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QJsonObject>
#include <QString>
#include <QtGlobal>

#include <optional>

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

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TypeId COLOR = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const TypeId DIMENSION = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
const TypeId DURATION = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration")));
const Color BLUE = valid(Color::from8Bit({0, 0, 255}));

ThemeDefinition baseTheme(const TokenId &target = ACCENT)
{
    return valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE, COLOR)},
                                          {BACKGROUND, TokenDefinition::reference(target, COLOR)},
                                          {RADIUS, TokenDefinition::literal(6, DIMENSION)}}));
}

template <typename Theme> void checkLiterals(const Theme &theme, const Color &color, int pixels)
{
    const std::optional<TokenDefinition> accent = theme.find(ACCENT);
    CHECK(accent && accent->declaredType() == COLOR && accent->literalValue<Color>() == color);
    const std::optional<TokenDefinition> radius = theme.find(RADIUS);
    CHECK(radius && radius->declaredType() == DIMENSION && radius->literalValue<int>() == pixels);
}

template <typename Theme>
void checkTheme(const Theme &theme, const Color &color, int pixels, const TokenId &target = ACCENT)
{
    checkLiterals(theme, color, pixels);
    const std::optional<TokenDefinition> background = theme.find(BACKGROUND);
    CHECK(background && background->declaredType() == COLOR && background->referenceTarget() == target);
}

void baseWithoutOverrides()
{
    const ThemeDefinition base = baseTheme();
    const ThemeLayer empty = valid(ThemeLayer::create({}));
    checkTheme(valid(EffectiveThemeDefinition::compose(base)), BLUE, 6);
    checkTheme(valid(EffectiveThemeDefinition::compose(base, {empty})), BLUE, 6);
    const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::compose(empty, {empty, empty}));
    CHECK(!result.find(ACCENT) && !result.find(RADIUS) && !result.find(BACKGROUND));
}

void selectedAdditionsOnly()
{
    const TokenId target = X76C_TOKEN_ID("draft.accent");
    const ThemeDefinition base = baseTheme(target);
    const ThemeLayer draft = valid(ThemeLayer::create({{target, TokenDefinition::literal(BLUE, COLOR)}}));
    const EffectiveThemeDefinition preview = valid(EffectiveThemeDefinition::compose(base, {draft}));
    const EffectiveThemeDefinition mainTheme = valid(EffectiveThemeDefinition::compose(base));
    const std::optional<TokenDefinition> selected = preview.find(target);
    CHECK(selected && selected->declaredType() == COLOR && selected->literalValue<Color>() == BLUE);
    CHECK(!mainTheme.find(target));
    checkTheme(preview, BLUE, 6, target);
    checkTheme(mainTheme, BLUE, 6, target);
}

void orderedOverridesAndReuse()
{
    const Color green = valid(Color::from8Bit({0, 255, 0}));
    const Color purple = valid(Color::from8Bit({128, 0, 128}));
    const ThemeDefinition base = baseTheme();
    const ThemeDefinition empty = valid(ThemeDefinition::create({}));
    const ThemeLayer brand = valid(ThemeLayer::create(
        {{ACCENT, TokenDefinition::literal(green, COLOR)}, {RADIUS, TokenDefinition::literal(8, DIMENSION)}}));
    const ThemeLayer user = valid(ThemeLayer::create({{ACCENT, TokenDefinition::literal(purple, COLOR)}}));
    const ThemeLayer radiusOnly = valid(ThemeLayer::create({{RADIUS, TokenDefinition::literal(8, DIMENSION)}}));

    const EffectiveThemeDefinition first = valid(EffectiveThemeDefinition::compose(base, {brand, user}));
    checkTheme(first, purple, 8);
    checkTheme(valid(EffectiveThemeDefinition::compose(base, {user, brand})), green, 8);
    const EffectiveThemeDefinition mainTheme = valid(EffectiveThemeDefinition::compose(base, {brand}));
    checkTheme(valid(EffectiveThemeDefinition::compose(base)), BLUE, 6);
    const EffectiveThemeDefinition preview = valid(EffectiveThemeDefinition::compose(base, {brand, user}));
    checkTheme(valid(EffectiveThemeDefinition::compose(base, {brand, empty, user})), purple, 8);
    checkTheme(valid(EffectiveThemeDefinition::compose(base, {radiusOnly, user})), purple, 8);
    checkTheme(valid(EffectiveThemeDefinition::compose(base, {user, radiusOnly})), purple, 8);

    const EffectiveThemeDefinition partial = valid(EffectiveThemeDefinition::compose(empty, {brand, user}));
    checkLiterals(partial, purple, 8);
    CHECK(!partial.find(BACKGROUND));

    checkTheme(first, purple, 8);
    checkTheme(preview, purple, 8);
    checkTheme(mainTheme, green, 8);
    checkTheme(base, BLUE, 6);
    const std::optional<TokenDefinition> brandColor = brand.find(ACCENT);
    const std::optional<TokenDefinition> userColor = user.find(ACCENT);
    CHECK(brandColor && brandColor->literalValue<Color>() == green && !brand.find(BACKGROUND));
    CHECK(userColor && userColor->literalValue<Color>() == purple && !user.find(RADIUS) && !user.find(BACKGROUND));
}

void undeclaredOverridesStayNative()
{
    const ThemeLayer upper = valid(ThemeLayer::create(
        {{RADIUS, TokenDefinition::literal(8)}, {ACCENT, TokenDefinition::literal(QStringLiteral("#8B5CF6"))}}));
    const ThemeDefinition timed = valid(ThemeDefinition::create(
        {{RADIUS, TokenDefinition::literal(8, DURATION)}, {ACCENT, TokenDefinition::literal(150, DURATION)}}));
    const ThemeDefinition empty = valid(ThemeDefinition::create({}));
    for (const ThemeDefinition &base : {baseTheme(), timed, empty})
    {
        const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::compose(base, {upper}));
        const std::optional<TokenDefinition> radius = result.find(RADIUS);
        CHECK(radius && !radius->declaredType() && radius->literalValue<int>() == 8);
        const std::optional<TokenDefinition> accent = result.find(ACCENT);
        CHECK(accent && !accent->declaredType() && accent->literalValue<QString>() == QStringLiteral("#8B5CF6"));
    }
    const ThemeLayer sameValue = valid(ThemeLayer::create({{RADIUS, TokenDefinition::literal(6)}}));
    const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::compose(baseTheme(), {sameValue}));
    const std::optional<TokenDefinition> radius = result.find(RADIUS);
    CHECK(radius && !radius->declaredType() && radius->literalValue<int>() == 6);
}

void explicitNumericReplacements()
{
    const TokenId delay = X76C_TOKEN_ID("animation.delay");
    const TokenId amount = X76C_TOKEN_ID("amount");
    const EffectiveThemeDefinition result =
        valid(EffectiveThemeDefinition::composeDeclarations({{amount, TokenDefinition::literal(150.0, DIMENSION)},
                                                             {RADIUS, TokenDefinition::literal(6, DIMENSION)},
                                                             {delay, TokenDefinition::literal(200, DURATION)}},
                                                            {{{amount, TokenDefinition::literal(150, DURATION)},
                                                              {RADIUS, TokenDefinition::literal(2, DIMENSION)},
                                                              {delay, TokenDefinition::literal(50, DURATION)}}}));
    const std::optional<TokenDefinition> retyped = result.find(amount);
    CHECK(retyped && retyped->declaredType() == DURATION && retyped->literalValue<int>() == 150);
    const std::optional<TokenDefinition> radius = result.find(RADIUS);
    CHECK(radius && radius->declaredType() == DIMENSION && radius->literalValue<int>() == 2);
    const std::optional<TokenDefinition> duration = result.find(delay);
    CHECK(duration && duration->declaredType() == DURATION && duration->literalValue<int>() == 50);
}

void completeColorReplacements()
{
    const Color translucentBlue = valid(Color::from8Bit({0, 0, 255, 128}));
    const Color white = valid(Color::from8Bit({255, 255, 255}));
    const Color red = valid(Color::from8Bit({255, 0, 0}));
    const Color transparentRed = valid(Color::from8Bit({255, 0, 0, 0}));
    const ThemeDefinition base =
        valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(translucentBlue, COLOR)},
                                       {BACKGROUND, TokenDefinition::literal(white, COLOR)}}));
    const ThemeLayer upper = valid(ThemeLayer::create({{ACCENT, TokenDefinition::literal(red, COLOR)},
                                                       {BACKGROUND, TokenDefinition::literal(transparentRed, COLOR)}}));
    const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::compose(base, {upper}));
    const std::optional<TokenDefinition> accent = result.find(ACCENT);
    CHECK(accent && accent->declaredType() == COLOR && accent->literalValue<Color>() == red);
    const std::optional<TokenDefinition> background = result.find(BACKGROUND);
    CHECK(background && background->declaredType() == COLOR && background->literalValue<Color>() == transparentRed);

    const ColorInput<ColorInteger> alphaOnly{{}, {}, {}, 128};
    const ThemeLayer partial = valid(ThemeLayer::create({{BACKGROUND, TokenDefinition::literal(alphaOnly, COLOR)}}));
    const Result<EffectiveThemeDefinition> rejected = EffectiveThemeDefinition::compose(base, {partial});
    CHECK(!rejected.hasValue() && rejected.failureReason()->id() == ColorDiagnostics::missingRgb());
}

void referenceReplacements()
{
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const TokenId secondary = X76C_TOKEN_ID("color.secondary");
    const TokenId border = X76C_TOKEN_ID("button.border");
    const Color purple = valid(Color::from8Bit({139, 92, 246}));
    const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::composeDeclarations(
        {{primary, TokenDefinition::literal(purple, COLOR)},
         {secondary, TokenDefinition::literal(purple, COLOR)},
         {BACKGROUND, TokenDefinition::literal(BLUE, COLOR)},
         {ACCENT, TokenDefinition::reference(primary)},
         {border, TokenDefinition::reference(X76C_TOKEN_ID("missing.color"))}},
        {{{BACKGROUND, TokenDefinition::reference(secondary)},
          {ACCENT, TokenDefinition::reference(secondary, COLOR)},
          {border, TokenDefinition::literal(BLUE, COLOR)}}}));
    const std::optional<TokenDefinition> background = result.find(BACKGROUND);
    CHECK(background && !background->storageType() && !background->declaredType() &&
          background->referenceTarget() == secondary);
    const std::optional<TokenDefinition> accent = result.find(ACCENT);
    CHECK(accent && !accent->storageType() && accent->declaredType() == COLOR &&
          accent->referenceTarget() == secondary);
    const std::optional<TokenDefinition> fixed = result.find(border);
    CHECK(fixed && !fixed->referenceTarget() && fixed->declaredType() == COLOR && fixed->literalValue<Color>() == BLUE);
}

void unknownMaterialReplacesAllFields()
{
    const TokenId material = X76C_TOKEN_ID("window.material");
    const TypeId type = valid(TypeId::create(QStringLiteral("vendor"), QStringLiteral("Material")));
    const QJsonObject original{{QStringLiteral("radius"), 6},
                               {QStringLiteral("tint"), QJsonObject{{QStringLiteral("alpha"), 128}}}};
    const QJsonObject replacement{
        {QStringLiteral("tint"), QJsonObject{{QStringLiteral("color"), QStringLiteral("#8B5CF6")}}}};
    const EffectiveThemeDefinition result = valid(
        EffectiveThemeDefinition::composeDeclarations({{material, TokenDefinition::literal(original, type)}},
                                                      {{{material, TokenDefinition::literal(replacement, type)}}}));
    const std::optional<TokenDefinition> effective = result.find(material);
    CHECK(effective && effective->declaredType() == type && effective->literalValue<QJsonObject>() == replacement);
}
} // namespace

int main()
{
    baseWithoutOverrides();
    selectedAdditionsOnly();
    orderedOverridesAndReuse();
    undeclaredOverridesStayNative();
    explicitNumericReplacements();
    completeColorReplacements();
    referenceReplacements();
    unknownMaterialReplacesAllFields();
}
