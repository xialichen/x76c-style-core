#ifndef X76C_STYLE_DIMENSION_H
#define X76C_STYLE_DIMENSION_H

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>

#include <QtGlobal>

#include <type_traits>

namespace x76c::style
{
namespace DimensionDiagnostics
{
/** 输入为 NaN 或无穷大。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId nonFinite();
/** 原值超出 binary64 有限范围。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId outOfRange();
/** 非零输入就近舍入后将变成零。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId roundsToZero();
} // namespace DimensionDiagnostics

/**
 * 设备无关的有符号长度，只支持整体替换。零、负数和小数均无特殊含义。
 * 非有限、原值越界或非零输入舍入到零时返回失败，原因见 DimensionDiagnostics。
 * 创建和比较可对独立输入或共享只读输入并发执行。安全交接后可并发读取和异线程销毁。
 */
class X76C_STYLECORE_EXPORT Dimension final
{
public:
    /** 接受有限的 double 或至多 64 位的非布尔整数。整数直接按原值舍入，不先转换为浮点数。 */
    template <typename T,
              std::enable_if_t<std::is_same_v<T, double> ||
                                   (std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= sizeof(quint64)),
                               int> = 0>
    [[nodiscard]] static Result<Dimension> fromPixels(T pixels)
    {
        if constexpr (std::is_same_v<T, double>)
        {
            return fromDouble(pixels);
        }
        else
        {
            if constexpr (std::is_signed_v<T>)
            {
                if (pixels < 0)
                {
                    // 不直接对最小有符号整数取负。
                    return fromPixels(BinaryInput{static_cast<quint64>(-(pixels + 1)) + 1, 0, true});
                }
            }
            return fromPixels(BinaryInput{static_cast<quint64>(pixels), 0});
        }
    }

    /** 以逻辑像素为单位就近舍入到 binary64，中点取偶。 */
    [[nodiscard]] static Result<Dimension> fromPixels(BinaryInput input);

    /** 返回逻辑像素值。设备缩放、取整和具体用途的限制由消费者处理。 */
    [[nodiscard]] double pixels() const noexcept
    {
        return m_pixels;
    }

    /** 精确比较最终数值，正负零相等。 */
    bool operator==(const Dimension &other) const noexcept
    {
        return m_pixels == other.m_pixels;
    }

    /** 不使用容差或像素对齐后的结果。 */
    bool operator!=(const Dimension &other) const noexcept
    {
        return !(*this == other);
    }

private:
    static Result<Dimension> fromDouble(double pixels);

    explicit Dimension(double pixels) : m_pixels(pixels) {}

    double m_pixels;
};
} // namespace x76c::style
#endif // X76C_STYLE_DIMENSION_H
