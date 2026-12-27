#include <x76c/style/Dimension.h>

#include "Binary64Cases.h"

#include <QtGlobal>

#include <array>
#include <cfenv>
#include <cmath>
#include <condition_variable>
#include <limits>
#include <memory>
#include <mutex>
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
static_assert(!std::is_default_constructible_v<Dimension>);

Dimension valid(const Result<Dimension> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

void logicalPixels()
{
    using Limits = std::numeric_limits<double>;
    for (double input : {6.0,
                         0.0,
                         -2.0,
                         0.5,
                         1.25,
                         -1.5,
                         100000.0,
                         -100000.0,
                         (Limits::max)(),
                         -(Limits::max)(),
                         Limits::denorm_min(),
                         -Limits::denorm_min()})
    {
        CHECK(valid(Dimension::fromPixels(input)).pixels() == input);
    }
    Dimension length = valid(Dimension::fromPixels(6.0));
    CHECK(length.pixels() * 1 == 6 && length.pixels() * 2 == 12 && length.pixels() == 6);
    length = valid(Dimension::fromPixels(2.0));
    CHECK(length.pixels() == 2);
    length = valid(Dimension::fromPixels(-1.0));
    CHECK(length.pixels() == -1);
    length = valid(Dimension::fromPixels(6.0));
    length = valid(Dimension::fromPixels(0.0));
    CHECK(length.pixels() == 0);
    const Dimension fraction = valid(Dimension::fromPixels(1.5));
    CHECK(std::floor(fraction.pixels()) == 1 && std::ceil(fraction.pixels()) == 2 && fraction.pixels() == 1.5);
}

void rejected(const Result<Dimension> &result, const DiagnosticId &id)
{
    CHECK(!result.hasValue() && !result.valueOrNull());
    const Diagnostic *reason = result.failureReason();
    CHECK(reason && reason->id() == id && reason->severity() == DiagnosticSeverity::Error);
    CHECK(result.diagnostics().size() == 1 && reason->arguments().size() == 0);
    CHECK(reason->id().domain() == QStringLiteral("x76c.style.dimension") && !reason->message().isEmpty());
}

void nonFinite()
{
    using Limits = std::numeric_limits<double>;
    const DiagnosticId id = DimensionDiagnostics::nonFinite();
    CHECK(id.code() == QStringLiteral("NonFinite"));
    for (double input : {Limits::quiet_NaN(), Limits::infinity(), -Limits::infinity()})
    {
        rejected(Dimension::fromPixels(input), id);
    }
}

void binaryInputs()
{
    const DiagnosticId overflow = DimensionDiagnostics::outOfRange();
    const DiagnosticId underflow = DimensionDiagnostics::roundsToZero();
    CHECK(overflow.code() == QStringLiteral("OutOfRange"));
    CHECK(underflow.code() == QStringLiteral("RoundsToZero"));
    tests::binary64Cases([](BinaryInput input, double expected)
                         { CHECK(valid(Dimension::fromPixels(input)).pixels() == expected); },
                         [&overflow](BinaryInput input) { rejected(Dimension::fromPixels(input), overflow); },
                         [&underflow](BinaryInput input) { rejected(Dimension::fromPixels(input), underflow); });
}

template <typename T, typename = void> struct AcceptsPixels : std::false_type
{
};

template <typename T>
struct AcceptsPixels<T, std::void_t<decltype(Dimension::fromPixels(std::declval<T>()))>> : std::true_type
{
};

static_assert(!AcceptsPixels<bool>::value && !AcceptsPixels<long double>::value);
static_assert(!std::is_convertible_v<double, Dimension> && !std::is_convertible_v<Dimension, double>);

void integerInputs()
{
    const int original = std::fegetround();
    CHECK(original != -1 && std::fesetround(FE_DOWNWARD) == 0);
    CHECK(valid(Dimension::fromPixels(9007199254740995ULL)).pixels() == 9007199254740996.0);
    CHECK(std::fesetround(original) == 0);
    CHECK(valid(Dimension::fromPixels(6)).pixels() == 6);
    CHECK(valid(Dimension::fromPixels(-2)).pixels() == -2);
    CHECK(valid(Dimension::fromPixels((std::numeric_limits<qint64>::min)())).pixels() == -0x1p63);
    CHECK(valid(Dimension::fromPixels((std::numeric_limits<quint64>::max)())).pixels() == 0x1p64);
    CHECK(valid(Dimension::fromPixels(-9007199254740995LL)).pixels() == -9007199254740996.0);
}

void exactEquality()
{
    CHECK(valid(Dimension::fromPixels(6)) == valid(Dimension::fromPixels(6.0)));
    CHECK(valid(Dimension::fromPixels(0.0)) == valid(Dimension::fromPixels(-0.0)));
    CHECK(valid(Dimension::fromPixels(9007199254740993ULL)) == valid(Dimension::fromPixels(0x1p53)));
    for (double sign : {1.0, -1.0})
    {
        CHECK(valid(Dimension::fromPixels(sign)) != valid(Dimension::fromPixels(std::nextafter(sign, 2 * sign))));
        CHECK(valid(Dimension::fromPixels(sign * std::numeric_limits<double>::denorm_min())) !=
              valid(Dimension::fromPixels(0)));
    }
    const Dimension a = valid(Dimension::fromPixels(1.25));
    const Dimension b = valid(Dimension::fromPixels(1.375));
    CHECK(std::round(a.pixels()) == std::round(b.pixels()) && a != b);
}

template <typename Operation> void runTogether(const Operation &operation)
{
    std::array<std::thread, 4> workers;
    std::mutex mutex;
    std::condition_variable start;
    std::size_t ready = 0;
    for (std::thread &worker : workers)
    {
        worker = std::thread(
            [&mutex, &start, &ready, &operation, count = workers.size()]()
            {
                std::unique_lock<std::mutex> lock(mutex);
                ++ready;
                start.notify_all();
                start.wait(lock, [&ready, count]() { return ready == count; });
                lock.unlock();
                operation();
            });
    }
    for (std::thread &worker : workers)
    {
        worker.join();
    }
}

struct Inputs
{
    BinaryInput m_fraction{3, -1076, true};
    BinaryInput m_overflow{1, 1024};
    BinaryInput m_underflow{1, -1075};
    double m_invalid = std::numeric_limits<double>::infinity();
    qint64 m_integer = -2;
};

void checkOperations(const Inputs &input, const Dimension &expected)
{
    Dimension local = valid(Dimension::fromPixels(input.m_integer));
    CHECK(local != expected && local.pixels() == -2);
    local = valid(Dimension::fromPixels(input.m_fraction));
    CHECK(local == expected && local.pixels() == expected.pixels());
    rejected(Dimension::fromPixels(input.m_overflow), DimensionDiagnostics::outOfRange());
    rejected(Dimension::fromPixels(input.m_underflow), DimensionDiagnostics::roundsToZero());
    rejected(Dimension::fromPixels(input.m_invalid), DimensionDiagnostics::nonFinite());
}

void concurrentOperations()
{
    const Inputs shared;
    std::unique_ptr<const Dimension> value =
        std::make_unique<const Dimension>(valid(Dimension::fromPixels(-std::numeric_limits<double>::denorm_min())));
    checkOperations(shared, *value);
    runTogether(
        [&shared, &value]()
        {
            const Inputs independent;
            const Dimension copy = *value;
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
    logicalPixels();
    nonFinite();
    binaryInputs();
    integerInputs();
    exactEquality();
    concurrentOperations();
}
