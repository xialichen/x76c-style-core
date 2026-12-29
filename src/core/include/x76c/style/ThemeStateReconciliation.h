#ifndef X76C_STYLE_THEMESTATERECONCILIATION_H
#define X76C_STYLE_THEMESTATERECONCILIATION_H

#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/ThemeChangeSet.h>

#include <QtGlobal>

#include <optional>

namespace x76c::style
{
class ThemeState;
class ThemeStateChange;

/** @brief 消费者按实际采用的状态衔接通知；不决定是否采用或刷新。 */
namespace ThemeStateReconciliation
{
/** @brief 调用方对本次交付的核验结论。 */
enum class Delivery
{
    Unverified, ///< 来源不明、非当前来源或本次接收关系已经失效。
    Current     ///< 已确认来自当前来源的有效接收关系。
};

/** @brief 最近成功采用的状态与本次通知是否来自同一主题上下文。 */
enum class Source
{
    Unknown,
    Different,
    Same
};

/** @brief 实际采用的版本，不是最后收到的版本。 */
struct AdoptedRevision final
{
    Source m_source = Source::Unknown; ///< 不以版本号推断来源。
    std::optional<quint64> m_revision; ///< 已采用但版本无法确认时为空；零是合法版本。
};

/** @brief 仅 Continuous 允许复用通知的变更集与外观变化标志。 */
enum class Continuity
{
    Inapplicable,    ///< 无法确认交付有效。
    NoAdoption,      ///< 尚无已采用状态。
    DifferentSource, ///< 已采用状态来自其他上下文，版本不可比较。
    UnknownBaseline, ///< 无法确认本地起点。
    Stale,           ///< 目标版本早于已采用版本。
    Duplicate,       ///< 目标版本已经采用。
    Gap,             ///< 通知起点与已采用版本不符。
    Continuous       ///< 同源且通知从已采用版本开始。
};

/** @brief 先核对本次交付，再判断本地起点。尚未采用任何状态时传 std::nullopt。 */
[[nodiscard]] X76C_STYLECORE_EXPORT Continuity assess(const ThemeStateChange &change,
                                                      Delivery delivery,
                                                      std::optional<AdoptedRevision> adopted) noexcept;

/** @brief 两端的独立变化结论，不持有状态或通知。 */
struct Difference final
{
    ThemeChangeSet m_changes; ///< 仅比较两端快照，不累计中间变更。
    bool m_appearanceChanged; ///< 有效外观是否不同，与 Token 有无变化相互独立。
};

/** @brief 从实际采用状态重新比较到目标状态，不判断目标是否可采用。沿用 ThemeChangeSet::compare 的异常约定。 */
[[nodiscard]] X76C_STYLECORE_EXPORT Difference compare(const ThemeState &adopted, const ThemeState &target);
} // namespace ThemeStateReconciliation
} // namespace x76c::style
#endif // X76C_STYLE_THEMESTATERECONCILIATION_H
