#ifndef X76C_STYLE_RAWCOLORCOMPONENTS_H
#define X76C_STYLE_RAWCOLORCOMPONENTS_H

#include <x76c/style/Color.h>

namespace x76c::style::detail
{
// 只比较原始整数和分数字段，不能先校验、约分或量化为颜色等级。
struct RawColorComponents
{
    static bool equal(ColorInteger left, ColorInteger right) noexcept
    {
        return left.m_value == right.m_value;
    }

    static bool equal(const ColorRatio &left, const ColorRatio &right) noexcept
    {
        return equal(left.m_numerator, right.m_numerator) && equal(left.m_denominator, right.m_denominator);
    }
};
} // namespace x76c::style::detail
#endif // X76C_STYLE_RAWCOLORCOMPONENTS_H
