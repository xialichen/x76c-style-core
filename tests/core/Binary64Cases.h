#ifndef X76C_TESTS_BINARY64CASES_H
#define X76C_TESTS_BINARY64CASES_H

#include <x76c/style/BinaryInput.h>

#include <QtGlobal>

#include <cmath>
#include <initializer_list>
#include <limits>

namespace x76c::style::tests
{
// DIM-13～16：只给出精确原值与预期结果，设计类型各自检查公开的创建、读取和诊断入口。
template <typename Accepted, typename Overflow, typename Underflow>
void binary64Cases(Accepted accepted, Overflow overflow, Underflow underflow)
{
    using Limits = std::numeric_limits<double>;
    constexpr quint64 unit = 1ULL << 54;
    constexpr quint64 largest = 0xfffffffffffff800ULL; // M = largest × 2^960
    constexpr quint64 half = 1ULL << 63;               // m/2 = half × 2^-1138
    constexpr int extreme = (std::numeric_limits<int>::min)();
    for (bool negative : {false, true})
    {
        const double sign = negative ? -1.0 : 1.0;
        const double tiny = sign * Limits::denorm_min();
        const double maximum = sign * (Limits::max)();

        accepted(BinaryInput{unit + 1, -54, negative}, sign);
        accepted(BinaryInput{unit + 2, -54, negative}, sign);
        accepted(BinaryInput{unit + 3, -54, negative}, sign * std::nextafter(1.0, 2.0));
        accepted(BinaryInput{unit / 2 + 1, 0, negative}, sign * 9007199254740992.0);
        accepted(BinaryInput{unit / 2 + 3, 0, negative}, sign * 9007199254740996.0);
        accepted(BinaryInput{(std::numeric_limits<quint64>::max)(), 0, negative}, sign * 0x1p64);

        accepted(BinaryInput{largest - 1, 960, negative}, maximum);
        accepted(BinaryInput{largest, 960, negative}, maximum);
        overflow(BinaryInput{largest + 1, 960, negative});
        overflow(BinaryInput{1, 1024, negative});
        overflow(BinaryInput{1, (std::numeric_limits<int>::max)(), negative});

        accepted(BinaryInput{0, extreme, negative}, 0.0);
        underflow(BinaryInput{1, extreme, negative});
        underflow(BinaryInput{1, -1076, negative});
        underflow(BinaryInput{half - 1, -1138, negative});
        underflow(BinaryInput{1, -1075, negative});
        accepted(BinaryInput{half + 1, -1138, negative}, tiny);
        accepted(BinaryInput{3, -1076, negative}, tiny);
        accepted(BinaryInput{1, -1074, negative}, tiny);
        accepted(BinaryInput{3, -1075, negative}, 2 * tiny);
        accepted(BinaryInput{5, -1075, negative}, 2 * tiny);
        accepted(BinaryInput{(1ULL << 53) - 1, -1075, negative}, sign * (Limits::min)());
    }
}
} // namespace x76c::style::tests
#endif // X76C_TESTS_BINARY64CASES_H
