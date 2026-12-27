#ifndef X76C_STYLE_BINARYINPUT_H
#define X76C_STYLE_BINARYINPUT_H

#include <QtGlobal>

#include <type_traits>

namespace x76c::style
{
/** 未舍入的二进制输入。绝对值为整数有效数乘以 2 的指定次幂，无须规范化。 */
struct BinaryInput
{
    quint64 m_significand;   ///< 非负整数有效数，零表示显式零。
    int m_exponent;          ///< 二进制指数。
    bool m_negative = false; ///< 为真时取负。
};

namespace detail
{
template <typename T>
inline constexpr bool isBinaryInteger =
    std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= sizeof(quint64);

template <typename T> using EnableBinaryNumber = std::enable_if_t<std::is_same_v<T, double> || isBinaryInteger<T>, int>;

template <typename T> constexpr BinaryInput integerInput(T value) noexcept
{
    static_assert(isBinaryInteger<T>);
    if constexpr (std::is_signed_v<T>)
    {
        if (value < 0)
        {
            // 不直接对最小有符号整数取负。
            return BinaryInput{static_cast<quint64>(-(value + 1)) + 1, 0, true};
        }
    }
    return BinaryInput{static_cast<quint64>(value), 0};
}
} // namespace detail
} // namespace x76c::style
#endif // X76C_STYLE_BINARYINPUT_H
