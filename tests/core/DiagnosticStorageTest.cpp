#include <x76c/style/DiagnosticArguments.h>

#include "DiagnosticReplacement.h"
#include "DiagnosticStorageProbe.h"

namespace
{
using namespace diagnosticTest;

// 同时覆盖左值和右值调用，在候选准备后、完整提交前中断，再重试同一次替换。
// NOLINTBEGIN(bugprone-use-after-move)
template <typename T, typename Equal> void checkInterrupted(const T &original, const T &previous, Equal equal)
{
    for (bool move : {false, true})
    {
        T source(original);
        T target(previous);
        const auto assign = [&source, &target, move]
        {
            if (move)
            {
                target = std::move(source);
            }
            else
            {
                target = source;
            }
        };
        diagnosticProbe::failBeforeCommit = true;
        try
        {
            assign();
            CHECK(false);
        }
        catch (const diagnosticProbe::CopyFailure &)
        {
            diagnosticProbe::failBeforeCommit = false;
        }
        CHECK(equal(target, previous) && equal(source, original));
        assign();
        CHECK(equal(target, original) && equal(source, original));
    }
}

// NOLINTEND(bugprone-use-after-move)

void interruptValueReplacement()
{
    forEachValuePair(checkInterrupted<Value, decltype(&equalValue)>);
    const Entry entries[]{{QStringLiteral("offset"), quint64{42}},
                          {QStringLiteral("mode"), QStringLiteral("Acrylic")},
                          {QString{}, false}};
    for (const Entry &source : entries)
    {
        for (const Entry &target : entries)
        {
            checkInterrupted(source, target, equalEntry);
        }
    }
}

void checkCollectionStorage()
{
    const QString name = QStringLiteral("offset");
    const Result full = Arguments::create({{name, quint64{0}}, {QStringLiteral("unit"), Unit::Byte}});
    CHECK(full.hasValue());
    const Arguments &original = *full.valueOrNull();
    Arguments copy(original);
    // 只有私有存储检查比较地址，确保在非 const 副本上只读访问也不会分离。
    CHECK(copy.begin().operator->() == original.begin().operator->());
    CHECK(copy.find(name) == original.find(name) && !copy.find(QStringLiteral("missing")));
    for (const Entry &entry : copy)
    {
        CHECK(&entry.value() == original.find(entry.name()));
    }
    CHECK(copy.cbegin().operator->() == original.cbegin().operator->());
    const Arguments collections[]{Arguments{}, original};
    for (const Arguments &source : collections)
    {
        for (const Arguments &target : collections)
        {
            checkInterrupted(source, target, equalArguments);
        }
    }
}

void interruptResultReplacement()
{
    const Entry item(QStringLiteral("offset"), quint64{42});
    const Result results[]{Arguments::create({}),
                           Arguments::create({item, {QStringLiteral("text"), QStringLiteral("a")}}),
                           Arguments::create({{QString{}, false}}),
                           Arguments::create({item, item})};
    for (const Result &source : results)
    {
        for (const Result &target : results)
        {
            checkInterrupted(source, target, equalResult);
        }
    }
}

void checkCapacity()
{
    const Entry a(QStringLiteral("a"), true);
    const Entry b(QStringLiteral("b"), false);
    const Entry c(QStringLiteral("c"), quint32{0});
    const Entry d(QStringLiteral("d"), QString{});
    const std::initializer_list<Entry> full{a, b, c};
    for (const Result &result : {Arguments::create(full), Arguments::create(QVector<Entry>(full))})
    {
        CHECK(result.hasValue() && !result.errorOrNull() && result.valueOrNull() && result.valueOrNull()->size() == 3);
    }
    const auto verifyOverflow = [](std::initializer_list<Entry> inputs)
    {
        for (const Result &result : {Arguments::create(inputs), Arguments::create(QVector<Entry>(inputs))})
        {
            CHECK(!result.hasValue() && !result.valueOrNull() && result.errorOrNull());
            CHECK(result.errorOrNull()->code() == DiagnosticArgumentsErrorCode::UnrepresentableCount);
            CHECK(result.errorOrNull()->inputIndex() == 3);
        }
    };
    verifyOverflow({a, b, c, d});
    verifyOverflow({a, a, c, d});
    verifyOverflow({{QString{}, true}, b, c, d});
}
} // namespace

int main()
{
    checkCapacity();
    interruptValueReplacement();
    checkCollectionStorage();
    interruptResultReplacement();
    return 0;
}
