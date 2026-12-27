#include <x76c/style/Result.h>

#include "DiagnosticReplacement.h"

#include <QSemaphore>

#include <algorithm>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>

namespace
{
using namespace x76c::style;
using Reports = QVector<Diagnostic>;

template <typename R> using Value = decltype(std::declval<R>().value());
template <typename R> using Pointer = decltype(std::declval<R>().valueOrNull());
template <typename R> using Reason = decltype(std::declval<R>().failureReason());
template <typename R> using Diagnostics = decltype(std::declval<R>().diagnostics());
template <typename R> using Take = decltype(std::declval<R>().takeValue());
template <typename R> using NoReason = decltype(R::failure());
template <typename R> using BatchOnly = decltype(R::failure(Reports{}));
template <typename R> using Nonempty = decltype(R::failure(Reports{std::declval<Diagnostic>()}));
template <typename R> using NoValue = decltype(R::success());

template <template <typename> class Expression, typename R, typename = void> constexpr bool VALID = false;
template <template <typename> class Expression, typename R>
constexpr bool VALID<Expression, R, std::void_t<Expression<R>>> = true;

template <typename R, typename T> constexpr bool readOnly()
{
    static_assert(!VALID<Take, R &> && !VALID<Take, R &&>);
    static_assert(!VALID<Value, R &&> && !VALID<Pointer, R &&> && !VALID<Reason, R &&> && !VALID<Diagnostics, R &&>);
    static_assert(std::is_same_v<decltype(std::declval<R>().hasValue()), bool>);
    static_assert(std::is_same_v<Value<R &>, const T &>);
    static_assert(std::is_same_v<Pointer<R &>, const T *>);
    static_assert(std::is_same_v<Reason<R &>, const Diagnostic *>);
    static_assert(std::is_same_v<Diagnostics<R &>, const Reports &>);
    return noexcept(std::declval<R &>().hasValue()) && noexcept(std::declval<R &>().value()) &&
           noexcept(std::declval<R &>().valueOrNull()) && noexcept(std::declval<R &>().failureReason()) &&
           noexcept(std::declval<R &>().diagnostics());
}

using Number = Result<int>;
static_assert(readOnly<Number, int>() && readOnly<const Number, int>());
static_assert(!std::is_default_constructible_v<Number> && !std::is_constructible_v<Number, int, Reports>);
static_assert(!std::is_constructible_v<Number, Diagnostic, Reports> && !std::is_constructible_v<Number, int>);
static_assert(!VALID<NoReason, Number> && !VALID<BatchOnly, Number> && !VALID<Nonempty, Number> &&
              !VALID<NoValue, Number>);

DiagnosticArguments subjectArguments(const QString &subject)
{
    const auto arguments = DiagnosticArguments::create({{QStringLiteral("subject"), subject}});
    CHECK(arguments.hasValue());
    return *arguments.valueOrNull();
}

Diagnostic report(DiagnosticSeverity severity, const QString &subject)
{
    const QString code =
        severity == DiagnosticSeverity::Error ? QStringLiteral("MissingReference") : QStringLiteral("Extra");
    const DiagnosticId id = DiagnosticId::create(QStringLiteral("extension"), code).value();
    const DiagnosticArguments arguments = subjectArguments(subject);
    return Diagnostic::create(id, severity, QStringLiteral("Check reference."), arguments).value();
}

bool matches(const Diagnostic &actual, const Diagnostic &expected)
{
    return actual.id() == expected.id() && actual.severity() == expected.severity() &&
           diagnosticTest::equalArguments(actual.arguments(), expected.arguments());
}

void checkReports(const Reports &actual, const Reports &expected)
{
    CHECK(actual.size() == expected.size());
    for (const Diagnostic &item : expected)
    {
        CHECK(std::count_if(actual.cbegin(),
                            actual.cend(),
                            [&item](const Diagnostic &entry) { return matches(entry, item); }) == 1);
    }
}

void checkSuccess()
{
    const Diagnostic info = report(DiagnosticSeverity::Info, QStringLiteral("first"));
    const Diagnostic warning = report(DiagnosticSeverity::Warning, QStringLiteral("second"));
    Reports input{info, warning};
    Diagnostic &alias = input[0];
    const Result<int> result = Result<int>::success(42, input);
    alias = warning;
    CHECK(result.hasValue() && result.value() == 42 && !result.failureReason());
    checkReports(result.diagnostics(), {info, warning});
}

void checkBatchValue()
{
    const Diagnostic info = report(DiagnosticSeverity::Info, QStringLiteral("original"));
    Reports input{info};
    Diagnostic &alias = input.first();
    const Result<Reports> result = Result<Reports>::success(input, input);
    alias = report(DiagnosticSeverity::Warning, QStringLiteral("changed"));
    checkReports(result.value(), {info});
    checkReports(result.diagnostics(), {info});
}

Diagnostic savedReason()
{
    QString buffer = QStringLiteral("button.background");
    const QString subject = QString::fromRawData(buffer.data(), buffer.size());
    const DiagnosticId id =
        DiagnosticId::create(QStringLiteral("extension"), QStringLiteral("MissingReference")).value();
    const DiagnosticArguments arguments = subjectArguments(subject);
    const DiagnosticContext context{subject, QStringLiteral("theme:12"), {}};
    const auto reason =
        Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Check reference."), arguments, context);
    CHECK(reason);
    const Result<int> failure = Result<int>::failure(*reason);
    CHECK(failure.failureReason());
    const Diagnostic saved(*failure.failureReason());
    buffer.fill(QChar('x'));
    return saved;
}

void checkFailure()
{
    using Batch = Result<Reports>;
    std::optional<Batch> operation;
    CHECK(!operation);
    const Diagnostic first = report(DiagnosticSeverity::Error, QStringLiteral("button.background"));
    const Diagnostic saved = savedReason();
    CHECK(matches(saved, first) && saved.message() == first.message());
    CHECK(saved.context().m_subject == QStringLiteral("button.background") &&
          saved.context().m_location == QStringLiteral("theme:12"));
    const Diagnostic second = report(DiagnosticSeverity::Error, QStringLiteral("input.border"));
    const Diagnostic warning = report(DiagnosticSeverity::Warning, QStringLiteral("extra"));
    for (const Batch &failure : {Batch::failure(first), Batch::failure(first, {})})
    {
        CHECK(!failure.hasValue() && !failure.valueOrNull());
        CHECK(failure.failureReason() && matches(*failure.failureReason(), first));
        checkReports(failure.diagnostics(), {first});
    }
    for (bool selectFirst : {true, false})
    {
        const Diagnostic &reason = selectFirst ? first : second;
        Reports extra{warning, selectFirst ? second : first};
        Diagnostic &alias = extra[1];
        operation = Batch::failure(reason, extra);
        alias = warning;
        CHECK(operation && !operation->hasValue() && !operation->valueOrNull());
        CHECK(operation->failureReason() && matches(*operation->failureReason(), reason));
        checkReports(operation->diagnostics(), {first, second, warning});
    }
    CHECK(!Batch::failure(first).hasValue() && Batch::success({}).hasValue());
}

struct CopyError
{
};

struct Payload
{
    explicit Payload(int number) : m_number(number) {}

    Payload(const Payload &other) : m_number(other.m_number)
    {
        ++m_copies;
        if (m_number < 0)
        {
            throw CopyError{};
        }
    }

    static inline int m_copies = 0;
    const int m_number;
};

using Outcome = Result<Payload>;
static_assert(readOnly<Outcome, Payload>() && readOnly<const Outcome, Payload>());
static_assert(!std::is_default_constructible_v<Payload> && !std::is_copy_assignable_v<Payload>);

bool sameOutcome(const Outcome &actual, const Outcome &expected)
{
    checkReports(actual.diagnostics(), expected.diagnostics());
    if (expected.hasValue())
    {
        return actual.hasValue() && !actual.failureReason() && actual.valueOrNull() == &actual.value() &&
               actual.value().m_number == expected.value().m_number;
    }
    return !actual.hasValue() && !actual.valueOrNull() && actual.failureReason() &&
           matches(*actual.failureReason(), *expected.failureReason());
}

void checkReplacement()
{
    const Diagnostic warning = report(DiagnosticSeverity::Warning, QStringLiteral("extra"));
    const Diagnostic first = report(DiagnosticSeverity::Error, QStringLiteral("first"));
    const Diagnostic second = report(DiagnosticSeverity::Error, QStringLiteral("second"));
    const Diagnostic info = report(DiagnosticSeverity::Info, QStringLiteral("notice"));
    const Outcome plain = Outcome::success(Payload(5));
    CHECK(plain.hasValue() && plain.value().m_number == 5 && !plain.failureReason() && plain.diagnostics().isEmpty());
    for (const Outcome &source :
         {Outcome::success(Payload(7), {info, warning}), Outcome::failure(first, {second, warning})})
    {
        for (Outcome target : {Outcome::success(Payload(9), {warning}), Outcome::failure(second, {warning})})
        {
            const Outcome before(target);
            if (source.hasValue())
            {
                checkReports(source.diagnostics(), {info, warning});
            }
            target = target;
            CHECK(sameOutcome(target, before));
            try
            {
                target = Outcome::success(Payload(-1), {info});
                CHECK(false);
            }
            catch (const CopyError &)
            {
                CHECK(sameOutcome(target, before));
            }
            const int copies = Payload::m_copies;
            target = source;
            CHECK(sameOutcome(target, source) && Payload::m_copies == copies);
            if (target.hasValue())
            {
                // 显式复制后仍可重新借用原结果。
                const Payload saved(target.value()); // NOLINT(performance-unnecessary-copy-initialization)
                CHECK(saved.m_number == 7 && sameOutcome(target, source));
            }
            diagnosticTest::checkReplacement(source, before, sameOutcome);
        }
    }
}

void checkHandoff(bool success)
{
    using SharedValue = std::shared_ptr<const int>;
    using Snapshot = Result<SharedValue>;
    const Diagnostic reason = report(DiagnosticSeverity::Error, QStringLiteral("missing"));
    const Diagnostic warning = report(DiagnosticSeverity::Warning, QStringLiteral("extra"));
    int releases = 0;
    std::thread::id lastOwner;
    const auto release = [&releases, &lastOwner](const int *value)
    {
        ++releases;
        lastOwner = std::this_thread::get_id();
        delete value;
    };
    Snapshot original = success ? Snapshot::success(SharedValue(new int(42), release), {warning})
                                : Snapshot::failure(reason, {warning});
    QSemaphore start;
    QSemaphore replaced;
    const auto read = [&start, &replaced, success, reason, warning](const Snapshot &copy)
    {
        start.acquire();
        for (int pass = 0; pass < 2; ++pass)
        {
            if (success)
            {
                CHECK(copy.hasValue() && *copy.value() == 42 && !copy.failureReason());
                checkReports(copy.diagnostics(), {warning});
            }
            else
            {
                CHECK(!copy.hasValue() && !copy.valueOrNull() && copy.failureReason() &&
                      matches(*copy.failureReason(), reason));
                checkReports(copy.diagnostics(), {reason, warning});
            }
            if (pass == 0)
            {
                replaced.acquire();
            }
        }
    };
    std::thread left(read, original);
    std::thread right(read, original);
    const std::thread::id first = left.get_id();
    const std::thread::id second = right.get_id();
    start.release(2);
    original = Snapshot::failure(reason);
    replaced.release(2);
    left.join();
    right.join();
    if (success)
    {
        CHECK(releases == 1 && (lastOwner == first || lastOwner == second));
    }
}

void checkCopyableTags()
{
    const auto none = Result<std::nullopt_t>::success(std::nullopt);
    const auto inPlace = Result<std::in_place_t>::success(std::in_place);
    CHECK(none.hasValue() && none.valueOrNull());
    CHECK(inPlace.hasValue() && inPlace.valueOrNull());
}

// 仅在本项内部检查共享存储释放，不把 Qt 的分离状态作为调用者契约。
void checkFailureRelease()
{
    const Diagnostic reason = report(DiagnosticSeverity::Error, QStringLiteral("missing"));
    const Diagnostic warning = report(DiagnosticSeverity::Warning, QStringLiteral("extra"));
    Reports witness;
    int releases = 0;
    std::thread::id lastOwner;
    QSemaphore ready;
    std::thread worker;
    {
        const Number result = Number::failure(reason, {warning});
        witness = result.diagnostics();
        const auto release = [&](const Number *last)
        {
            CHECK(!witness.isDetached());
            delete last;
            CHECK(witness.isDetached());
            ++releases;
            lastOwner = std::this_thread::get_id();
        };
        std::unique_ptr<const Number, decltype(release)> copy(new Number(result), release);
        worker = std::thread(
            [&ready, holder = std::move(copy)]() mutable
            {
                ready.acquire();
                CHECK(holder->failureReason() && holder->diagnostics().size() == 2);
                holder.reset();
            });
    }
    const std::thread::id expected = worker.get_id();
    ready.release();
    worker.join();
    CHECK(releases == 1 && lastOwner == expected);
}

void checkEmptyValue()
{
    const Result<Reports> result = Result<Reports>::success({});
    CHECK(result.hasValue() && result.value().isEmpty());
    CHECK(result.valueOrNull() == &result.value());
    CHECK(!result.failureReason() && result.diagnostics().isEmpty());
}
} // namespace

int main()
{
    checkCopyableTags();
    checkEmptyValue();
    checkFailureRelease();
    checkSuccess();
    checkBatchValue();
    checkFailure();
    checkReplacement();
    checkHandoff(true);
    checkHandoff(false);
}
