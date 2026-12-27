#ifndef X76C_STYLE_TYPEREGISTRY_H
#define X76C_STYLE_TYPEREGISTRY_H

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Color.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>

#include <QString>

#include <memory>
#include <optional>
#include <type_traits>
#include <variant>

namespace x76c::style
{
namespace TypeDiagnostics
{
/** 命名空间或局部名称为空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidId();
/** 表中没有对应完整标识的定义。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId unknownType();
/** 已知类型不接受这种来源数据。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidInput();
} // namespace TypeDiagnostics

/** 设计类型的完整查找键，不代表类型身份。 */
class TypeId final
{
public:
    /** 复制两个非空字段，不做裁剪或规范化。空字段报告 TypeDiagnostics::invalidId()。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT Result<TypeId> create(const QString &nameSpace,
                                                                     const QString &localName);

    /** 取得命名空间原文。 */
    [[nodiscard]] QString nameSpace() const
    {
        return m_nameSpace;
    }

    /** 取得局部名称原文。 */
    [[nodiscard]] QString localName() const
    {
        return m_localName;
    }

    /** 逐字段区分大小写比较。 */
    bool operator==(const TypeId &other) const noexcept
    {
        return m_nameSpace == other.m_nameSpace && m_localName == other.m_localName;
    }

    /** 任一字段不同即不等。 */
    bool operator!=(const TypeId &other) const noexcept
    {
        return !(*this == other);
    }

    /** 复制或移动均保留完整源标识。 */
    TypeId(const TypeId &) = default;
    /** 整体替换标识。 */
    TypeId &operator=(const TypeId &) = default;

private:
    friend class DesignType;

    TypeId(const QString &nameSpace, const QString &localName)
        : m_nameSpace(nameSpace.constData(), nameSpace.size()), m_localName(localName.constData(), localName.size())
    {
    }

    QString m_nameSpace;
    QString m_localName;
};

class DesignValue;

/**
 * 可复制的不可变设计类型定义，不借用注册表。可并发解析独立或共享只读输入。
 * 不匹配的输入种类报告 TypeDiagnostics::invalidInput()，内容非法则保留对应内置规则的诊断。
 */
class DesignType final
{
public:
    /** 返回查找此定义所用的完整标识。 */
    [[nodiscard]] TypeId id() const
    {
        return m_id;
    }

    /** 按定义确认身份。同一内置种类跨表一致，不比较名称或地址。 */
    [[nodiscard]] bool sameIdentity(const DesignType &other) const noexcept
    {
        return m_kind == other.m_kind;
    }

    /** 按当前定义解析数值。只接受 double 或至多 64 位的非布尔整数，不先转为浮点数。
     * 尺寸按逻辑像素、时长按毫秒解释，保留对应类型的失败原因。其他类型报告 TypeDiagnostics::invalidInput()。 */
    template <typename T, detail::EnableBinaryNumber<T> = 0>
    [[nodiscard]] Result<DesignValue> parseNumber(T input) const;
    /** 解析尚未舍入的二进制数，范围及舍入规则同 Dimension 和 Duration。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignValue> parseNumber(BinaryInput input) const;
    /** 按 Color::from8Bit 校验并解析；非颜色定义报告 TypeDiagnostics::invalidInput()。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignValue> parse8Bit(const ColorInput<ColorInteger> &input) const;
    /** 同 parse8Bit，但接受 16 位等级。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignValue> parse16Bit(const ColorInput<ColorInteger> &input) const;
    /** 按 Color::fromNormalized 校验并量化；仅接受颜色定义。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignValue> parseNormalized(const ColorInput<long double> &input) const;
    /** 按 Color::fromRatios 直接量化精确分数；仅接受颜色定义。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignValue> parseRatios(const ColorInput<ColorRatio> &input) const;

private:
    template <typename T>
    Result<DesignValue> parseColor(const ColorInput<T> &input, Result<Color> (*parse)(const ColorInput<T> &)) const;
    template <typename T> Result<DesignValue> checked(const Result<T> &result) const;
    template <typename T> Result<DesignValue> quantity(T input) const;
    X76C_STYLECORE_EXPORT Result<DesignValue> parseDouble(double input) const;
    friend class TypeRegistry;
    enum class Kind
    {
        Color,
        Dimension,
        Duration
    };
    DesignType(Kind kind, const QString &name);
    Kind m_kind;
    TypeId m_id;
};

/** 通过定义校验的设计值，持有实际定义。安全交接后可并发读取和异线程销毁。 */
class DesignValue final
{
public:
    /** 取得解析时的定义，不依赖原表。 */
    [[nodiscard]] DesignType type() const
    {
        return m_type;
    }

    /** 仅内置颜色返回副本，不匹配时返回空。 */
    [[nodiscard]] std::optional<Color> asColor() const
    {
        return read<Color>();
    }

    /** 仅内置尺寸返回副本，不匹配时返回空。 */
    [[nodiscard]] std::optional<Dimension> asDimension() const
    {
        return read<Dimension>();
    }

    /** 仅内置时长返回副本，不匹配时返回空。 */
    [[nodiscard]] std::optional<Duration> asDuration() const
    {
        return read<Duration>();
    }

    /** 先确认身份一致，再按类型规则精确比较。 */
    bool operator==(const DesignValue &other) const
    {
        return m_type.sameIdentity(other.m_type) && m_value == other.m_value;
    }

    /** 类型身份或值不同均不等。 */
    bool operator!=(const DesignValue &other) const
    {
        return !(*this == other);
    }

private:
    friend class DesignType;

    template <typename T> DesignValue(const DesignType &type, const T &value) : m_type(type), m_value(value) {}

    template <typename T> std::optional<T> read() const
    {
        if (const T *value = std::get_if<T>(&m_value))
        {
            return *value;
        }
        return std::nullopt;
    }

    DesignType m_type;
    std::variant<Color, Dimension, Duration> m_value;
};

template <typename T, detail::EnableBinaryNumber<T>> Result<DesignValue> DesignType::parseNumber(T input) const
{
    if constexpr (std::is_same_v<T, double>)
    {
        return parseDouble(input);
    }
    else
    {
        return parseNumber(detail::integerInput(input));
    }
}

/** 只读类型注册表。可并发查找，构建另一份表不改变已有定义。 */
class TypeRegistry final
{
public:
    /** 独立构建含 x76c.style 下 Color、Dimension 和 Duration 的表。 */
    X76C_STYLECORE_EXPORT TypeRegistry();
    /** 复制或移动共享原表，源表仍可用。 */
    TypeRegistry(const TypeRegistry &) = default;
    /** 改为共享另一份表，不改写原表。 */
    TypeRegistry &operator=(const TypeRegistry &) = default;
    /** 只按完整标识查找，找不到时报告 TypeDiagnostics::unknownType()。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignType> find(const TypeId &id) const;

private:
    struct Data;
    std::shared_ptr<const Data> m_data;
};
} // namespace x76c::style
#endif // X76C_STYLE_TYPEREGISTRY_H
