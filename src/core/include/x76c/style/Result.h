#ifndef X76C_STYLE_RESULT_H
#define X76C_STYLE_RESULT_H

#include <x76c/style/Diagnostic.h>

#include <QLoggingCategory>
#include <QVector>

#include <cstdlib>
#include <memory>
#include <type_traits>
#include <utility>
#include <variant>

namespace x76c::style
{
/**
 * 一次已执行的单值操作。T 须可复制构造，无须默认构造或赋值。
 * 只读借用截至原结果被替换、移动或销毁。独立副本的跨线程交接、并发读取和
 * 最后释放分别受值及全部诊断的线程限制约束。
 */
template <typename T> class Result final
{
public:
    static_assert(std::is_object_v<T> && std::is_copy_constructible_v<T>, "Result requires a copyable value");

    /** 复制有效值，空集合也可作为成功值。 */
    [[nodiscard]] static Result success(const T &value, const QVector<Diagnostic> &diagnostics = {})
    {
        return Result(std::make_shared<const Data>(std::in_place, value, diagnostics));
    }

    /** 以 reason 为主因，不构造 T。additional 只传其他诊断，不要重复主因。 */
    [[nodiscard]] static Result failure(const Diagnostic &reason, const QVector<Diagnostic> &additional = {})
    {
        return Result(std::make_shared<const Data>(reason, additional));
    }

    /** 复制或移动均保留源结果的全部内容。 */
    Result(const Result &) = default;

    /** 整体替换，右值赋值及自赋值也不清空源结果。 */
    Result &operator=(const Result &) = default;

    /** 仅成功时为真，临时结果也可查询。 */
    [[nodiscard]] bool hasValue() const noexcept
    {
        return m_data->m_value.index() == 1;
    }

    /** 仅在 hasValue() 为真时借用成功值，否则由 qFatal 报告并终止进程。 */
    [[nodiscard]] const T &value() const & noexcept
    {
        if (!hasValue())
        {
            qFatal("Result<T>::value() requires hasValue() == true");
            // Qt 5 在 MSVC 下不保证 fatal 不返回。
            std::abort();
        }
        return std::get<1>(m_data->m_value);
    }

    /** 借用同一成功值，失败时返回空指针。 */
    [[nodiscard]] const T *valueOrNull() const & noexcept
    {
        return std::get_if<1>(&m_data->m_value);
    }

    /** 借用明确指定的主因，成功时返回空指针。 */
    [[nodiscard]] const Diagnostic *failureReason() const & noexcept
    {
        return hasValue() ? nullptr : &m_data->m_diagnostics.first();
    }

    /** 借用本次操作的全部诊断，含失败时指定的主因，不按标识去重。 */
    [[nodiscard]] const QVector<Diagnostic> &diagnostics() const & noexcept
    {
        return m_data->m_diagnostics;
    }

    const T &value() const && = delete;
    const T *valueOrNull() const && = delete;
    const Diagnostic *failureReason() const && = delete;
    const QVector<Diagnostic> &diagnostics() const && = delete;

private:
    struct Data
    {
        // 逐项复制，避免输入批次中已有的可写引用改写结果。
        Data(std::in_place_t, const T &value, const QVector<Diagnostic> &reports)
            : m_diagnostics(reports.cbegin(), reports.cend())
        {
            if constexpr (std::is_same_v<std::remove_cv_t<T>, QVector<Diagnostic>>)
            {
                m_value.template emplace<1>(value.cbegin(), value.cend());
            }
            else
            {
                m_value.template emplace<1>(value);
            }
        }

        Data(const Diagnostic &reason, const QVector<Diagnostic> &additional) : m_diagnostics{reason}
        {
            for (const Diagnostic &report : additional)
            {
                m_diagnostics.append(report);
            }
        }

        // 以分支索引区分失败和成功，允许 T 本身是空值标签或 monostate。
        std::variant<std::monostate, T> m_value;
        QVector<Diagnostic> m_diagnostics;
    };

    explicit Result(const std::shared_ptr<const Data> &data) : m_data(data) {}

    std::shared_ptr<const Data> m_data;
};
} // namespace x76c::style

#endif // X76C_STYLE_RESULT_H
