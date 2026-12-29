#ifndef X76C_STYLE_WIDGETS_PALETTEAPPLICATION_H
#define X76C_STYLE_WIDGETS_PALETTEAPPLICATION_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/widgets/PalettePreflight.h>
#include <x76c/style/widgets/StyleWidgetsExport.h>

#include <QBrush>
#include <QColor>
#include <QPalette>
#include <QRgba64>
#include <QString>
#include <QVector>

#include <functional>
#include <optional>
#include <vector>

namespace x76c::style::widgets
{
namespace WidgetPaletteDiagnostics
{
/** @brief TargetNotSatisfied：设置后回读的目标未满足。必含 tokenId（QString 完整标识）、
 * group 和 role（qint64，分别为颜色组与角色枚举值）。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId targetNotSatisfied();

/** @brief TargetUnconfirmed：写入后无法可靠复核。必含 tokenId（QString 完整标识）、
 * group、role（qint64 枚举值）和 reason（QString 观测限制原因标识）。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId targetUnconfirmed();
} // namespace WidgetPaletteDiagnostics

/** @brief 本次请求中一个具体目标的期望与实际画刷。 */
struct PaletteObservation final
{
    /** @brief 是否确认纯色填充且完整 16 位 RGBA 相同。返回 false 时须区分无法确认与未满足。 */
    [[nodiscard]] bool satisfied() const
    {
        return !m_readbackLimit && m_actual.style() == Qt::SolidPattern && m_actual.color().isValid() &&
               m_actual.color().rgba64() == m_expected.color().rgba64();
    }

    PaletteMappingEntry m_mapping; ///< 来源标识与目标。
    QBrush m_expected;             ///< 候选中的纯色画刷。
    QBrush m_actual;               ///< 操作结束时的应用画刷，仅在没有观测限制时有效，不代表控件绘制效果。
    std::optional<QString> m_readbackLimit = std::nullopt; ///< 有值表示无法确认，记录本项目标的限制原因。
};

/** @brief 独立的单次后端结果，不包含主题提交或持续授权。 */
struct PaletteApplicationResult final
{
    /** @brief 单次操作的执行结论。 */
    enum class Status
    {
        Rejected,         ///< 预检或复核拒绝，整组未执行。
        NoTargets,        ///< 成功，显式空映射无须写入。
        AlreadySatisfied, ///< 成功，非空映射全部满足，未重复设置。
        NotSatisfied,     ///< 已执行设置，但全部目标均未满足，逐项见 m_targets。
        Applied,          ///< 已设置应用调色板，目标全部满足。
        PartiallyApplied, ///< 已设置，部分目标确认满足，其余确认未满足。
        Unconfirmed       ///< 已设置，至少一项无法确认；其他目标的已知结论见 m_targets。
    };

    /** @brief 是否实际调用了 QApplication::setPalette()。 */
    [[nodiscard]] bool wrotePalette() const
    {
        return m_submitted.has_value();
    }

    Status m_status = Status::Rejected;        ///< 本次执行结论。
    std::vector<PaletteObservation> m_targets; ///< 按具体目标去重；拒绝时为空。
    QVector<Diagnostic> m_diagnostics;         ///< 预检诊断或写后逐项的 TargetNotSatisfied、TargetUnconfirmed。
    std::optional<QPalette> m_submitted = std::nullopt; ///< 实际传入设置操作的整份内容；未执行时为空。
};

/** @brief 在 GUI 线程独立应用一次全局调色板，不设置样式、字体或提交主题。
 * 固定本次快照和映射，先按 conditions 预检，通过后按 recheck 返回的新条件复核整组。
 * 宿主换样式或改色本身不决定请求是否有效。新请求缩小映射时，不恢复移出范围的旧画刷。
 * 仅以复核后的实际配色为底；空映射或全部目标已满足时不调用设置操作。
 * 否则一次设置完整候选，并在返回前回读实际目标。不保存授权或回调。
 * 调用期间 QApplication 须存活。结果按值保留，含图形资源时仍须遵守 Qt 的线程与生命周期约束。
 * @param snapshot 本次就绪快照，无须生效。
 * @param mapping 本次明确选定的完整映射。
 * @param conditions 用于整组预检的初始条件。
 * @param recheck 预检通过后同步调用，由宿主重新确认原请求、目标、权限、能力与隔离条件。
 * 宿主按自己的选择判断原请求，不按上下文版本或到达顺序裁决。已知失效时填写 m_invalidation，
 * 无法确认时不置 m_current。回调为空或抛出异常均按 RequestNotCurrent 拒绝。
 * 最新授权须覆盖所有原映射目标（包括已满足项），扩大授权不增加目标。
 * @return 仅报告本次操作，影响提示不代表实际发生的连带变化。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT PaletteApplicationResult
applyPalette(ThemeSnapshot snapshot,
             std::vector<PaletteMappingEntry> mapping,
             const PaletteConditions &conditions,
             std::function<PaletteConditions()> recheck);
} // namespace x76c::style::widgets
#endif // X76C_STYLE_WIDGETS_PALETTEAPPLICATION_H
