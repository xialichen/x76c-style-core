#include <x76c/style/ThemeChangeSet.h>

#include "ChangeSetSamples.h"

#include <QtGlobal>

#include <algorithm>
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

void checkEntries(const ThemeChangeSet &changes, const Entries &expected)
{
    CHECK(changes.isEmpty() == expected.empty());
    const Entries actual = changes.entries();
    CHECK(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
}

void comparesActualNativeTypes()
{
    const ThemeSnapshot before = ThemePreparation::prepareDeclarations(
                                     {{RADIUS, TokenDefinition::literal(6)}, {BORDER, TokenDefinition::literal(2)}})
                                     .snapshot()
                                     .value();
    const ThemeSnapshot after = ThemePreparation::prepareDeclarations(
                                    {{RADIUS, TokenDefinition::literal(6)}, {BORDER, TokenDefinition::literal(2.0)}})
                                    .snapshot()
                                    .value();
    checkEntries(ThemeChangeSet::compare(before, after), {{BORDER, Kind::Modified}});
}

void comparesNativeInteger()
{
    const auto snapshot = [](const TokenDefinition &radius)
    { return ThemePreparation::prepareDeclarations({{RADIUS, radius}}).snapshot().value(); };
    const ThemeSnapshot six = snapshot(TokenDefinition::literal(6));
    checkEntries(ThemeChangeSet::compare(six, snapshot(TokenDefinition::literal(6))), {});
    checkEntries(ThemeChangeSet::compare(six, snapshot(TokenDefinition::literal(7))), {{RADIUS, Kind::Modified}});
    checkEntries(
        ThemeChangeSet::compare(six, snapshot(TokenDefinition::literal(6, builtIn(QStringLiteral("Dimension"))))),
        {{RADIUS, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(six, snapshot(TokenDefinition::literal(6.0))), {{RADIUS, Kind::Modified}});
}

void comparesNativeDataWithoutEqualityRule()
{
    const TokenId data = X76C_TOKEN_ID("custom.data");
    const std::vector<int> stops{10, 20};
    const ThemeDefinition::Entry input{data, TokenDefinition::literal(stops)};
    const ThemeSnapshot first = ThemePreparation::prepareDeclarations({input}).snapshot().value();
    CHECK(std::get<std::vector<int>>(first.lookupNative<std::vector<int>>(data)) == stops);
    checkEntries(ThemeChangeSet::compare(first, first), {});
    checkEntries(ThemeChangeSet::compare(first, ThemeSnapshot{first}), {});

    // 再次准备同一份输入，不能因载荷共享就判为相等。
    const ThemeSnapshot second = ThemePreparation::prepareDeclarations({input}).snapshot().value();
    CHECK(std::get<std::vector<int>>(second.lookupNative<std::vector<int>>(data)) == stops);
    checkEntries(ThemeChangeSet::compare(first, second), {{data, Kind::Modified}});

    checkEntries(ThemeChangeSet::compare(snapshotA({{input}}), snapshotB({{input}})),
                 {{BORDER, Kind::Added},
                  {ANIMATION, Kind::Removed},
                  {ACCENT, Kind::Modified},
                  {BACKGROUND, Kind::Modified},
                  {data, Kind::Modified}});
}

void onlyMatchingIdentitiesInvokeComparator()
{
    struct ComparisonFailure final
    {
    };

    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("Elevation"));
    const auto registry = [&id]()
    {
        const Result<DesignType> type = DesignType::custom<int, int>(
            id.value(),
            [](int level) { return Result<int>::success(level); },
            [](int, int) -> bool { throw ComparisonFailure{}; });
        TypeRegistryBuilder builder;
        CHECK(builder.registerType(type.value()).hasValue());
        return builder.build();
    };
    const TokenId elevation = X76C_TOKEN_ID("card.elevation");
    const auto snapshot = [&id, &elevation](const TypeRegistry &types)
    {
        return ThemePreparation::prepareDeclarations({{elevation, TokenDefinition::literal(1, id.value())}}, {}, types)
            .snapshot()
            .value();
    };
    const TypeRegistry types = registry();
    const ThemeSnapshot first = snapshot(types);
    checkEntries(ThemeChangeSet::compare(first, first), {});
    checkEntries(ThemeChangeSet::compare(first, snapshot(registry())), {{elevation, Kind::Modified}});
    try
    {
        (void)ThemeChangeSet::compare(first, snapshot(types));
        CHECK(false);
    }
    catch (const ComparisonFailure &)
    {
    }
}
} // namespace

int main()
{
    const ThemeSnapshot a = snapshotA();
    const ThemeSnapshot b = snapshotB();
    const ThemeChangeSet forward = ThemeChangeSet::compare(a, b);
    const Entries original = forward.entries();
    for (const ThemeChangeSet::Entry &entry : original)
    {
        CHECK(forward.kind(entry.first) == entry.second);
    }
    CHECK(!forward.kind(RADIUS));
    CHECK(!forward.kind(X76C_TOKEN_ID("window.material")));
    CHECK(!forward.kind(X76C_TOKEN_ID("button")));
    CHECK(!forward.kind(X76C_TOKEN_ID("Accent")));
    checkEntries(forward, original);
    checkEntries(
        forward,
        {{BORDER, Kind::Added}, {ANIMATION, Kind::Removed}, {ACCENT, Kind::Modified}, {BACKGROUND, Kind::Modified}});
    checkEntries(
        ThemeChangeSet::compare(b, a),
        {{BORDER, Kind::Removed}, {ANIMATION, Kind::Added}, {ACCENT, Kind::Modified}, {BACKGROUND, Kind::Modified}});
    const ThemeSnapshot empty = ThemePreparation::prepareDeclarations({}).snapshot().value();
    checkEntries(
        ThemeChangeSet::compare(a, empty),
        {{ANIMATION, Kind::Removed}, {ACCENT, Kind::Removed}, {BACKGROUND, Kind::Removed}, {RADIUS, Kind::Removed}});
    checkEntries(ThemeChangeSet::compare(empty, a),
                 {{ANIMATION, Kind::Added}, {ACCENT, Kind::Added}, {BACKGROUND, Kind::Added}, {RADIUS, Kind::Added}});
    const ThemeSnapshot anotherEmpty = ThemePreparation::prepareDeclarations({}).snapshot().value();
    checkEntries(ThemeChangeSet::compare(empty, anotherEmpty), {});
    comparesActualNativeTypes();
    comparesNativeInteger();
    comparesNativeDataWithoutEqualityRule();
    onlyMatchingIdentitiesInvokeComparator();
    return 0;
}
