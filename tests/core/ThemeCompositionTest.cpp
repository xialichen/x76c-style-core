#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Color.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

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
const Color BLUE = valid(Color::from8Bit({0, 0, 255}));

ThemeDefinition baseTheme(const TokenId &target = ACCENT)
{
    return valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE, COLOR)},
                                          {BACKGROUND, TokenDefinition::reference(target, COLOR)},
                                          {RADIUS, TokenDefinition::literal(6, DIMENSION)}}));
}

template <typename Theme>
void checkTheme(const Theme &theme, const Color &color, int pixels, const TokenId &target = ACCENT)
{
    const std::optional<TokenDefinition> accent = theme.find(ACCENT);
    CHECK(accent && accent->declaredType() == COLOR && accent->literalValue<Color>() == color);
    const std::optional<TokenDefinition> radius = theme.find(RADIUS);
    CHECK(radius && radius->declaredType() == DIMENSION && radius->literalValue<int>() == pixels);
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
    const std::optional<TokenDefinition> accent = partial.find(ACCENT);
    const std::optional<TokenDefinition> radius = partial.find(RADIUS);
    CHECK(accent && accent->declaredType() == COLOR && accent->literalValue<Color>() == purple);
    CHECK(radius && radius->declaredType() == DIMENSION && radius->literalValue<int>() == 8);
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
} // namespace

int main()
{
    baseWithoutOverrides();
    selectedAdditionsOnly();
    orderedOverridesAndReuse();
}
