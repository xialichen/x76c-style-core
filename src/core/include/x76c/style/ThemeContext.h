#ifndef X76C_STYLE_THEMECONTEXT_H
#define X76C_STYLE_THEMECONTEXT_H

#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QObject>
#include <QtGlobal>

#include <functional>
#include <memory>

namespace x76c::style
{
/** @brief 只管理一次主题订阅，不拥有上下文或接收者。
 *  任一端销毁后不再启动排队中的回调。即使双方均已销毁，仍可安全取消或销毁句柄。
 *  可在任意线程取消订阅或销毁句柄，均立即生效，无须等待上下文所属线程处理清理任务。
 */
class X76C_STYLECORE_EXPORT ThemeSubscription final
{
public:
    ThemeSubscription(const ThemeSubscription &) = delete;
    ThemeSubscription &operator=(const ThemeSubscription &) = delete;
    /** @brief 转移订阅，原句柄不再管理该订阅。 */
    ThemeSubscription(ThemeSubscription &&) noexcept = default;
    /** @brief 先取消本句柄管理的订阅，再接管另一份订阅。 */
    ThemeSubscription &operator=(ThemeSubscription &&other) noexcept;
    /** @brief 销毁时自动取消，效果与调用 cancel() 相同。 */
    ~ThemeSubscription();
    /** @brief 任意线程均可重复取消本订阅，不影响其他订阅。
     *  立即拦截尚未开始的回调，包括排队交付。回调可取消自身，取消不打断也不等待已开始的回调。
     *  同一接收者改接其他上下文或重新订阅原上下文，都不会恢复本订阅的排队交付。
     */
    void cancel() noexcept;

private:
    friend class ThemeContext;
    struct Delivery;
    explicit ThemeSubscription(const std::shared_ptr<Delivery> &delivery);
    std::shared_ptr<Delivery> m_delivery;
};

/** @brief 由调用方独立持有的主题上下文。仅在所属线程访问；跨线程请交接已取得的状态值。
 *  销毁时不构造最终状态、不增版，不发布主题变化或订阅终止事件，也不替接收者选择回退主题。
 */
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
     *  比较器异常报告为内部失败。提交生效后，消费者另报的应用失败不改变本次结果或回滚状态。
     *  失败不改变状态或版本，不发出通知。调用方须保证上下文存活至返回，槽不得抛出异常。
     */
    [[nodiscard]] ThemeSubmissionResult submit(ThemeState candidate);

    /** @brief 在上下文所属线程建立独立订阅，回调在 receiver 所属线程执行。
     *  initial 取得建立时的完整状态和版本，不产生变更；changed 接收此后逐次真实变化。
     *  起点不取决于请求发起或回调执行的时刻。有效订阅即使延迟交付，也按版本逐次进入回调，
     *  不合并首尾等值的变化，不保证回调启动的异步任务按序完成。
     *  已提交但尚未发布或正在同步发布的变化只计入初始状态，不重放。不同订阅间不保证回调顺序。
     *  initial 可能在本调用返回前进入，也可能排队交付；不要假定回调时已取得返回句柄。
     *  两个回调都须有效且不抛出异常。建立期间须保证双方存活，跨线程接收须能处理排队调用。
     *  保留返回句柄以维持订阅。任一端销毁即失效；已进入的回调所需资源须保持至其退出。
     *  @throws std::invalid_argument 任一回调为空，建立前拒绝，不交付初始状态。
     */
    [[nodiscard]] ThemeSubscription subscribe(QObject &receiver,
                                              std::function<void(ThemeState, quint64)> initial,
                                              std::function<void(ThemeStateChangePtr)> changed);

    /** @brief 与 subscribe 的交付、取消及存活期约定相同，但即使同线程也将两种回调排入接收者队列。
     *  不在建立订阅或提交期间直接启动回调。须让接收线程处理事件，初始内容仍取自订阅建立时。
     */
    [[nodiscard]] ThemeSubscription subscribeQueued(QObject &receiver,
                                                    std::function<void(ThemeState, quint64)> initial,
                                                    std::function<void(ThemeStateChangePtr)> changed);

private:
    friend class ThemeTransaction;
    ThemeSubscription subscribeImpl(QObject &receiver,
                                    std::function<void(ThemeState, quint64)> initial,
                                    std::function<void(ThemeStateChangePtr)> changed,
                                    Qt::ConnectionType connection);
    ThemeSubmissionResult commit(const ThemeState &previous, const ThemeState &candidate, ThemeStateChangePtr &change);

    struct Lifetime
    {
    };

    ThemeState m_state;
    quint64 m_revision = 0;
    bool m_submitting = false;
    const std::shared_ptr<Lifetime> m_lifetime = std::make_shared<Lifetime>();
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMECONTEXT_H
