#include <x76c/style/TokenId.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <vector>

// 仅在独立的 glibc 测量进程中计数，覆盖动态 Qt 和标准库的普通堆分配请求。
#ifdef __GLIBC__
namespace
{
thread_local std::size_t allocationCount = 0;
}

extern "C" void *__libc_malloc(std::size_t) noexcept;
extern "C" void *__libc_calloc(std::size_t, std::size_t) noexcept;
extern "C" void *__libc_realloc(void *, std::size_t) noexcept;

extern "C" void *malloc(std::size_t size) noexcept
{
    ++allocationCount;
    return __libc_malloc(size);
}

extern "C" void *calloc(std::size_t count, std::size_t size) noexcept
{
    ++allocationCount;
    return __libc_calloc(count, size);
}

extern "C" void *realloc(void *data, std::size_t size) noexcept
{
    ++allocationCount;
    return __libc_realloc(data, size);
}
#endif

namespace
{
using namespace x76c::style;
using Parsed = Result<TokenId>;
using Clock = std::chrono::steady_clock;
constexpr int BATCH = 4096;

template <typename Setup, typename Run> void measure(const char *name, int count, Setup setup, Run run)
{
    std::array<double, 31> times{};
    setup();
    run();
    for (double &time : times)
    {
        setup();
        const auto start = Clock::now();
        run();
        time = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
    }
    std::sort(times.begin(), times.end());
    std::printf("%-20s %4d %10.0f ns", name, count, times[times.size() / 2]);
#ifdef __GLIBC__
    setup();
    allocationCount = 0;
    run();
    std::printf(" %zu allocations", allocationCount);
#endif
    std::puts("");
}
} // namespace

int main()
{
    const QByteArray bytes("color.primary");
    const QString text = QString::fromLatin1(bytes);
    const QByteArray invalid("color..primary");
    const QString invalidText = QString::fromLatin1(invalid);
    const TokenId id = X76C_TOKEN_ID("color.primary");
    const Parsed failure = TokenId::parse(invalid);
    const Diagnostic &reason = *failure.failureReason();
    const QVector<Diagnostic> warnings{
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example"), QStringLiteral("Warn")).value(),
                           DiagnosticSeverity::Warning,
                           QStringLiteral("Example warning."))
            .value()};
    const Parsed original = Parsed::success(id);
    std::vector<Parsed> results;
    results.reserve(BATCH);
    const auto fill = [&results](int count, auto create)
    {
        for (int i = 0; i < count; ++i)
        {
            results.push_back(create());
        }
    };
    const auto createResults = [&](const char *name, int count, auto create)
    { measure(name, count, [&results] { results.clear(); }, [&] { fill(count, create); }); };
    for (int count : {1, BATCH})
    {
        createResults("parse bytes", count, [&] { return TokenId::parse(bytes); });
        createResults("parse text", count, [&] { return TokenId::parse(text); });
        createResults("invalid bytes", count, [&] { return TokenId::parse(invalid); });
        createResults("invalid text", count, [&] { return TokenId::parse(invalidText); });
    }
    const auto success = [&] { return Parsed::success(id); };
    createResults("success", BATCH, success);
    createResults("success warning", BATCH, [&] { return Parsed::success(id, warnings); });
    createResults("failure", BATCH, [&] { return Parsed::failure(reason); });
    createResults("copy", BATCH, [&]() -> const Parsed & { return original; });
    const auto clear = [&results] { results.clear(); };
    measure("release copy", BATCH, [&] { results.assign(BATCH, original); }, clear);
    measure(
        "release last",
        BATCH,
        [&]
        {
            results.clear();
            fill(BATCH, success);
        },
        clear);
}
