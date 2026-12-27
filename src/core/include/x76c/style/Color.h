#ifndef X76C_STYLE_COLOR_H
#define X76C_STYLE_COLOR_H

#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>

#include <QtGlobal>

#include <optional>
#include <type_traits>

namespace x76c::style
{
namespace detail
{
struct RawColorComponents;
} // namespace detail

namespace ColorDiagnostics
{
/** 分量不符合输入范围。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidComponent();
/** 缺少至少一个 RGB 分量。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingRgb();
/** 输入尚未适配为 sRGB。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId unsupportedSpace();
} // namespace ColorDiagnostics

/** 输入所用的色彩空间，非 sRGB 必须由调用方先行适配。 */
enum class ColorSpace
{
    SRgb,      ///< sRGB。
    DisplayP3, ///< Display P3。
    Other      ///< 其他空间。
};

/** 待校验的非负整数。避免在检查等级范围前截断宽整数或将小数转换为整数。 */
class ColorInteger final
{
public:
    /** 接受至多 64 位的非布尔整数；负值在创建颜色时报错。 */
    template <
        typename T,
        std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= sizeof(quint64), int> = 0>
    ColorInteger(T value) noexcept : m_value(static_cast<quint64>(value))
    {
    }

private:
    friend class Color;
    friend struct detail::RawColorComponents;
    // 负数转为无符号后始终高于所有合法等级。
    quint64 m_value;
};

/** 精确归一化分量。分子和分母须在无符号 32 位范围内，且分子不大于分母。 */
struct ColorRatio
{
    ColorInteger m_numerator;   ///< 分子。
    ColorInteger m_denominator; ///< 非零分母。
};

/** 未校验的颜色输入。RGB 缺项不合法，只有 Alpha 可省略。 */
template <typename T> struct ColorInput
{
    std::optional<T> m_red{};              ///< 红色。
    std::optional<T> m_green{};            ///< 绿色。
    std::optional<T> m_blue{};             ///< 蓝色。
    std::optional<T> m_alpha{};            ///< 不透明度，省略表示完全不透明。
    ColorSpace m_space = ColorSpace::SRgb; ///< 输入色彩空间。
};

/**
 * sRGB 设计值。四个 16 位等级各自独立，不预乘 Alpha。只支持整体替换。
 * 创建时依次检查色彩空间、RGB 完整性和分量范围，失败原因见 ColorDiagnostics。
 * 创建和比较可在独立输入或共享只读输入上并发执行。安全交接后可并发读取和异线程销毁。
 */
class X76C_STYLECORE_EXPORT Color final
{
public:
    /** 读取 0 至 255 的整数等级，精确扩展为原等级的 257 倍。 */
    [[nodiscard]] static Result<Color> from8Bit(const ColorInput<ColorInteger> &input);

    /** 读取 0 至 65535 的整数等级。 */
    [[nodiscard]] static Result<Color> from16Bit(const ColorInput<ColorInteger> &input);

    /** 只接受 [0, 1] 内的有限浮点数。按实际二进制值就近量化，中点取偶。 */
    [[nodiscard]] static Result<Color> fromNormalized(const ColorInput<long double> &input);

    /** 直接从分数就近量化，中点取偶，不经过浮点转换。 */
    [[nodiscard]] static Result<Color> fromRatios(const ColorInput<ColorRatio> &input);

    /** 红色等级。 */
    [[nodiscard]] quint16 red() const noexcept
    {
        return m_red;
    }

    /** 绿色等级。 */
    [[nodiscard]] quint16 green() const noexcept
    {
        return m_green;
    }

    /** 蓝色等级。 */
    [[nodiscard]] quint16 blue() const noexcept
    {
        return m_blue;
    }

    /** 不透明度等级，0 为完全透明，65535 为完全不透明。 */
    [[nodiscard]] quint16 alpha() const noexcept
    {
        return m_alpha;
    }

    /** 逐分量精确比较，完全透明时也比较 RGB。 */
    bool operator==(const Color &other) const noexcept
    {
        return m_red == other.m_red && m_green == other.m_green && m_blue == other.m_blue && m_alpha == other.m_alpha;
    }

    /** 任一等级不同即不等。 */
    bool operator!=(const Color &other) const noexcept
    {
        return !(*this == other);
    }

private:
    template <typename T, typename Validate, typename Quantize>
    static Result<Color> checked(const ColorInput<T> &input, Validate valid, Quantize quantize);
    static Result<Color> fromLevels(const ColorInput<ColorInteger> &input, quint64 upper);

    Color(quint16 red, quint16 green, quint16 blue, quint16 alpha)
        : m_red(red), m_green(green), m_blue(blue), m_alpha(alpha)
    {
    }

    quint16 m_red;
    quint16 m_green;
    quint16 m_blue;
    quint16 m_alpha;
};
} // namespace x76c::style
#endif // X76C_STYLE_COLOR_H
