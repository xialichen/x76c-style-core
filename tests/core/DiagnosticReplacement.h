#ifndef X76C_TESTS_DIAGNOSTIC_REPLACEMENT_H
#define X76C_TESTS_DIAGNOSTIC_REPLACEMENT_H

#include <x76c/style/DiagnosticArguments.h>

#include <cstdio>
#include <cstdlib>
#include <utility>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                       \
            std::exit(EXIT_FAILURE);                                                                                   \
        }                                                                                                              \
    } while (false)

namespace diagnosticTest
{
using namespace x76c::style;
using Value = DiagnosticArgumentValue;
using Arguments = DiagnosticArguments;
using Result = DiagnosticArgumentsCreationResult;
using Error = DiagnosticArgumentsCreationError;
using Code = DiagnosticArgumentsErrorCode;
using Entry = DiagnosticArgumentEntry;
using Type = DiagnosticArgumentType;
using Unit = DiagnosticInputUnit;

template <typename T> bool sameValue(const Value &left, const Value &right)
{
    const T *a = left.getIf<T>();
    const T *b = right.getIf<T>();
    return a && b && *a == *b;
}

inline bool equalValue(const Value &left, const Value &right)
{
    return left.type() == right.type() &&
           (sameValue<bool>(left, right) || sameValue<quint32>(left, right) || sameValue<quint64>(left, right) ||
            sameValue<qint64>(left, right) || sameValue<double>(left, right) || sameValue<QString>(left, right) ||
            sameValue<Unit>(left, right));
}

inline bool equalEntry(const Entry &left, const Entry &right)
{
    return left.name() == right.name() && equalValue(left.value(), right.value());
}

inline bool equalArguments(const Arguments &left, const Arguments &right)
{
    if (left.size() != right.size())
    {
        return false;
    }
    for (const Entry &entry : right)
    {
        const Value *value = left.find(entry.name());
        if (!value || !equalValue(*value, entry.value()))
        {
            return false;
        }
    }
    return true;
}

inline bool equalError(const Error &left, const Error &right)
{
    return left.code() == right.code() && left.inputIndex() == right.inputIndex();
}

inline bool equalResult(const Result &left, const Result &right)
{
    if (right.hasValue())
    {
        return left.hasValue() && !left.errorOrNull() && left.valueOrNull() &&
               equalArguments(*left.valueOrNull(), *right.valueOrNull());
    }
    return !left.hasValue() && !left.valueOrNull() && left.errorOrNull() &&
           equalError(*left.errorOrNull(), *right.errorOrNull());
}

template <typename Check> void forEachValuePair(Check check)
{
    const Value sources[]{Value(true),
                          Value(quint32{1}),
                          Value(quint64{1} << 40),
                          Value(qint64{-1}),
                          Value(0.25),
                          Value(QStringLiteral("source")),
                          Value(Unit::Byte)};
    const Value targets[]{Value(false),
                          Value(quint32{2}),
                          Value(quint64{0}),
                          Value(qint64{2}),
                          Value(-1.5),
                          Value(QStringLiteral("target")),
                          Value(Unit::Utf16CodeUnit)};
    for (const Value &source : sources)
    {
        for (const Value &target : targets)
        {
            check(source, target, equalValue);
        }
    }
}

// ADR 0140、0149 要求右值操作后重新借用源对象，不能通过提前保存借用验证。
// NOLINTBEGIN(bugprone-use-after-move)
template <typename T, typename Equal> void checkReplacement(const T &original, const T &other, Equal equal)
{
    T source(original);
    T copied(source);
    T moved(std::move(source));
    CHECK(equal(source, original) && equal(copied, original) && equal(moved, original));
    copied = other;
    moved = other;
    CHECK(equal(copied, other) && equal(moved, other) && equal(source, original));
    copied = source;
    moved = std::move(source);
    CHECK(equal(source, original) && equal(copied, original) && equal(moved, original));
    copied = other;
    moved = other;
    source = std::move(source);
    CHECK(equal(source, original));
}

// NOLINTEND(bugprone-use-after-move)

} // namespace diagnosticTest

#endif // X76C_TESTS_DIAGNOSTIC_REPLACEMENT_H
