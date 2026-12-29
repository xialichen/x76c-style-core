#ifndef X76C_STYLE_THEMESUBMISSIONRESULT_H
#define X76C_STYLE_THEMESUBMISSIONRESULT_H

#include <QtGlobal>

#include <optional>

namespace x76c::style
{
/** @brief 一次主题提交的独立结果。后续提交不改变已确认的版本。 */
class ThemeSubmissionResult final
{
public:
    /** @brief 提交结论。 */
    enum class Status
    {
        Changed,   ///< 已采用候选状态。
        Unchanged, ///< 保留原状态和版本。
        Failed     ///< 提交被拒绝，未确认版本。
    };

    /** @brief 可供程序区分的提交失败原因。 */
    enum class Failure
    {
        ReentrantSubmission, ///< 同一上下文正在处理提交或同步发布通知。
        RevisionExhausted,   ///< 真实变更需要新版本，但版本已达到上限。
        InternalError        ///< 提交前的内部处理失败。
    };

    /** @brief 返回本次提交结论。 */
    [[nodiscard]] Status status() const
    {
        return m_status;
    }

    /** @brief 成功时返回本次确认的版本，包括零；失败时为空。 */
    [[nodiscard]] std::optional<quint64> confirmedRevision() const
    {
        return m_revision;
    }

    /** @brief 仅失败时提供原因。 */
    [[nodiscard]] std::optional<Failure> failure() const
    {
        return m_failure;
    }

private:
    friend class ThemeContext;

    ThemeSubmissionResult(Status status, quint64 revision) : m_status(status), m_revision(revision) {}

    ThemeSubmissionResult(Failure failure) : m_status(Status::Failed), m_failure(failure) {}

    Status m_status;
    std::optional<quint64> m_revision;
    std::optional<Failure> m_failure;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMESUBMISSIONRESULT_H
