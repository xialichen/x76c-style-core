#include <x76c/style/Duration.h>

#include "Binary64Cases.h"
#include "ConcurrentOperations.h"

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Result.h>

#include <QString>
#include <QtGlobal>

#include <cfenv>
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
static_assert(!std::is_default_constructible_v<Duration>);

Duration valid(const Result<Duration> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

static_assert(!std::is_convertible_v<Duration, Dimension> && !std::is_convertible_v<Dimension, Duration>);
static_assert(!std::is_convertible_v<double, Duration> && !std::is_convertible_v<Duration, double>);

void signedMilliseconds()
{
    using Limits = std::numeric_limits<double>;
    for (double input : {150.0,
                         0.0,
                         -50.0,
                         -1.0,
                         150.5,
                         0.5,
                         -12.25,
                         (Limits::max)(),
                         -(Limits::max)(),
                         Limits::denorm_min(),
                         -Limits::denorm_min()})
    {
        CHECK(valid(Duration::fromMilliseconds(input)).milliseconds() == input);
    }
    const Duration fraction = valid(Duration::fromMilliseconds(150.5));
    CHECK(std::floor(fraction.milliseconds()) == 150 && std::ceil(fraction.milliseconds()) == 151);
    CHECK(fraction.milliseconds() == 150.5);
    const Duration original = valid(Duration::fromMilliseconds(200.0));
    CHECK(original.milliseconds() / 2 == 100 && original.milliseconds() == 200);
    for (double replacement : {0.0, 50.0})
    {
        Duration interval = original;
        interval = valid(Duration::fromMilliseconds(replacement));
        CHECK(interval.milliseconds() == replacement && original.milliseconds() == 200);
    }
}

void rejected(const Result<Duration> &result, const DiagnosticId &id)
{
    CHECK(!result.hasValue() && !result.valueOrNull());
    const Diagnostic *reason = result.failureReason();
    CHECK(reason && reason->id() == id && reason->severity() == DiagnosticSeverity::Error);
    CHECK(result.diagnostics().size() == 1 && reason->arguments().size() == 0);
    CHECK(reason->id().domain() == QStringLiteral("x76c.style.duration") && !reason->message().isEmpty());
}

void nonFinite()
{
    using Limits = std::numeric_limits<double>;
    const DiagnosticId id =
        DiagnosticId::create(QStringLiteral("x76c.style.duration"), QStringLiteral("NonFinite")).value();
    CHECK(DurationDiagnostics::nonFinite() == id);
    for (double input : {Limits::quiet_NaN(), Limits::infinity(), -Limits::infinity()})
    {
        rejected(Duration::fromMilliseconds(input), id);
    }
}

void binaryInputs()
{
    const DiagnosticId overflow = DurationDiagnostics::outOfRange();
    const DiagnosticId underflow = DurationDiagnostics::roundsToZero();
    CHECK(overflow.code() == QStringLiteral("OutOfRange"));
    CHECK(underflow.code() == QStringLiteral("RoundsToZero"));
    tests::binary64Cases([](BinaryInput input, double expected)
                         { CHECK(valid(Duration::fromMilliseconds(input)).milliseconds() == expected); },
                         [&overflow](BinaryInput input) { rejected(Duration::fromMilliseconds(input), overflow); },
                         [&underflow](BinaryInput input) { rejected(Duration::fromMilliseconds(input), underflow); });
}

template <typename T, typename = void> struct AcceptsMilliseconds : std::false_type
{
};

template <typename T>
struct AcceptsMilliseconds<T, std::void_t<decltype(Duration::fromMilliseconds(std::declval<T>()))>> : std::true_type
{
};

static_assert(!AcceptsMilliseconds<bool>::value && !AcceptsMilliseconds<long double>::value);
static_assert(!AcceptsMilliseconds<Dimension>::value);

void integerInputs()
{
    const int original = std::fegetround();
    CHECK(original != -1 && std::fesetround(FE_DOWNWARD) == 0);
    CHECK(valid(Duration::fromMilliseconds(9007199254740995ULL)).milliseconds() == 9007199254740996.0);
    CHECK(std::fesetround(original) == 0);
    CHECK(valid(Duration::fromMilliseconds(150)).milliseconds() == 150);
    CHECK(valid(Duration::fromMilliseconds(-50)).milliseconds() == -50);
    CHECK(valid(Duration::fromMilliseconds(3000000000LL)).milliseconds() == 3000000000.0);
    CHECK(valid(Duration::fromMilliseconds(-3000000000LL)).milliseconds() == -3000000000.0);
    CHECK(valid(Duration::fromMilliseconds((std::numeric_limits<qint64>::min)())).milliseconds() == -0x1p63);
    CHECK(valid(Duration::fromMilliseconds((std::numeric_limits<quint64>::max)())).milliseconds() == 0x1p64);
    CHECK(valid(Duration::fromMilliseconds(-9007199254740995LL)).milliseconds() == -9007199254740996.0);
}

void exactEquality()
{
    CHECK(valid(Duration::fromMilliseconds(150)) == valid(Duration::fromMilliseconds(150.0)));
    CHECK(valid(Duration::fromMilliseconds(0)) == valid(Duration::fromMilliseconds(-0.0)));
    CHECK(valid(Duration::fromMilliseconds(9007199254740993ULL)) == valid(Duration::fromMilliseconds(0x1p53)));
    for (double sign : {1.0, -1.0})
    {
        CHECK(!(valid(Duration::fromMilliseconds(sign)) ==
                valid(Duration::fromMilliseconds(std::nextafter(sign, 2 * sign)))));
        CHECK(!(valid(Duration::fromMilliseconds(sign * std::numeric_limits<double>::denorm_min())) ==
                valid(Duration::fromMilliseconds(0))));
    }
    const Duration a = valid(Duration::fromMilliseconds(150.1));
    const Duration b = valid(Duration::fromMilliseconds(150.2));
    CHECK(std::round(a.milliseconds()) == 150 && std::round(b.milliseconds()) == 150 && a != b);
}

struct Inputs
{
    BinaryInput m_fraction{3, -1076, true};
    BinaryInput m_overflow{1, 1024};
    BinaryInput m_underflow{1, -1075};
    double m_invalid = std::numeric_limits<double>::infinity();
    qint64 m_offset = -50;
    double m_interval = 150.5;
};

void checkOperations(const Inputs &input, const Duration &expected)
{
    Duration local = valid(Duration::fromMilliseconds(input.m_interval));
    CHECK(local.milliseconds() == 150.5 && local != expected);
    local = valid(Duration::fromMilliseconds(input.m_offset));
    CHECK(local.milliseconds() == -50 && local != expected);
    local = valid(Duration::fromMilliseconds(input.m_fraction));
    CHECK(local == expected && !(local != expected) && local.milliseconds() == expected.milliseconds());
    rejected(Duration::fromMilliseconds(input.m_overflow), DurationDiagnostics::outOfRange());
    rejected(Duration::fromMilliseconds(input.m_underflow), DurationDiagnostics::roundsToZero());
    rejected(Duration::fromMilliseconds(input.m_invalid), DurationDiagnostics::nonFinite());
}

void concurrentOperations()
{
    const Inputs shared;
    std::unique_ptr<const Duration> value =
        std::make_unique<const Duration>(valid(Duration::fromMilliseconds(-std::numeric_limits<double>::denorm_min())));
    checkOperations(shared, *value);
    tests::runTogether(
        [&shared, &value]()
        {
            const Inputs independent;
            const Duration copy = *value;
            for (int i = 0; i < 100; ++i)
            {
                checkOperations(independent, copy);
                checkOperations(shared, *value);
            }
        });
    const std::thread::id creator = std::this_thread::get_id();
    std::thread release(
        [creator, last = std::move(value)]() mutable
        {
            CHECK(last && std::this_thread::get_id() != creator);
            last.reset();
        });
    release.join();
    CHECK(!value);
}
} // namespace

int main()
{
    signedMilliseconds();
    nonFinite();
    binaryInputs();
    integerInputs();
    exactEquality();
    concurrentOperations();
}
