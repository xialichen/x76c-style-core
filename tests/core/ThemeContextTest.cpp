#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemePreparation.h>

#include <QtGlobal>

#include <type_traits>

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

static_assert(!std::is_default_constructible_v<ThemeSnapshot>);
static_assert(!std::is_default_constructible_v<ThemeState>);
static_assert(!std::is_constructible_v<ThemeState, EffectiveAppearance>);
static_assert(!std::is_constructible_v<ThemeState, ThemeSnapshot>);
static_assert(!std::is_default_constructible_v<ThemeContext>);
static_assert(!std::is_constructible_v<ThemeContext, EffectiveAppearance>);

const TokenId ACCENT = X76C_TOKEN_ID("color.accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("color.background");
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");

ThemeSnapshot snapshotA()
{
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    TokenContract contract;
    contract.m_items.emplace(ACCENT, TokenContract::Item{color.value(), true});
    contract.m_items.emplace(BACKGROUND, TokenContract::Item{color.value(), true});
    contract.m_items.emplace(RADIUS, TokenContract::Item{dimension.value(), true});
    return ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))},
                                                  {BACKGROUND, TokenDefinition::literal(QStringLiteral("#ffffff"))},
                                                  {RADIUS, TokenDefinition::literal(6)}},
                                                 {},
                                                 {},
                                                 {{}, contract})
        .snapshot()
        .value();
}

void readsInitialState()
{
    const ThemeContext context(ThemeState(snapshotA(), EffectiveAppearance::Light));
    CHECK(context.revision() == 0);
    const ThemeState state = context.state();
    CHECK(state.appearance() == EffectiveAppearance::Light);
    const ThemeSnapshot snapshot = state.snapshot();
    CHECK(snapshot.tokenIds().size() == 3);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const Result<Color> white = Color::from8Bit({255, 255, 255});
    CHECK(snapshot.designValue(ACCENT).value().asColor() == blue.value());
    CHECK(snapshot.designValue(BACKGROUND).value().asColor() == white.value());
    CHECK(snapshot.designValue(RADIUS).value().asDimension().value().pixels() == 6);
}

void keepsEmptySnapshotAndUnspecifiedAppearance()
{
    const ThemeSnapshot empty = ThemePreparation::prepareDeclarations({}).snapshot().value();
    const ThemeContext context(ThemeState(empty, EffectiveAppearance::Unspecified));
    CHECK(context.revision() == 0);
    const ThemeState state = context.state();
    CHECK(state.appearance() == EffectiveAppearance::Unspecified);
    CHECK(state.snapshot().tokenIds().empty());
}

void sharedSnapshotAllowsIndependentContexts()
{
    const ThemeSnapshot snapshot = snapshotA();
    const ThemeContext mainContext(ThemeState(snapshot, EffectiveAppearance::Light));
    const ThemeContext preview(ThemeState(snapshot, EffectiveAppearance::Dark));
    CHECK(mainContext.state().appearance() == EffectiveAppearance::Light);
    CHECK(mainContext.revision() == 0);
    CHECK(preview.revision() == 0);
    const ThemeState previewState = preview.state();
    CHECK(previewState.appearance() == EffectiveAppearance::Dark);
    CHECK(previewState.snapshot().designValue(RADIUS).value().asDimension().value().pixels() == 6);
}
} // namespace

int main()
{
    readsInitialState();
    keepsEmptySnapshotAndUnspecifiedAppearance();
    sharedSnapshotAllowsIndependentContexts();
}
