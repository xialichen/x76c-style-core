#ifndef X76C_STYLE_THEMETRANSACTION_H
#define X76C_STYLE_THEMETRANSACTION_H

#include <x76c/style/ThemeContext.h>

#include <QScopedValueRollback>

#include <type_traits>

namespace x76c::style
{
// 参与方只能在真实变化生效后、同步发布前完成交接，不能再否决已提交的状态。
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
        if (change)
        {
            afterCommit();
            Q_EMIT context.sig_stateChanged(change);
        }
        return result;
    }
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMETRANSACTION_H
