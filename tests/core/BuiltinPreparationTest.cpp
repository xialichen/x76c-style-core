#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemePreparation.h>

#include "ChangeSetSamples.h"
#include "ConcurrentOperations.h"

#include <QString>
#include <QtGlobal>

#include <cmath>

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

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

const TypeId COLOR = builtIn(QStringLiteral("Color"));
const TypeId DIMENSION = builtIn(QStringLiteral("Dimension"));
const TypeId DURATION = builtIn(QStringLiteral("Duration"));
const TokenId OFFSET = X76C_TOKEN_ID("animation.offset");
const Color TRANSPARENT_RED = valid(Color::from8Bit({255, 0, 0, 0}));
const Color WHITE = valid(Color::from8Bit({255, 255, 255}));

ThemeSnapshot ready(const ThemePreparationResult &result)
{
    CHECK(result.succeeded() && result.definition() && result.diagnostics().isEmpty());
    return result.snapshot().value();
}

void transparentColorIsPresent()
{
    const ThemeDefinition empty = valid(ThemeDefinition::create({}));
    const ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(WHITE, COLOR)}}));
    ThemeLayer top = valid(ThemeLayer::create({{ACCENT, TokenDefinition::literal(TRANSPARENT_RED, COLOR)}}));
    TokenContract contract;
    contract.m_items = {{ACCENT, {COLOR, false}}};
    const ThemeSnapshot absent = ready(ThemePreparation::prepare(empty, {}, {}, {{}, contract}));
    const ThemeSnapshot present = ready(ThemePreparation::prepare(empty, {top}, {}, {{}, contract}));
    CHECK(!absent.contains(ACCENT) && present.designValue(ACCENT).value().asColor() == TRANSPARENT_RED);
    const ThemeChangeSet added = ThemeChangeSet::compare(absent, present);
    CHECK(added.entries().size() == 1 && added.kind(ACCENT) == Kind::Added);

    contract.m_items.at(ACCENT).m_required = true;
    const ThemePreparationResult covered = ThemePreparation::prepare(base, {top}, {}, {{}, contract});
    CHECK(covered.compatibility() == ContractCompatibility::Compatible);
    const ThemeSnapshot before = ready(covered);
    CHECK(valid(ThemePatch::remove(ACCENT).apply(&top)) == PatchChange::Changed);
    const ThemeSnapshot after = ready(ThemePreparation::prepare(base, {top}, {}, {{}, contract}));
    CHECK(before.designValue(ACCENT).value().asColor() == TRANSPARENT_RED);
    CHECK(after.designValue(ACCENT).value().asColor() == WHITE);
    CHECK(ThemeChangeSet::compare(before, after).kind(ACCENT) == Kind::Modified);
}

double radius(const ThemeSnapshot &snapshot)
{
    return snapshot.designValue(RADIUS).value().asDimension().value().pixels();
}

double milliseconds(const ThemeSnapshot &snapshot, const TokenId &id)
{
    return snapshot.designValue(id).value().asDuration().value().milliseconds();
}

void roundingStaysLocalToConsumers()
{
    const ThemeSnapshot negative = ready(ThemePreparation::prepareDeclarations(
        {{RADIUS, TokenDefinition::literal(2, DIMENSION)}}, {{{RADIUS, TokenDefinition::literal(-1, DIMENSION)}}}));
    CHECK(radius(negative) == -1);
    const ThemeSnapshot shared = ready(ThemePreparation::prepareDeclarations(
        {{RADIUS, TokenDefinition::literal(1.5, DIMENSION)}, {ANIMATION, TokenDefinition::literal(150.5, DURATION)}}));
    CHECK(std::floor(radius(shared)) == 1 && std::ceil(radius(shared)) == 2);
    CHECK(std::floor(milliseconds(shared, ANIMATION)) == 150 && std::ceil(milliseconds(shared, ANIMATION)) == 151);
    CHECK(radius(shared) == 1.5 && milliseconds(shared, ANIMATION) == 150.5);
}

ThemeDefinition baseTheme()
{
    return valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(WHITE, COLOR)},
                                          {RADIUS, TokenDefinition::literal(6, DIMENSION)},
                                          {ANIMATION, TokenDefinition::literal(200, DURATION)}}));
}

ThemeLayer overrides()
{
    return valid(ThemeLayer::create({{ACCENT, TokenDefinition::literal(TRANSPARENT_RED, COLOR)},
                                     {RADIUS, TokenDefinition::literal(0, DIMENSION)},
                                     {ANIMATION, TokenDefinition::literal(0, DURATION)},
                                     {OFFSET, TokenDefinition::literal(-1, DURATION)}}));
}

void concurrentPreparationMatchesSerialValues()
{
    const ThemeDefinition base = baseTheme();
    const ThemeLayer top = overrides();
    const TypeRegistry registry;
    const ThemeSnapshot expected = ready(ThemePreparation::prepare(base, {top}, registry));
    CHECK(expected.tokenIds().size() == 4 && expected.designValue(ACCENT).value().asColor() == TRANSPARENT_RED);
    CHECK(radius(expected) == 0 && milliseconds(expected, ANIMATION) == 0);
    CHECK(milliseconds(expected, OFFSET) == -1);

    tests::runTogether(
        [&base, &top, &registry, &expected]()
        {
            for (int i = 0; i < 32; ++i)
            {
                const ThemeSnapshot shared = ready(ThemePreparation::prepare(base, {top}, registry));
                const ThemeLayer local = overrides();
                const ThemeSnapshot independent = ready(ThemePreparation::prepare(baseTheme(), {local}));
                CHECK(ThemeChangeSet::compare(expected, shared).isEmpty());
                CHECK(ThemeChangeSet::compare(expected, independent).isEmpty());
            }
        });
}
} // namespace

int main()
{
    transparentColorIsPresent();
    roundingStaysLocalToConsumers();
    concurrentPreparationMatchesSerialValues();
}
