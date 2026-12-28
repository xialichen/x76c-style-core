#ifndef X76C_STYLE_TYPEREGISTRY_H
#define X76C_STYLE_TYPEREGISTRY_H

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Color.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>

#include <QByteArray>
#include <QString>
#include <QVector>

#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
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
/** 构建时完整标识已被占用。必需参数 namespace 和 localName 均为 QString，分别保留命名空间和局部名称原文。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId duplicateId();
/** 自定义定义缺少必需的回调或完整字面解析入口。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidDefinition();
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
class TokenDefinition;

/** 字面输入的检查结果。成功值仅表示通过检查，不是完整设计值。 */
using InputValidation = Result<std::monostate>;

/**
 * 可复制的不可变设计类型定义，不借用注册表。可并发解析独立或共享只读输入。
 * 不匹配的输入种类报告 TypeDiagnostics::invalidInput()，内容非法则保留对应定义的诊断。
 */
class DesignType final
{
public:
    /**
     * 创建独立的自定义定义，不自动注册。parse 或 equal 为空时报告 TypeDiagnostics::invalidDefinition()。
     * parse 借用 Input，须校验并返回完整、可复制的 Value 或失败诊断；equal 只比较同一定义的值。
     * merge 可省略或传空，表示整体替换；否则按下层、上层顺序借用输入，返回可独立使用的原始输入或失败诊断。
     * 字面输入检查使用完整解析。如需单独检查已提供的字段，请使用 customWithValidation()。
     * 所有回调须支持独立及共享只读输入的并发调用；回调异常原样传播，不代替可预期失败。
     * 定义持有回调。提供者须保证捕获的依赖有效、值及嵌套数据稳定，支持并发读取和任意线程清理。
     */
    template <typename Input, typename Value>
    [[nodiscard]] static Result<DesignType> custom(
        const TypeId &id,
        std::function<Result<Value>(const Input &)> parse,
        std::function<bool(const Value &, const Value &)> equal,
        std::function<Result<Input>(const Input &, const Input &)> merge = {})
    {
        return customWithValidation<Input, Value>(id, std::move(parse), std::move(equal), std::move(merge), {});
    }

    /**
     * 与 custom() 的输入、生命期和并发约束相同，另可提供局部检查规则。
     * validate 须检查已提供的字段并决定是否允许缺项；传空时按完整解析检查。
     */
    template <typename Input, typename Value>
    [[nodiscard]] static Result<DesignType> customWithValidation(
        const TypeId &id,
        std::function<Result<Value>(const Input &)> parse,
        std::function<bool(const Value &, const Value &)> equal,
        std::function<Result<Input>(const Input &, const Input &)> merge,
        std::function<InputValidation(const Input &)> validate);

    /** 复制或移动共享同一定义，源定义仍可用。 */
    DesignType(const DesignType &) = default;
    /** 整体替换定义，不清空源定义。 */
    DesignType &operator=(const DesignType &) = default;

    /** 返回查找此定义所用的完整标识。 */
    [[nodiscard]] TypeId id() const
    {
        return m_id;
    }

    /** 按定义确认身份。同一内置种类跨表一致；自定义类型须共享同一定义。 */
    [[nodiscard]] bool sameIdentity(const DesignType &other) const noexcept
    {
        return m_kind == other.m_kind && m_custom == other.m_custom;
    }

    /** 是否显式提供专用合并策略。内置类型均返回 false。 */
    [[nodiscard]] bool hasMergePolicy() const noexcept;

    /**
     * 同步组合两份可复制的原始输入。调用者须确认两份字面值均显式声明此定义，不能仅凭名称或 Input 判断身份。
     * 内置定义或 Input 不匹配时报 TypeDiagnostics::invalidInput()。无专用策略时只复制 upper；
     * 有策略时原样返回其结果及诊断，不回退。此处不解析，取得设计值仍须调用 parseCustom()。
     */
    template <typename Input> [[nodiscard]] Result<Input> mergeCustom(const Input &lower, const Input &upper) const;

    /**
     * 同步检查一份原始输入，不调用合并策略。若提供 validate，只调用该规则，否则按 parseCustom() 检查。
     * 保留成功或失败诊断；内置定义或输入种类不符时报告 TypeDiagnostics::invalidInput()。
     */
    template <typename Input> [[nodiscard]] InputValidation validateCustom(const Input &input) const;

    /**
     * 无需知道 Input，按 validateCustom() 的规则检查已存字面值。调用方选定此定义，不读取类型声明。
     * 引用、内置定义或原生存储类型不匹配时报告 TypeDiagnostics::invalidInput()，不做转换。
     */
    [[nodiscard]] X76C_STYLECORE_EXPORT InputValidation validateCustomLiteral(const TokenDefinition &definition) const;

    /**
     * 按此定义检查字面值，不读取或改写声明。引用和不匹配的原生类型报告 TypeDiagnostics::invalidInput()。
     * 自定义类型沿用 validateCustomLiteral() 的检查与异常规则。
     * Color 接受 Color、严格的 QString `#RRGGBB`、ColorInput<ColorInteger>（8 位）、ColorInput<long double>
     * 和 ColorInput<ColorRatio>；16 位整数分量请先用 Color::from16Bit() 构造。
     * Dimension（逻辑像素）和 Duration（毫秒）接受各自的设计值、double、至多 64 位的非布尔整数和 BinaryInput。
     */
    [[nodiscard]] X76C_STYLECORE_EXPORT InputValidation validateLiteral(const TokenDefinition &definition) const;

    /**
     * 按调用方选定的此定义完整解析已存字面值，不读取或改写类型声明，也不查找或注册类型。
     * 内置输入及单位同 validateLiteral()；引用或输入种类不匹配报告 TypeDiagnostics::invalidInput()。
     * 自定义类型直接调用完整解析器，无需调用方知道 Input 或 Value，不以局部检查代替完整解析。
     * 旧版扩展未提供完整字面解析入口时报告 TypeDiagnostics::invalidDefinition()，需用当前头文件重新编译。
     * 成功值保留本次定义的身份。保留成功诊断或失败主因与附加诊断，回调异常原样传播。
     */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignValue> parseLiteral(const TokenDefinition &definition) const;

    /** 按自定义规则同步解析。保留主因和附加诊断；输入类型不符或定义为内置时报告 TypeDiagnostics::invalidInput()。 */
    template <typename Input> [[nodiscard]] Result<DesignValue> parseCustom(const Input &input) const;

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
    Result<TokenDefinition> mergeLiterals(const TokenDefinition &lower, const TokenDefinition &upper) const;
    friend class EffectiveThemeDefinition;
    friend class TypeRegistry;
    friend class DesignValue;
    enum class Kind
    {
        Color,
        Dimension,
        Duration,
        Custom
    };
    DesignType(Kind kind, const QString &name);
    struct Operations;

    static Diagnostic unexpectedInput()
    {
        return Diagnostic::create(TypeDiagnostics::invalidInput(),
                                  DiagnosticSeverity::Error,
                                  QStringLiteral("Unexpected custom input type."))
            .value();
    }

    DesignType(const TypeId &id, const std::shared_ptr<const Operations> &operations)
        : m_kind(Kind::Custom), m_id(id), m_custom(operations)
    {
    }

    Kind m_kind;
    TypeId m_id;
    std::shared_ptr<const Operations> m_custom;
};

/** 通过定义校验的设计值，持有实际定义。安全交接后可并发读取和异线程销毁。 */
class DesignValue final
{
public:
    /** 复制或移动均共享不可变载荷，源值仍可用。 */
    DesignValue(const DesignValue &) = default;

    /** 整体替换；先释放旧载荷，保证清理期间其类型实现仍存活。 */
    DesignValue &operator=(const DesignValue &other)
    {
        m_value = other.m_value;
        m_type = other.m_type;
        return *this;
    }

    /** 取得解析时的定义，不依赖原表。 */
    [[nodiscard]] DesignType type() const
    {
        return m_type;
    }

    /** 仅在预期的自定义类型身份与 Value 均匹配时返回副本，不做隐式转换。 */
    template <typename Value> [[nodiscard]] std::optional<Value> asCustom(const DesignType &expected) const
    {
        // 扩展的复制构造可能释放调用方最后一个值，保留载荷和定义直至复制结束。
        const DesignValue owner(*this);
        const Payload *payload = std::get_if<Payload>(&owner.m_value);
        if (payload && owner.m_type.sameIdentity(expected))
        {
            if (const Value *value = std::any_cast<Value>(payload->get()))
            {
                return *value;
            }
        }
        return std::nullopt;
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

    /** 先确认身份一致，再按类型规则比较；自定义比较器的异常原样传播。 */
    bool operator==(const DesignValue &other) const;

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

    using Payload = std::shared_ptr<const std::any>;
    DesignType m_type;
    std::variant<Color, Dimension, Duration, Payload> m_value;
};

struct DesignType::Operations
{
    template <typename Input> using Parser = std::function<Result<DesignValue>(const DesignType &, const Input &)>;
    using Literal = std::shared_ptr<const std::any>;

    // 将完整解析入口封装在原有的擦除槽内，不移动旧扩展的比较、合并和校验回调。
    struct Parsers
    {
        std::any m_typed;
        Result<DesignValue> (*m_literal)(const DesignType &, const std::any &);
    };

    template <typename Input> const Parser<Input> *parser() const
    {
        const Parsers *parsers = std::any_cast<Parsers>(&m_parser);
        return std::any_cast<Parser<Input>>(parsers ? &parsers->m_typed : &m_parser);
    }

    std::any m_parser;
    std::function<bool(const std::any &, const std::any &)> m_equal;
    std::any m_merge;
    Result<Literal> (*m_mergeLiteral)(const DesignType &, const std::any &, const std::any &);
    std::any m_validate;
    InputValidation (*m_validateLiteral)(const DesignType &, const std::any &);
};

inline bool DesignType::hasMergePolicy() const noexcept
{
    return m_custom && m_custom->m_merge.has_value();
}

inline bool DesignValue::operator==(const DesignValue &other) const
{
    if (!m_type.sameIdentity(other.m_type))
    {
        return false;
    }
    if (m_type.m_custom)
    {
        // 直到回调返回或异常展开完毕才释放双方载荷，最后释放实现。
        const auto operations = m_type.m_custom;
        const Payload left = std::get<Payload>(m_value);
        const Payload right = std::get<Payload>(other.m_value);
        return operations->m_equal(*left, *right);
    }
    return m_value == other.m_value;
}

namespace detail
{
// 直接声明和专用合并产物使用相同的所有权规则，隔离 Qt 的外部缓冲区。
template <typename T> std::shared_ptr<const std::any> copyLiteral(const T &value)
{
    if constexpr (std::is_same_v<T, QString> || std::is_same_v<T, QByteArray>)
    {
        if (!value.isNull())
        {
            return std::make_shared<const std::any>(std::in_place_type<T>, value.constData(), value.size());
        }
    }
    return std::make_shared<const std::any>(std::in_place_type<T>, value);
}

// 只排除本次指定的主因本身，不能按诊断的排列位置或标识筛选。
template <typename To, typename From> Result<To> propagateFailure(const Result<From> &result)
{
    const Diagnostic *reason = result.failureReason();
    QVector<Diagnostic> others;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (&report != reason)
        {
            others.append(report);
        }
    }
    return Result<To>::failure(*reason, others);
}
} // namespace detail

template <typename Input, typename Value>
Result<DesignType> DesignType::customWithValidation(const TypeId &id,
                                                    std::function<Result<Value>(const Input &)> parse,
                                                    std::function<bool(const Value &, const Value &)> equal,
                                                    std::function<Result<Input>(const Input &, const Input &)> merge,
                                                    std::function<InputValidation(const Input &)> validate)
{
    if (!parse || !equal)
    {
        return Result<DesignType>::failure(
            Diagnostic::create(TypeDiagnostics::invalidDefinition(),
                               DiagnosticSeverity::Error,
                               QStringLiteral("Both parser and equality predicate are required."))
                .value());
    }
    Operations::Parser<Input> parser = [parse = std::move(parse)](const DesignType &type, const Input &input)
    {
        const Result<Value> result = parse(input);
        if (!result.hasValue())
        {
            return detail::propagateFailure<DesignValue>(result);
        }
        const auto payload = std::make_shared<const std::any>(std::in_place_type<Value>, result.value());
        return Result<DesignValue>::success(DesignValue(type, payload), result.diagnostics());
    };
    Operations::Parsers parsers{std::move(parser),
                                [](const DesignType &type, const std::any &literal)
                                {
                                    if (const auto *input = std::any_cast<std::remove_reference_t<Input>>(&literal))
                                    {
                                        return type.parseCustom<Input>(*input);
                                    }
                                    return Result<DesignValue>::failure(unexpectedInput());
                                }};
    Operations operations{std::move(parsers),
                          [equal = std::move(equal)](const std::any &left, const std::any &right)
                          { return equal(std::any_cast<const Value &>(left), std::any_cast<const Value &>(right)); },
                          {},
                          nullptr,
                          std::move(validate),
                          [](const DesignType &type, const std::any &literal)
                          {
                              if (const auto *input = std::any_cast<std::remove_reference_t<Input>>(&literal))
                              {
                                  return type.validateCustom<Input>(*input);
                              }
                              return InputValidation::failure(unexpectedInput());
                          }};
    if (merge)
    {
        operations.m_merge = std::move(merge);
        // 组合前已按本定义检查双方的原生类型，后续层得到的合并产物仍为 Input。
        operations.m_mergeLiteral = [](const DesignType &type, const std::any &lower, const std::any &upper)
        {
            const Result<Input> merged =
                type.mergeCustom<Input>(std::any_cast<const Input &>(lower), std::any_cast<const Input &>(upper));
            if (!merged.hasValue())
            {
                return detail::propagateFailure<Operations::Literal>(merged);
            }
            return Result<Operations::Literal>::success(detail::copyLiteral(merged.value()), merged.diagnostics());
        };
    }
    return Result<DesignType>::success(DesignType(id, std::make_shared<const Operations>(std::move(operations))));
}

template <typename Input> Result<Input> DesignType::mergeCustom(const Input &lower, const Input &upper) const
{
    // 策略可能重入替换定义，保留原实现直到返回或异常展开结束。
    const std::shared_ptr<const Operations> operations = m_custom;
    if (operations)
    {
        using Merge = std::function<Result<Input>(const Input &, const Input &)>;
        if (const Merge *merge = std::any_cast<Merge>(&operations->m_merge))
        {
            return (*merge)(lower, upper);
        }
        if (!operations->m_merge.has_value() && operations->parser<Input>())
        {
            return Result<Input>::success(upper);
        }
    }
    return Result<Input>::failure(unexpectedInput());
}

template <typename Input> InputValidation DesignType::validateCustom(const Input &input) const
{
    // 校验回调可能重入替换定义，保留原实现直到返回或异常展开结束。
    const std::shared_ptr<const Operations> operations = m_custom;
    if (operations)
    {
        using Validator = std::function<InputValidation(const Input &)>;
        if (const Validator *validate = std::any_cast<Validator>(&operations->m_validate); validate && *validate)
        {
            return (*validate)(input);
        }
    }
    const Result<DesignValue> result = parseCustom<Input>(input);
    if (!result.hasValue())
    {
        return detail::propagateFailure<std::monostate>(result);
    }
    return InputValidation::success({}, result.diagnostics());
}

template <typename Input> Result<DesignValue> DesignType::parseCustom(const Input &input) const
{
    if (m_custom)
    {
        if (const auto *parser = m_custom->parser<Input>())
        {
            // 回调可能替换调用方手中的定义；结果始终绑定开始解析时的实现。
            return (*parser)(DesignType(*this), input);
        }
    }
    return Result<DesignValue>::failure(unexpectedInput());
}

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
    friend class TypeRegistryBuilder;
    struct Data;

    explicit TypeRegistry(const std::shared_ptr<const Data> &data) : m_data(data) {}

    std::shared_ptr<const Data> m_data;
};

/** 在单一线程汇集定义，不要求 GUI 线程。初始包含三种内置类型。 */
class TypeRegistryBuilder final
{
public:
    /** 注册并返回共享身份的定义。完整标识已占用时报告 TypeDiagnostics::duplicateId()，不替换原定义。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<DesignType> registerType(const DesignType &definition);

    /** 取得当前只读表。后续注册不改变已交付的表。 */
    [[nodiscard]] TypeRegistry build() const
    {
        return m_table;
    }

private:
    TypeRegistry m_table;
};
} // namespace x76c::style
#endif // X76C_STYLE_TYPEREGISTRY_H
