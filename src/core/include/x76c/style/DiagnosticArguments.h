#ifndef X76C_STYLE_DIAGNOSTIC_ARGUMENTS_H
#define X76C_STYLE_DIAGNOSTIC_ARGUMENTS_H

#include <x76c/style/StyleCoreExport.h>

#include <QString>
#include <QVector>

#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <utility>
#include <variant>

namespace x76c::style
{
/** 诊断中原始输入的计量单位，不能用整数或显示文本代替。 */
enum class DiagnosticInputUnit
{
    Byte,         ///< 原始字节数。
    Utf16CodeUnit ///< UTF-16 代码单元数。
};

/** 诊断参数的实际类型。枚举数值不作为持久化协议。 */
enum class DiagnosticArgumentType
{
    Boolean,
    UInt32,
    UInt64,
    Int64,
    Double,
    String,
    InputUnit
};

namespace detail
{
template <typename T> constexpr auto argumentType()
{
    if constexpr (std::is_same_v<T, bool>)
    {
        return DiagnosticArgumentType::Boolean;
    }
    else if constexpr (std::is_same_v<T, quint32>)
    {
        return DiagnosticArgumentType::UInt32;
    }
    else if constexpr (std::is_same_v<T, quint64>)
    {
        return DiagnosticArgumentType::UInt64;
    }
    else if constexpr (std::is_same_v<T, qint64>)
    {
        return DiagnosticArgumentType::Int64;
    }
    else if constexpr (std::is_same_v<T, double>)
    {
        return DiagnosticArgumentType::Double;
    }
    else if constexpr (std::is_same_v<T, QString>)
    {
        return DiagnosticArgumentType::String;
    }
    else if constexpr (std::is_same_v<T, DiagnosticInputUnit>)
    {
        return DiagnosticArgumentType::InputUnit;
    }
}

// 没有类型映射时返回类型推导为 void，构造和读取使用同一约束。
template <typename T> constexpr bool IS_ARGUMENT_TYPE = !std::is_void_v<decltype(argumentType<T>())>;

// 普通复制可能继续借用 fromRawData 的缓冲区，按完整 UTF-16 长度保存。
inline QString ownedArgumentText(const QString &text)
{
    return text.isNull() ? QString{} : QString(text.constData(), text.size());
}
} // namespace detail

/** 始终有值的诊断参数。零、假和空文本都是有效值。 */
class X76C_STYLECORE_EXPORT DiagnosticArgumentValue final
{
public:
    /**
     * 显式接收 bool、quint32、quint64、qint64、double、QString 或 DiagnosticInputUnit。
     * 不隐式提升，文本不借用输入缓冲区。业务枚举等须先显式转换成约定的类型。
     */
    template <typename T, std::enable_if_t<detail::IS_ARGUMENT_TYPE<T>, int> = 0>
    explicit DiagnosticArgumentValue(const T &value) : m_value(std::in_place_type<T>, ownedValue(value))
    {
    }

    // 精确匹配非法实参，避免改走业务对象到包装类型的隐式转换再复制。
    template <typename T, std::enable_if_t<!detail::IS_ARGUMENT_TYPE<T>, int> = 0>
    DiagnosticArgumentValue(const T &) = delete;

    /** 复制与移动都保留源值。 */
    DiagnosticArgumentValue(const DiagnosticArgumentValue &) = default;

    /** 整体替换类型和值，准备失败时目标保持原值。 */
    DiagnosticArgumentValue &operator=(const DiagnosticArgumentValue &other);

    /** 返回实际类型，通用工具可对未处理的类型采用回退展示。 */
    [[nodiscard]] DiagnosticArgumentType type() const noexcept
    {
        return std::visit([](const auto &value) { return detail::argumentType<std::decay_t<decltype(value)>>(); },
                          m_value);
    }

    /** 精确匹配时只读借用值，否则返回空指针，不做类型转换。赋值、移动或销毁后借用失效。 */
    template <typename T, std::enable_if_t<detail::IS_ARGUMENT_TYPE<T>, int> = 0>
    [[nodiscard]] const T *getIf() const & noexcept
    {
        return std::get_if<T>(&m_value);
    }

    template <typename T, std::enable_if_t<detail::IS_ARGUMENT_TYPE<T>, int> = 0> const T *getIf() const && = delete;

private:
    template <typename T> static T ownedValue(const T &value)
    {
        if constexpr (std::is_same_v<T, QString>)
        {
            return detail::ownedArgumentText(value);
        }
        else
        {
            return value;
        }
    }

    std::variant<bool, quint32, quint64, qint64, double, QString, DiagnosticInputUnit> m_value;
};

/**
 * 一对独立持有的名称和参数值。复制或移动均保留源内容，只能整体替换，失败时原内容不变。
 * 名称和值的借用截至输入项被赋值、移动或销毁。
 */
class X76C_STYLECORE_EXPORT DiagnosticArgumentEntry final
{
public:
    /** 接收七种原始值之一或已包装的参数值。允许空名称，提交整批时统一校验。 */
    template <typename T,
              std::enable_if_t<detail::IS_ARGUMENT_TYPE<T> || std::is_same_v<T, DiagnosticArgumentValue>, int> = 0>
    DiagnosticArgumentEntry(const QString &name, const T &value)
        : m_name(detail::ownedArgumentText(name)), m_value(value)
    {
    }

    /** 复制完整内容，包括尚未校验的名称。 */
    DiagnosticArgumentEntry(const DiagnosticArgumentEntry &) = default;

    /** 同时替换名称和值，准备失败时两者都不改变。 */
    DiagnosticArgumentEntry &operator=(const DiagnosticArgumentEntry &other);

    /** 只读借用完整名称。 */
    [[nodiscard]] const QString &name() const & noexcept
    {
        return m_name;
    }

    /** 只读借用已提供的值。 */
    [[nodiscard]] const DiagnosticArgumentValue &value() const & noexcept
    {
        return m_value;
    }

    const QString &name() const && = delete;
    const DiagnosticArgumentValue &value() const && = delete;

private:
    QString m_name;
    DiagnosticArgumentValue m_value;
};

class X76C_STYLECORE_EXPORT DiagnosticArgumentsCreationResult;

/**
 * 一条诊断的全部公开参数。只读，名称按完整文本区分大小写。复制和移动均保留源内容。
 * 两个 create() 均先检查项数能否表示，再按输入顺序报告首个空名称或重名。失败不交付部分集合。
 * 创建时分配失败不是输入错误。通用校验不检查具体诊断的必需参数。
 * 赋值、移动或销毁集合后，迭代器及所有借用失效。若集合借自创建结果，还受结果的借用期限约束。
 */
class X76C_STYLECORE_EXPORT DiagnosticArguments final
{
public:
    /** 只读前向迭代器。每遍访问各项恰好一次，不保证次序。 */
    class const_iterator final
    {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = DiagnosticArgumentEntry;
        using difference_type = std::ptrdiff_t;
        using pointer = const value_type *;
        using reference = const value_type &;

        /** 构造不可解引用的迭代器，两个默认构造的迭代器相等。 */
        const_iterator() = default;

        /** 借用当前位置的输入项，不能解引用尾后位置。 */
        [[nodiscard]] reference operator*() const noexcept
        {
            return *m_current;
        }

        /** 只读访问与解引用相同的输入项。 */
        [[nodiscard]] pointer operator->() const noexcept
        {
            return m_current;
        }

        /** 前进一项，返回自身。 */
        const_iterator &operator++() noexcept
        {
            ++m_current;
            return *this;
        }

        /** 前进一项，返回原位置。 */
        const_iterator operator++(int) noexcept
        {
            const_iterator previous = *this;
            ++*this;
            return previous;
        }

        /** 比较同一集合内的迭代位置。 */
        bool operator==(const const_iterator &other) const noexcept
        {
            return m_current == other.m_current;
        }

        /** 判断同一集合内的迭代位置是否不同。 */
        bool operator!=(const const_iterator &other) const noexcept
        {
            return !(*this == other);
        }

    private:
        friend class DiagnosticArguments;

        explicit const_iterator(pointer current) noexcept : m_current(current) {}

        pointer m_current = nullptr;
    };

    /** 构造合法的空集合。 */
    DiagnosticArguments() = default;

    /** 复制已校验的内容，替换副本不改变原集合。 */
    DiagnosticArguments(const DiagnosticArguments &) = default;

    /** 整体替换，准备失败时仍保留原集合。 */
    DiagnosticArguments &operator=(const DiagnosticArguments &other);

    /** 提交已知的全部参数，空列表也成功。 */
    [[nodiscard]] static DiagnosticArgumentsCreationResult create(
        std::initializer_list<DiagnosticArgumentEntry> entries);

    /** 提交动态收集的一批参数。返回后可修改或销毁批次。 */
    [[nodiscard]] static DiagnosticArgumentsCreationResult create(const QVector<DiagnosticArgumentEntry> &entries);

    /** 按完整名称只读查找，缺失时返回空指针且不插入。命中后用 getIf<T>() 区分类型不符和有效值。 */
    [[nodiscard]] const DiagnosticArgumentValue *find(const QString &name) const & noexcept;
    const DiagnosticArgumentValue *find(const QString &name) const && = delete;

    /** 是否没有公开参数。 */
    [[nodiscard]] bool isEmpty() const noexcept
    {
        return m_entries.isEmpty();
    }

    /** 返回公开参数总数。 */
    [[nodiscard]] quint64 size() const noexcept
    {
        return static_cast<quint64>(m_entries.size());
    }

    /** 返回只读起点，空集合时等于 end()。 */
    [[nodiscard]] const_iterator begin() const & noexcept
    {
        return const_iterator(m_entries.constData());
    }

    /** 返回尾后位置。 */
    [[nodiscard]] const_iterator end() const & noexcept
    {
        return const_iterator(m_entries.constData() + m_entries.size());
    }

    /** 等同于 begin()。 */
    [[nodiscard]] const_iterator cbegin() const & noexcept
    {
        return begin();
    }

    /** 等同于 end()。 */
    [[nodiscard]] const_iterator cend() const & noexcept
    {
        return end();
    }

    const_iterator begin() const && = delete;
    const_iterator end() const && = delete;
    const_iterator cbegin() const && = delete;
    const_iterator cend() const && = delete;

private:
    friend class DiagnosticArgumentsCreationResult;
    template <typename Batch> static DiagnosticArgumentsCreationResult createBatch(const Batch &entries);

    QVector<DiagnosticArgumentEntry> m_entries;
};

/** 不能创建参数集合的原因。 */
enum class DiagnosticArgumentsErrorCode
{
    EmptyName,           ///< 参数名称为空。
    DuplicateName,       ///< 同名参数已出现过。
    UnrepresentableCount ///< 项数超出表示范围。
};

/** 创建失败时独立保留的错误种类和位置，复制和移动均保留源内容。 */
class DiagnosticArgumentsCreationError final
{
public:
    /** 返回创建错误种类，不是具体诊断的域内码。 */
    [[nodiscard]] DiagnosticArgumentsErrorCode code() const noexcept
    {
        return m_code;
    }

    /** 从零开始的提交索引。重名指第二次出现，超量指首个超出上限的输入项。 */
    [[nodiscard]] quint64 inputIndex() const noexcept
    {
        return m_inputIndex;
    }

private:
    friend class DiagnosticArguments;

    DiagnosticArgumentsCreationError(DiagnosticArgumentsErrorCode code, quint64 index) noexcept
        : m_code(code), m_inputIndex(index)
    {
    }

    DiagnosticArgumentsErrorCode m_code;
    quint64 m_inputIndex;
};

/** 一次批量创建的结果。集合和错误恰有一个存在。复制和移动均保留源内容，借用不得跨结果的赋值、移动或销毁。 */
class X76C_STYLECORE_EXPORT DiagnosticArgumentsCreationResult final
{
public:
    /** 复制原有分支及其完整内容。 */
    DiagnosticArgumentsCreationResult(const DiagnosticArgumentsCreationResult &) = default;

    /** 整体替换分支及内容，准备失败时保留原结果。 */
    DiagnosticArgumentsCreationResult &operator=(const DiagnosticArgumentsCreationResult &other);

    /** 是否取得了完整集合，包含成功的空集合。 */
    [[nodiscard]] bool hasValue() const noexcept
    {
        return std::holds_alternative<DiagnosticArguments>(m_result);
    }

    /** 只读借用完整集合，失败时返回空指针。 */
    [[nodiscard]] const DiagnosticArguments *valueOrNull() const & noexcept
    {
        return std::get_if<DiagnosticArguments>(&m_result);
    }

    /** 只读借用创建错误，成功时返回空指针。 */
    [[nodiscard]] const DiagnosticArgumentsCreationError *errorOrNull() const & noexcept
    {
        return std::get_if<DiagnosticArgumentsCreationError>(&m_result);
    }

    const DiagnosticArguments *valueOrNull() const && = delete;
    const DiagnosticArgumentsCreationError *errorOrNull() const && = delete;

private:
    friend class DiagnosticArguments;

    explicit DiagnosticArgumentsCreationResult(const DiagnosticArguments &arguments) : m_result(arguments) {}

    explicit DiagnosticArgumentsCreationResult(DiagnosticArgumentsCreationError error) : m_result(error) {}

    std::variant<DiagnosticArguments, DiagnosticArgumentsCreationError> m_result;
};
} // namespace x76c::style

#endif // X76C_STYLE_DIAGNOSTIC_ARGUMENTS_H
