#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Color.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemePreparation.h>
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

void checkColor(const std::optional<TokenDefinition> &definition, const QString &raw)
{
    CHECK(definition.has_value());
    CHECK(definition->declaredType() == COLOR);
    CHECK(definition->literalValue<QString>() == raw);
}

void checkReference(const std::optional<TokenDefinition> &definition, const TokenId &target)
{
    CHECK(definition.has_value());
    CHECK(!definition->declaredType());
    CHECK(definition->referenceTarget() == target);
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

void checkInvalidDraft(const ThemeDefinition &draft)
{
    checkColor(draft.find(ACCENT), PURPLE);
    checkColor(draft.find(PRIMARY), INVALID_COLOR);
}

void checkRejectedDraft(const ThemePreparationResult &result, const DiagnosticId &reason)
{
    CHECK(!result.succeeded() && !result.snapshot());
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == reason && report.severity() == DiagnosticSeverity::Error)
        {
            return;
        }
    }
    qFatal("Missing draft diagnostic: %s", qPrintable(reason.code()));
}

void checkBrokenReference(const ThemeDefinition &draft, const TokenId &source)
{
    const ThemePreparationResult result = ThemePreparation::prepare(draft);
    checkRejectedDraft(result, ThemeDiagnostics::missingReferenceTarget());
    CHECK(result.definition() && !result.definition()->find(PRIMARY));
    checkReference(result.definition()->find(source), PRIMARY);
    checkReference(draft.find(source), PRIMARY);
    for (const Diagnostic &report : result.diagnostics())
    {
        const auto details = ThemeDiagnostics::missingReferenceTargetDetails(report);
        if (details && details->m_tokenId == source && details->m_referenceTarget == PRIMARY)
        {
            return;
        }
    }
    qFatal("Missing reference location");
}

void checkContractRejection(const ThemeDefinition &draft,
                            const TokenId &id,
                            const TypeId &expected,
                            const DiagnosticId &reason)
{
    TokenContract contract;
    contract.m_items = {{id, {expected, true}}};
    const ThemePreparationResult result = ThemePreparation::prepare(draft, {}, {}, {{}, contract});
    checkRejectedDraft(result, reason);
    CHECK(result.definition() && result.compatibility() == ContractCompatibility::Incompatible);
}

void repairOnlyInvalidColor()
{
    ThemeDefinition draft = valid(ThemeDefinition::create({}));
    const ThemePatch edit =
        ThemePatch::batch({ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE, COLOR)),
                           ThemePatch::set(PRIMARY, TokenDefinition::literal(INVALID_COLOR, COLOR))});
    CHECK(valid(edit.apply(&draft)) == PatchChange::Changed);
    checkInvalidDraft(draft);

    const Composition rejected = EffectiveThemeDefinition::compose(draft);
    checkInvalidPrimary(rejected, 0);
    const ThemePreparationResult invalid = ThemePreparation::prepare(draft);
    checkRejectedDraft(invalid, ThemeDiagnostics::invalidInput());
    CHECK(!invalid.definition());
    checkInvalidDraft(draft);

    const ThemePatch repair = ThemePatch::set(PRIMARY, TokenDefinition::literal(BLUE, COLOR));
    CHECK(valid(repair.apply(&draft)) == PatchChange::Changed);
    const EffectiveThemeDefinition repaired = valid(EffectiveThemeDefinition::compose(draft));
    checkColor(repaired.find(ACCENT), PURPLE);
    checkColor(repaired.find(PRIMARY), BLUE);
    const ThemePreparationResult retry = ThemePreparation::prepare(draft);
    CHECK(retry.succeeded());
    const ThemeSnapshot snapshot = retry.snapshot().value();
    CHECK(snapshot.designValue(ACCENT).value().asColor() == valid(Color::from8Bit({128, 0, 128})));
    CHECK(snapshot.designValue(PRIMARY).value().asColor() == valid(Color::from8Bit({0, 0, 255})));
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
    checkColor(valid(EffectiveThemeDefinition::compose(base, {upper})).find(PRIMARY), BLUE);

    checkInvalidPrimary(EffectiveThemeDefinition::compose(base, {lower, upper}), 1);
    const ThemePreparationResult rejected = ThemePreparation::prepare(base, {lower, upper});
    checkRejectedDraft(rejected, ThemeDiagnostics::invalidInput());
    CHECK(!rejected.definition());
    checkColor(lower.find(PRIMARY), INVALID_COLOR);
    checkColor(upper.find(PRIMARY), BLUE);
}

void moveReferenceInThreeEdits()
{
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId replacement = X76C_TOKEN_ID("color.accent");
    ThemeDefinition draft = valid(ThemeDefinition::create(
        {{PRIMARY, TokenDefinition::literal(BLUE, COLOR)}, {background, TokenDefinition::reference(PRIMARY)}}));
    CHECK(valid(ThemePatch::remove(PRIMARY).apply(&draft)) == PatchChange::Changed);
    CHECK(!draft.find(PRIMARY));
    checkReference(draft.find(background), PRIMARY);
    const EffectiveThemeDefinition removed = valid(EffectiveThemeDefinition::compose(draft));
    checkBrokenReference(draft, background);

    const ThemePatch add = ThemePatch::set(replacement, TokenDefinition::literal(PURPLE, COLOR));
    CHECK(valid(add.apply(&draft)) == PatchChange::Changed);
    checkColor(draft.find(replacement), PURPLE);
    checkReference(draft.find(background), PRIMARY);
    const EffectiveThemeDefinition added = valid(EffectiveThemeDefinition::compose(draft));
    checkBrokenReference(draft, background);

    const ThemePatch redirect = ThemePatch::set(background, TokenDefinition::reference(replacement));
    CHECK(valid(redirect.apply(&draft)) == PatchChange::Changed);
    checkReference(draft.find(background), replacement);
    const EffectiveThemeDefinition redirected = valid(EffectiveThemeDefinition::compose(draft));

    const ThemePreparationResult repaired = ThemePreparation::prepare(draft);
    CHECK(repaired.succeeded());
    const ThemeSnapshot snapshot = repaired.snapshot().value();
    CHECK(!snapshot.contains(PRIMARY));
    CHECK(snapshot.designValue(background).value().asColor() == valid(Color::from8Bit({128, 0, 128})));
    CHECK(!removed.find(PRIMARY) && !removed.find(replacement));
    checkReference(removed.find(background), PRIMARY);
    CHECK(!added.find(PRIMARY));
    checkReference(added.find(background), PRIMARY);
    checkColor(added.find(replacement), PURPLE);
    CHECK(!redirected.find(PRIMARY));
    checkReference(redirected.find(background), replacement);
    checkColor(redirected.find(replacement), PURPLE);
}

void retainReferenceCycle()
{
    ThemeDefinition draft = valid(ThemeDefinition::create(
        {{ACCENT, TokenDefinition::reference(PRIMARY)}, {PRIMARY, TokenDefinition::literal(BLUE, COLOR)}}));
    const ThemePatch closeCycle = ThemePatch::set(PRIMARY, TokenDefinition::reference(ACCENT));
    CHECK(valid(closeCycle.apply(&draft)) == PatchChange::Changed);
    checkReference(draft.find(PRIMARY), ACCENT);
    checkReference(draft.find(ACCENT), PRIMARY);
    const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(draft));
    checkReference(effective.find(PRIMARY), ACCENT);
    checkReference(effective.find(ACCENT), PRIMARY);
    const ThemePreparationResult cycle = ThemePreparation::prepare(draft);
    checkRejectedDraft(cycle, ThemeDiagnostics::referenceCycle());
    CHECK(cycle.definition());
    checkReference(draft.find(PRIMARY), ACCENT);
    checkReference(draft.find(ACCENT), PRIMARY);
}

void removeRequiredAccent()
{
    ThemeDefinition draft = valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(PURPLE, COLOR)}}));
    CHECK(valid(ThemePatch::remove(ACCENT).apply(&draft)) == PatchChange::Changed);
    CHECK(!draft.find(ACCENT));
    const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(draft));
    checkContractRejection(draft, ACCENT, COLOR, ThemeDiagnostics::missingContractToken());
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
    checkContractRejection(draft, radius, dimension, ThemeDiagnostics::contractTypeConflict());
    const std::optional<TokenDefinition> edited = draft.find(radius);
    CHECK(edited && edited->declaredType() == duration && edited->literalValue<int>() == 150);
    const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(draft));
    const std::optional<TokenDefinition> retained = effective.find(radius);
    CHECK(retained && retained->declaredType() == duration && retained->literalValue<int>() == 150);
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
