#include <x76c/style/Color.h>

#include <array>
#include <cmath>
#include <condition_variable>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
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
static_assert(!std::is_default_constructible_v<Color>);

Color valid(const Result<Color> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

void rejected(const Result<Color> &result, const DiagnosticId &id)
{
    CHECK(!result.hasValue() && !result.valueOrNull());
    const Diagnostic *reason = result.failureReason();
    CHECK(reason && reason->id() == id && reason->severity() == DiagnosticSeverity::Error);
    CHECK(result.diagnostics().size() == 1 && reason->arguments().size() == 0);
    CHECK(reason->id().domain() == QStringLiteral("x76c.style.color") && !reason->message().isEmpty());
}

static_assert(!std::is_constructible_v<ColorInteger, double>);
static_assert(!std::is_constructible_v<ColorInteger, bool>);

using Levels = std::array<int, 4>;

Levels levels(const Color &color)
{
    return {color.red(), color.green(), color.blue(), color.alpha()};
}

void integerPrecision()
{
    const Levels sample{12345, 23456, 34567, 45678};
    CHECK(levels(valid(Color::from16Bit({12345, 23456, 34567, 45678}))) == sample);
    CHECK(valid(Color::from8Bit({255, 0, 0})).alpha() == 65535);
    for (std::size_t channel = 0; channel < 4; ++channel)
    {
        Levels expected{};
        std::optional<Color> previous;
        for (int n = 0; n <= 65535; ++n)
        {
            expected[channel] = n;
            const Color current = valid(Color::from16Bit({expected[0], expected[1], expected[2], expected[3]}));
            CHECK(levels(current) == expected);
            CHECK(!previous || *previous != current);
            previous = current;
            if (n % 257 == 0)
            {
                Levels bytes{};
                bytes[channel] = n / 257;
                const Color expanded = valid(Color::from8Bit({bytes[0], bytes[1], bytes[2], bytes[3]}));
                CHECK(expanded == current && levels(expanded) == expected);
            }
        }
    }
    rejected(Color::from8Bit({256, 0, 0}), ColorDiagnostics::invalidComponent());
    rejected(Color::from8Bit({0, 0, 0, -1}), ColorDiagnostics::invalidComponent());
}

void normalizedLevels()
{
    const Levels allZero{};
    const Levels allOne{65535, 65535, 65535, 65535};
    CHECK(levels(valid(Color::fromNormalized({0, 0, 0, -0.0}))) == allZero);
    CHECK(levels(valid(Color::fromNormalized({1, 1, 1, 1}))) == allOne);
    const Levels quarters{0, 16384, 49151, 65535};
    CHECK(levels(valid(Color::fromNormalized({0.0, 0.25, 0.75, 1.0}))) == quarters);
    const Color half = valid(Color::fromNormalized({1.0, 0.0, 0.0, 0.5}));
    const Color bytes = valid(Color::from8Bit({255, 0, 0, 128}));
    CHECK(half == valid(Color::from16Bit({65535, 0, 0, 32768})));
    CHECK(bytes.alpha() == 32896 && half != bytes);
    CHECK(valid(Color::fromNormalized({1.0, 0.0, 0.0, 0x1p-18})) == valid(Color::from16Bit({65535, 0, 0, 0})));
    CHECK(valid(Color::fromNormalized({1.0, 0.0, 0.0})).alpha() == 65535);
}

void normalizedBoundaries()
{
    using Limits = std::numeric_limits<double>;
    for (double bad : {-0.1,
                       1.2,
                       -0x1p-18,
                       1.0 + 0x1p-18,
                       -Limits::denorm_min(),
                       std::nextafter(1.0, 2.0),
                       Limits::infinity(),
                       -Limits::infinity(),
                       Limits::quiet_NaN()})
    {
        const DiagnosticId invalid = ColorDiagnostics::invalidComponent();
        rejected(Color::fromNormalized({bad, 0, 0}), invalid);
        rejected(Color::fromNormalized({0, bad, 0}), invalid);
        rejected(Color::fromNormalized({0, 0, bad}), invalid);
        rejected(Color::fromNormalized({0, 0, 0, bad}), invalid);
    }
    // 两个近似值都略小于 32769.5 / 65535，但按各自精度相乘会舍入到中点。
    const long double below = 0x0.8002000200020002p0L;
    const double below64 = 0x1.0004000400040p-1;
    const Levels expected{32769, 32769, 32770, 0};
    CHECK(levels(valid(Color::fromNormalized({below, below64, std::nextafter(below64, 1.0), Limits::denorm_min()}))) ==
          expected);
}

void exactRatios()
{
    const ColorRatio zero{0, 1};
    const ColorRatio one{1, 1};
    const ColorRatio half{1, 2};
    const ColorRatio threeTenths{3, 10};
    const Levels expected{19660, 32768, 0, 65535};
    CHECK(levels(valid(Color::fromRatios({threeTenths, half, zero, one}))) == expected);
    CHECK(valid(Color::fromRatios({one, zero, zero, half})) == valid(Color::fromNormalized({1, 0, 0, 0.5})));
    const quint32 limit = (std::numeric_limits<quint32>::max)();
    const Levels edges{32767, 32768, 65535, 65535};
    CHECK(levels(valid(Color::fromRatios(
              {ColorRatio{limit / 2, limit}, ColorRatio{limit / 2 + 1, limit}, ColorRatio{limit, limit}}))) == edges);
    for (const ColorRatio bad : {ColorRatio{1, 0},
                                 ColorRatio{0, 0},
                                 ColorRatio{-1, 2},
                                 ColorRatio{0, -1},
                                 ColorRatio{limit, limit - 1},
                                 ColorRatio{0, quint64{1} << 32},
                                 ColorRatio{quint64{1} << 32, 1}})
    {
        rejected(Color::fromRatios({one, zero, zero, bad}), ColorDiagnostics::invalidComponent());
    }
}

void integerBounds()
{
    const DiagnosticId invalid = ColorDiagnostics::invalidComponent();
    CHECK(invalid != ColorDiagnostics::missingRgb() && invalid != ColorDiagnostics::unsupportedSpace());
    rejected(Color::from16Bit({65536, 0, 0}), invalid);
    rejected(Color::from16Bit({-1, 0, 0}), invalid);
    rejected(Color::from16Bit({0, 65536, 0}), invalid);
    rejected(Color::from16Bit({0, 0, (std::numeric_limits<quint64>::max)()}), invalid);
    rejected(Color::from16Bit({0, 0, 0, (std::numeric_limits<qint64>::min)()}), invalid);
}

void incompleteOrUnadapted()
{
    const DiagnosticId missing = ColorDiagnostics::missingRgb();
    CHECK(missing.code() == QStringLiteral("MissingRgb"));
    CHECK(ColorDiagnostics::unsupportedSpace().code() == QStringLiteral("UnsupportedSpace"));
    CHECK(ColorDiagnostics::invalidComponent().code() == QStringLiteral("InvalidComponent"));
    rejected(Color::from16Bit({{}, {}, {}, 32768}), missing);
    rejected(Color::from8Bit({{}, 256, 0}), missing);
    rejected(Color::from8Bit({{}, 256, 0, {}, ColorSpace::Other}), ColorDiagnostics::unsupportedSpace());
    rejected(Color::from16Bit({{}, 0, 0}), missing);
    rejected(Color::from16Bit({0, {}, 0}), missing);
    rejected(Color::from16Bit({0, 0, {}}), missing);
    CHECK(missing != ColorDiagnostics::unsupportedSpace());
    rejected(Color::from16Bit({1, 2, 3, 4, ColorSpace::DisplayP3}), ColorDiagnostics::unsupportedSpace());
    rejected(Color::from16Bit({1, 2, 3, 4, ColorSpace::Other}), ColorDiagnostics::unsupportedSpace());
}

void alphaAndReplacement()
{
    const Color red = valid(Color::from16Bit({65535, 0, 0}));
    const Color half = valid(Color::from16Bit({65535, 0, 0, 32768}));
    const Color clear = valid(Color::from16Bit({65535, 0, 0, 0}));
    const Color blue = valid(Color::from16Bit({0, 0, 65535, 0}));
    CHECK(red.alpha() == 65535 && half.alpha() == 32768 && clear.alpha() == 0);
    for (const Color &color : {red, half, clear})
    {
        CHECK(color.red() == 65535 && color.green() == 0 && color.blue() == 0);
    }
    CHECK(red != half && half != clear && clear != blue);
    CHECK(blue == valid(Color::from16Bit({0, 0, 65535, 0})));
    Color current = valid(Color::from16Bit({0, 0, 65535, 32768}));
    current = red;
    CHECK(current == red && current.alpha() == 65535);
    current = valid(Color::from16Bit({65535, 65535, 65535}));
    current = clear;
    CHECK(current == clear);
}

struct Inputs
{
    ColorInput<ColorInteger> m_bytes{255, 0, 128, 0};
    ColorInput<ColorInteger> m_words{65535, 0, 32896, 0};
    ColorInput<long double> m_normalized{1, 0, 0.5, 0};
    ColorInput<ColorRatio> m_ratios{ColorRatio{1, 1}, ColorRatio{0, 1}, ColorRatio{1, 2}, ColorRatio{0, 1}};
    ColorInput<ColorInteger> m_overflow{256, 0, 0};
    ColorInput<ColorInteger> m_partial{{}, {}, {}, 1};
    ColorInput<long double> m_p3{1, 0, 0, 1, ColorSpace::DisplayP3};
};

void checkOperations(const Inputs &inputs, const Color &expected)
{
    Color local = valid(Color::from8Bit(inputs.m_bytes));
    const Levels byteLevels{65535, 0, 32896, 0};
    CHECK(levels(local) == byteLevels && local == valid(Color::from16Bit(inputs.m_words)) && local != expected);
    local = valid(Color::fromNormalized(inputs.m_normalized));
    CHECK(local == expected && levels(local) == levels(expected));
    CHECK(valid(Color::fromRatios(inputs.m_ratios)) == expected);
    rejected(Color::from8Bit(inputs.m_overflow), ColorDiagnostics::invalidComponent());
    rejected(Color::from16Bit(inputs.m_partial), ColorDiagnostics::missingRgb());
    rejected(Color::fromNormalized(inputs.m_p3), ColorDiagnostics::unsupportedSpace());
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

void concurrentOperations()
{
    const Inputs shared;
    std::unique_ptr<const Color> value = std::make_unique<const Color>(valid(Color::fromRatios(shared.m_ratios)));
    checkOperations(shared, *value);
    runTogether(
        [&shared, &value]()
        {
            const Inputs independent;
            const Color copy = *value;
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
    alphaAndReplacement();
    incompleteOrUnadapted();
    integerBounds();
    integerPrecision();
    normalizedLevels();
    normalizedBoundaries();
    exactRatios();
    concurrentOperations();
}
