#include <x76c/style/Color.h>

#include <cmath>
#include <limits>

namespace x76c::style
{
namespace
{
template <typename T> quint16 nearestLevel(quint16 lower, T value, T midpoint)
{
    const bool up = value > midpoint || (value == midpoint && lower % 2 != 0);
    return static_cast<quint16>(lower + up);
}

quint16 normalizedLevel(long double x)
{
    const quint16 lower = static_cast<quint16>(x * 65535);
    // 乘法单独舍入可能把中点附近的值误判为中点。只对差值舍入，保留真实方向。
    const long double delta = std::fma(x, 65535.0L, -(lower + 0.5L));
    return nearestLevel(lower, delta, 0.0L);
}

DiagnosticId colorId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.color"), code).value();
}

Result<Color> failure(const DiagnosticId &id, const QString &message)
{
    return Result<Color>::failure(Diagnostic::create(id, DiagnosticSeverity::Error, message).value());
}
} // namespace

DiagnosticId ColorDiagnostics::invalidComponent()
{
    return colorId(QStringLiteral("InvalidComponent"));
}

DiagnosticId ColorDiagnostics::missingRgb()
{
    return colorId(QStringLiteral("MissingRgb"));
}

DiagnosticId ColorDiagnostics::unsupportedSpace()
{
    return colorId(QStringLiteral("UnsupportedSpace"));
}

template <typename T, typename Validate, typename Quantize>
Result<Color> Color::checked(const ColorInput<T> &input, Validate valid, Quantize quantize)
{
    if (input.m_space != ColorSpace::SRgb)
    {
        return failure(ColorDiagnostics::unsupportedSpace(), QStringLiteral("Convert the input to sRGB first."));
    }
    if (!input.m_red || !input.m_green || !input.m_blue)
    {
        return failure(ColorDiagnostics::missingRgb(), QStringLiteral("All three RGB components are required."));
    }
    if (!valid(*input.m_red) || !valid(*input.m_green) || !valid(*input.m_blue) ||
        (input.m_alpha && !valid(*input.m_alpha)))
    {
        return failure(ColorDiagnostics::invalidComponent(),
                       QStringLiteral("Invalid RGBA component for the specified encoding."));
    }
    const quint16 alpha = input.m_alpha ? quantize(*input.m_alpha) : 65535;
    return Result<Color>::success(
        Color(quantize(*input.m_red), quantize(*input.m_green), quantize(*input.m_blue), alpha));
}

Result<Color> Color::fromLevels(const ColorInput<ColorInteger> &input, quint64 upper)
{
    return checked(
        input,
        [upper](ColorInteger n) { return n.m_value <= upper; },
        [scale = 65535 / upper](ColorInteger n) { return static_cast<quint16>(n.m_value * scale); });
}

Result<Color> Color::from8Bit(const ColorInput<ColorInteger> &input)
{
    return fromLevels(input, 255);
}

Result<Color> Color::from16Bit(const ColorInput<ColorInteger> &input)
{
    return fromLevels(input, 65535);
}

Result<Color> Color::fromNormalized(const ColorInput<long double> &input)
{
    return checked(input, [](long double x) { return std::isfinite(x) && x >= 0 && x <= 1; }, normalizedLevel);
}

Result<Color> Color::fromRatios(const ColorInput<ColorRatio> &input)
{
    const auto valid = [](ColorRatio ratio)
    {
        const quint64 denominator = ratio.m_denominator.m_value;
        return denominator != 0 && denominator <= (std::numeric_limits<quint32>::max)() &&
               ratio.m_numerator.m_value <= denominator;
    };
    const auto quantize = [](ColorRatio ratio)
    {
        // 校验后乘积至多 48 位，余数翻倍也不会溢出。
        const quint64 scaled = ratio.m_numerator.m_value * 65535;
        const quint64 denominator = ratio.m_denominator.m_value;
        const quint64 lower = scaled / denominator;
        const quint64 twiceRemainder = 2 * (scaled % denominator);
        return nearestLevel(static_cast<quint16>(lower), twiceRemainder, denominator);
    };
    return checked(input, valid, quantize);
}
} // namespace x76c::style
