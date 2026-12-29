#ifndef X76C_STYLE_THEMETRANSACTION_H
#define X76C_STYLE_THEMETRANSACTION_H

#include <x76c/style/ThemeContext.h>

#include <QScopedValueRollback>

#include <type_traits>

namespace x76c::style
{
// 成功提交后交接（含无变化），只有真实变化才同步发布。交接不能再否决已确认的状态。
class ThemeTransaction final
{
public:
    template <typename AfterCommit>
    static ThemeSubmissionResult submit(ThemeContext &context, const ThemeState &candidate, AfterCommit afterCommit)
    {
        static_assert(std::is_nothrow_invocable_v<AfterCommit &>);
        const QScopedValueRollback<bool> guard(context.m_submitting);
        // 固定旧状态直至同步发布结束，避免替换状态时释放旧设计值并进入外部代码。
        const ThemeState previous = context.state();
        ThemeStateChangePtr change;
        const ThemeSubmissionResult result = context.commit(previous, candidate, change);
        if (!result.failure())
        {
            afterCommit();
        }
        if (change)
        {
            Q_EMIT context.sig_stateChanged(change);
        }
        return result;
    }
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMETRANSACTION_H
