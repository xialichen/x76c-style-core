#ifndef X76C_STYLE_TYPES_BINARY64_H
#define X76C_STYLE_TYPES_BINARY64_H

#include <x76c/style/BinaryInput.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <variant>

namespace x76c::style::detail
{
enum class BinaryError
{
    OutOfRange,
    RoundsToZero
};
using BinaryResult = std::variant<double, BinaryError>;

inline BinaryResult binary64(BinaryInput input)
{
    using Limits = std::numeric_limits<double>;
    static_assert(Limits::is_iec559 && Limits::digits == 53 && Limits::max_exponent == 1024);
    quint64 bits = input.m_significand;
    if (bits == 0)
    {
        return input.m_negative ? -0.0 : 0.0;
    }
    qint64 exponent = input.m_exponent;
    while (bits < (1ULL << 63))
    {
        bits <<= 1;
        --exponent;
    }
    constexpr int normalShift = 64 - Limits::digits;
    // 最高位对齐后，最大有限值的低 11 位为零，其余位全为一。舍入前比较。
    constexpr int maxExponent = Limits::max_exponent - 64;
    constexpr quint64 maxBits = (std::numeric_limits<quint64>::max)() << normalShift;
    if (exponent > maxExponent || (exponent == maxExponent && bits > maxBits))
    {
        return BinaryError::OutOfRange;
    }
    // 次正规数按最小间距 2^-1074 舍入。单独处理舍弃全部 64 位的区间，避免越界移位。
    constexpr int minExponent = Limits::min_exponent - Limits::digits;
    if (exponent <= minExponent - 64)
    {
        if (exponent < minExponent - 64 || bits == (1ULL << 63))
        {
            return BinaryError::RoundsToZero;
        }
        return input.m_negative ? -Limits::denorm_min() : Limits::denorm_min();
    }
    const int shift = (std::max)(normalShift, minExponent - static_cast<int>(exponent));
    quint64 retained = bits >> shift;
    const quint64 midpoint = 1ULL << (shift - 1);
    const quint64 remainder = bits & (2 * midpoint - 1);
    if (remainder > midpoint || (remainder == midpoint && retained % 2 != 0))
    {
        ++retained;
    }
    // 进位最多得到 2^53，转换与缩放均已精确，无需依赖当前舍入模式。
    const double value = std::ldexp(static_cast<double>(retained), static_cast<int>(exponent + shift));
    return input.m_negative ? -value : value;
}
} // namespace x76c::style::detail
#endif // X76C_STYLE_TYPES_BINARY64_H
