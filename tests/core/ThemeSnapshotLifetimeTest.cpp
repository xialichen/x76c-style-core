#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include <algorithm>
#include <memory>
#include <optional>
#include <thread>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>

#include "ChangeSetSamples.h"
#include "ConcurrentOperations.h"
#include "ThemeSubscriptionSamples.h"

namespace
{
using namespace x76c::style;
using namespace x76c::style::tests::samples;

ThemeSnapshot prepare(const std::vector<ThemeDefinition::Entry> &draft, const TypeRegistry &registry = {})
{
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(draft, {}, registry);
    CHECK(result.succeeded());
    return result.snapshot().value();
}

DesignValue read(const ThemeSnapshot &snapshot, const TokenId &id, const DesignType &type)
{
    const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(id, type);
    CHECK(std::holds_alternative<DesignValue>(lookup));
    return std::get<DesignValue>(lookup);
}

void checkButton(const ThemeSnapshot &snapshot, const Color &color, int pixels)
{
    const std::vector<TokenId> expected{ACCENT, BACKGROUND, RADIUS};
    const std::vector<TokenId> ids = snapshot.tokenIds();
    CHECK(std::is_permutation(ids.begin(), ids.end(), expected.begin(), expected.end()));
    const TypeRegistry registry;
    const Result<DesignType> colors = registry.find(builtIn(QStringLiteral("Color")));
    const Result<DesignType> dimensions = registry.find(builtIn(QStringLiteral("Dimension")));
    CHECK(read(snapshot, ACCENT, colors.value()).asColor() == color);
    CHECK(read(snapshot, BACKGROUND, colors.value()).asColor() == color);
    const Result<Dimension> radius = Dimension::fromPixels(pixels);
    CHECK(read(snapshot, RADIUS, dimensions.value()).asDimension() == radius.value());
}

void editingDeclarationsKeepsResolvedValues()
{
    const TypeId color = builtIn(QStringLiteral("Color"));
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    std::vector<ThemeDefinition::Entry> draft{{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), color)},
                                              {BACKGROUND, TokenDefinition::reference(ACCENT)},
                                              {RADIUS, TokenDefinition::literal(6, dimension)}};
    const ThemeSnapshot original = prepare(draft);
    draft.front().second = TokenDefinition::literal(QStringLiteral("#800080"), color);
    draft.back().second = TokenDefinition::literal(12, dimension);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const Result<Color> purple = Color::from8Bit({128, 0, 128});
    checkButton(original, blue.value(), 6);
    checkButton(prepare(draft), purple.value(), 12);
    checkButton(original, blue.value(), 6);
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");

struct LayeredMaterial
{
    Dimension m_radius;
    Color m_tint;
    double m_noise;
    std::vector<std::vector<int>> m_layers;
};

bool equalMaterial(const LayeredMaterial &left, const LayeredMaterial &right)
{
    return left.m_radius == right.m_radius && left.m_tint == right.m_tint && left.m_noise == right.m_noise &&
           left.m_layers == right.m_layers;
}

DesignType materialType()
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("LayeredMaterial"));
    const Result<DesignType> type = DesignType::custom<LayeredMaterial, LayeredMaterial>(
        id.value(),
        [](const LayeredMaterial &input) { return Result<LayeredMaterial>::success(input); },
        equalMaterial);
    return type.value();
}

LayeredMaterial blueMaterial()
{
    const Result<Dimension> radius = Dimension::fromPixels(20);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    return {radius.value(), blue.value(), 0.1, {{1, 2}, {3}}};
}

ThemeSnapshot prepareMaterial(const LayeredMaterial &input, const DesignType &type)
{
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(type).hasValue());
    return prepare({{MATERIAL, TokenDefinition::literal(input, type.id())}}, builder.build());
}

void checkOriginalMaterial(const ThemeSnapshot &snapshot, const DesignType &type)
{
    CHECK(snapshot.tokenIds() == std::vector<TokenId>{MATERIAL});
    CHECK(snapshot.actualType(MATERIAL) == ThemeSnapshot::ActualType{type.id()});
    const DesignValue value = read(snapshot, MATERIAL, type);
    CHECK(value.type().sameIdentity(type));
    const std::optional<LayeredMaterial> material = value.asCustom<LayeredMaterial>(type);
    CHECK(material && equalMaterial(*material, blueMaterial()));
    LayeredMaterial expected = blueMaterial();
    const Result<DesignValue> same = type.parseCustom(expected);
    CHECK(value == same.value());
    expected.m_layers.front().back() = 9;
    const Result<DesignValue> different = type.parseCustom(expected);
    CHECK(!(value == different.value()));
}

void editingMaterialKeepsNestedValues()
{
    const DesignType type = materialType();
    LayeredMaterial input = blueMaterial();
    const ThemeSnapshot original = prepareMaterial(input, type);
    const Result<Dimension> radius = Dimension::fromPixels(40);
    const Result<Color> purple = Color::from8Bit({128, 0, 128});
    input.m_radius = radius.value();
    input.m_tint = purple.value();
    input.m_noise = 0.2;
    input.m_layers.front().back() = 9;
    input.m_layers.push_back({4});
    checkOriginalMaterial(original, type);
    const ThemeSnapshot edited = prepareMaterial(input, type);
    const std::optional<LayeredMaterial> updated = read(edited, MATERIAL, type).asCustom<LayeredMaterial>(type);
    CHECK(updated && equalMaterial(*updated, input));
    checkOriginalMaterial(original, type);
}

void independentDesignValueKeepsItsMaterial()
{
    const DesignType type = materialType();
    const DesignValue retained = [&type]()
    {
        const ThemeSnapshot snapshot = prepareMaterial(blueMaterial(), type);
        const DesignValue value = read(snapshot, MATERIAL, type);
        std::optional<LayeredMaterial> copy = value.asCustom<LayeredMaterial>(type);
        CHECK(copy.has_value());
        copy->m_noise = 0.2;
        copy->m_layers.front().back() = 9;
        CHECK(copy->m_noise == 0.2 && copy->m_layers.front().back() == 9);
        checkOriginalMaterial(snapshot, type);
        return value;
    }();
    CHECK(retained.type().sameIdentity(type));
    const std::optional<LayeredMaterial> material = retained.asCustom<LayeredMaterial>(type);
    CHECK(material && equalMaterial(*material, blueMaterial()));
}

void independentNativeCopyKeepsItsEdits()
{
    const TokenId stops = X76C_TOKEN_ID("gradient.stops");
    const std::vector<int> expected{0, 50, 100};
    std::vector<int> copy;
    {
        const ThemeSnapshot snapshot = prepare({{stops, TokenDefinition::literal(expected)}});
        copy = std::get<std::vector<int>>(snapshot.lookupNative<std::vector<int>>(stops));
        CHECK(copy == expected);
        copy[1] = 75;
        CHECK(std::get<std::vector<int>>(snapshot.lookupNative<std::vector<int>>(stops)) == expected);
    }
    const std::vector<int> edited{0, 75, 100};
    CHECK(copy == edited);
}

struct TrackedMaterial
{
    std::shared_ptr<const LayeredMaterial> m_value;
    std::shared_ptr<const std::thread::id> m_released;
};

struct CleanupObservation
{
    std::weak_ptr<int> m_implementation;
    std::weak_ptr<const LayeredMaterial> m_delivered;
    std::shared_ptr<const std::thread::id> m_released;
};

DesignType trackedMaterialType(CleanupObservation &observation)
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("TrackedMaterial"));
    // 交付后只有类型的解析回调持有实现，材质清理时只通过弱引用观察。
    const std::shared_ptr<int> implementation = std::make_shared<int>(1);
    observation.m_implementation = implementation;
    const auto parse = [implementation](const LayeredMaterial &input)
    {
        CHECK(*implementation == 1);
        const std::shared_ptr<std::thread::id> released = std::make_shared<std::thread::id>();
        const auto cleanup = [released, marker = std::weak_ptr<int>(implementation)](const LayeredMaterial *value)
        {
            delete value;
            CHECK(!marker.expired());
            *released = std::this_thread::get_id();
        };
        return Result<TrackedMaterial>::success(
            {std::shared_ptr<const LayeredMaterial>(new LayeredMaterial(input), cleanup), released});
    };
    const auto equal = [](const TrackedMaterial &left, const TrackedMaterial &right)
    { return equalMaterial(*left.m_value, *right.m_value); };
    const Result<DesignType> type = DesignType::custom<LayeredMaterial, TrackedMaterial>(id.value(), parse, equal);
    return type.value();
}

std::unique_ptr<ThemeSnapshot> readSharedSnapshot(CleanupObservation &observation)
{
    const DesignType material = trackedMaterialType(observation);
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(material).hasValue());
    const TypeRegistry registry = builder.build();
    const Result<DesignType> color = registry.find(builtIn(QStringLiteral("Color")));
    const Result<DesignType> dimension = registry.find(builtIn(QStringLiteral("Dimension")));
    const Result<DesignType> duration = registry.find(builtIn(QStringLiteral("Duration")));
    const LayeredMaterial expected = blueMaterial();
    std::unique_ptr<ThemeSnapshot> owner = std::make_unique<ThemeSnapshot>(
        prepare({{BORDER, TokenDefinition::literal(2)},
                 {ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), color.value().id())},
                 {RADIUS, TokenDefinition::literal(20, dimension.value().id())},
                 {ANIMATION, TokenDefinition::literal(150, duration.value().id())},
                 {MATERIAL, TokenDefinition::literal(expected, material.id())}},
                registry));
    const ThemeSnapshot &snapshot = *owner;
    // 每次解析单独记录清理线程，只观察就绪快照实际交付的材质。
    {
        const std::optional<TrackedMaterial> delivered =
            read(snapshot, MATERIAL, material).asCustom<TrackedMaterial>(material);
        CHECK(delivered && delivered->m_value && delivered->m_released);
        observation.m_delivered = delivered->m_value;
        observation.m_released = delivered->m_released;
    }
    const std::vector<TokenId> expectedIds{BORDER, ACCENT, RADIUS, ANIMATION, MATERIAL};
    const Result<Duration> time = Duration::fromMilliseconds(150);
    const auto check = [&snapshot, &expectedIds, &expected, &time, &color, &dimension, &duration, &material]()
    {
        const std::vector<TokenId> ids = snapshot.tokenIds();
        CHECK(std::is_permutation(ids.begin(), ids.end(), expectedIds.begin(), expectedIds.end()));
        CHECK(snapshot.actualType(BORDER) == ThemeSnapshot::ActualType{std::type_index(typeid(int))});
        CHECK(snapshot.actualType(ACCENT) == ThemeSnapshot::ActualType{color.value().id()});
        CHECK(snapshot.actualType(RADIUS) == ThemeSnapshot::ActualType{dimension.value().id()});
        CHECK(snapshot.actualType(ANIMATION) == ThemeSnapshot::ActualType{duration.value().id()});
        CHECK(snapshot.actualType(MATERIAL) == ThemeSnapshot::ActualType{material.id()});
        CHECK(std::get<int>(snapshot.lookupNative<int>(BORDER)) == 2);
        CHECK(read(snapshot, ACCENT, color.value()).asColor() == expected.m_tint);
        CHECK(read(snapshot, RADIUS, dimension.value()).asDimension() == expected.m_radius);
        CHECK(read(snapshot, ANIMATION, duration.value()).asDuration() == time.value());
        const std::optional<TrackedMaterial> value =
            read(snapshot, MATERIAL, material).asCustom<TrackedMaterial>(material);
        CHECK(value && value->m_value && equalMaterial(*value->m_value, expected));
        CHECK(!snapshot.actualType(BACKGROUND));
        CHECK(std::holds_alternative<ThemeSnapshot::Missing>(snapshot.lookupNative<int>(BACKGROUND)));
        CHECK(std::holds_alternative<ThemeSnapshot::Missing>(snapshot.lookupDesign(BACKGROUND, material)));
        CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupNative<double>(BORDER)));
        CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(snapshot.lookupDesign(ACCENT, material)));
    };
    check();
    tests::runTogether(check);
    return owner;
}

void removalOutlivesMaterialAndType()
{
    CleanupObservation observation;
    std::optional<ThemeChangeSet> changes;
    {
        const DesignType type = trackedMaterialType(observation);
        TypeRegistryBuilder builder;
        CHECK(builder.registerType(type).hasValue());
        const TypeRegistry registry = builder.build();
        {
            const ThemeSnapshot from =
                prepare({{MATERIAL, TokenDefinition::literal(blueMaterial(), type.id())}}, registry);
            const std::optional<TrackedMaterial> delivered = read(from, MATERIAL, type).asCustom<TrackedMaterial>(type);
            CHECK(delivered && delivered->m_value);
            observation.m_delivered = delivered->m_value;
            changes = ThemeChangeSet::compare(from, prepare({}));
            CHECK(!observation.m_delivered.expired() && !observation.m_implementation.expired());
        }
        CHECK(observation.m_delivered.expired());
        CHECK(!observation.m_implementation.expired());
    }
    CHECK(observation.m_implementation.expired());
    const std::vector<ThemeChangeSet::Entry> expected{{MATERIAL, ThemeChangeSet::Kind::Removed}};
    CHECK(changes && !changes->isEmpty());
    CHECK(changes->kind(MATERIAL) == ThemeChangeSet::Kind::Removed);
    CHECK(changes->entries() == expected);
}

ThemeStateChangePtr materialNotification(const DesignType &type, const TypeRegistry &registry)
{
    const ThemeState empty(prepare({}), EffectiveAppearance::Light);
    const ThemeSnapshot ready = prepare({{MATERIAL, TokenDefinition::literal(blueMaterial(), type.id())}}, registry);
    const ThemeState candidate(ready, EffectiveAppearance::Light);
    ThemeContext context(empty);
    tests::subscriptionSamples::Record record;
    QObject receiver;
    ThemeSubscription subscription = record.subscribe(context, receiver);
    tests::subscriptionSamples::checkStart(record, empty, 0);
    tests::subscriptionSamples::submitChanged(context, candidate, 1);
    CHECK(record.m_changes.size() == 1);
    subscription.cancel();
    return record.m_changes.front();
}

void additionOutlivesNotificationAndMaterial()
{
    CleanupObservation observation;
    std::optional<ThemeChangeSet> changes;
    {
        const DesignType type = trackedMaterialType(observation);
        TypeRegistryBuilder builder;
        CHECK(builder.registerType(type).hasValue());
        const TypeRegistry registry = builder.build();
        ThemeStateChangePtr notification = materialNotification(type, registry);
        CHECK(notification);
        changes = notification->changes();
        // 只让完整通知持有新状态，读取副本不能参与后续寿命检查。
        {
            const ThemeSnapshot snapshot = notification->state().snapshot();
            const std::optional<TrackedMaterial> delivered =
                read(snapshot, MATERIAL, type).asCustom<TrackedMaterial>(type);
            CHECK(delivered && delivered->m_value && equalMaterial(*delivered->m_value, blueMaterial()));
            observation.m_delivered = delivered->m_value;
        }
        CHECK(!observation.m_delivered.expired());
        notification.reset();
        CHECK(observation.m_delivered.expired());
        CHECK(!observation.m_implementation.expired());
    }
    CHECK(observation.m_implementation.expired());
    const std::vector<ThemeChangeSet::Entry> expected{{MATERIAL, ThemeChangeSet::Kind::Added}};
    CHECK(changes.value().kind(MATERIAL) == ThemeChangeSet::Kind::Added);
    CHECK(changes.value().entries() == expected);
    changes.reset();
}

void concurrentReadsThenLastReleaseOnWorker()
{
    CleanupObservation observation;
    std::unique_ptr<ThemeSnapshot> last = readSharedSnapshot(observation);
    CHECK(!observation.m_implementation.expired());
    CHECK(!observation.m_delivered.expired());
    CHECK(*observation.m_released == std::thread::id{});
    std::thread worker(
        [owner = std::move(last), &observation]() mutable
        {
            owner.reset();
            CHECK(observation.m_delivered.expired());
            CHECK(*observation.m_released == std::this_thread::get_id());
            CHECK(observation.m_implementation.expired());
        });
    worker.join();
}
} // namespace

int main()
{
    editingDeclarationsKeepsResolvedValues();
    editingMaterialKeepsNestedValues();
    independentDesignValueKeepsItsMaterial();
    independentNativeCopyKeepsItsEdits();
    concurrentReadsThenLastReleaseOnWorker();
    removalOutlivesMaterialAndType();
    additionOutlivesNotificationAndMaterial();
}
