#include <x76c/style/Dimension.h>

#include "Binary64.h"

#include <cmath>

namespace x76c::style
{
namespace
{
DiagnosticId dimensionId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.dimension"), code).value();
}

Result<Dimension> failure(const DiagnosticId &id, const QString &message)
{
    return Result<Dimension>::failure(Diagnostic::create(id, DiagnosticSeverity::Error, message).value());
}
} // namespace

DiagnosticId DimensionDiagnostics::nonFinite()
{
    return dimensionId(QStringLiteral("NonFinite"));
}

DiagnosticId DimensionDiagnostics::outOfRange()
{
    return dimensionId(QStringLiteral("OutOfRange"));
}

DiagnosticId DimensionDiagnostics::roundsToZero()
{
    return dimensionId(QStringLiteral("RoundsToZero"));
}

Result<Dimension> Dimension::fromDouble(double pixels)
{
    if (!std::isfinite(pixels))
    {
        return failure(DimensionDiagnostics::nonFinite(), QStringLiteral("A dimension must be finite."));
    }
    return Result<Dimension>::success(Dimension(pixels));
}

Result<Dimension> Dimension::fromPixels(BinaryInput input)
{
    const detail::BinaryResult result = detail::binary64(input);
    if (const double *pixels = std::get_if<double>(&result))
    {
        return Result<Dimension>::success(Dimension(*pixels));
    }
    if (std::get<detail::BinaryError>(result) == detail::BinaryError::RoundsToZero)
    {
        return failure(DimensionDiagnostics::roundsToZero(), QStringLiteral("Nonzero dimension would round to zero."));
    }
    return failure(DimensionDiagnostics::outOfRange(), QStringLiteral("Dimension exceeds the finite binary64 range."));
}
} // namespace x76c::style
