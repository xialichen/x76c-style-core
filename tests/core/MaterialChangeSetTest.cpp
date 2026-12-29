#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemePreparation.h>

#include "AcrylicMaterial.h"
#include "ChangeSetSamples.h"
#include "ConcurrentOperations.h"

#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <optional>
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
using namespace x76c::style::tests;
using namespace x76c::style::tests::samples;
using Kind = ThemeChangeSet::Kind;

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue());
    return result.value();
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");
const Color BLUE = valid(Color::from8Bit({0, 0, 255}));
const Color RED = valid(Color::from8Bit({255, 0, 0}));

DesignType countedAcrylic(std::atomic<int> &calls)
{
    const auto equal = [&calls](const AcrylicMaterial &left, const AcrylicMaterial &right)
    {
        ++calls;
        return equalAcrylic(left, right);
    };
    const Result<DesignType> type = DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, equal);
    return valid(type);
}

TypeRegistry registered(const DesignType &type)
{
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(type).hasValue());
    return builder.build();
}

ThemeSnapshot snapshot(const TypeRegistry &registry, const Color &tint, bool includeRadius = false)
{
    const AcrylicInput input{valid(Dimension::fromPixels(8)), tint, 9};
    std::vector<ThemeDefinition::Entry> entries{
        {MATERIAL, TokenDefinition::literal(input, acrylicId())},
        {ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), builtIn(QStringLiteral("Color")))}};
    if (includeRadius)
    {
        entries.emplace_back(RADIUS, TokenDefinition::literal(8));
    }
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(entries, {}, registry);
    CHECK(result.succeeded() && result.snapshot());
    const ThemeSnapshot ready = result.snapshot().value();
    CHECK(ready.actualType(MATERIAL) == ThemeSnapshot::ActualType{acrylicId()});
    return ready;
}

void checkModified(const ThemeChangeSet &changes)
{
    CHECK(changes.entries().size() == 1 && changes.kind(MATERIAL) == Kind::Modified);
}

void checkDistinctDefinitions(const ThemeSnapshot &left,
                              const TypeRegistry &other,
                              std::atomic<int> &leftCalls,
                              std::atomic<int> &rightCalls)
{
    const ThemeSnapshot right = snapshot(other, BLUE);
    leftCalls = 0;
    rightCalls = 0;
    checkModified(ThemeChangeSet::compare(left, right));
    checkModified(ThemeChangeSet::compare(right, left));
    CHECK(leftCalls == 0 && rightCalls == 0);
    CHECK(ThemeChangeSet::compare(right, snapshot(other, BLUE)).isEmpty());
    CHECK(rightCalls > 0);
}

void replacementPreservesOriginalRules()
{
    std::atomic<int> originalCalls{0};
    std::atomic<int> replacementCalls{0};
    const DesignType original = countedAcrylic(originalCalls);
    TypeRegistry current = registered(original);
    const ThemeSnapshot first = snapshot(current, BLUE);
    current = registered(original);
    const ThemeSnapshot equal = snapshot(current, BLUE);
    const ThemeSnapshot changed = snapshot(current, RED);
    const auto compareOriginals = [&]()
    {
        originalCalls = 0;
        CHECK(ThemeChangeSet::compare(first, equal).isEmpty());
        CHECK(originalCalls > 0);
        originalCalls = 0;
        checkModified(ThemeChangeSet::compare(first, changed));
        CHECK(originalCalls > 0);
    };
    compareOriginals();
    current = registered(countedAcrylic(replacementCalls));
    const Result<DesignType> replacement = current.find(acrylicId());
    CHECK(!replacement.value().sameIdentity(original));
    compareOriginals();
    CHECK(replacementCalls == 0);

    // 连名称、表示、解析器和判等函数的签名都相同，也不能据此确认身份。
    checkDistinctDefinitions(first, current, originalCalls, replacementCalls);

    // 另一种表示保留输入的可选字段，字段内容不变。
    std::atomic<int> inputCalls{0};
    const DesignType alternate = valid(DesignType::custom<AcrylicInput, AcrylicInput>(
        acrylicId(),
        [](const AcrylicInput &input) { return Result<AcrylicInput>::success(input); },
        [&inputCalls](const AcrylicInput &left, const AcrylicInput &right)
        {
            ++inputCalls;
            return left.m_radius == right.m_radius && left.m_tint == right.m_tint && left.m_noise == right.m_noise;
        }));
    checkDistinctDefinitions(first, registered(alternate), originalCalls, inputCalls);
}

void checkInput(const ThemeSnapshot &ready, const DesignType &type, const Color &tint, bool includeRadius)
{
    CHECK(ready.tokenIds().size() == (includeRadius ? 3U : 2U));
    const DesignType color = valid(TypeRegistry{}.find(builtIn(QStringLiteral("Color"))));
    const ThemeSnapshot::LookupResult<DesignValue> accent = ready.lookupDesign(ACCENT, color);
    CHECK(std::get<DesignValue>(accent).asColor() == BLUE);
    const ThemeSnapshot::LookupResult<DesignValue> material = ready.lookupDesign(MATERIAL, type);
    const std::optional<AcrylicMaterial> value = std::get<DesignValue>(material).asCustom<AcrylicMaterial>(type);
    CHECK(value && value->m_tint == tint && value->m_radius == valid(Dimension::fromPixels(8)) && value->m_noise == 9);
    const ThemeSnapshot::LookupResult<int> radius = ready.lookupNative<int>(RADIUS);
    CHECK(includeRadius ? std::get<int>(radius) == 8 : std::holds_alternative<ThemeSnapshot::Missing>(radius));
}

void concurrentComparisons()
{
    const DesignType type = valid(acrylicType());
    const ThemeSnapshot from = snapshot(registered(type), BLUE);
    const ThemeSnapshot to = snapshot(registered(type), RED, true);
    checkInput(from, type, BLUE, false);
    checkInput(to, type, RED, true);
    const ThemeChangeSet forward = ThemeChangeSet::compare(from, to);
    const ThemeChangeSet reverse = ThemeChangeSet::compare(to, from);
    CHECK(forward.entries().size() == 2 && forward.kind(MATERIAL) == Kind::Modified &&
          forward.kind(RADIUS) == Kind::Added);
    CHECK(reverse.entries().size() == 2 && reverse.kind(MATERIAL) == Kind::Modified &&
          reverse.kind(RADIUS) == Kind::Removed);

    std::atomic<int> worker{0};
    runTogether(
        [&]()
        {
            const bool backwards = worker.fetch_add(1) % 2 != 0;
            const std::vector<ThemeChangeSet::Entry> expected = (backwards ? reverse : forward).entries();
            for (int iteration = 0; iteration < 100; ++iteration)
            {
                const ThemeChangeSet changes =
                    backwards ? ThemeChangeSet::compare(to, from) : ThemeChangeSet::compare(from, to);
                const std::vector<ThemeChangeSet::Entry> actual = changes.entries();
                CHECK(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
            }
        });
    checkInput(from, type, BLUE, false);
    checkInput(to, type, RED, true);
}
} // namespace

int main()
{
    replacementPreservesOriginalRules();
    concurrentComparisons();
    return 0;
}
