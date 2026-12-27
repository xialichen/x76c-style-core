#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Color.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <QtGlobal>

#include "AcrylicMaterial.h"

#include <atomic>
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

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

static_assert(!std::is_invocable_v<decltype(&ThemePatch::apply), const ThemePatch &, EffectiveThemeDefinition *>);

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const TypeId COLOR = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const Color BLUE = valid(Color::from8Bit({0, 0, 255}));
const Color GREEN = valid(Color::from8Bit({0, 255, 0}));
const Color PURPLE = valid(Color::from8Bit({128, 0, 128}));

void setOnEmptyLayer()
{
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE));
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    CHECK(user.find(ACCENT).value().literalValue<Color>() == PURPLE);
}

void setReplacesWholeDefinition()
{
    ThemeLayer user = valid(ThemeLayer::create(
        {{ACCENT, TokenDefinition::literal(PURPLE, COLOR)}, {BACKGROUND, TokenDefinition::literal(BLUE)}}));
    const EffectiveThemeDefinition before = valid(EffectiveThemeDefinition::compose(user));
    const ThemePatch follow = ThemePatch::set(BACKGROUND, TokenDefinition::reference(ACCENT, COLOR));
    CHECK(valid(follow.apply(&user)) == PatchChange::Changed);
    const TokenDefinition reference = user.find(BACKGROUND).value();
    CHECK(reference.referenceTarget() == ACCENT && !reference.storageType());
    CHECK(reference.declaredType() == COLOR);

    const ThemePatch fix = ThemePatch::set(BACKGROUND, TokenDefinition::literal(BLUE));
    CHECK(valid(fix.apply(&user)) == PatchChange::Changed);
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    const TokenDefinition fixed = user.find(BACKGROUND).value();
    CHECK(!fixed.referenceTarget() && !fixed.declaredType() && fixed.literalValue<Color>() == BLUE);
    const TokenDefinition accent = user.find(ACCENT).value();
    CHECK(accent.literalValue<Color>() == GREEN && !accent.declaredType());
    CHECK(before.find(ACCENT).value().literalValue<Color>() == PURPLE);
}

void setDoesNotMergeFields()
{
    using namespace x76c::style::tests;
    std::atomic<int> calls{0};
    const auto record = [&calls](const AcrylicInput &lower, const AcrylicInput &upper)
    {
        ++calls;
        return mergeAcrylic(lower, upper);
    };
    const DesignType type = valid(DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parseAcrylic, equalAcrylic, record, validateAcrylicInput));
    const TokenId material = X76C_TOKEN_ID("window.material");
    const AcrylicInput old{valid(Dimension::fromPixels(8)), BLUE, 21};
    const AcrylicInput tint{{}, GREEN, {}};
    ThemeDefinition base = valid(ThemeDefinition::create({{material, TokenDefinition::literal(old, type.id())}}));
    const ThemePatch replace = ThemePatch::set(material, TokenDefinition::literal(tint, type.id()));
    CHECK(valid(replace.apply(&base)) == PatchChange::Changed);
    const TokenDefinition item = base.find(material).value();
    CHECK(item.declaredType() == type.id());
    const AcrylicInput fields = item.literalValue<AcrylicInput>().value();
    CHECK(!fields.m_radius && fields.m_tint == GREEN && !fields.m_noise);
    CHECK(calls == 0);
    CHECK(type.mergeCustom(old, tint).hasValue() && calls == 1);
}

void removeOnlyFromSelectedTarget()
{
    const ThemePatch remove = ThemePatch::remove(ACCENT);
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN));
    ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(remove.apply(&user)) == PatchChange::Unchanged);
    CHECK(!user.find(ACCENT) && base.find(ACCENT).value().literalValue<Color>() == BLUE);

    const TokenId other = X76C_TOKEN_ID("Accent");
    user = valid(
        ThemeLayer::create({{other, TokenDefinition::literal(PURPLE)}, {ACCENT, TokenDefinition::literal(BLUE)}}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    CHECK(user.find(ACCENT).value().literalValue<Color>() == GREEN);
    CHECK(valid(remove.apply(&user)) == PatchChange::Changed);
    CHECK(!user.find(ACCENT));
    CHECK(valid(remove.apply(&user)) == PatchChange::Unchanged);
    CHECK(user.find(other).value().literalValue<Color>() == PURPLE);
    CHECK(base.find(ACCENT).value().literalValue<Color>() == BLUE);
    CHECK(valid(remove.apply(&base)) == PatchChange::Changed);
    CHECK(!base.find(ACCENT));
}

void rejectMissingTarget()
{
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE));
    const ThemePatch remove = ThemePatch::remove(ACCENT);
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    for (const ThemePatch &patch : {remove, paint})
    {
        const Result<PatchChange> rejected = patch.apply(nullptr);
        CHECK(!rejected.hasValue() && rejected.failureReason());
        const Diagnostic &reason = *rejected.failureReason();
        CHECK(reason.id() == ThemeDiagnostics::invalidPatchTarget());
        CHECK(reason.id().domain() == QStringLiteral("x76c.style.theme"));
        CHECK(reason.id().code() == QStringLiteral("InvalidPatchTarget"));
        CHECK(reason.severity() == DiagnosticSeverity::Error && reason.arguments().isEmpty());
        CHECK(user.find(ACCENT).value().literalValue<Color>() == BLUE);
    }
    ThemeLayer empty = valid(ThemeLayer::create({}));
    CHECK(valid(remove.apply(&empty)) == PatchChange::Unchanged);
    CHECK(!empty.find(ACCENT));
}

void preserveRawLiteralAcrossReadFailure()
{
    struct CopyFailure
    {
    };

    struct Input
    {
        Input() = default;

        Input(const Input &other) : m_stored(true)
        {
            if (other.m_stored)
            {
                throw CopyFailure{};
            }
        }

        bool m_stored = false;
    };

    // 原生 TokenId 字面值不是引用；编辑另一项也不应尝试复制扩展载荷。
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(Input{}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    try
    {
        (void)user.find(ACCENT).value().literalValue<Input>();
        CHECK(false);
    }
    catch (const CopyFailure &)
    {
    }
    const ThemePatch label = ThemePatch::set(BACKGROUND, TokenDefinition::literal(ACCENT));
    CHECK(valid(label.apply(&user)) == PatchChange::Changed);
    CHECK(user.find(ACCENT).value().storageType() == typeid(Input));
    const TokenDefinition item = user.find(BACKGROUND).value();
    CHECK(!item.referenceTarget() && item.literalValue<TokenId>() == ACCENT);
}
} // namespace

int main()
{
    setOnEmptyLayer();
    setReplacesWholeDefinition();
    setDoesNotMergeFields();
    removeOnlyFromSelectedTarget();
    rejectMissingTarget();
    preserveRawLiteralAcrossReadFailure();
}
