#include <x76c/style/DiagnosticArguments.h>

#include "DiagnosticReplacement.h"

#include <QVariant>

#include <iterator>
#include <type_traits>
#include <utility>

enum class MaterialMode
{
    Acrylic
};
Q_DECLARE_METATYPE(MaterialMode)

struct Material
{
    operator quint32() const
    {
        return 42;
    }
};
Q_DECLARE_METATYPE(Material)

namespace
{
using namespace diagnosticTest;

template <typename V, typename T, typename = void> constexpr bool CAN_READ = false;

template <typename V, typename T>
constexpr bool CAN_READ<V, T, std::void_t<decltype(std::declval<V>().template getIf<T>())>> = true;

template <typename T>
constexpr bool REJECTED = !std::is_constructible_v<Value, T> && !CAN_READ<Value &, T> && !CAN_READ<const Value &, T> &&
                          !std::is_constructible_v<Entry, QString, T>;

// 即使扩展提供了到包装类型的转换，构造时也不能通过复制构造函数绕过白名单。
struct ImplicitArgument
{
    operator Value() const;
};

static_assert(REJECTED<ImplicitArgument>);
static_assert(!std::is_default_constructible_v<Value>);
static_assert(REJECTED<int> && REJECTED<float> && REJECTED<const char *> && REJECTED<decltype("42")>);
static_assert(REJECTED<Material *> && REJECTED<std::nullptr_t> && REJECTED<MaterialMode> && REJECTED<Material>);
static_assert(REJECTED<QByteArray> && REJECTED<QVariant> && REJECTED<QVariantList>);
static_assert(!CAN_READ<Value &, const quint64> && !CAN_READ<Value &, quint64 &>);
static_assert(std::is_constructible_v<Value, qreal> == std::is_same_v<qreal, double>);
static_assert(std::is_constructible_v<Value, unsigned long> ==
              (std::is_same_v<unsigned long, quint64> || std::is_same_v<unsigned long, quint32>));

template <typename T> void checkExactValue(const T &input, Type expected)
{
    static_assert(std::is_constructible_v<Entry, QString, T>);
    static_assert(std::is_constructible_v<Value, T> && !std::is_convertible_v<T, Value>);
    static_assert(std::is_same_v<decltype(Value(input).type()), Type>);
    static_assert(noexcept(std::declval<const Value &>().type()));
    static_assert(CAN_READ<Value &, T> && CAN_READ<const Value &, T>);
    static_assert(!CAN_READ<Value &&, T> && !CAN_READ<const Value &&, T>);
    Value value(input);
    static_assert(noexcept(value.getIf<T>()) && noexcept(std::as_const(value).getIf<T>()));
    static_assert(std::is_same_v<decltype(value.getIf<T>()), const T *>);
    static_assert(std::is_same_v<decltype(std::as_const(value).getIf<T>()), const T *>);
    const Entry direct(QStringLiteral("direct"), input);
    CHECK(direct.value().type() == expected && direct.value().getIf<T>() && *direct.value().getIf<T>() == input);
    CHECK(Value(input).type() == expected);
    CHECK(value.getIf<T>() && *value.getIf<T>() == input);
    CHECK((value.getIf<bool>() != nullptr) == (expected == Type::Boolean));
    CHECK((value.getIf<quint32>() != nullptr) == (expected == Type::UInt32));
    CHECK((value.getIf<quint64>() != nullptr) == (expected == Type::UInt64));
    CHECK((value.getIf<qint64>() != nullptr) == (expected == Type::Int64));
    CHECK((value.getIf<double>() != nullptr) == (expected == Type::Double));
    CHECK((value.getIf<QString>() != nullptr) == (expected == Type::String));
    CHECK((value.getIf<Unit>() != nullptr) == (expected == Type::InputUnit));
}

void exactValues()
{
    checkExactValue(static_cast<quint32>(Material{}), Type::UInt32);
    checkExactValue(false, Type::Boolean);
    checkExactValue(quint32{42}, Type::UInt32);
    checkExactValue(quint64{42}, Type::UInt64);
    checkExactValue(qint64{42}, Type::Int64);
    checkExactValue(42.0, Type::Double);
    checkExactValue(QStringLiteral("Byte"), Type::String);
    checkExactValue(Unit::Byte, Type::InputUnit);
    checkExactValue(quint32{0}, Type::UInt32);
    checkExactValue(quint64{0}, Type::UInt64);
    checkExactValue(QString{}, Type::String);
}

void ownsBorrowedText()
{
    QChar buffer[]{QChar('a'), QChar(0), QChar(0xd800)};
    const Value text(QString::fromRawData(buffer, 3));
    buffer[0] = QChar('x');
    const QString *stored = text.getIf<QString>();
    CHECK(stored && stored->size() == 3 && stored->at(0) == QChar('a') && stored->at(1).isNull() &&
          stored->at(2).unicode() == 0xd800);
}

template <typename T, typename = void> constexpr bool CAN_BORROW_NAME = false;
template <typename T> constexpr bool CAN_BORROW_NAME<T, std::void_t<decltype(std::declval<T>().name())>> = true;
template <typename T, typename = void> constexpr bool CAN_BORROW_VALUE = false;
template <typename T> constexpr bool CAN_BORROW_VALUE<T, std::void_t<decltype(std::declval<T>().value())>> = true;

Entry borrowedEntry()
{
    QChar name[]{QChar('n'), QChar(0), QChar('1')};
    QChar text[]{QChar('t'), QChar(0), QChar('2')};
    const Entry entry(QString::fromRawData(name, 3), QString::fromRawData(text, 3));
    name[0] = QChar('x');
    text[0] = QChar('y');
    CHECK(entry.name() == QStringLiteral("n\0001"));
    CHECK(equalValue(entry.value(), Value(QStringLiteral("t\0002"))));
    return entry;
}

void independentEntries()
{
    static_assert(!std::is_default_constructible_v<Entry> && !std::is_constructible_v<Entry, QString>);
    static_assert(std::is_same_v<decltype(std::declval<Entry &>().name()), const QString &>);
    static_assert(std::is_same_v<decltype(std::declval<Entry &>().value()), const Value &>);
    static_assert(!CAN_BORROW_NAME<Entry &&> && !CAN_BORROW_NAME<const Entry &&>);
    static_assert(!CAN_BORROW_VALUE<Entry &&> && !CAN_BORROW_VALUE<const Entry &&>);
    const Entry text = borrowedEntry();
    CHECK(equalEntry(text, {QStringLiteral("n\0001"), Value(QStringLiteral("t\0002"))}));
    const Entry entries[]{text, {QStringLiteral("offset"), quint64{42}}, {QString{}, false}};
    CHECK(entries[2].name().isEmpty());
    for (const Entry &source : entries)
    {
        for (const Entry &target : entries)
        {
            checkReplacement(source, target, equalEntry);
        }
    }
}

template <typename T, typename = void> constexpr bool CAN_BORROW_RESULT = false;
template <typename T>
constexpr bool CAN_BORROW_RESULT<T, std::void_t<decltype(std::declval<T>().valueOrNull())>> = true;
template <typename T, typename = void> constexpr bool CAN_BORROW_ERROR = false;
template <typename T> constexpr bool CAN_BORROW_ERROR<T, std::void_t<decltype(std::declval<T>().errorOrNull())>> = true;

template <typename R, typename = void> constexpr bool HAS_SUCCESS_FACTORY = false;
template <typename R>
constexpr bool HAS_SUCCESS_FACTORY<R, std::void_t<decltype(R::success(std::declval<Arguments>()))>> = true;
template <typename R, typename = void> constexpr bool HAS_FAILURE_FACTORY = false;
template <typename R>
constexpr bool HAS_FAILURE_FACTORY<R, std::void_t<decltype(R::failure(std::declval<Error>()))>> = true;

template <typename R> constexpr void checkResultApi()
{
    static_assert(std::is_same_v<decltype(std::declval<R>().hasValue()), bool> &&
                  noexcept(std::declval<R>().hasValue()));
    static_assert(std::is_same_v<decltype(std::declval<R &>().valueOrNull()), const Arguments *>);
    static_assert(std::is_same_v<decltype(std::declval<R &>().errorOrNull()), const Error *>);
    static_assert(noexcept(std::declval<R &>().valueOrNull()) && noexcept(std::declval<R &>().errorOrNull()));
    static_assert(!CAN_BORROW_RESULT<R &&> && !CAN_BORROW_ERROR<R &&>);
}

void checkSuccess(const Result &result, quint64 count)
{
    CHECK(result.valueOrNull() && !result.errorOrNull() && result.hasValue());
    CHECK(result.valueOrNull()->size() == count && result.valueOrNull()->isEmpty() == (count == 0));
}

void batchCreation()
{
    using ListFactory = Result (*)(std::initializer_list<Entry>);
    using VectorFactory = Result (*)(const QVector<Entry> &);
    constexpr ListFactory fromList = &Arguments::create;
    constexpr VectorFactory fromVector = &Arguments::create;
    static_assert(!std::is_default_constructible_v<Result> && !std::is_constructible_v<Result, Arguments> &&
                  !std::is_constructible_v<Result, Error>);
    static_assert(!HAS_SUCCESS_FACTORY<Result> && !HAS_FAILURE_FACTORY<Result>);
    checkResultApi<Result>();
    checkResultApi<const Result>();
    static_assert(std::is_same_v<decltype(Arguments{}.size()), quint64> && noexcept(Arguments{}.size()));
    static_assert(std::is_same_v<decltype(Arguments{}.isEmpty()), bool> && noexcept(Arguments{}.isEmpty()));
    CHECK(Arguments{}.isEmpty() && Arguments{}.size() == 0);
    checkSuccess(Arguments::create({}), 0);
    QVector<Entry> batch;
    checkSuccess(Arguments::create(batch), 0);
    CHECK(Arguments::create({}).hasValue());
    const std::initializer_list<Entry> inputs{{QStringLiteral("offset"), quint64{42}},
                                              {QStringLiteral("Offset"), Value(quint32{0})}};
    for (const Entry &input : inputs)
    {
        batch.append(input);
    }
    checkSuccess(fromList(inputs), 2);
    checkSuccess(fromVector(batch), 2);
}

template <typename T, typename = void> constexpr bool CAN_FIND = false;
template <typename T>
constexpr bool CAN_FIND<T, std::void_t<decltype(std::declval<T>().find(std::declval<const QString &>()))>> = true;

template <typename A> constexpr void checkFindApi()
{
    static_assert(!CAN_FIND<A &&>);
    static_assert(noexcept(std::declval<A &>().find(std::declval<const QString &>())));
    static_assert(std::is_same_v<decltype(std::declval<A &>().find(std::declval<const QString &>())), const Value *>);
}

void strictLookup()
{
    checkFindApi<Arguments>();
    checkFindApi<const Arguments>();
    const QString offset = QStringLiteral("offset");
    const std::initializer_list<Entry> inputs{{offset, quint64{0}},
                                              {QStringLiteral("Offset"), quint64{42}},
                                              {QStringLiteral("inputUnit"), Unit::Byte},
                                              {QStringLiteral("enabled"), false},
                                              {QStringLiteral("text"), QString{}}};
    for (const Result &result : {Arguments::create(inputs), Arguments::create(QVector<Entry>(inputs))})
    {
        checkSuccess(result, 5);
        Arguments arguments = *result.valueOrNull();
        CHECK(!arguments.find(QStringLiteral("OFFSET")) && !arguments.find(QString{}));
        CHECK(arguments.size() == 5);
        for (const Entry &input : inputs)
        {
            const Value *found = arguments.find(input.name());
            CHECK(found && equalValue(*found, input.value()));
        }
        CHECK(!arguments.find(QStringLiteral("inputUnit"))->getIf<quint32>());
    }
    for (const Value &wrong : {Value(quint32{42}), Value(QStringLiteral("42"))})
    {
        const Result result = Arguments::create({{offset, wrong}});
        checkSuccess(result, 1);
        const Value *found = result.valueOrNull()->find(offset);
        CHECK(found && !found->getIf<quint64>() && equalValue(*found, wrong));
    }
}

void checkFailure(const Result &result, Code code, quint64 index)
{
    const Error *error = result.errorOrNull();
    static_assert(noexcept(error->code()) && std::is_same_v<decltype(error->code()), Code>);
    static_assert(noexcept(error->inputIndex()) && std::is_same_v<decltype(error->inputIndex()), quint64>);
    CHECK(error && !result.hasValue() && !result.valueOrNull());
    CHECK(error->code() == code && error->inputIndex() == index);
}

void firstNameError()
{
    const Entry offset(QStringLiteral("offset"), quint64{42});
    const Entry duplicate(QStringLiteral("offset"), false);
    const Entry unit(QStringLiteral("inputUnit"), Unit::Byte);
    const Entry empty(QString{}, QString{});
    const auto verify = [](std::initializer_list<Entry> entries, Code code, quint64 index)
    {
        const Result fromList = Arguments::create(entries);
        const Result fromVector = Arguments::create(QVector<Entry>(entries));
        checkFailure(fromList, code, index);
        checkFailure(fromVector, code, index);
    };
    verify({offset, unit, duplicate}, Code::DuplicateName, 2);
    verify({offset, empty, duplicate}, Code::EmptyName, 1);
    verify({offset, duplicate, empty}, Code::DuplicateName, 1);
    verify({empty, empty}, Code::EmptyName, 0);
    CHECK(!Arguments::create({empty}).hasValue());
    QVector<Entry> batch{offset, unit, duplicate};
    const Result failed = Arguments::create(batch);
    checkFailure(failed, Code::DuplicateName, 2);
    batch[static_cast<int>(failed.errorOrNull()->inputIndex())] = {QStringLiteral("Offset"), false};
    checkSuccess(Arguments::create(batch), 3);
    checkSuccess(Arguments::create({offset, unit, batch.at(2)}), 3);
    checkFailure(failed, Code::DuplicateName, 2);
}

using Iterator = Arguments::const_iterator;
using Traits = std::iterator_traits<Iterator>;
static_assert(std::is_same_v<Traits::iterator_category, std::forward_iterator_tag>);
static_assert(std::is_same_v<Traits::value_type, Entry> && std::is_signed_v<Traits::difference_type>);
static_assert(std::is_same_v<Traits::reference, const Entry &> && std::is_same_v<Traits::pointer, const Entry *>);
static_assert(std::is_same_v<decltype(*std::declval<const Iterator &>()), const Entry &>);
static_assert(std::is_same_v<decltype(std::declval<const Iterator &>().operator->()), const Entry *>);
static_assert(std::is_same_v<decltype(++std::declval<Iterator &>()), Iterator &>);
static_assert(std::is_same_v<decltype(std::declval<Iterator &>()++), Iterator>);

#define CHECK_ITERATOR(member)                                                                                         \
    template <typename A, typename = void> constexpr bool CAN_CALL_##member = false;                                   \
    template <typename A>                                                                                              \
    constexpr bool CAN_CALL_##member<A, std::void_t<decltype(std::declval<A>().member())>> = true;                     \
    static_assert(!CAN_CALL_##member<Arguments &&> && !CAN_CALL_##member<const Arguments &&>);                         \
    static_assert(noexcept(std::declval<Arguments &>().member()) &&                                                    \
                  noexcept(std::declval<const Arguments &>().member()));                                               \
    static_assert(std::is_same_v<decltype(std::declval<Arguments &>().member()), Iterator>);                           \
    static_assert(std::is_same_v<decltype(std::declval<const Arguments &>().member()), Iterator>)

CHECK_ITERATOR(begin);
CHECK_ITERATOR(end);
CHECK_ITERATOR(cbegin);
CHECK_ITERATOR(cend);
#undef CHECK_ITERATOR

template <typename A> void checkEnumeration(A &arguments, std::initializer_list<Entry> expected)
{
    CHECK(arguments.size() == expected.size());
    CHECK(arguments.begin() == arguments.cbegin() && arguments.end() == arguments.cend());
    CHECK(std::distance(arguments.cbegin(), arguments.cend()) == static_cast<std::ptrdiff_t>(expected.size()));
    for (int pass = 0; pass < 2; ++pass)
    {
        quint64 count = 0;
        for (const Entry &entry : arguments)
        {
            const Value *found = arguments.find(entry.name());
            CHECK(found && equalValue(*found, entry.value()));
            ++count;
        }
        CHECK(count == arguments.size());
        for (const Entry &input : expected)
        {
            int matches = 0;
            for (const Entry &entry : arguments)
            {
                if (equalEntry(entry, input))
                {
                    ++matches;
                }
            }
            CHECK(matches == 1);
        }
    }
}

// thirdparty.material.InvalidValue 的扩展契约要求材质名称非空，不限制通用集合中的其他文本。
bool acceptsMaterial(const Arguments &arguments)
{
    const Value *name = arguments.find(QStringLiteral("material"));
    const QString *text = name ? name->getIf<QString>() : nullptr;
    return text && !text->isEmpty();
}

QString display(const Entry &entry)
{
    if (entry.value().type() == Type::String)
    {
        return *entry.value().getIf<QString>();
    }
    return entry.name() + QStringLiteral(": unsupported");
}

void enumerateExtension()
{
    CHECK(Iterator{} == Iterator{});
    Arguments empty;
    checkEnumeration(empty, {});
    const Result blank = Arguments::create({{QStringLiteral("material"), QString{}}});
    checkSuccess(blank, 1);
    CHECK(!acceptsMaterial(empty) && !acceptsMaterial(*blank.valueOrNull()));
    const std::initializer_list<Entry> inputs{{QStringLiteral("material"), QStringLiteral("Acrylic")},
                                              {QStringLiteral("id"), static_cast<quint32>(Material{})},
                                              {QStringLiteral("radius"), -0.5},
                                              {QStringLiteral("enabled"), false},
                                              {QStringLiteral("lowerBound"), qint64{-5}},
                                              {QStringLiteral("offset"), quint64{0}},
                                              {QStringLiteral("inputUnit"), Unit::Utf16CodeUnit}};
    const Result result = Arguments::create(inputs);
    checkSuccess(result, 7);
    Arguments arguments = *result.valueOrNull();
    CHECK(acceptsMaterial(arguments));
    checkEnumeration(arguments, inputs);
    checkEnumeration(*result.valueOrNull(), inputs);
    Iterator first = arguments.begin();
    Iterator second = first;
    CHECK(second++ == first && second != first);
    CHECK(first->name() != second->name() && equalValue(second->value(), (*second).value()));
    CHECK(++first == second);
    for (const Entry &entry : arguments)
    {
        const QString expected = entry.name() == QStringLiteral("material")
                                     ? QStringLiteral("Acrylic")
                                     : entry.name() + QStringLiteral(": unsupported");
        CHECK(display(entry) == expected);
    }
}

Result submitBatch()
{
    QVector<Entry> batch{{QStringLiteral("offset"), quint64{42}}};
    Entry &first = batch[0];
    const Result submitted = Arguments::create(batch);
    first = {QString{}, false};
    checkFailure(Arguments::create(batch), Code::EmptyName, 0);
    checkSuccess(submitted, 1);
    checkEnumeration(*submitted.valueOrNull(), {{QStringLiteral("offset"), quint64{42}}});
    batch.append(borrowedEntry());
    batch[0] = {QStringLiteral("offset"), quint64{42}};
    return Arguments::create(batch);
}

void replaceBatches()
{
    const Result submitted = submitBatch();
    checkSuccess(submitted, 2);
    CHECK(!submitted.valueOrNull()->find(QStringLiteral("n")));
    const Entry offset(QStringLiteral("offset"), quint64{42});
    checkEnumeration(*submitted.valueOrNull(), {offset, {QStringLiteral("n\0001"), QStringLiteral("t\0002")}});
    const Result results[]{
        submitted, Arguments::create({}), Arguments::create({{QString{}, false}}), Arguments::create({offset, offset})};
    static_assert(std::is_nothrow_copy_assignable_v<Error> && std::is_nothrow_move_assignable_v<Error>);
    for (const Result &source : results)
    {
        for (const Result &target : results)
        {
            if (source.hasValue() && target.hasValue())
            {
                checkReplacement(*source.valueOrNull(), *target.valueOrNull(), equalArguments);
            }
            if (!source.hasValue() && !target.hasValue())
            {
                checkReplacement(*source.errorOrNull(), *target.errorOrNull(), equalError);
            }
            checkReplacement(source, target, equalResult);
        }
    }
}
} // namespace

int main()
{
    exactValues();
    ownsBorrowedText();
    forEachValuePair(checkReplacement<Value, decltype(&equalValue)>);
    independentEntries();
    batchCreation();
    strictLookup();
    firstNameError();
    enumerateExtension();
    replaceBatches();
    return 0;
}
