#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>

namespace x76c::style
{
std::optional<DiagnosticId> DiagnosticId::create(const QString &domain, const QString &code)
{
    const auto valid = [](const QString &text)
    {
        for (QChar character : text)
        {
            if (character.isSpace() || character.category() == QChar::Other_Control)
            {
                return false;
            }
        }
        return !text.isEmpty();
    };
    if (!valid(domain) || !valid(code))
    {
        return std::nullopt;
    }
    return DiagnosticId(detail::ownedArgumentText(domain), detail::ownedArgumentText(code));
}

struct Diagnostic::Data
{
    DiagnosticId m_id;
    DiagnosticSeverity m_severity;
    QString m_message;
    DiagnosticArguments m_arguments;
    DiagnosticContext m_context;
};

std::optional<Diagnostic> Diagnostic::create(const DiagnosticId &id,
                                             DiagnosticSeverity severity,
                                             const QString &message,
                                             const DiagnosticArguments &arguments,
                                             const DiagnosticContext &context)
{
    if ((severity != DiagnosticSeverity::Info && severity != DiagnosticSeverity::Warning &&
         severity != DiagnosticSeverity::Error) ||
        message.trimmed().isEmpty())
    {
        return std::nullopt;
    }
    const DiagnosticContext ownedContext{detail::ownedArgumentText(context.m_subject),
                                         detail::ownedArgumentText(context.m_location),
                                         detail::ownedArgumentText(context.m_additional)};
    return Diagnostic(
        std::make_shared<const Data>(Data{id, severity, detail::ownedArgumentText(message), arguments, ownedContext}));
}

const DiagnosticId &Diagnostic::id() const & noexcept
{
    return m_data->m_id;
}

DiagnosticSeverity Diagnostic::severity() const noexcept
{
    return m_data->m_severity;
}

const QString &Diagnostic::message() const & noexcept
{
    return m_data->m_message;
}

const DiagnosticArguments &Diagnostic::arguments() const & noexcept
{
    return m_data->m_arguments;
}

const DiagnosticContext &Diagnostic::context() const & noexcept
{
    return m_data->m_context;
}

namespace TokenDiagnostics
{
namespace
{
DiagnosticId tokenDiagnosticId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.token"), code).value();
}
} // namespace

DiagnosticId emptyIdentifier()
{
    return tokenDiagnosticId(QStringLiteral("EmptyIdentifier"));
}

DiagnosticId emptySegment()
{
    return tokenDiagnosticId(QStringLiteral("EmptySegment"));
}

DiagnosticId invalidCharacter()
{
    return tokenDiagnosticId(QStringLiteral("InvalidCharacter"));
}

DiagnosticId unrepresentableIdentifier()
{
    return tokenDiagnosticId(QStringLiteral("UnrepresentableIdentifier"));
}
} // namespace TokenDiagnostics
} // namespace x76c::style
