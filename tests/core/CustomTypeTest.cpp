#include "AcrylicMaterial.h"
#include "ConcurrentOperations.h"

#include <QtGlobal>

#include <memory>
#include <optional>
#include <thread>
#include <utility>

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

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

template <typename T> void rejected(const Result<T> &result, const DiagnosticId &id)
{
    CHECK(!result.valueOrNull() && result.failureReason() && result.failureReason()->id() == id);
}

TypeRegistry withType(const DesignType &definition)
{
    TypeRegistryBuilder builder;
    CHECK(valid(builder.registerType(definition)).sameIdentity(definition));
    return builder.build();
}

void registration()
{
    const DesignType definition = valid(acrylicType());
    TypeRegistry table = withType(definition);
    const TypeRegistry editor = table;
    table = TypeRegistry();
    rejected(table.find(acrylicId()), TypeDiagnostics::unknownType());
    const DesignType found = valid(editor.find(acrylicId()));
    CHECK(found.id() == acrylicId() && found.sameIdentity(definition));
    CHECK(!found.sameIdentity(valid(acrylicType())));
    const TypeId color = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
    CHECK(valid(editor.find(color)).sameIdentity(valid(table.find(color))));
}

void missingOperations()
{
    rejected(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), {}, equalAcrylic),
             TypeDiagnostics::invalidDefinition());
    rejected(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, {}),
             TypeDiagnostics::invalidDefinition());
}

AcrylicInput complete()
{
    return {valid(Dimension::fromPixels(8.5)), valid(Color::from8Bit({20, 30, 40, 128})), 12};
}

TypeRegistry materialTable()
{
    return withType(valid(acrylicType()));
}

void fields()
{
    const DesignType type = valid(materialTable().find(acrylicId()));
    AcrylicInput input = complete();
    const DesignValue value = valid(type.parseCustom(input));
    input.m_noise = 0;
    const std::optional<AcrylicMaterial> material = value.asCustom<AcrylicMaterial>(type);
    CHECK(material && material->m_radius.pixels() == 8.5 && material->m_noise == 12);
    CHECK(material->m_tint == *input.m_tint);
    CHECK(!value.asColor() && !value.asCustom<Color>(type));
    CHECK(!value.asCustom<AcrylicMaterial>(valid(acrylicType())));
    rejected(type.parseCustom(12), TypeDiagnostics::invalidInput());
    rejected(type.parseNumber(12), TypeDiagnostics::invalidInput());
}

void concurrentOperations()
{
    const TypeRegistry table = materialTable();
    const DesignType type = valid(table.find(acrylicId()));
    const AcrylicInput shared = complete();
    AcrylicInput changed = shared;
    changed.m_tint = valid(Color::from8Bit({21, 30, 40, 128}));
    const DesignValue expected = valid(type.parseCustom(shared));
    const DesignValue tinted = valid(type.parseCustom(changed));
    CHECK(expected != tinted);
    const auto verify = [&type, &expected, &tinted](const AcrylicInput &input, const AcrylicInput &other)
    {
        const DesignValue value = valid(type.parseCustom(input));
        CHECK(value == expected && value != tinted);
        CHECK(valid(type.parseCustom(other)) == tinted);
        const std::optional<AcrylicMaterial> material = expected.asCustom<AcrylicMaterial>(type);
        CHECK(material && material->m_radius.pixels() == 8.5);
    };
    verify(shared, changed);
    runTogether(
        [&shared, &changed, &verify, &table, &type]()
        {
            CHECK(valid(table.find(acrylicId())).sameIdentity(type));
            verify(shared, changed);
            const AcrylicInput local = changed;
            verify(complete(), local);
        });
}

void validation()
{
    const Diagnostic detail =
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example.acrylic"), QStringLiteral("Checked")).value(),
                           DiagnosticSeverity::Info,
                           QStringLiteral("Checked material."))
            .value();
    const auto parse = [detail](const AcrylicInput &input)
    {
        const Result<AcrylicMaterial> result = parseAcrylic(input);
        return result.hasValue() ? Result<AcrylicMaterial>::success(result.value(), {detail})
                                 : Result<AcrylicMaterial>::failure(*result.failureReason(), {detail});
    };
    const TypeRegistry table =
        withType(valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parse, equalAcrylic)));
    const DesignType type = valid(table.find(acrylicId()));
    AcrylicInput negative = complete();
    negative.m_radius = valid(Dimension::fromPixels(-1));
    const auto check = [&type, &detail](const AcrylicInput &input, const std::optional<DiagnosticId> &error)
    {
        const Result<DesignValue> result = type.parseCustom(input);
        if (!error)
        {
            CHECK(result.hasValue() && result.diagnostics().size() == 1);
        }
        else
        {
            rejected(result, *error);
            CHECK(result.diagnostics().size() == 2);
        }
        CHECK(result.diagnostics().last().id() == detail.id());
    };
    const Diagnostic invalidRadius = acrylicError(QStringLiteral("NegativeRadius"));
    const Diagnostic missingField = acrylicError(QStringLiteral("MissingField"));
    check(negative, invalidRadius.id());
    const AcrylicInput input = complete();
    check({{}, input.m_tint, input.m_noise}, missingField.id());
    check({input.m_radius, {}, input.m_noise}, missingField.id());
    check({input.m_radius, input.m_tint, {}}, missingField.id());
    check({valid(Dimension::fromPixels(0)), input.m_tint, 0}, std::nullopt);
    runTogether(
        [&check, &negative, &invalidRadius, &missingField]()
        {
            check(negative, invalidRadius.id());
            check({}, missingField.id());
        });
}

struct TrackedMaterial
{
    AcrylicMaterial m_value;
    std::shared_ptr<const int> m_cleanup;
};

DesignValue trackedValue(std::weak_ptr<int> &observer, std::thread::id &released)
{
    // 只有解析回调强持有实现；返回表后，构建者和最初的定义都已销毁。
    const TypeRegistry table = [&observer, &released]()
    {
        const std::shared_ptr<int> implementation = std::make_shared<int>(12);
        observer = implementation;
        const auto parse = [implementation, &released](const AcrylicInput &input)
        {
            const Result<AcrylicMaterial> result = parseAcrylic(input);
            if (!result.hasValue())
            {
                return Result<TrackedMaterial>::failure(*result.failureReason());
            }
            const auto cleanup = [weak = std::weak_ptr<int>(implementation), &released](const int *data)
            {
                CHECK(!weak.expired());
                released = std::this_thread::get_id();
                delete data;
            };
            return Result<TrackedMaterial>::success(
                {result.value(), std::shared_ptr<const int>(new int(*implementation), cleanup)});
        };
        const auto equal = [](const TrackedMaterial &left, const TrackedMaterial &right)
        { return equalAcrylic(left.m_value, right.m_value); };
        return withType(valid(DesignType::custom<AcrylicInput, TrackedMaterial>(acrylicId(), parse, equal)));
    }();
    CHECK(!observer.expired());
    return valid(valid(table.find(acrylicId())).parseCustom(complete()));
}

void lifetime()
{
    std::thread::id released;
    std::weak_ptr<int> observer;
    DesignValue value = trackedValue(observer, released);
    CHECK(!observer.expired());
    CHECK(value == valid(value.type().parseCustom(complete())));
    released = {};
    value = valid(valid(materialTable().find(acrylicId())).parseCustom(complete()));
    CHECK(observer.expired() && released == std::this_thread::get_id());

    released = {};
    auto last = std::make_unique<DesignValue>(trackedValue(observer, released));
    std::thread worker(
        [owner = std::move(last), &released]() mutable
        {
            CHECK(owner->asCustom<TrackedMaterial>(owner->type()).value().m_value.m_noise == 12);
            owner.reset();
            CHECK(released == std::this_thread::get_id());
        });
    worker.join();
    CHECK(observer.expired());
}

void callbackLifetime()
{
    struct Interrupted
    {
    };

    const DesignType replacement = valid(acrylicType());
    DesignType current = replacement;
    const auto parse = [&current, replacement](const AcrylicInput &input)
    {
        current = replacement;
        if (!input.m_radius)
        {
            throw Interrupted{};
        }
        return parseAcrylic(input);
    };
    current = valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parse, equalAcrylic));
    const DesignType original = static_cast<DesignType &&>(current);
    CHECK(current.sameIdentity(original));
    DesignValue first = valid(current.parseCustom(complete()));
    CHECK(current.sameIdentity(replacement) && first.type().sameIdentity(original));
    const DesignValue second = static_cast<DesignValue &&>(first);
    current = original;
    try
    {
        (void)current.parseCustom(AcrylicInput{});
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(current.sameIdentity(replacement));
        CHECK(first == second && first == valid(original.parseCustom(complete())));
    }
}

void comparisonLifetime()
{
    using Material = std::shared_ptr<const AcrylicMaterial>;
    std::optional<DesignValue> current;
    const auto parse = [](const AcrylicInput &input)
    {
        const Result<AcrylicMaterial> result = parseAcrylic(input);
        if (!result.hasValue())
        {
            return Result<Material>::failure(*result.failureReason());
        }
        return Result<Material>::success(std::make_shared<const AcrylicMaterial>(result.value()));
    };
    const auto equal = [&current](const Material &left, const Material &right)
    {
        const std::weak_ptr<const AcrylicMaterial> observer = left;
        current.reset();
        CHECK(!observer.expired());
        return equalAcrylic(*left, *right);
    };
    const DesignType type = valid(DesignType::custom<AcrylicInput, Material>(acrylicId(), parse, equal));
    current = valid(type.parseCustom(complete()));
    const DesignValue other = valid(type.parseCustom(complete()));
    CHECK(*current == other);
    CHECK(!current);
}

struct ReadProbe
{
    explicit ReadProbe(std::optional<DesignValue> &owner) : m_owner(owner) {}

    ReadProbe(const ReadProbe &other) : m_owner(other.m_owner)
    {
        if (m_owner)
        {
            // 释放后只检查源对象的独立寿命标记，不再访问 other。
            const std::weak_ptr<int> source = other.m_lifetime;
            m_owner.reset();
            CHECK(!source.expired());
        }
    }

    std::optional<DesignValue> &m_owner;
    std::shared_ptr<int> m_lifetime = std::make_shared<int>(0);
};

void readLifetime()
{
    std::optional<DesignValue> owner;
    const auto parse = [&owner](int) { return Result<ReadProbe>::success(ReadProbe(owner)); };
    const auto equal = [](const ReadProbe &, const ReadProbe &) { return true; };
    const DesignType type = valid(DesignType::custom<int, ReadProbe>(acrylicId(), parse, equal));
    owner = valid(type.parseCustom(1));
    CHECK(owner->asCustom<ReadProbe>(type).has_value());
    CHECK(!owner);
}

void publishedTables()
{
    TypeRegistryBuilder builder;
    const TypeRegistry before = builder.build();
    const DesignType definition = valid(builder.registerType(valid(acrylicType())));
    const TypeRegistry published = builder.build();
    const DesignValue old = valid(valid(published.find(acrylicId())).parseCustom(complete()));
    builder = TypeRegistryBuilder();
    rejected(before.find(acrylicId()), TypeDiagnostics::unknownType());
    rejected(builder.build().find(acrylicId()), TypeDiagnostics::unknownType());
    CHECK(valid(published.find(acrylicId())).sameIdentity(definition));
    CHECK(old == valid(definition.parseCustom(complete())));
}
} // namespace

int main()
{
    registration();
    publishedTables();
    missingOperations();
    fields();
    concurrentOperations();
    validation();
    lifetime();
    callbackLifetime();
    comparisonLifetime();
    readLifetime();
}
