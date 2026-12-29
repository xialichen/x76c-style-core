#ifndef X76C_STYLE_WIDGETS_PALETTESWITCH_H
#define X76C_STYLE_WIDGETS_PALETTESWITCH_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>
#include <x76c/style/widgets/StyleWidgetsExport.h>

#include <functional>
#include <optional>
#include <vector>

namespace x76c::style
{
class ThemeContext;

namespace widgets
{
namespace WidgetPaletteDiagnostics
{
/** @brief ContextThreadRequired：目标上下文不属于当前 GUI 线程，无必备参数。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId contextThreadRequired();
} // namespace WidgetPaletteDiagnostics

/** @brief 同一次协调换色各阶段的独立结果，不保留授权或回调。
 * 提交成功时，按 m_submission->status() 判断主题变更，按 m_application->wrotePalette() 判断实际写入。
 * 主题变更时可能没有目标或目标已满足；无变化提交仍可按本次授权写入。
 */
struct PaletteSwitchResult final
{
    /** @brief 本次提交成功（含无变化），但后端拒绝执行、全部未满足、仅部分完成或违反明确约束。
     * 仅依据本次结果判断。返回 false 不代表全部成功：提交未成功或后端无法确认（Unconfirmed）
     * 时也返回 false，须分别查看各阶段结果及诊断。
     */
    [[nodiscard]] bool isPartialSuccess() const
    {
        using Status = PaletteApplicationResult::Status;
        return m_submission && m_submission->confirmedRevision() && m_application &&
               (m_application->m_status == Status::Rejected || m_application->m_status == Status::NotSatisfied ||
                m_application->m_status == Status::PartiallyApplied ||
                m_application->m_status == Status::ConstraintViolated);
    }

    Result<std::vector<PaletteMappingEntry>> m_preflight;  ///< 整组预检，含影响提示或拒绝原因。
    std::optional<ThemeSubmissionResult> m_submission;     ///< 预检失败时为空，否则为本次提交结果。
    std::optional<PaletteApplicationResult> m_application; ///< 仅提交成功时有值，含写前复核结论。
};

/** @brief 在 GUI 线程预检候选状态的映射并协调一次主题提交与全局换色。
 * @param context 须属于当前 GUI 线程，否则预检拒绝（ContextThreadRequired）。由宿主调度，
 * 调用期间上下文与 QApplication 须存活且不迁移。主题订阅与槽遵循 ThemeContext 的契约。
 * @param candidate 已准备好的完整候选状态；仅用它的快照换色，不重新准备主题。
 * @param mapping 本次完整映射，显式空表合法。
 * @param conditions 初始条件。整组预检遵循 preflightPalette()；拒绝时不提交。
 * @param recheck 仅提交成功后同步复核一次，含无变化提交。授权、异常、回读与影响规则同 applyPalette()。
 * @param completed 可选同步观察者。有后端结果时调用一次，参数仅在回调内有效，可复制保留。
 * 回调抛出的异常被忽略。回调不得修改外观或启动事件循环。
 * @return 提交失败不执行后端。成功后即使后端拒绝也不回退主题。实际变化在后端结果确定且观察者
 * 返回后发布一次，无变化不发布。交接和同步发布期间仍拒绝对同一上下文的重入提交。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT PaletteSwitchResult
switchPalette(ThemeContext &context,
              ThemeState candidate,
              std::vector<PaletteMappingEntry> mapping,
              PaletteConditions conditions,
              std::function<PaletteConditions()> recheck,
              std::function<void(const PaletteApplicationResult &)> completed = {});
} // namespace widgets
} // namespace x76c::style
#endif // X76C_STYLE_WIDGETS_PALETTESWITCH_H
