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

/** @brief BrushUnconfirmed：映射外画刷或恢复目标无法可靠回读，必含 group、role（qint64 枚举值）及 reason（QString
 * 原因标识）。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId brushUnconfirmed();

/** @brief FontUnconfirmed：无法复核应用字体，必含 reason（QString 原因标识）。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId fontUnconfirmed();

/** @brief BrushIsolationViolated：要求不变的画刷发生变化，必含 group、role（qint64 枚举值）。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId brushIsolationViolated();

/** @brief UnauthorizedBrushWrite：适配层主动写入映射外画刷，必含 group、role（qint64 枚举值）。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId unauthorizedBrushWrite();

/** @brief FontIsolationViolated：应用字体违反不变要求，无必备参数。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId fontIsolationViolated();

/** @brief UnauthorizedFontWrite：确认适配层越权设置字体，无必备参数。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId unauthorizedFontWrite();
/** @brief RestorationUnavailable：整组未尝试。必含 group、role（qint64 枚举值）、reason（QString）。
 * reason 为 TargetNotAuthorized（未授权）、ImpactUnconfirmed（原影响无法确认）、BrushChanged（当前画刷不符）
 * 或 DuplicateTarget（重复目标）。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId restorationUnavailable();
/** @brief BrushNotRestored：恢复后实际画刷与原画刷不同，必含 group、role（qint64 枚举值）。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId brushNotRestored();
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

/** @brief 映射外画刷的实际差异及独立的写入审计记录。 */
struct PaletteImpact final
{
    /** @brief 只按本次独立证据归因。 */
    enum class Origin
    {
        Unknown, ///< 无法确定来源。
        Style    ///< 已确认由样式引起。
    };
    PaletteTarget m_target;            ///< 受影响的画刷。
    QBrush m_before;                   ///< 写前应用画刷。
    QBrush m_after;                    ///< 写后应用画刷，有回读限制时不能据此判断差异。
    Origin m_origin = Origin::Unknown; ///< 写后差异的已知来源，不以主动写入推断终态。
    bool m_unauthorizedWrite = false;  ///< 有适配层主动越权写入证据，即使最终无色差或样式介入也报告。
    std::optional<QString> m_readbackLimit = std::nullopt; ///< 有值时无法确认该画刷的实际变化。
};

/** @brief 独立的单次后端结果，不包含主题提交或持续授权。 */
struct PaletteApplicationResult final
{
    /** @brief 单次操作的执行结论。 */
    enum class Status
    {
        Rejected,          ///< 预检或复核拒绝，整组未执行。
        NoTargets,         ///< 成功，显式空映射无须写入。
        AlreadySatisfied,  ///< 成功，非空映射全部满足，未重复设置。
        NotSatisfied,      ///< 已执行设置，但全部目标均未满足，逐项见 m_targets。
        Applied,           ///< 已设置应用调色板，目标全部满足。
        PartiallyApplied,  ///< 已设置，部分目标确认满足，其余确认未满足。
        Unconfirmed,       ///< 已设置，目标、隔离或审计证据无法确认。
        ConstraintViolated ///< 已执行，但违反本次明确限制；逐项目标仍独立报告。
    };

    /** @brief 是否实际调用了 QApplication::setPalette()。 */
    [[nodiscard]] bool wrotePalette() const
    {
        return m_submitted.has_value();
    }

    Status m_status = Status::Rejected;                 ///< 本次执行结论。
    std::vector<PaletteObservation> m_targets;          ///< 按具体目标去重；拒绝时为空。
    QVector<Diagnostic> m_diagnostics;                  ///< 预检、目标复核与本次影响诊断。
    std::optional<QPalette> m_submitted = std::nullopt; ///< 实际传入设置操作的整份内容；未执行时为空。
    std::vector<PaletteImpact> m_impacts = {};          ///< 映射外画刷的实际影响、越权或观测限制，不含仅预期的变化。
    std::optional<bool> m_fontChanged = std::nullopt;   ///< 按写前后 QApplication::font() 比较；未写或无法观测时为空。
    std::optional<QString> m_fontReadbackLimit = std::nullopt; ///< 无法观测应用字体时的原因标识。
};

/** @brief 在 GUI 线程独立应用一次全局调色板，不设置样式、字体或提交主题。
 * 固定本次快照和映射，先按 conditions 预检，通过后按 recheck 返回的新条件复核整组。
 * 宿主换样式或改色本身不决定请求是否有效。新请求缩小映射时，不恢复移出范围的旧画刷。
 * 仅以复核后的实际配色为底；空映射或全部目标已满足时不调用设置操作。
 * 否则一次设置完整候选，并在返回前回读实际目标。不保存授权或回调。
 * 调用期间 QApplication 须存活。结果按值保留，含图形资源时仍须遵守 Qt 的线程与生命周期约束。
 * @note switchPalette() 已确认提交后，仅重试换色也用本函数。宿主须另行授权，预检和写入前均须确认
 * 原来源、所依据的主题状态和映射仍为当前选择。版本相同不足以确认目标有效。
 * 本次结果不修改原提交或换色记录；用户改选后再要求原配色时按新请求处理。
 * @param snapshot 本次就绪快照，无须生效。
 * @param mapping 本次明确选定的完整映射。
 * @param conditions 用于整组预检的初始条件。
 * @param recheck 预检通过后同步调用，由宿主重新确认原请求、目标、权限、能力与隔离条件。
 * 宿主按自己的选择判断原请求，不按上下文版本或到达顺序裁决。已知失效时填写 m_invalidation，
 * 无法确认时不置 m_current。回调为空或抛出异常均按 RequestNotCurrent 拒绝。
 * 最新授权须覆盖所有原映射目标（包括已满足项），扩大授权不增加目标。
 * 字体、具体画刷隔离及保留渐变的初始要求与复核要求合并，按复核时的条件重新检查。
 * @return 主动提交范围见 wrotePalette()、m_targets 和 m_submitted；预期影响不代表实际差异。
 * 写后按应用调色板比较所有未映射画刷；样式归因须有本次证据。确认越权或隔离失败时
 * ConstraintViolated 优先于 Unconfirmed 和目标完成情况，逐项目标及诊断仍保留。
 * 仅有字体或映射外画刷观测限制时，若要求该项隔离则无法确认，否则给出警告。证据回调抛出异常时报告错误，不能确认完整成功。
 * 不判断控件绘制，也不自动恢复。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT PaletteApplicationResult
applyPalette(ThemeSnapshot snapshot,
             std::vector<PaletteMappingEntry> mapping,
             const PaletteConditions &conditions,
             std::function<PaletteConditions()> recheck);

/** @brief 一项已提交的恢复操作。 */
struct PaletteRestoration final
{
    /** @brief 写后复核结论，不代表回滚事件。 */
    enum class Outcome
    {
        Restored,    ///< 完整画刷与原值相同。
        NotRestored, ///< 可靠回读与原值不同。
        Unconfirmed  ///< 无法可靠确认。
    };
    Outcome m_outcome;                                     ///< 本项结论。
    PaletteTarget m_target;                                ///< 实际尝试的具体目标。
    QBrush m_expected;                                     ///< 要恢复的原画刷。
    QBrush m_actual;                                       ///< 写后回读；存在限制时不能据此判定成败。
    std::optional<QString> m_readbackLimit = std::nullopt; ///< 无法可靠观测时的原因标识。
};

/** @brief 独立的单次恢复结果，不改写原应用结果。 */
struct PaletteRestorationResult final
{
    /** @brief 是否实际调用 QApplication::setPalette() 尝试整组恢复。 */
    [[nodiscard]] bool wrotePalette() const
    {
        return m_submitted.has_value();
    }

    PaletteApplicationResult::Status m_status = PaletteApplicationResult::Status::Rejected; ///< 本次执行结论。
    std::vector<PaletteRestoration> m_targets;                 ///< 按请求顺序记录每项尝试，未提交时为空。
    QVector<Diagnostic> m_diagnostics;                         ///< 拒绝原因、恢复和影响诊断。
    std::optional<QPalette> m_submitted = std::nullopt;        ///< 本次实际提交内容。
    std::vector<PaletteImpact> m_impacts = {};                 ///< 恢复范围外的实际影响、越权或观测限制。
    std::optional<bool> m_fontChanged = std::nullopt;          ///< 可确认时的字体变化。
    std::optional<QString> m_fontReadbackLimit = std::nullopt; ///< 无法比较字体时的原因。
};

/** @brief 在 GUI 线程按另一次授权恢复选定画刷，不提交主题或设置样式、字体。
 * @param selected 宿主从原结果中选出的影响，每个具体组和角色至多一次。固定原画刷及受影响后的画刷，
 * 两次检查均要求原影响可确认且当前画刷仍与 m_after 一致；否则整组拒绝，不覆盖后续选择。
 * @param conditions 本次恢复的预检条件，须授权全部选定目标。保留渐变的目标不可同时要求整项恢复。
 * @param recheck 预检通过后由宿主同步重新确认选择、实际目标和全部权限。同色也不能代替有效性确认。
 * 空回调或异常按 RequestNotCurrent 拒绝。隔离、必然影响、证据、观测限制及应用生命周期同 applyPalette()。
 * @return 空请求为 NoTargets，全部原值未变为 AlreadySatisfied。否则以最新配色为底一次提交选定项的
 * m_before，逐项记录尝试和结局。BrushNotRestored 表示实际画刷不同，BrushUnconfirmed 表示无法确认。
 * 整体状态优先级同 applyPalette()。不延续授权，不承诺撤回原生事件、原子回滚或恢复旧主题。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT PaletteRestorationResult
restorePalette(const std::vector<PaletteImpact> &selected,
               const PaletteConditions &conditions,
               std::function<PaletteConditions()> recheck);
} // namespace x76c::style::widgets
#endif // X76C_STYLE_WIDGETS_PALETTEAPPLICATION_H
