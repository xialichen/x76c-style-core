#ifndef X76C_STYLE_DURATION_H
#define X76C_STYLE_DURATION_H

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>

#include <QtGlobal>

#include <type_traits>

namespace x76c::style
{
namespace DurationDiagnostics
{
/** 输入为 NaN 或正负无穷大。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId nonFinite();
/** 原值超出 binary64 有限范围。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId outOfRange();
/** 非零输入就近舍入后将变成零。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId roundsToZero();
} // namespace DurationDiagnostics

/**
 * 有符号毫秒间隔或相对偏移，只支持整体替换。零、负数和小数均无特殊含义。
 * 非有限、原值越界或非零输入舍入到零时返回失败，原因见 DurationDiagnostics。
 * 可对独立或共享只读输入并发创建与比较。安全交接后可并发读取，在任意线程销毁。
 */
class X76C_STYLECORE_EXPORT Duration final
{
public:
    /** 接受有限的 double 或至多 64 位的非布尔整数。整数直接按原值舍入，不先转换为浮点数。 */
    template <typename T,
              std::enable_if_t<std::is_same_v<T, double> ||
                                   (std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= sizeof(quint64)),
                               int> = 0>
    [[nodiscard]] static Result<Duration> fromMilliseconds(T milliseconds)
    {
        if constexpr (std::is_same_v<T, double>)
        {
            return fromDouble(milliseconds);
        }
        else
        {
            return fromMilliseconds(detail::integerInput(milliseconds));
        }
    }

    /** 先检查精确毫秒值的范围，再就近舍入到 binary64，中点取偶。保留非零次正规数。 */
    [[nodiscard]] static Result<Duration> fromMilliseconds(BinaryInput input);

    /** 返回毫秒原值。播放速度、减少动态效果偏好和计时器取整均由消费者处理。 */
    [[nodiscard]] double milliseconds() const noexcept
    {
        return m_milliseconds;
    }

    /** 精确比较最终毫秒值，正负零相等。 */
    bool operator==(const Duration &other) const noexcept
    {
        return m_milliseconds == other.m_milliseconds;
    }

    /** 比较时不按计时器精度取整，也不使用容差。 */
    bool operator!=(const Duration &other) const noexcept
    {
        return !(*this == other);
    }

private:
    static Result<Duration> fromDouble(double milliseconds);

    explicit Duration(double milliseconds) : m_milliseconds(milliseconds) {}

    double m_milliseconds;
};
} // namespace x76c::style
#endif // X76C_STYLE_DURATION_H
