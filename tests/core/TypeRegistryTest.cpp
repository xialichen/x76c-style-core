#include <x76c/style/TypeRegistry.h>

#include "ConcurrentOperations.h"

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Color.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>

#include <QString>
#include <QtGlobal>

#include <array>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <memory>
#include <thread>
#include <type_traits>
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
static_assert(!std::is_default_constructible_v<TypeId>);

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

template <typename T> void rejected(const Result<T> &result, const DiagnosticId &id)
{
    CHECK(!result.valueOrNull() && result.failureReason() && result.failureReason()->id() == id);
}

void completeNames()
{
    const QString name = QStringLiteral(" A.\0\u4e2d ");
    rejected(TypeId::create({}, name), TypeDiagnostics::invalidId());
    rejected(TypeId::create(name, {}), TypeDiagnostics::invalidId());
    const TypeId id = [&name]()
    {
        QString storage = name;
        QChar *data = storage.data();
        const QString raw = QString::fromRawData(data, storage.size());
        const TypeId copy = valid(TypeId::create(raw, raw));
        data[0] = QChar('x');
        return copy;
    }();
    CHECK(id.nameSpace() == name && id.localName() == name);
    CHECK(id == valid(TypeId::create(name, name)));
    CHECK(id != valid(TypeId::create(name.toLower(), name)));
    CHECK(id != valid(TypeId::create(name, name.toLower())));
    CHECK(valid(TypeId::create(QStringLiteral("a.b"), QStringLiteral("c"))) !=
          valid(TypeId::create(QStringLiteral("a"), QStringLiteral("b.c"))));
}

TypeId builtin(const QString &name)
{
    return valid(TypeId::create(QStringLiteral("x76c.style"), name));
}

void lookup()
{
    TypeRegistry first;
    const TypeRegistry shared = first;
    const TypeRegistry second;
    for (const QString &name : {QStringLiteral("Color"), QStringLiteral("Dimension"), QStringLiteral("Duration")})
    {
        const TypeId id = builtin(name);
        const DesignType definition = valid(first.find(id));
        CHECK(definition.id() == id);
        CHECK(definition.sameIdentity(valid(shared.find(id))));
        CHECK(definition.sameIdentity(valid(second.find(id))));
        CHECK(definition.sameIdentity(valid(TypeRegistry().find(id))));
        rejected(shared.find(builtin(name.toLower())), TypeDiagnostics::unknownType());
        rejected(first.find(valid(TypeId::create(QStringLiteral("X76C.style"), name))), TypeDiagnostics::unknownType());
    }
    first = TypeRegistry();
    CHECK(valid(shared.find(builtin(QStringLiteral("Color"))))
              .sameIdentity(valid(first.find(builtin(QStringLiteral("Color"))))));
    rejected(first.find(valid(TypeId::create(QStringLiteral("x76c"), QStringLiteral("style.Color")))),
             TypeDiagnostics::unknownType());
    CHECK(!valid(first.find(builtin(QStringLiteral("Duration"))))
               .sameIdentity(valid(second.find(builtin(QStringLiteral("Dimension"))))));
}

DesignType builtinDefinition(const QString &name)
{
    return valid(TypeRegistry().find(builtin(name)));
}

DesignType dimension()
{
    return builtinDefinition(QStringLiteral("Dimension"));
}

DesignType duration()
{
    return builtinDefinition(QStringLiteral("Duration"));
}

void quantities()
{
    static_assert(!std::is_default_constructible_v<DesignValue>);
    static_assert(!std::is_convertible_v<int, DesignValue>);
    const DesignValue length = valid(dimension().parseNumber(150));
    const DesignValue time = valid(duration().parseNumber(150));
    CHECK(length.type().sameIdentity(dimension()) && time.type().sameIdentity(duration()));
    CHECK(length.asDimension()->pixels() == 150 && !length.asDuration());
    CHECK(time.asDuration()->milliseconds() == 150 && !time.asDimension());
    CHECK(length != time && time != length);
    for (const DesignType &type : {dimension(), duration()})
    {
        const DesignValue value = valid(type.parseNumber(150.0));
        CHECK(value == (type.sameIdentity(dimension()) ? length : time));
        CHECK(value != valid(type.parseNumber(std::nextafter(150.0, 151.0))));
        CHECK(valid(type.parseNumber(-0.0)) == valid(type.parseNumber(0)));
        CHECK(valid(type.parseNumber(BinaryInput{1, -1074})) ==
              valid(type.parseNumber(std::numeric_limits<double>::denorm_min())));
        CHECK(valid(type.parseNumber(9007199254740993ULL)) == valid(type.parseNumber(9007199254740992.0)));
    }
    rejected(dimension().parseNumber(std::numeric_limits<double>::infinity()), DimensionDiagnostics::nonFinite());
    rejected(duration().parseNumber(std::numeric_limits<double>::quiet_NaN()), DurationDiagnostics::nonFinite());
    rejected(dimension().parseNumber(BinaryInput{1, -1075}), DimensionDiagnostics::roundsToZero());
    rejected(duration().parseNumber(BinaryInput{1, 1024}), DurationDiagnostics::outOfRange());
}

DesignType color()
{
    return builtinDefinition(QStringLiteral("Color"));
}

void colors()
{
    const DesignValue transparent = valid(color().parse8Bit({128, 0, 0, 0}));
    CHECK(transparent.type().sameIdentity(color()));
    CHECK(transparent.asColor()->red() == 32896 && transparent.asColor()->alpha() == 0);
    CHECK(!transparent.asDimension() && !transparent.asDuration());
    CHECK(transparent == valid(color().parse16Bit({32896, 0, 0, 0})));
    CHECK(transparent != valid(color().parse16Bit({32897, 0, 0, 0})));
    CHECK(transparent != valid(color().parse8Bit({128, 0, 0})));
    CHECK(valid(color().parseNormalized({0.5L, 0, 0})) == valid(color().parse16Bit({32768, 0, 0})));
    rejected(color().parseNumber(150), TypeDiagnostics::invalidInput());
    rejected(duration().parse8Bit({1, 2, 3}), TypeDiagnostics::invalidInput());
    rejected(dimension().parseNormalized({0, 0, 0}), TypeDiagnostics::invalidInput());
    rejected(color().parse8Bit({256, 0, 0}), ColorDiagnostics::invalidComponent());
    rejected(color().parse16Bit({{}, {}, {}, 42}), ColorDiagnostics::missingRgb());
    rejected(color().parseNormalized({0, 0, 0, 1, ColorSpace::DisplayP3}), ColorDiagnostics::unsupportedSpace());
}

using Values = std::array<DesignValue, 3>;

Values parse(const TypeRegistry &table, const ColorInput<ColorRatio> &rgb, const BinaryInput &number)
{
    const DesignType paint = valid(table.find(builtin(QStringLiteral("Color"))));
    const DesignType size = valid(table.find(builtin(QStringLiteral("Dimension"))));
    const DesignType interval = valid(table.find(builtin(QStringLiteral("Duration"))));
    rejected(paint.parseRatios({ColorRatio{1, 0}, rgb.m_green, rgb.m_blue}), ColorDiagnostics::invalidComponent());
    rejected(size.parseNumber(BinaryInput{1, 1024}), DimensionDiagnostics::outOfRange());
    rejected(interval.parseNumber(BinaryInput{1, -1075}), DurationDiagnostics::roundsToZero());
    return {valid(paint.parseRatios(rgb)), valid(size.parseNumber(number)), valid(interval.parseNumber(number))};
}

void concurrentValues()
{
    const TypeRegistry table;
    const ColorInput<ColorRatio> rgb{ColorRatio{1, 2}, ColorRatio{0, 1}, ColorRatio{1, 1}};
    const BinaryInput number{3, -1, true};
    auto values = std::make_unique<const Values>(parse(table, rgb, number));
    tests::runTogether(
        [&table, &rgb, &number, &values]()
        {
            const Values &expected = *values;
            CHECK(expected[0].asColor()->red() == 32768);
            CHECK(expected[1].asDimension()->pixels() == -1.5);
            CHECK(expected[2].asDuration()->milliseconds() == -1.5);
            const ColorInput<ColorRatio> localRgb = rgb;
            const BinaryInput localNumber = number;
            CHECK(parse(table, rgb, number) == expected);
            CHECK(parse(TypeRegistry(), localRgb, localNumber) == expected);
        });
    std::thread release([last = std::move(values)]() mutable { last.reset(); });
    release.join();
}
} // namespace

int main()
{
    completeNames();
    lookup();
    quantities();
    colors();
    concurrentValues();
}
