#ifndef X76C_STYLE_BINARYINPUT_H
#define X76C_STYLE_BINARYINPUT_H

#include <QtGlobal>

namespace x76c::style
{
/** 未舍入的二进制输入。绝对值为整数有效数乘以 2 的指定次幂，无须规范化。 */
struct BinaryInput
{
    quint64 m_significand;   ///< 非负整数有效数，零表示显式零。
    int m_exponent;          ///< 二进制指数。
    bool m_negative = false; ///< 为真时取负。
};
} // namespace x76c::style
#endif // X76C_STYLE_BINARYINPUT_H
