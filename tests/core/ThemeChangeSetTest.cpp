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

template <typename T> ThemeSnapshot builtInSnapshot(const TokenId &id, const TypeId &type, const T &input)
{
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{id, TokenDefinition::literal(input, type)}});
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.actualType(id) == ThemeSnapshot::ActualType{type});
    return snapshot;
}

template <typename T> ThemeSnapshot numericSnapshot(const TokenId &id, const TypeId &type, T expected)
{
    const ThemeSnapshot snapshot = builtInSnapshot(id, type, expected);
    const DesignValue value = snapshot.designValue(id).value();
    if (type == builtIn(QStringLiteral("Dimension")))
    {
        CHECK(value.asDimension().value().pixels() == expected);
    }
    else
    {
        CHECK(value.asDuration().value().milliseconds() == expected);
    }
    return snapshot;
}

void comparesBuiltInTypes()
{
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    checkEntries(
        ThemeChangeSet::compare(numericSnapshot(RADIUS, dimension, 6), numericSnapshot(RADIUS, dimension, 6.0)), {});
    const ThemeSnapshot pixels = numericSnapshot(ANIMATION, dimension, 150);
    const TypeId duration = builtIn(QStringLiteral("Duration"));
    const ThemeSnapshot milliseconds = numericSnapshot(ANIMATION, duration, 150);
    checkEntries(ThemeChangeSet::compare(milliseconds, numericSnapshot(ANIMATION, duration, 150.0)), {});
    checkEntries(ThemeChangeSet::compare(pixels, milliseconds), {{ANIMATION, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(milliseconds, pixels), {{ANIMATION, Kind::Modified}});
    const ThemeSnapshot native =
        ThemePreparation::prepareDeclarations({{ANIMATION, TokenDefinition::literal(150)}}).snapshot().value();
    CHECK(std::get<int>(native.lookupNative<int>(ANIMATION)) == 150);
    checkEntries(ThemeChangeSet::compare(native, milliseconds), {{ANIMATION, Kind::Modified}});
}

void comparesResolvedNumbers(const TokenId &id, const TypeId &type, double first, double second)
{
    const auto snapshot = [&](double value) { return numericSnapshot(id, type, value); };
    checkEntries(ThemeChangeSet::compare(snapshot(0.0), snapshot(-0.0)), {});
    checkEntries(ThemeChangeSet::compare(snapshot(1.0), snapshot(1.0 + 0x1p-52)), {{id, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(snapshot(first), snapshot(second)), {{id, Kind::Modified}});
}

struct ColorLevels
{
    quint16 m_red;
    quint16 m_green;
    quint16 m_blue;
    quint16 m_alpha;
};

template <typename T> ThemeSnapshot background(const T &input, const ColorLevels &expected)
{
    const ThemeSnapshot snapshot = builtInSnapshot(BACKGROUND, builtIn(QStringLiteral("Color")), input);
    const Color actual = snapshot.designValue(BACKGROUND).value().asColor().value();
    CHECK(actual.red() == expected.m_red);
    CHECK(actual.green() == expected.m_green);
    CHECK(actual.blue() == expected.m_blue);
    CHECK(actual.alpha() == expected.m_alpha);
    return snapshot;
}

ThemeSnapshot background16(const ColorLevels &levels)
{
    const Result<Color> color = Color::from16Bit({levels.m_red, levels.m_green, levels.m_blue, levels.m_alpha});
    CHECK(color.hasValue());
    return background(color.value(), levels);
}

void comparesTransparency(const ThemeSnapshot &empty)
{
    const ColorLevels redLevels{65535, 0, 0, 0};
    const ThemeSnapshot red = background(ColorInput<ColorInteger>{255, 0, 0, 0}, redLevels);
    CHECK(!empty.designValue(BACKGROUND));
    checkEntries(ThemeChangeSet::compare(empty, red), {{BACKGROUND, Kind::Added}});

    const ThemeSnapshot opaque = background(ColorInput<ColorInteger>{255, 0, 0, 255}, {65535, 0, 0, 65535});
    const ThemeSnapshot half = background(ColorInput<long double>{1, 0, 0, 0.5}, {65535, 0, 0, 32768});
    checkEntries(ThemeChangeSet::compare(opaque, half), {{BACKGROUND, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(half, red), {{BACKGROUND, Kind::Modified}});

    const ColorInput<ColorInteger> transparentBlue{0, 0, 255, 0};
    const ColorLevels blueLevels{0, 0, 65535, 0};
    const ThemeSnapshot blue = background(transparentBlue, blueLevels);
    checkEntries(ThemeChangeSet::compare(red, blue), {{BACKGROUND, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(blue, background(transparentBlue, blueLevels)), {});

    const ThemeSnapshot midpoint = background16({65535, 0, 0, 32768});
    const ThemeSnapshot bytes = background(ColorInput<ColorInteger>{255, 0, 0, 128}, {65535, 0, 0, 32896});
    checkEntries(ThemeChangeSet::compare(half, midpoint), {});
    checkEntries(ThemeChangeSet::compare(half, bytes), {{BACKGROUND, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(midpoint, bytes), {{BACKGROUND, Kind::Modified}});

    const ThemeSnapshot tiny = background(ColorInput<long double>{1, 0, 0, 0x1p-18}, redLevels);
    checkEntries(ThemeChangeSet::compare(tiny, red), {});
}

void comparesColorLevels()
{
    const ColorLevels levels16{32896, 32896, 32896, 32896};
    const ThemeSnapshot bytes = background(ColorInput<ColorInteger>{128, 128, 128, 128}, levels16);
    const ThemeSnapshot base = background16(levels16);
    checkEntries(ThemeChangeSet::compare(bytes, base), {});
    const ColorLevels adjacent[] = {{32897, 32896, 32896, 32896},
                                    {32896, 32897, 32896, 32896},
                                    {32896, 32896, 32897, 32896},
                                    {32896, 32896, 32896, 32897}};
    for (const ColorLevels &levels : adjacent)
    {
        checkEntries(ThemeChangeSet::compare(base, background16(levels)), {{BACKGROUND, Kind::Modified}});
    }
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
    CHECK(std::get<int>(six.lookupNative<int>(RADIUS)) == 6);
    checkEntries(ThemeChangeSet::compare(six, snapshot(TokenDefinition::literal(6))), {});
    checkEntries(ThemeChangeSet::compare(six, snapshot(TokenDefinition::literal(7))), {{RADIUS, Kind::Modified}});
    checkEntries(ThemeChangeSet::compare(six, numericSnapshot(RADIUS, builtIn(QStringLiteral("Dimension")), 6)),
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
    comparesTransparency(empty);
    comparesColorLevels();
    comparesBuiltInTypes();
    comparesResolvedNumbers(RADIUS, builtIn(QStringLiteral("Dimension")), 1.25, 1.375);
    comparesResolvedNumbers(ANIMATION, builtIn(QStringLiteral("Duration")), 150.1, 150.2);
    comparesActualNativeTypes();
    comparesNativeInteger();
    comparesNativeDataWithoutEqualityRule();
    onlyMatchingIdentitiesInvokeComparator();
    return 0;
}
