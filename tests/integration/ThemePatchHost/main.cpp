#include <x76c/style/Result.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <QtGlobal>

#include <cstdio>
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

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const QString BLUE = QStringLiteral("#0000ff");
const QString PURPLE = QStringLiteral("#800080");

template <typename T> T checked(const Result<T> &result)
{
    if (!result.hasValue())
    {
        qFatal("Theme operation failed: %s", qPrintable(result.failureReason()->message()));
    }
    return result.value();
}

const TypeId COLOR = checked(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));

bool isLiteral(const std::optional<TokenDefinition> &entry, const QString &color)
{
    return entry && entry->declaredType() == COLOR && entry->literalValue<QString>() == color;
}

bool followsAccent(const std::optional<TokenDefinition> &entry)
{
    return entry && !entry->declaredType() && entry->referenceTarget() == ACCENT;
}

EffectiveThemeDefinition composeUserView(const ThemeDefinition &base, const ThemeLayer &user)
{
    return checked(EffectiveThemeDefinition::compose(base, {user}));
}

void checkSameColorOverride(ThemeDefinition base)
{
    ThemeLayer preview = checked(ThemeLayer::create({}));
    ThemeLayer user = checked(ThemeLayer::create({}));
    const ThemePatch setBlue = ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE, COLOR));
    CHECK(isLiteral(base.find(ACCENT), BLUE));
    CHECK(!preview.find(ACCENT));
    CHECK(checked(setBlue.apply(&preview)) == PatchChange::Changed);
    CHECK(isLiteral(preview.find(ACCENT), BLUE));
    CHECK(!user.find(ACCENT));
    CHECK(checked(setBlue.apply(&user)) == PatchChange::Changed);
    CHECK(isLiteral(user.find(ACCENT), BLUE));
    CHECK(checked(setBlue.apply(&user)) == PatchChange::Unchanged);
    CHECK(isLiteral(preview.find(ACCENT), BLUE));
    CHECK(isLiteral(user.find(ACCENT), BLUE));
    const EffectiveThemeDefinition covered = composeUserView(base, user);
    CHECK(isLiteral(covered.find(ACCENT), BLUE));
    CHECK(followsAccent(covered.find(BACKGROUND)));
    std::puts("Same blue accent: preview Changed, user Changed, user replay Unchanged");

    // 只改这组对照的基础主题副本，确认同色覆盖没有被折叠。
    const ThemePatch changeBase = ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE, COLOR));
    CHECK(checked(changeBase.apply(&base)) == PatchChange::Changed);
    CHECK(isLiteral(composeUserView(base, user).find(ACCENT), BLUE));
    CHECK(checked(ThemePatch::remove(ACCENT).apply(&user)) == PatchChange::Changed);
    CHECK(isLiteral(composeUserView(base, user).find(ACCENT), PURPLE));
    CHECK(isLiteral(preview.find(ACCENT), BLUE));
    std::puts("Base accent changed: user override stays blue until removed; preview stays blue");
}
} // namespace

int main()
{
    using namespace x76c::style;
    const ThemeDefinition base = checked(ThemeDefinition::create(
        {{ACCENT, TokenDefinition::literal(BLUE, COLOR)}, {BACKGROUND, TokenDefinition::reference(ACCENT)}}));
    ThemeLayer user = checked(ThemeLayer::create({}));
    ThemeLayer preview = checked(ThemeLayer::create({}));
    const ThemePatch fixBlue = ThemePatch::set(BACKGROUND, TokenDefinition::literal(BLUE, COLOR));
    const EffectiveThemeDefinition initial = composeUserView(base, user);
    CHECK(followsAccent(initial.find(BACKGROUND)));
    CHECK(isLiteral(initial.find(ACCENT), BLUE));
    CHECK(!preview.find(BACKGROUND));
    CHECK(checked(fixBlue.apply(&preview)) == PatchChange::Changed);
    const EffectiveThemeDefinition trial = checked(EffectiveThemeDefinition::compose(base, {user, preview}));
    const EffectiveThemeDefinition mainView = composeUserView(base, user);
    CHECK(isLiteral(preview.find(BACKGROUND), BLUE));
    CHECK(isLiteral(trial.find(BACKGROUND), BLUE));
    CHECK(isLiteral(trial.find(ACCENT), BLUE));
    CHECK(!user.find(BACKGROUND));
    CHECK(followsAccent(mainView.find(BACKGROUND)));
    CHECK(isLiteral(mainView.find(ACCENT), BLUE));
    std::puts("Preview: button.background = #0000ff; main: button.background -> accent (#0000ff)");

    CHECK(checked(fixBlue.apply(&user)) == PatchChange::Changed);
    const EffectiveThemeDefinition applied = composeUserView(base, user);
    CHECK(isLiteral(user.find(BACKGROUND), BLUE));
    CHECK(isLiteral(applied.find(BACKGROUND), BLUE));
    CHECK(isLiteral(applied.find(ACCENT), BLUE));
    CHECK(!user.find(ACCENT));
    std::puts("User: same patch -> Changed; main: button.background = #0000ff");

    const ThemePatch changeAccent = ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE, COLOR));
    CHECK(checked(changeAccent.apply(&user)) == PatchChange::Changed);
    const EffectiveThemeDefinition fixed = composeUserView(base, user);
    CHECK(isLiteral(user.find(ACCENT), PURPLE));
    CHECK(isLiteral(user.find(BACKGROUND), BLUE));
    CHECK(isLiteral(fixed.find(ACCENT), PURPLE));
    CHECK(isLiteral(fixed.find(BACKGROUND), BLUE));
    std::puts("Main: accent = #800080; button.background stays fixed at #0000ff");

    CHECK(checked(ThemePatch::remove(BACKGROUND).apply(&user)) == PatchChange::Changed);
    const EffectiveThemeDefinition restored = composeUserView(base, user);
    CHECK(!user.find(BACKGROUND));
    CHECK(followsAccent(restored.find(BACKGROUND)));
    CHECK(isLiteral(restored.find(ACCENT), PURPLE));
    std::puts("Removed user background: button.background -> accent; current accent = #800080");

    const EffectiveThemeDefinition original = checked(EffectiveThemeDefinition::compose(base));
    CHECK(followsAccent(original.find(BACKGROUND)));
    CHECK(isLiteral(original.find(ACCENT), BLUE));
    CHECK(followsAccent(base.find(BACKGROUND)));
    CHECK(isLiteral(base.find(ACCENT), BLUE));
    CHECK(isLiteral(user.find(ACCENT), PURPLE));
    CHECK(!user.find(BACKGROUND));
    CHECK(!preview.find(ACCENT));
    CHECK(isLiteral(preview.find(BACKGROUND), BLUE));
    std::puts("No layers selected: original reference and blue accent; user and preview edits retained");

    checkSameColorOverride(base);
    return 0;
}
