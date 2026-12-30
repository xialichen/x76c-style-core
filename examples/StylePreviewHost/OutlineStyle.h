#ifndef X76C_STYLE_EXAMPLES_OUTLINESTYLE_H
#define X76C_STYLE_EXAMPLES_OUTLINESTYLE_H

#include "Adoption.h"
#include "ButtonShadow.h"
#include "ButtonTokens.h"
#include <QUuid>
#include <QtGlobal>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateReconciliation.h>

#include <QPointer>
#include <QProxyStyle>
#include <QStyle>

#include <memory>
#include <optional>
#include <utility>

class QPainter;
class QStyleOption;
class QWidget;

namespace x76c::style::examples
{
/** @brief 预览普通按钮的描边样式，只接管宿主明确交付的独立实例。 */
class OutlineStyle final : public QProxyStyle
{
public:
    /** @brief 仅供 GUI 线程核对示例是否实际构造候选。不登记或持有任何实例。 */
    [[nodiscard]] static quint64 constructionCount() noexcept
    {
        return m_constructions;
    }

    enum class Owner
    {
        Unconfirmed,
        Application,
        Proxy,
        Parent
    };

    /** @brief 仅在 GUI 线程检查可见归属；未发现归属不能证明转交资格。 */
    [[nodiscard]] static Owner knownOwner(const QStyle &base);

    /** @brief 还未消耗句柄时核对实例、线程和可见归属。调用方仍须独立保证有权转交。 */
    [[nodiscard]] static bool canAccept(const QStyle *base);

    /** @brief 仅 GUI 线程。调用者须独占且有权转交，不能包装借用指针。
     *  先检查再移动，拒绝时不改变原句柄；成功后由代理清理，不自动返还。
     *  接受派生类型的原句柄，避免检查前隐式转换为 unique_ptr<QStyle> 消耗所有权。
     */
    template <typename Base>
    [[nodiscard]] static std::unique_ptr<OutlineStyle> create(std::unique_ptr<Base> &&base,
                                                              const ButtonTokens &tokens = {})
    {
        if (!canAccept(base.get()))
        {
            return {};
        }
        return std::unique_ptr<OutlineStyle>(new OutlineStyle(std::move(base), tokens));
    }

    /** @brief 从本实例下次接收状态起持续生效，直到修改或传空解除。按未取整的逻辑像素检查，不追溯已采用状态。 */
    void setMinimumWidth(std::optional<Dimension> minimum)
    {
        m_minimumWidth = minimum;
    }

    /** @brief 本实例的宽度低于局部下限。以下三个参数均为必需：
     *  tokenId（QString）为宽度 Token 的完整标识；minimumPixels（double）为本实例要求的最小宽度，
     *  actualPixels（double）为本次收到的实际宽度，两者单位均为未取整的逻辑像素。
     */
    [[nodiscard]] static DiagnosticId belowMinimumWidth();

    /** @brief 只有取得首绘和度量依据后宿主才能使用候选，不代表安装授权。 */
    [[nodiscard]] bool ready() const noexcept
    {
        return m_state.has_value();
    }

    /** @brief 本实例从同一来源跳过版本后的恢复方式，不影响其他消费者。 */
    enum class Recovery
    {
        Refresh,         ///< 按完整新状态更新，不另做比较。
        CompareEndpoints ///< 比较实际采用状态和新状态。若无法比较则按完整状态更新。
    };

    /** @brief 仅改变后续跨版本恢复策略，不重新处理已有交付。 */
    void setRecovery(Recovery recovery)
    {
        m_recovery = recovery;
    }

    /** @brief 最近一次成功采用实际使用的端点差异。未采用过或该次未使用端点比较时为空。 */
    [[nodiscard]] std::optional<ThemeStateReconciliation::Difference> recoveryDifference() const
    {
        return m_recoveryDifference;
    }

    enum class Delivery
    {
        Immediate, ///< 与同线程默认订阅一致，直接启动回调。
        Queued     ///< 初始同步与后续变化均在 GUI 队列交付时才启动回调。
    };

    /** @brief 在 GUI 线程订阅同线程上下文。source 由宿主稳定分配，交付不代表采用。 */
    void bind(ThemeContext &context, const QUuid &source, Delivery delivery = Delivery::Immediate);

    /** @brief 在 GUI 线程取消本次订阅和未开始的投递。可重复调用，不清除已有的采用结果和呈现状态。 */
    void unbind();

    /** @brief 当前订阅是否存在且来源仍然存活，与交付、首绘条件分别判断。 */
    [[nodiscard]] bool bound() const noexcept
    {
        return !m_context.isNull();
    }

    /** @brief 当前有效订阅的来源，初始同步前即可查询。取消或来源销毁后为空，不影响已采用状态的归属。 */
    [[nodiscard]] std::optional<QUuid> receivingSource() const noexcept
    {
        return bound() ? std::optional<QUuid>(m_source) : std::nullopt;
    }

    /** @brief 仅供宿主复核已确认来自当前订阅的通知。断开后返回不适用，不触发交付或刷新。 */
    [[nodiscard]] ThemeStateReconciliation::Continuity assessCurrent(const ThemeStateChange &change) const noexcept;

    /** @brief 本实例累计启动的订阅回调数。进入回调即计数，不等待排队交付或采用。 */
    [[nodiscard]] quint64 subscriptionCallbackCount() const noexcept
    {
        return *m_subscriptionCallbackCount;
    }

    /** @brief GUI 线程只读观察累计回调次数。计数可独立保留，不延长实例和订阅的寿命。 */
    [[nodiscard]] std::shared_ptr<const quint64> observeCallbacks() const noexcept
    {
        return m_subscriptionCallbackCount;
    }

    /** @brief 首次交付前为空；拒绝不改变上一次成功采用的来源和版本。 */
    [[nodiscard]] std::optional<Adoption> adoption() const
    {
        return m_adoption;
    }

    /** @brief 最近一次实际交付的完整状态，仅供宿主核对。拒绝时不能将它用于绘制或度量。 */
    [[nodiscard]] std::optional<ThemeState> lastDelivery() const
    {
        return m_lastDelivery;
    }

    /** @brief 最近成功采用的完整状态；无状态时不得安装。 */
    [[nodiscard]] std::optional<ThemeState> state() const
    {
        return m_state;
    }

    /** @brief 原输入能否通过局部检查、这次任务能否写回当前实例是两个独立结论。 */
    struct Completion final
    {
        bool m_compatible;
        bool m_current;
    };

    /** @brief 在 GUI 线程把下一次交付的采用分成两步。示例一次仅保留一个未完成任务。 */
    void deferNextAdoption() noexcept
    {
        m_deferNext = bound() && !m_pending;
    }

    /** @brief 已经检查 Token，尚未完成本次实例限制检查。与未启动的订阅回调不同。 */
    [[nodiscard]] bool hasPendingAdoption() const noexcept
    {
        return m_pending.has_value();
    }

    /** @brief 在 GUI 线程完成已经开始的检查。没有待完成任务时返回空，过期任务不能写回。 */
    [[nodiscard]] std::optional<Completion> finishPendingAdoption();

    /** @brief 设置当前目标和许可。无明确授权、缺少提供方或必要输入时按无阴影绘制。 */
    void setShadowTarget(const ShadowTarget &target)
    {
        m_shadowTarget = target;
    }

    /** @brief 用已采用的 shadow.color 和 shadow.radius 生成遮罩，必要条件不全则不开始。 */
    [[nodiscard]] std::optional<ButtonShadow> startShadow() const;
    /** @brief 仅采用已完成且仍适用的独立资源。失败不覆盖现有缓存，不写主题状态。 */
    [[nodiscard]] bool acceptShadow(const ButtonShadow &shadow);
    /** @brief 返回当前可用的缓存图像；未生成或不再适用时返回空图像。 */
    [[nodiscard]] QImage cachedShadow() const;

    /** @brief 普通按钮只用强调色画四边，内部沿用 Button 画刷，Dark 时增加白色辅助高光。文字按主题色居中。 */
    void drawControl(ControlElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override;

    /** @brief PM_ButtonMargin 为单侧 6 个逻辑像素加实际描边宽度。未就绪时不提供按钮度量。 */
    int pixelMetric(PixelMetric metric,
                    const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override;

private:
    using QProxyStyle::setBaseStyle;
    OutlineStyle(std::unique_ptr<QStyle> base, const ButtonTokens &tokens);
    void consider(const ThemeState &state, const Revision &attempt, std::optional<quint64> previous);

    struct Preparation final
    {
        ThemeState m_state;
        Adoption m_report;
        std::optional<Dimension> m_minimum;
        bool m_current = true;
    };

    Completion complete(Preparation work);
    void refresh(const ThemeState &state, const Adoption &report);

    std::optional<ButtonShadow::Inputs> shadowInputs() const;

    inline static quint64 m_constructions = 0;
    const ButtonTokens m_tokens;
    ShadowTarget m_shadowTarget;
    std::optional<ButtonShadow> m_shadow;
    Recovery m_recovery = Recovery::Refresh;
    std::optional<ThemeStateReconciliation::Difference> m_recoveryDifference;
    const std::shared_ptr<quint64> m_subscriptionCallbackCount = std::make_shared<quint64>(0);
    std::optional<Dimension> m_minimumWidth;
    int m_width = 0;
    bool m_highlight = false;
    Adoption m_deliveryLog;
    bool m_deferNext = false;
    std::optional<Preparation> m_pending;
    std::optional<Adoption> m_adoption;
    std::optional<ThemeState> m_lastDelivery;
    std::optional<ThemeState> m_state;
    QUuid m_source;
    QPointer<ThemeContext> m_context;
    std::optional<ThemeSubscription> m_subscription;
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_OUTLINESTYLE_H
