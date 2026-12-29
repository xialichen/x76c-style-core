#ifndef X76C_STYLE_THEMECONTEXT_H
#define X76C_STYLE_THEMECONTEXT_H

#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QObject>
#include <QtGlobal>

namespace x76c::style
{
/** @brief 由调用方独立持有的主题上下文。仅在所属线程访问；跨线程请交接已取得的状态值。 */
class X76C_STYLECORE_EXPORT ThemeContext final : public QObject
{
    Q_OBJECT

Q_SIGNALS:
    /** @brief 仅在真实变更生效后发出一次非空通知，不提供初始同步。
     *  支持 Qt 排队连接。跨线程接收者应读取通知本身，不回查上下文。
     */
    void sig_stateChanged(x76c::style::ThemeStateChangePtr change);

public:
    /** @brief 直接采用完整初始状态，不重新准备快照或推断外观。 */
    explicit ThemeContext(const ThemeState &initialState);

    /** @brief 取得当前完整状态的副本，可在上下文销毁后继续读取。 */
    [[nodiscard]] ThemeState state() const
    {
        return m_state;
    }

    /** @brief 返回本上下文的状态版本，从零开始，不与其他上下文的版本比较。 */
    [[nodiscard]] quint64 revision() const
    {
        return m_revision;
    }

    /** @brief 在所属线程提交完整候选状态，不重新准备快照。
     *  候选可来自不同契约或注册环境，不沿用上次准备的必需项。类型身份不同的同名项记为修改，不转换。
     *  清空须显式提交合法空快照，原有项全部记为移除。
     *  快照等值且外观相同时保留原状态及版本；否则成功时采用整个候选状态并增版一次。
     *  从比较到同步发布结束，对本上下文重入即返回 ReentrantSubmission，即使候选与当前状态相同。
     *  被拒绝的请求不确认版本、不自动重试。可向同线程空闲的其他上下文提交。
     *  比较器异常报告为内部失败。
     *  失败不改变状态或版本，不发出通知。调用方须保证上下文存活至返回，槽不得抛出异常。
     */
    [[nodiscard]] ThemeSubmissionResult submit(ThemeState candidate);

private:
    ThemeState m_state;
    quint64 m_revision = 0;
    bool m_submitting = false;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMECONTEXT_H
