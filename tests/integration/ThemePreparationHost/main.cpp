#include <x76c/style/ThemePreparation.h>

#include <QString>
#include <QtGlobal>

#include <cstdio>
#include <optional>
#include <vector>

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
const TokenId MISSING = X76C_TOKEN_ID("missing.color");
const TokenId MATERIAL = X76C_TOKEN_ID("panel.material");
const TokenId NOTE = X76C_TOKEN_ID("preview.note");
const QString TEXT = QStringLiteral("preview");

template <typename T> T checked(const Result<T> &result)
{
    CHECK(result.hasValue());
    return result.value();
}

const TypeId CUSTOM = checked(TypeId::create(QStringLiteral("editor"), QStringLiteral("Material")));
const TypeId COLOR = checked(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));

void checkDiagnostics(const ThemePreparationResult &result, bool expectMissing, bool expectExtra)
{
    bool missing = false;
    bool extra = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        const Diagnostic incomplete =
            Diagnostic::create(report.id(), report.severity(), QStringLiteral("Incomplete")).value();
        CHECK(!ThemeDiagnostics::missingReferenceTargetDetails(incomplete));
        CHECK(!ThemeDiagnostics::extraTokenDetails(incomplete));
        if (report.id() == ThemeDiagnostics::missingReferenceTarget())
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const std::optional<ThemeDiagnostics::MissingReferenceTargetDetails> details =
                ThemeDiagnostics::missingReferenceTargetDetails(report);
            CHECK(details && details->m_tokenId == BACKGROUND && details->m_referenceTarget == MISSING);
            missing = true;
        }
        else
        {
            CHECK(report.id() == ThemeDiagnostics::extraToken());
            CHECK(report.severity() == DiagnosticSeverity::Warning);
            CHECK(ThemeDiagnostics::extraTokenDetails(report) == NOTE);
            extra = true;
        }
    }
    CHECK(missing == expectMissing && extra == expectExtra);
}

void checkDefinition(const ThemePreparationResult &result, const QString &color, const TokenId &target, bool hasNote)
{
    const EffectiveThemeDefinition definition = result.definition().value();
    const TokenDefinition accent = definition.find(ACCENT).value();
    CHECK(accent.declaredType() == COLOR && accent.literalValue<QString>() == color);
    const TokenDefinition background = definition.find(BACKGROUND).value();
    CHECK(!background.declaredType() && background.referenceTarget() == target);
    CHECK(!definition.find(MISSING) && !definition.find(MATERIAL));
    const std::optional<TokenDefinition> note = definition.find(NOTE);
    CHECK(note.has_value() == hasNote);
    if (note)
    {
        CHECK(!note->declaredType() && note->literalValue<QString>() == TEXT);
    }
}

void checkFailure(const ThemePreparationResult &result)
{
    CHECK(!result.succeeded() && !result.snapshot());
    CHECK(result.compatibility() == ContractCompatibility::Undetermined);
    checkDefinition(result, BLUE, MISSING, true);
    checkDiagnostics(result, true, true);
}

void checkSuccess(const ThemePreparationResult &result, const QString &literal, const Color &expected, bool hasNote)
{
    CHECK(result.succeeded() && result.compatibility() == ContractCompatibility::Compatible);
    checkDefinition(result, literal, ACCENT, hasNote);
    checkDiagnostics(result, false, hasNote);
    const ThemeSnapshot snapshot = result.snapshot().value();
    for (const TokenId &id : {ACCENT, BACKGROUND})
    {
        CHECK(snapshot.designValue(id).value().asColor() == expected);
    }
    CHECK(!snapshot.contains(MISSING) && !snapshot.contains(MATERIAL));
    CHECK(snapshot.contains(NOTE) == hasNote);
    if (hasNote)
    {
        CHECK(snapshot.nativeValue<QString>(NOTE) == TEXT);
    }
}

void checkBlue(const ThemePreparationResult &result)
{
    checkSuccess(result, BLUE, checked(Color::from8Bit({0, 0, 255})), true);
}

void checkInputs(const ThemeDefinition &base,
                 const ThemeLayer &draft,
                 const ThemePreparationOptions &options,
                 const TypeRegistry &registry,
                 const TokenId &target,
                 bool hasNote)
{
    const TokenDefinition accent = base.find(ACCENT).value();
    CHECK(accent.declaredType() == COLOR && accent.literalValue<QString>() == BLUE);
    CHECK(!base.find(BACKGROUND) && !base.find(NOTE));
    CHECK(!base.find(MISSING) && !draft.find(MISSING) && !base.find(MATERIAL) && !draft.find(MATERIAL));
    const TokenDefinition background = draft.find(BACKGROUND).value();
    CHECK(!background.declaredType() && background.referenceTarget() == target);
    if (hasNote)
    {
        CHECK(!draft.find(ACCENT));
        const TokenDefinition note = draft.find(NOTE).value();
        CHECK(!note.declaredType() && note.literalValue<QString>() == TEXT);
    }
    else
    {
        CHECK(!draft.find(NOTE));
        const TokenDefinition overrideColor = draft.find(ACCENT).value();
        CHECK(overrideColor.declaredType() == COLOR && overrideColor.literalValue<QString>() == PURPLE);
    }
    const TokenContract &contract = options.m_contract.value();
    CHECK(options.m_requiredTokens.empty() && contract.m_extraTokenPolicy == ExtraTokenPolicy::Warn);
    CHECK(contract.m_items.size() == 3 && !contract.m_maxTokenSegments && contract.m_layerPermissions.empty());
    for (const TokenId &id : {ACCENT, BACKGROUND, MATERIAL})
    {
        const TokenContract::Item &item = contract.m_items.at(id);
        CHECK(item.m_required == (id != MATERIAL));
        CHECK(item.m_type == (id == MATERIAL ? CUSTOM : COLOR));
        CHECK(!item.m_layer && item.m_permissions.m_allowLiteral && item.m_permissions.m_allowReference);
        CHECK(!item.m_permissions.m_allowedTargets && !item.m_permissions.m_allowedTargetLayers);
    }
    CHECK(checked(registry.find(COLOR)).sameIdentity(checked(TypeRegistry().find(COLOR))));
    CHECK(!registry.find(CUSTOM).hasValue());
}

std::vector<ThemePreparationResult> editDraft()
{
    const ThemeDefinition base = checked(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE, COLOR)}}));
    ThemeLayer draft = checked(ThemeLayer::create(
        {{BACKGROUND, TokenDefinition::reference(MISSING)}, {NOTE, TokenDefinition::literal(TEXT)}}));
    const TypeRegistry registry;
    ThemePreparationOptions options;
    TokenContract contract;
    contract.m_items = {{ACCENT, {COLOR, true}}, {BACKGROUND, {COLOR, true}}, {MATERIAL, {CUSTOM, false}}};
    contract.m_extraTokenPolicy = ExtraTokenPolicy::Warn;
    options.m_contract = contract;
    const auto prepare = [&base, &draft, &options, &registry](const TokenId &target, bool hasNote)
    {
        checkInputs(base, draft, options, registry, target, hasNote);
        const ThemePreparationResult result = ThemePreparation::prepare(base, {draft}, registry, options);
        checkInputs(base, draft, options, registry, target, hasNote);
        return result;
    };

    const ThemePreparationResult first = prepare(MISSING, true);
    checkFailure(first);
    std::puts("A: no snapshot, button.background -> missing.color, preview.note warning; compatibility undetermined");

    CHECK(checked(ThemePatch::set(BACKGROUND, TokenDefinition::reference(ACCENT)).apply(&draft)) ==
          PatchChange::Changed);
    const ThemePreparationResult second = prepare(ACCENT, true);
    checkBlue(second);
    std::puts("B: accent and button.background blue, preview.note warning only; compatible");

    CHECK(checked(ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE, COLOR)).apply(&draft)) ==
          PatchChange::Changed);
    CHECK(checked(ThemePatch::remove(NOTE).apply(&draft)) == PatchChange::Changed);
    const ThemePreparationResult third = prepare(ACCENT, false);
    checkSuccess(third, PURPLE, checked(Color::from8Bit({128, 0, 128})), false);
    std::puts("C: accent and button.background purple, no preview.note or diagnostics; compatible");
    return {first, second, third};
}
} // namespace

int main()
{
    const std::vector<ThemePreparationResult> history = editDraft();
    CHECK(history.size() == 3);
    checkFailure(history.at(0));
    checkBlue(history.at(1));
    checkSuccess(history.at(2), PURPLE, checked(Color::from8Bit({128, 0, 128})), false);
    std::puts("A, B and C retained their definitions, snapshots, diagnostics and compatibility after input release");
}
