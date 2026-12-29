#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>

#include <QMetaType>
#include <QScopedValueRollback>

#include <limits>
#include <utility>

namespace x76c::style
{
ThemeContext::ThemeContext(const ThemeState &initialState) : m_state(initialState)
{
    qRegisterMetaType<ThemeStateChangePtr>("x76c::style::ThemeStateChangePtr");
}

ThemeSubmissionResult ThemeContext::submit(const ThemeState candidate)
{
    using Status = ThemeSubmissionResult::Status;
    using Failure = ThemeSubmissionResult::Failure;
    if (m_submitting)
    {
        return Failure::ReentrantSubmission;
    }
    const QScopedValueRollback<bool> guard(m_submitting, true);

    // 固定两端直至同步发布结束，避免替换状态时释放旧设计值并进入外部代码。
    const ThemeState previous = m_state;
    ThemeStateChangePtr change;
    try
    {
        ThemeChangeSet changes = ThemeChangeSet::compare(previous.snapshot(), candidate.snapshot());
        const bool appearanceChanged = previous.appearance() != candidate.appearance();
        if (changes.isEmpty() && !appearanceChanged)
        {
            return {Status::Unchanged, m_revision};
        }
        if (m_revision == (std::numeric_limits<quint64>::max)())
        {
            return Failure::RevisionExhausted;
        }
        change.reset(new const ThemeStateChange(m_revision, candidate, std::move(changes), appearanceChanged));
    }
    catch (...)
    {
        return Failure::InternalError;
    }

    // 提交后不再捕获发布端异常，不能把已生效的变化报告成失败。
    m_state = candidate;
    ++m_revision;
    Q_EMIT sig_stateChanged(change);
    return {Status::Changed, m_revision};
}
} // namespace x76c::style
