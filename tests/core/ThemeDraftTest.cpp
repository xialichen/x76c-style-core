#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <QtGlobal>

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
using Composition = Result<EffectiveThemeDefinition>;

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId PRIMARY = X76C_TOKEN_ID("color.primary");
const TypeId COLOR = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const QString PURPLE = QStringLiteral("#800080");
const QString BLUE = QStringLiteral("#0000ff");
const QString INVALID_COLOR = QStringLiteral("not-a-color");

void checkColor(const TokenDefinition &definition, const QString &raw)
{
    CHECK(definition.declaredType() == COLOR);
    CHECK(definition.literalValue<QString>() == raw);
}

void checkInvalidPrimary(const Composition &result, quint64 inputIndex)
{
    CHECK(!result.valueOrNull() && result.failureReason());
    CHECK(result.failureReason()->id() == TypeDiagnostics::invalidInput());
    CHECK(result.failureReason()->severity() == DiagnosticSeverity::Error);
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::invalidInput())
        {
            const auto details = ThemeDiagnostics::invalidInputDetails(report);
            CHECK(details && details->m_inputIndex == inputIndex && details->m_tokenId == PRIMARY);
            CHECK(details->m_type == COLOR && details->m_cause == result.failureReason()->id());
            located = true;
        }
    }
    CHECK(located);
}

void repairOnlyInvalidColor()
{
    ThemeDefinition draft = valid(ThemeDefinition::create({}));
    const ThemePatch edit =
        ThemePatch::batch({ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE, COLOR)),
                           ThemePatch::set(PRIMARY, TokenDefinition::literal(INVALID_COLOR, COLOR))});
    CHECK(valid(edit.apply(&draft)) == PatchChange::Changed);
    checkColor(draft.find(ACCENT).value(), PURPLE);
    checkColor(draft.find(PRIMARY).value(), INVALID_COLOR);

    const Composition rejected = EffectiveThemeDefinition::compose(draft);
    checkInvalidPrimary(rejected, 0);
    checkColor(draft.find(ACCENT).value(), PURPLE);
    checkColor(draft.find(PRIMARY).value(), INVALID_COLOR);

    const ThemePatch repair = ThemePatch::set(PRIMARY, TokenDefinition::literal(BLUE, COLOR));
    CHECK(valid(repair.apply(&draft)) == PatchChange::Changed);
    const EffectiveThemeDefinition repaired = valid(EffectiveThemeDefinition::compose(draft));
    checkColor(repaired.find(ACCENT).value(), PURPLE);
    checkColor(repaired.find(PRIMARY).value(), BLUE);
    checkInvalidPrimary(rejected, 0);
}

void upperColorCannotHideInvalidDraft()
{
    const ThemeDefinition base = valid(ThemeDefinition::create({}));
    ThemeLayer lower = valid(ThemeLayer::create({}));
    ThemeLayer upper = valid(ThemeLayer::create({}));
    const ThemePatch invalid = ThemePatch::set(PRIMARY, TokenDefinition::literal(INVALID_COLOR, COLOR));
    const ThemePatch cover = ThemePatch::set(PRIMARY, TokenDefinition::literal(BLUE, COLOR));
    CHECK(valid(invalid.apply(&lower)) == PatchChange::Changed);
    CHECK(valid(cover.apply(&upper)) == PatchChange::Changed);
    checkColor(valid(EffectiveThemeDefinition::compose(base, {upper})).find(PRIMARY).value(), BLUE);

    checkInvalidPrimary(EffectiveThemeDefinition::compose(base, {lower, upper}), 1);
    checkColor(lower.find(PRIMARY).value(), INVALID_COLOR);
    checkColor(upper.find(PRIMARY).value(), BLUE);
}

void moveReferenceInThreeEdits()
{
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId replacement = X76C_TOKEN_ID("color.accent");
    ThemeDefinition draft = valid(ThemeDefinition::create(
        {{PRIMARY, TokenDefinition::literal(BLUE, COLOR)}, {background, TokenDefinition::reference(PRIMARY)}}));
    CHECK(valid(ThemePatch::remove(PRIMARY).apply(&draft)) == PatchChange::Changed);
    CHECK(!draft.find(PRIMARY) && draft.find(background).value().referenceTarget() == PRIMARY);
    const EffectiveThemeDefinition removed = valid(EffectiveThemeDefinition::compose(draft));

    const ThemePatch add = ThemePatch::set(replacement, TokenDefinition::literal(PURPLE, COLOR));
    CHECK(valid(add.apply(&draft)) == PatchChange::Changed);
    checkColor(draft.find(replacement).value(), PURPLE);
    CHECK(draft.find(background).value().referenceTarget() == PRIMARY);
    const EffectiveThemeDefinition added = valid(EffectiveThemeDefinition::compose(draft));

    const ThemePatch redirect = ThemePatch::set(background, TokenDefinition::reference(replacement));
    CHECK(valid(redirect.apply(&draft)) == PatchChange::Changed);
    CHECK(draft.find(background).value().referenceTarget() == replacement);
    const EffectiveThemeDefinition redirected = valid(EffectiveThemeDefinition::compose(draft));

    CHECK(!removed.find(PRIMARY) && !removed.find(replacement));
    CHECK(removed.find(background).value().referenceTarget() == PRIMARY);
    CHECK(!added.find(PRIMARY) && added.find(background).value().referenceTarget() == PRIMARY);
    checkColor(added.find(replacement).value(), PURPLE);
    CHECK(!redirected.find(PRIMARY) && redirected.find(background).value().referenceTarget() == replacement);
    checkColor(redirected.find(replacement).value(), PURPLE);
}

void retainReferenceCycle()
{
    ThemeDefinition draft = valid(ThemeDefinition::create(
        {{ACCENT, TokenDefinition::reference(PRIMARY)}, {PRIMARY, TokenDefinition::literal(BLUE, COLOR)}}));
    const ThemePatch closeCycle = ThemePatch::set(PRIMARY, TokenDefinition::reference(ACCENT));
    CHECK(valid(closeCycle.apply(&draft)) == PatchChange::Changed);
    CHECK(draft.find(PRIMARY).value().referenceTarget() == ACCENT);
    CHECK(draft.find(ACCENT).value().referenceTarget() == PRIMARY);
    const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(draft));
    CHECK(effective.find(PRIMARY).value().referenceTarget() == ACCENT);
    CHECK(effective.find(ACCENT).value().referenceTarget() == PRIMARY);
}

void removeRequiredAccent()
{
    ThemeDefinition draft = valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(PURPLE, COLOR)}}));
    CHECK(valid(ThemePatch::remove(ACCENT).apply(&draft)) == PatchChange::Changed);
    CHECK(!draft.find(ACCENT));
    const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(draft));
    CHECK(!effective.find(ACCENT) && !draft.find(ACCENT));
}

void replaceDimensionWithDuration()
{
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const TypeId dimension = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
    const TypeId duration = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration")));
    ThemeDefinition draft = valid(ThemeDefinition::create({{radius, TokenDefinition::literal(6, dimension)}}));
    const ThemePatch retype = ThemePatch::set(radius, TokenDefinition::literal(150, duration));
    CHECK(valid(retype.apply(&draft)) == PatchChange::Changed);
    CHECK(draft.find(radius).value().declaredType() == duration);
    CHECK(draft.find(radius).value().literalValue<int>() == 150);
    const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(draft));
    CHECK(effective.find(radius).value().declaredType() == duration);
    CHECK(effective.find(radius).value().literalValue<int>() == 150);
}
} // namespace

int main()
{
    repairOnlyInvalidColor();
    upperColorCannotHideInvalidDraft();
    moveReferenceInThreeEdits();
    retainReferenceCycle();
    removeRequiredAccent();
    replaceDimensionWithDuration();
}
