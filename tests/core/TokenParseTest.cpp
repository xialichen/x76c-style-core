#include <x76c/style/TokenId.h>

#include "DiagnosticReplacement.h"

#ifdef X76C_TEST_SMALL_STORAGE
#include <QHash>
#endif

#include <limits>
#include <type_traits>
#include <utility>

namespace
{
using namespace x76c::style;
using Parsed = Result<TokenId>;
static_assert(std::is_same_v<decltype(TokenId::parse(QString{})), Parsed>);
static_assert(std::is_same_v<decltype(TokenId::parse(QByteArray{})), Parsed>);

using Unit = DiagnosticInputUnit;
namespace td = TokenDiagnostics;

template <typename T> T argument(const Diagnostic &report, const QString &name)
{
    const auto *entry = report.arguments().find(name);
    CHECK(entry && entry->getIf<T>());
    return *entry->getIf<T>();
}

Diagnostic failure(const Parsed &result, const DiagnosticId &id, Unit unit)
{
    CHECK(!result.hasValue() && !result.valueOrNull());
    CHECK(result.diagnostics().size() == 1 && result.failureReason() == &result.diagnostics().first());
    const Diagnostic &report = *result.failureReason();
    CHECK(report.id() == id && report.severity() == DiagnosticSeverity::Error);
    CHECK(!report.message().isEmpty() && !report.message().contains(QStringLiteral("marker")));
    CHECK(report.context().m_subject.isNull() && report.context().m_location.isNull() &&
          report.context().m_additional.isNull());
    CHECK(argument<Unit>(report, QStringLiteral("inputUnit")) == unit);
    return report;
}

void syntax(
    const Parsed &result, Unit unit, const DiagnosticId &id, quint64 offset, std::optional<quint32> offending = {})
{
    const Diagnostic report = failure(result, id, unit);
    CHECK(report.arguments().size() == (offending ? 3u : 2u));
    CHECK(argument<quint64>(report, QStringLiteral("offset")) == offset);
    if (offending)
    {
        const auto details = td::invalidCharacterDetails(report);
        CHECK(details && details->m_inputUnit == unit && details->m_offset == offset &&
              details->m_offendingUnit == *offending);
        CHECK(argument<quint32>(report, QStringLiteral("offendingUnit")) == *offending);
    }
    else
    {
        const auto details =
            id == td::emptyIdentifier() ? td::emptyIdentifierDetails(report) : td::emptySegmentDetails(report);
        CHECK(details && details->m_inputUnit == unit && details->m_offset == offset);
    }
}

void both(QByteArray bytes, const DiagnosticId &id, quint64 offset, std::optional<quint32> offending = {})
{
    const Parsed text = TokenId::parse(QString::fromLatin1(bytes.constData(), bytes.size()));
    const Parsed raw = TokenId::parse(bytes);
    bytes.clear();
    syntax(text, Unit::Utf16CodeUnit, id, offset, offending);
    syntax(raw, Unit::Byte, id, offset, offending);
}

#ifdef X76C_TEST_SMALL_STORAGE
void capacity()
{
    const TokenId prefix = X76C_TOKEN_ID("abc");
    QHash<TokenId, int> values{{prefix, 1}};
    for (const QByteArray &name : {QByteArray("abcd"), QByteArray(".abc"), QByteArray(100000, '!')})
    {
        for (Unit unit : {Unit::Byte, Unit::Utf16CodeUnit})
        {
            const Parsed result = unit == Unit::Byte ? TokenId::parse(name) : TokenId::parse(QString::fromLatin1(name));
            if (const TokenId *key = result.valueOrNull())
            {
                values[*key] = 2;
            }
            CHECK(values.size() == 1 && values.value(prefix) == 1);
            const Diagnostic report = failure(result, td::unrepresentableIdentifier(), unit);
            CHECK(report.arguments().size() == 2);
            const auto details = td::unrepresentableIdentifierDetails(report);
            CHECK(details && details->m_inputUnit == unit &&
                  details->m_inputLength == static_cast<quint64>(name.size()));
            CHECK(argument<quint64>(report, QStringLiteral("inputLength")) == static_cast<quint64>(name.size()));
        }
    }
    both(".ab", td::emptySegment(), 0);
    const Parsed a = TokenId::parse(QByteArray("a.b"));
    const Parsed b = TokenId::parse(QStringLiteral("a.b"));
    CHECK(a.value().toString() == QStringLiteral("a.b") && b.value().toByteArray() == "a.b");
}
#else
Diagnostic external(const DiagnosticId &id, std::initializer_list<DiagnosticArgumentEntry> entries)
{
    const auto args = DiagnosticArguments::create(entries);
    CHECK(args.hasValue());
    return Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("External report."), *args.valueOrNull())
        .value();
}

void malformed()
{
    using Entry = DiagnosticArgumentEntry;
    const Entry unit(QStringLiteral("inputUnit"), Unit::Byte);
    const Entry invalidUnit(QStringLiteral("inputUnit"), static_cast<Unit>(42));
    const Entry zero(QStringLiteral("offset"), quint64{0});
    const Entry bad(QStringLiteral("offendingUnit"), quint32{0});
    const Entry length(QStringLiteral("inputLength"), quint64{42});
    const auto foreign = [](const DiagnosticId &id)
    { return DiagnosticId::create(QStringLiteral("extension"), id.code()).value(); };
    const DiagnosticId empty = td::emptyIdentifier();
    const DiagnosticId segment = td::emptySegment();
    const DiagnosticId invalid = td::invalidCharacter();
    const DiagnosticId large = td::unrepresentableIdentifier();
    CHECK(!td::emptyIdentifierDetails(external(foreign(empty), {unit, zero})));
    CHECK(!td::emptySegmentDetails(external(foreign(segment), {unit, zero})));
    CHECK(!td::invalidCharacterDetails(external(foreign(invalid), {unit, zero, bad})));
    CHECK(!td::unrepresentableIdentifierDetails(external(foreign(large), {unit, length})));
    CHECK(!td::emptySegmentDetails(external(empty, {unit, zero})));
    CHECK(!td::emptySegmentDetails(external(segment, {})));
    CHECK(!td::emptySegmentDetails(external(segment, {unit, {QStringLiteral("Offset"), quint64{0}}})));
    CHECK(!td::emptySegmentDetails(external(segment, {unit, {QStringLiteral("offset"), quint32{0}}})));
    CHECK(!td::emptyIdentifierDetails(external(empty, {zero})));
    CHECK(!td::invalidCharacterDetails(external(invalid, {unit, zero})));
    CHECK(!td::invalidCharacterDetails(external(invalid, {unit, zero, {QStringLiteral("offendingUnit"), quint64{0}}})));
    CHECK(!td::unrepresentableIdentifierDetails(external(large, {unit, zero})));
    CHECK(!td::emptyIdentifierDetails(external(empty, {unit, {QStringLiteral("offset"), quint64{1}}})));
    CHECK(!td::emptySegmentDetails(external(segment, {unit, zero, bad})));
    CHECK(!td::emptySegmentDetails(external(segment, {invalidUnit, zero})));
    CHECK(!td::invalidCharacterDetails(external(invalid, {invalidUnit, zero, bad})));
    CHECK(!td::unrepresentableIdentifierDetails(external(large, {invalidUnit, length})));
    CHECK(!td::unrepresentableIdentifierDetails(external(large, {unit, {QStringLiteral("inputLength"), quint64{0}}})));
    for (quint32 value : {256u, 65u, 46u})
    {
        CHECK(!td::invalidCharacterDetails(external(invalid, {unit, zero, {QStringLiteral("offendingUnit"), value}})));
    }
    const Entry pastEnd(QStringLiteral("offset"), (std::numeric_limits<quint64>::max)());
    CHECK(!td::emptySegmentDetails(external(segment, {unit, pastEnd})));
    CHECK(!td::invalidCharacterDetails(external(invalid, {unit, pastEnd, bad})));
    const Entry text(QStringLiteral("inputUnit"), Unit::Utf16CodeUnit);
    CHECK(!td::invalidCharacterDetails(
        external(invalid, {text, zero, {QStringLiteral("offendingUnit"), quint32{65536}}})));
}

void rawUnits()
{
    syntax(TokenId::parse(QStringLiteral("a\u00e9")), Unit::Utf16CodeUnit, td::invalidCharacter(), 1, 0xe9);
    const QChar emoji[] = {QChar('a'), QChar('.'), QChar(0xd83d), QChar(0xde00)};
    syntax(TokenId::parse(QString(emoji, 4)), Unit::Utf16CodeUnit, td::invalidCharacter(), 2, 0xd83d);
    syntax(TokenId::parse(QByteArray("a.\xf0\x9f\x98\x80", 6)), Unit::Byte, td::invalidCharacter(), 2, 0xf0);
    syntax(TokenId::parse(QString(1, QChar(0xd800))), Unit::Utf16CodeUnit, td::invalidCharacter(), 0, 0xd800);
    syntax(TokenId::parse(QByteArray("\xff", 1)), Unit::Byte, td::invalidCharacter(), 0, 0xff);
}

void firstError()
{
    both("", td::emptyIdentifier(), 0);
    for (const QByteArray &name : {QByteArray(".a"), QByteArray(".color")})
    {
        both(name, td::emptySegment(), 0);
    }
    both("a.", td::emptySegment(), 2);
    both("a..b", td::emptySegment(), 2);
    both("color.", td::emptySegment(), 6);
    both("color..primary", td::emptySegment(), 6);
    both("a.b..c", td::emptySegment(), 4);
    both("a b", td::invalidCharacter(), 1, ' ');
    both(" a", td::invalidCharacter(), 0, ' ');
    both("a\nb", td::invalidCharacter(), 1, '\n');
    both(QByteArray("a\0b", 3), td::invalidCharacter(), 1, 0);
    both(QByteArray("\0", 1), td::invalidCharacter(), 0, 0);
    both(QByteArray("a\xc3\xa9", 3), td::invalidCharacter(), 1, 0xc3);
    const char buffer[] = {'o', 'k', '!'};
    const Parsed ok = TokenId::parse(QByteArray(buffer, 2));
    CHECK(ok.value().toByteArray() == "ok");
    both(QByteArray(buffer, 3), td::invalidCharacter(), 2, '!');
    const QByteArray segment(1024, 'x');
    for (const Parsed &parsed : {TokenId::parse(segment), TokenId::parse(QString::fromLatin1(segment))})
    {
        CHECK(parsed.hasValue() && parsed.value().toByteArray() == segment);
    }
    const QByteArray tail = QByteArray("a.").repeated(50000) + "marker";
    both("color..pri mary." + tail, td::emptySegment(), 6);
    both("color pri..mary." + tail, td::invalidCharacter(), 5, ' ');
    for (const Parsed &longName : {TokenId::parse(tail), TokenId::parse(QString::fromLatin1(tail))})
    {
        CHECK(longName.value().toByteArray() == tail);
    }
    both(tail + " ", td::invalidCharacter(), tail.size(), ' ');
}

void roundTrip(const QByteArray &name, const TokenId &literal)
{
    const QString text = QString::fromLatin1(name);
    QByteArray exportedBytes;
    QString exportedText;
    for (const Parsed &result : {TokenId::parse(name), TokenId::parse(text)})
    {
        CHECK(result.hasValue() && !result.failureReason() && result.diagnostics().isEmpty());
        const TokenId &id = result.value();
        CHECK(id.toString() == text && id.toByteArray() == literal.toByteArray());
        exportedBytes = id.toByteArray();
        exportedText = id.toString();
        const Parsed bytes = TokenId::parse(exportedBytes);
        const Parsed string = TokenId::parse(exportedText);
        CHECK(bytes.value().toByteArray() == name && string.value().toString() == text);
    }
    CHECK(exportedBytes == name && exportedText == text);
}

void borrowedInput()
{
    const auto results = []
    {
        QByteArray bytes("color.primary");
        QString text = QStringLiteral("color.primary");
        const Parsed a = TokenId::parse(QByteArray::fromRawData(bytes.data(), bytes.size()));
        const Parsed b = TokenId::parse(QString::fromRawData(text.data(), text.size()));
        bytes.fill('x');
        text.fill(QLatin1Char('x'));
        return std::make_pair(a, b);
    }();
    for (const Parsed &result : {results.first, results.second})
    {
        const TokenId &id = result.value();
        id.toByteArray().fill('z');
        id.toString().fill(QLatin1Char('z'));
        CHECK(id.toByteArray() == "color.primary" && id.toString() == QStringLiteral("color.primary"));
    }
}
#endif
} // namespace

int main()
{
#ifdef X76C_TEST_SMALL_STORAGE
    capacity();
#else
    roundTrip("accent", X76C_TOKEN_ID("accent"));
    roundTrip("color.primary", X76C_TOKEN_ID("color.primary"));
    roundTrip("Color.primary", X76C_TOKEN_ID("Color.primary"));
    roundTrip("2xl.a-b_C.500", X76C_TOKEN_ID("2xl.a-b_C.500"));
    borrowedInput();
    firstError();
    rawUnits();
    malformed();
#endif
}
