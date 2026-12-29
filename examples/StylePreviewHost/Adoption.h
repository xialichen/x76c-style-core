#ifndef X76C_STYLE_EXAMPLES_ADOPTION_H
#define X76C_STYLE_EXAMPLES_ADOPTION_H

#include <x76c/style/Diagnostic.h>

#include <QUuid>
#include <QVector>
#include <QtGlobal>

#include <optional>

namespace x76c::style::examples
{
/** @brief 宿主为每个上下文分配稳定且唯一的标识，结果不借用上下文。 */
struct Revision final
{
    QUuid m_source;
    quint64 m_revision = 0;
};

/** @brief 预览实例最近一次尝试的独立记录，不代表上下文的提交结果。 */
struct Adoption final
{
    enum class Status
    {
        Adopted,    ///< 本次状态已采用。
        Retained,   ///< 拒绝后继续使用旧状态。
        Unavailable ///< 拒绝且没有可用状态。
    };

    QUuid m_instance = QUuid::createUuid();
    quint64 m_initialCount = 0; ///< 本实例累计收到的初始同步次数，包含重新订阅。
    quint64 m_changeCount = 0;  ///< 本实例累计收到的真实变更次数，不以是否采用为条件。
    Revision m_attempt;
    Status m_status = Status::Unavailable;
    std::optional<Revision> m_active;
    QVector<Diagnostic> m_diagnostics;
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_ADOPTION_H
