#include <x76c/style/Duration.h>

#include "Binary64.h"

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Result.h>

#include <QString>

#include <cmath>
#include <variant>

namespace x76c::style
{
namespace
{
DiagnosticId durationId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.duration"), code).value();
}

Result<Duration> failure(const DiagnosticId &id, const QString &message)
{
    return Result<Duration>::failure(Diagnostic::create(id, DiagnosticSeverity::Error, message).value());
}
} // namespace

DiagnosticId DurationDiagnostics::nonFinite()
{
    return durationId(QStringLiteral("NonFinite"));
}

DiagnosticId DurationDiagnostics::outOfRange()
{
    return durationId(QStringLiteral("OutOfRange"));
}

DiagnosticId DurationDiagnostics::roundsToZero()
{
    return durationId(QStringLiteral("RoundsToZero"));
}

Result<Duration> Duration::fromDouble(double milliseconds)
{
    if (!std::isfinite(milliseconds))
    {
        return failure(DurationDiagnostics::nonFinite(), QStringLiteral("A duration must be finite."));
    }
    return Result<Duration>::success(Duration(milliseconds));
}

Result<Duration> Duration::fromMilliseconds(BinaryInput input)
{
    const detail::BinaryResult result = detail::binary64(input);
    if (const double *milliseconds = std::get_if<double>(&result))
    {
        return Result<Duration>::success(Duration(*milliseconds));
    }
    if (std::get<detail::BinaryError>(result) == detail::BinaryError::RoundsToZero)
    {
        return failure(DurationDiagnostics::roundsToZero(), QStringLiteral("Nonzero duration would round to zero."));
    }
    return failure(DurationDiagnostics::outOfRange(), QStringLiteral("Duration exceeds the finite binary64 range."));
}
} // namespace x76c::style
