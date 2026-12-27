#include <x76c/style/TokenId.h>

#include <QHashFunctions>

namespace x76c::style
{
TokenId::TokenId(const char *name, QByteArray::size_type length) : m_name(name, length) {}

namespace
{
using detail::TokenSyntax;
using namespace TokenDiagnostics;

Result<TokenId> reject(const DiagnosticId &id,
                       const QString &message,
                       std::initializer_list<DiagnosticArgumentEntry> entries)
{
    const auto arguments = DiagnosticArguments::create(entries);
    return Result<TokenId>::failure(
        Diagnostic::create(id, DiagnosticSeverity::Error, message, *arguments.valueOrNull()).value());
}

#ifdef X76C_TEST_SMALL_STORAGE
constexpr std::size_t CAPACITY = detail::tokenCapacity(QT_VERSION < QT_VERSION_CHECK(6, 0, 0) ? 32 : 24);
#else
constexpr std::size_t CAPACITY = detail::TOKEN_CAPACITY;
#endif

Result<TokenId> tooLong(DiagnosticInputUnit unit, quint64 length)
{
    return reject(unrepresentableIdentifier(),
                  QStringLiteral("Token identifier cannot be represented in full."),
                  {{QStringLiteral("inputUnit"), unit}, {QStringLiteral("inputLength"), length}});
}

Result<TokenId> syntaxFailure(TokenSyntax error, DiagnosticInputUnit unit)
{
    const DiagnosticArgumentEntry input(QStringLiteral("inputUnit"), unit);
    const DiagnosticArgumentEntry offset(QStringLiteral("offset"), static_cast<quint64>(error.m_offset));
    if (error.m_status == TokenSyntax::Invalid)
    {
        return reject(invalidCharacter(),
                      QStringLiteral("Token identifier contains an invalid character."),
                      {input, offset, {QStringLiteral("offendingUnit"), error.m_unit}});
    }
    if (error.m_status == TokenSyntax::Empty)
    {
        return reject(emptyIdentifier(), QStringLiteral("Token identifier is empty."), {input, offset});
    }
    return reject(emptySegment(), QStringLiteral("Token identifier contains an empty segment."), {input, offset});
}
} // namespace

Result<TokenId> TokenId::parse(const QByteArray &bytes)
{
    if (static_cast<std::size_t>(bytes.size()) > CAPACITY)
    {
        return tooLong(DiagnosticInputUnit::Byte, bytes.size());
    }
    const TokenSyntax check = detail::checkTokenSyntax(
        bytes.size(), [data = bytes.constData()](std::size_t i) { return static_cast<unsigned char>(data[i]); });
    if (check.m_status != TokenSyntax::Valid)
    {
        return syntaxFailure(check, DiagnosticInputUnit::Byte);
    }
    return Result<TokenId>::success(TokenId(bytes.constData(), bytes.size()));
}

Result<TokenId> TokenId::parse(const QString &text)
{
    if (static_cast<std::size_t>(text.size()) > CAPACITY)
    {
        return tooLong(DiagnosticInputUnit::Utf16CodeUnit, text.size());
    }
    const TokenSyntax check =
        detail::checkTokenSyntax(text.size(), [data = text.constData()](std::size_t i) { return data[i].unicode(); });
    if (check.m_status != TokenSyntax::Valid)
    {
        return syntaxFailure(check, DiagnosticInputUnit::Utf16CodeUnit);
    }
    return Result<TokenId>::success(TokenId(text.toLatin1().constData(), text.size()));
}

bool TokenId::operator==(const TokenId &other) const noexcept
{
    return m_name == other.m_name;
}

bool TokenId::operator!=(const TokenId &other) const noexcept
{
    return !(*this == other);
}

bool TokenId::operator<(const TokenId &other) const noexcept
{
    return m_name < other.m_name;
}

detail::TokenHash qHash(const TokenId &id, detail::TokenHash seed) noexcept
{
    return ::qHash(id.m_name, seed);
}

QString TokenId::toString() const
{
    return QString::fromLatin1(m_name.constData(), m_name.size());
}

QByteArray TokenId::toByteArray() const
{
    return m_name;
}
} // namespace x76c::style

namespace x76c::style::TokenDiagnostics
{
namespace
{
template <typename T> const T *read(const Diagnostic &report, const QString &name)
{
    const DiagnosticArgumentValue *value = report.arguments().find(name);
    return value ? value->getIf<T>() : nullptr;
}

const DiagnosticInputUnit *matchedUnit(const Diagnostic &report, const DiagnosticId &id, quint64 count)
{
    if (report.id() != id || report.arguments().size() != count)
    {
        return nullptr;
    }
    const DiagnosticInputUnit *unit = read<DiagnosticInputUnit>(report, QStringLiteral("inputUnit"));
    if (!unit || (*unit != DiagnosticInputUnit::Byte && *unit != DiagnosticInputUnit::Utf16CodeUnit))
    {
        return nullptr;
    }
    return unit;
}

std::optional<InsertionDetails> insertion(const Diagnostic &report, const DiagnosticId &id)
{
    const DiagnosticInputUnit *unit = matchedUnit(report, id, 2);
    const quint64 *offset = read<quint64>(report, QStringLiteral("offset"));
    if (!unit || !offset || *offset > detail::TOKEN_CAPACITY)
    {
        return std::nullopt;
    }
    return InsertionDetails{*unit, *offset};
}
} // namespace

std::optional<InsertionDetails> emptyIdentifierDetails(const Diagnostic &report)
{
    const auto details = insertion(report, emptyIdentifier());
    if (details && details->m_offset != 0)
    {
        return std::nullopt;
    }
    return details;
}

std::optional<InsertionDetails> emptySegmentDetails(const Diagnostic &report)
{
    return insertion(report, emptySegment());
}

std::optional<InvalidCharacterDetails> invalidCharacterDetails(const Diagnostic &report)
{
    const DiagnosticInputUnit *unit = matchedUnit(report, invalidCharacter(), 3);
    const quint64 *offset = read<quint64>(report, QStringLiteral("offset"));
    const quint32 *bad = read<quint32>(report, QStringLiteral("offendingUnit"));
    if (!unit || !offset || *offset >= detail::TOKEN_CAPACITY || !bad ||
        *bad > (*unit == DiagnosticInputUnit::Byte ? 0xffu : 0xffffu) || *bad == '.' ||
        detail::isSegmentCharacter(*bad))
    {
        return std::nullopt;
    }
    return InvalidCharacterDetails{*unit, *offset, *bad};
}

std::optional<UnrepresentableIdentifierDetails> unrepresentableIdentifierDetails(const Diagnostic &report)
{
    const DiagnosticInputUnit *unit = matchedUnit(report, unrepresentableIdentifier(), 2);
    const quint64 *length = read<quint64>(report, QStringLiteral("inputLength"));
    if (!unit || !length || *length == 0)
    {
        return std::nullopt;
    }
    return UnrepresentableIdentifierDetails{*unit, *length};
}
} // namespace x76c::style::TokenDiagnostics
