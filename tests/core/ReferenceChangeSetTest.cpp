#include <x76c/style/ThemeChangeSet.h>

#include "ChangeSetSamples.h"

#include <QtGlobal>

#include <algorithm>
#include <utility>
#include <variant>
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
using namespace x76c::style::tests::samples;
using Kind = ThemeChangeSet::Kind;
using Entries = std::vector<ThemeChangeSet::Entry>;
using Colors = std::vector<std::pair<TokenId, Color>>;

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

const TypeId COLOR = builtIn(QStringLiteral("Color"));
const Color BLUE = valid(Color::from8Bit({0, 0, 255}));
const Color RED = valid(Color::from8Bit({255, 0, 0}));
const Color PURPLE = valid(Color::from8Bit({128, 0, 128}));

TokenDefinition fixed(const Color &color)
{
    return TokenDefinition::literal(color, COLOR);
}

void checkColors(const ThemeSnapshot &snapshot, const Colors &expected)
{
    std::vector<TokenId> ids;
    for (const Colors::value_type &entry : expected)
    {
        const TokenId &id = entry.first;
        ids.push_back(id);
        CHECK(snapshot.actualType(id) == ThemeSnapshot::ActualType{COLOR});
        CHECK(snapshot.designValue(id).value().asColor() == entry.second);
    }
    const std::vector<TokenId> actual = snapshot.tokenIds();
    CHECK(std::is_permutation(actual.begin(), actual.end(), ids.begin(), ids.end()));
}

void checkChanges(const ThemeSnapshot &from, const ThemeSnapshot &to, const Entries &expected)
{
    const ThemeChangeSet changes = ThemeChangeSet::compare(from, to);
    CHECK(changes.isEmpty() == expected.empty());
    const Entries actual = changes.entries();
    CHECK(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
    for (const ThemeChangeSet::Entry &entry : expected)
    {
        CHECK(changes.kind(entry.first) == entry.second);
    }
}

void equalAcrossRegistries()
{
    const TypeRegistry first;
    const TypeRegistry second;
    const ThemeSnapshot referenced =
        ThemePreparation::prepareDeclarations(
            {{ACCENT, fixed(BLUE)}, {BACKGROUND, TokenDefinition::reference(ACCENT)}}, {}, first)
            .snapshot()
            .value();
    const ThemeSnapshot literal =
        ThemePreparation::prepareDeclarations({{ACCENT, fixed(BLUE)}, {BACKGROUND, fixed(BLUE)}}, {}, second)
            .snapshot()
            .value();
    const Colors expected = {{ACCENT, BLUE}, {BACKGROUND, BLUE}};
    checkColors(referenced, expected);
    checkColors(literal, expected);
    checkChanges(referenced, literal, {});
    CHECK(!ThemeChangeSet::compare(snapshotA(), snapshotB()).isEmpty());
}

void edit(ThemeDefinition &target, const ThemePatch &patch)
{
    CHECK(valid(patch.apply(&target)) == PatchChange::Changed);
}

void followsThroughTwoReferences()
{
    const TokenId primary = X76C_TOKEN_ID("action.primary");
    const TokenId blue = X76C_TOKEN_ID("color.blue.500");
    ThemeDefinition base = valid(ThemeDefinition::create({{BACKGROUND, TokenDefinition::reference(primary)},
                                                          {primary, TokenDefinition::reference(blue)},
                                                          {blue, fixed(BLUE)}}));
    const ThemeSnapshot before = ThemePreparation::prepare(base).snapshot().value();
    edit(base, ThemePatch::set(blue, fixed(RED)));
    const ThemeSnapshot after = ThemePreparation::prepare(base).snapshot().value();
    checkColors(before, {{BACKGROUND, BLUE}, {primary, BLUE}, {blue, BLUE}});
    checkColors(after, {{BACKGROUND, RED}, {primary, RED}, {blue, RED}});
    checkChanges(before, after, {{BACKGROUND, Kind::Modified}, {primary, Kind::Modified}, {blue, Kind::Modified}});
}

ThemeSnapshot prepare(const ThemeDefinition &base,
                      const ThemeLayer &user,
                      const TokenId &id,
                      const TokenDefinition &expected)
{
    const ThemePreparationResult result = ThemePreparation::prepare(base, {user});
    CHECK(result.succeeded());
    const TokenDefinition actual = result.definition().value().find(id).value();
    CHECK(actual.declaredType() == expected.declaredType());
    CHECK(actual.referenceTarget() == expected.referenceTarget());
    CHECK(actual.literalValue<Color>() == expected.literalValue<Color>());
    return result.snapshot().value();
}

void restoresReferenceBeforeRemovingOnlyDefinition()
{
    const TokenId foreground = X76C_TOKEN_ID("button.foreground");
    const Color white = valid(Color::from8Bit({255, 255, 255}));
    const Color green = valid(Color::from8Bit({0, 255, 0}));
    const TokenDefinition reference = TokenDefinition::reference(ACCENT);
    ThemeDefinition base =
        valid(ThemeDefinition::create({{ACCENT, fixed(BLUE)}, {BACKGROUND, reference}, {foreground, fixed(white)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    const ThemeSnapshot s1 = prepare(base, user, BACKGROUND, reference);
    edit(user, ThemePatch::set(ACCENT, fixed(PURPLE)));
    const ThemeSnapshot s2 = prepare(base, user, ACCENT, fixed(PURPLE));
    checkChanges(s1, s2, {{ACCENT, Kind::Modified}, {BACKGROUND, Kind::Modified}});
    edit(user, ThemePatch::set(BACKGROUND, fixed(RED)));
    const ThemeSnapshot s3 = prepare(base, user, BACKGROUND, fixed(RED));
    checkChanges(s2, s3, {{BACKGROUND, Kind::Modified}});
    edit(user, ThemePatch::set(ACCENT, fixed(green)));
    const ThemeSnapshot s4 = prepare(base, user, ACCENT, fixed(green));
    checkChanges(s3, s4, {{ACCENT, Kind::Modified}});
    edit(user, ThemePatch::remove(BACKGROUND));
    const ThemeSnapshot s5 = prepare(base, user, BACKGROUND, reference);
    checkChanges(s4, s5, {{BACKGROUND, Kind::Modified}});
    edit(base, ThemePatch::remove(foreground));
    const ThemeSnapshot removed = prepare(base, user, BACKGROUND, reference);
    checkChanges(s5, removed, {{foreground, Kind::Removed}});
    CHECK(!removed.actualType(foreground) && !removed.designValue(foreground));
    checkColors(removed, {{ACCENT, green}, {BACKGROUND, green}});
    checkColors(s1, {{ACCENT, BLUE}, {BACKGROUND, BLUE}, {foreground, white}});
    checkColors(s2, {{ACCENT, PURPLE}, {BACKGROUND, PURPLE}, {foreground, white}});
    checkColors(s3, {{ACCENT, PURPLE}, {BACKGROUND, RED}, {foreground, white}});
    checkColors(s4, {{ACCENT, green}, {BACKGROUND, RED}, {foreground, white}});
    checkColors(s5, {{ACCENT, green}, {BACKGROUND, green}, {foreground, white}});
}

void equalAccentMasksBase()
{
    ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, fixed(BLUE)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    const ThemeSnapshot before = prepare(base, user, ACCENT, fixed(BLUE));
    const ThemePatch paint = ThemePatch::set(ACCENT, fixed(BLUE));
    ThemeLayer preview = valid(ThemeLayer::create({}));
    edit(preview, paint);
    CHECK(!user.find(ACCENT));
    edit(user, paint);
    CHECK(user.find(ACCENT).value().literalValue<Color>() == BLUE);
    const ThemeSnapshot covered = prepare(base, user, ACCENT, fixed(BLUE));
    checkChanges(before, covered, {});
    edit(base, ThemePatch::set(ACCENT, fixed(PURPLE)));
    const ThemeSnapshot masked = prepare(base, user, ACCENT, fixed(BLUE));
    checkChanges(covered, masked, {});
    edit(user, ThemePatch::remove(ACCENT));
    CHECK(preview.find(ACCENT).value().literalValue<Color>() == BLUE);
    const ThemeSnapshot revealed = prepare(base, user, ACCENT, fixed(PURPLE));
    checkChanges(masked, revealed, {{ACCENT, Kind::Modified}});
    checkColors(before, {{ACCENT, BLUE}});
    checkColors(covered, {{ACCENT, BLUE}});
    checkColors(masked, {{ACCENT, BLUE}});
    checkColors(revealed, {{ACCENT, PURPLE}});
}

void equalLiteralStopsFollowing()
{
    const TokenDefinition reference = TokenDefinition::reference(ACCENT);
    const ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, fixed(BLUE)}, {BACKGROUND, reference}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    const ThemeSnapshot before = prepare(base, user, BACKGROUND, reference);
    edit(user, ThemePatch::set(BACKGROUND, fixed(BLUE)));
    const ThemeSnapshot covered = prepare(base, user, BACKGROUND, fixed(BLUE));
    checkChanges(before, covered, {});
    edit(user, ThemePatch::set(ACCENT, fixed(RED)));
    const ThemeSnapshot masked = prepare(base, user, BACKGROUND, fixed(BLUE));
    checkChanges(covered, masked, {{ACCENT, Kind::Modified}});
    edit(user, ThemePatch::remove(BACKGROUND));
    const ThemeSnapshot restored = prepare(base, user, BACKGROUND, reference);
    checkChanges(masked, restored, {{BACKGROUND, Kind::Modified}});
    checkColors(before, {{ACCENT, BLUE}, {BACKGROUND, BLUE}});
    checkColors(covered, {{ACCENT, BLUE}, {BACKGROUND, BLUE}});
    checkColors(masked, {{ACCENT, RED}, {BACKGROUND, BLUE}});
    checkColors(restored, {{ACCENT, RED}, {BACKGROUND, RED}});
}

void equalReferenceStartsFollowing()
{
    const TokenDefinition reference = TokenDefinition::reference(ACCENT);
    ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, fixed(BLUE)}, {BACKGROUND, fixed(BLUE)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    const ThemeSnapshot before = prepare(base, user, BACKGROUND, fixed(BLUE));
    edit(user, ThemePatch::set(BACKGROUND, reference));
    const ThemeSnapshot linked = prepare(base, user, BACKGROUND, reference);
    checkChanges(before, linked, {});
    edit(base, ThemePatch::set(ACCENT, fixed(RED)));
    const ThemeSnapshot followed = prepare(base, user, BACKGROUND, reference);
    checkChanges(linked, followed, {{ACCENT, Kind::Modified}, {BACKGROUND, Kind::Modified}});
    checkColors(before, {{ACCENT, BLUE}, {BACKGROUND, BLUE}});
    checkColors(linked, {{ACCENT, BLUE}, {BACKGROUND, BLUE}});
    checkColors(followed, {{ACCENT, RED}, {BACKGROUND, RED}});
}

void followsOnlyNewTarget()
{
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const TokenId brand = X76C_TOKEN_ID("color.brand");
    const ThemeDefinition base = valid(ThemeDefinition::create({{primary, fixed(BLUE)}, {brand, fixed(BLUE)}}));
    ThemeLayer user = valid(ThemeLayer::create({{BACKGROUND, TokenDefinition::reference(primary)}}));
    const ThemeSnapshot before = prepare(base, user, BACKGROUND, TokenDefinition::reference(primary));
    const TokenDefinition reference = TokenDefinition::reference(brand);
    edit(user, ThemePatch::set(BACKGROUND, reference));
    const ThemeSnapshot linked = prepare(base, user, BACKGROUND, reference);
    checkChanges(before, linked, {});
    edit(user, ThemePatch::set(primary, fixed(RED)));
    const ThemeSnapshot detached = prepare(base, user, BACKGROUND, reference);
    checkChanges(linked, detached, {{primary, Kind::Modified}});
    edit(user, ThemePatch::set(brand, fixed(PURPLE)));
    const ThemeSnapshot followed = prepare(base, user, BACKGROUND, reference);
    checkChanges(detached, followed, {{brand, Kind::Modified}, {BACKGROUND, Kind::Modified}});
    checkColors(before, {{primary, BLUE}, {brand, BLUE}, {BACKGROUND, BLUE}});
    checkColors(linked, {{primary, BLUE}, {brand, BLUE}, {BACKGROUND, BLUE}});
    checkColors(detached, {{primary, RED}, {brand, BLUE}, {BACKGROUND, BLUE}});
    checkColors(followed, {{primary, RED}, {brand, PURPLE}, {BACKGROUND, PURPLE}});
}

void removingEqualOverrideRevealsBase()
{
    ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, fixed(BLUE)}}));
    ThemeLayer user = valid(ThemeLayer::create({{ACCENT, fixed(BLUE)}}));
    const ThemeSnapshot before = prepare(base, user, ACCENT, fixed(BLUE));
    edit(user, ThemePatch::remove(ACCENT));
    CHECK(!user.find(ACCENT));
    const ThemeSnapshot revealed = prepare(base, user, ACCENT, fixed(BLUE));
    checkChanges(before, revealed, {});
    edit(base, ThemePatch::set(ACCENT, fixed(PURPLE)));
    const ThemeSnapshot changed = prepare(base, user, ACCENT, fixed(PURPLE));
    checkChanges(revealed, changed, {{ACCENT, Kind::Modified}});
    checkColors(before, {{ACCENT, BLUE}});
    checkColors(revealed, {{ACCENT, BLUE}});
    checkColors(changed, {{ACCENT, PURPLE}});
}

void requirementsDoNotFilterReferences()
{
    const ThemeDefinition base =
        valid(ThemeDefinition::create({{ACCENT, fixed(BLUE)}, {BACKGROUND, TokenDefinition::reference(ACCENT)}}));
    const ThemeLayer user = valid(ThemeLayer::create({{ACCENT, fixed(RED)}}));
    const TypeRegistry registry;
    const ThemeSnapshot both =
        ThemePreparation::prepare(base, {user}, registry, {{ACCENT, BACKGROUND}}).snapshot().value();
    const ThemeSnapshot accentOnly = ThemePreparation::prepare(base, {user}, registry, {{ACCENT}}).snapshot().value();
    checkColors(both, {{ACCENT, RED}, {BACKGROUND, RED}});
    checkColors(accentOnly, {{ACCENT, RED}, {BACKGROUND, RED}});
    checkChanges(both, accentOnly, {});
}

void contractResolvesUndeclaredOverride()
{
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    const ThemeDefinition base = valid(ThemeDefinition::create({{RADIUS, TokenDefinition::literal(6, dimension)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    TokenContract contract;
    contract.m_items = {{RADIUS, {dimension, true}}};
    const ThemePreparationOptions options{{}, contract};
    const ThemeSnapshot before = ThemePreparation::prepare(base).snapshot().value();
    const ThemeSnapshot required = ThemePreparation::prepare(base, {}, {}, options).snapshot().value();
    edit(user, ThemePatch::set(RADIUS, TokenDefinition::literal(6)));
    const ThemePreparationResult raw = ThemePreparation::prepare(base, {user});
    const ThemePreparationResult typed = ThemePreparation::prepare(base, {user}, {}, options);
    for (const ThemePreparationResult *result : {&raw, &typed})
    {
        const TokenDefinition input = result->definition().value().find(RADIUS).value();
        CHECK(!input.declaredType() && input.literalValue<int>() == 6);
    }
    const ThemeSnapshot native = raw.snapshot().value();
    CHECK(native.actualType(RADIUS) == ThemeSnapshot::ActualType{typeid(int)});
    CHECK(std::get<int>(native.lookupNative<int>(RADIUS)) == 6);
    checkChanges(before, native, {{RADIUS, Kind::Modified}});
    const ThemeSnapshot resolved = typed.snapshot().value();
    checkChanges(required, resolved, {});
    edit(user, ThemePatch::set(RADIUS, TokenDefinition::literal(6, dimension)));
    const ThemeSnapshot declared = ThemePreparation::prepare(base, {user}, {}, options).snapshot().value();
    checkChanges(resolved, declared, {});
    edit(user, ThemePatch::set(RADIUS, TokenDefinition::literal(6)));
    const ThemeSnapshot inferred = ThemePreparation::prepare(base, {user}, {}, options).snapshot().value();
    checkChanges(declared, inferred, {});
    for (const ThemeSnapshot *snapshot : {&before, &required, &resolved, &declared, &inferred})
    {
        CHECK(snapshot->actualType(RADIUS) == ThemeSnapshot::ActualType{dimension});
        CHECK(snapshot->designValue(RADIUS).value().asDimension().value().pixels() == 6);
    }
}

void equalNumberChangesDesignType()
{
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    const TypeId duration = builtIn(QStringLiteral("Duration"));
    const ThemeDefinition base =
        valid(ThemeDefinition::create({{ANIMATION, TokenDefinition::literal(150, dimension)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    const ThemeSnapshot before = ThemePreparation::prepare(base).snapshot().value();
    edit(user, ThemePatch::set(ANIMATION, TokenDefinition::literal(150, duration)));
    const ThemeSnapshot after = ThemePreparation::prepare(base, {user}).snapshot().value();
    CHECK(before.actualType(ANIMATION) == ThemeSnapshot::ActualType{dimension});
    CHECK(before.designValue(ANIMATION).value().asDimension().value().pixels() == 150);
    CHECK(after.actualType(ANIMATION) == ThemeSnapshot::ActualType{duration});
    CHECK(after.designValue(ANIMATION).value().asDuration().value().milliseconds() == 150);
    checkChanges(before, after, {{ANIMATION, Kind::Modified}});
}

void equalDimensionChangesStorage()
{
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    ThemeDefinition base = valid(ThemeDefinition::create({{RADIUS, TokenDefinition::literal(6, dimension)}}));
    const ThemeSnapshot before = ThemePreparation::prepare(base).snapshot().value();
    CHECK(base.find(RADIUS).value().literalValue<int>() == 6);
    edit(base, ThemePatch::set(RADIUS, TokenDefinition::literal(6.0, dimension)));
    CHECK(base.find(RADIUS).value().literalValue<double>() == 6.0);
    const ThemeSnapshot after = ThemePreparation::prepare(base).snapshot().value();
    for (const ThemeSnapshot *snapshot : {&before, &after})
    {
        CHECK(snapshot->actualType(RADIUS) == ThemeSnapshot::ActualType{dimension});
        CHECK(snapshot->designValue(RADIUS).value().asDimension().value().pixels() == 6);
    }
    checkChanges(before, after, {});
}
} // namespace

int main()
{
    equalAcrossRegistries();
    followsThroughTwoReferences();
    restoresReferenceBeforeRemovingOnlyDefinition();
    equalAccentMasksBase();
    equalLiteralStopsFollowing();
    equalReferenceStartsFollowing();
    followsOnlyNewTarget();
    removingEqualOverrideRevealsBase();
    requirementsDoNotFilterReferences();
    contractResolvesUndeclaredOverride();
    equalNumberChangesDesignType();
    equalDimensionChangesStorage();
}
