#ifndef X76C_STYLE_WIDGETS_PALETTEPREFLIGHT_H
#define X76C_STYLE_WIDGETS_PALETTEPREFLIGHT_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/widgets/StyleWidgetsExport.h>

#include <QPalette>
#include <QString>

#include <functional>
#include <optional>
#include <type_traits>
#include <vector>

class QApplication;

namespace x76c::style::widgets
{
/** @brief x76c.style.widgets.palette 域，参数见 preflightPalette()。 */
namespace WidgetPaletteDiagnostics
{
/** @brief ApplicationRequired：当前没有 QApplication。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId applicationRequired();

/** @brief GuiThreadRequired：未在应用所在的 GUI 线程执行。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId guiThreadRequired();

/** @brief PaletteAuthorizationRequired：没有本次调色板授权。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId paletteAuthorizationRequired();

/** @brief WriteTargetInvalid：原外观写入目标已失效。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId writeTargetInvalid();

/** @brief RequestReplaced：宿主已改选另一请求。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId requestReplaced();

/** @brief RequestExpired：本次换色请求已过期。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId requestExpired();

/** @brief AuthorizationRevoked：宿主已撤销本次授权。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId authorizationRevoked();

/** @brief ApplicationNotAuthorized：授权未覆盖当前应用实例。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId applicationNotAuthorized();

/** @brief RequestNotCurrent：未确认本次请求及目标仍然有效。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId requestNotCurrent();

/** @brief ApplicationScopeOnly：仅支持应用全局作用范围。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId applicationScopeOnly();

/** @brief IsolationUnavailable：无法保证指定隔离条件。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId isolationUnavailable();

/** @brief AdditionalWriteRequired：环境要求对映射外项目执行额外写入。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId additionalWriteRequired();

/** @brief InvalidConstraintTarget：影响或约束的画刷目标不具体。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId invalidConstraintTarget();

/** @brief TargetNotAuthorized：授权不足以覆盖映射目标。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId targetNotAuthorized();

/** @brief GradientNotPreservable：无法同时替换为纯色并保留渐变。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId gradientNotPreservable();

/** @brief ApplicationPalettePropagation：全局设置可能影响类调色板并触发通知。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId applicationPalettePropagation();

/** @brief EffectNotAccepted：上层未接受必然出现的连带影响。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId effectNotAccepted();

/** @brief ExpectedEffect：已接受的预期连带影响，不表示已发生。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId expectedEffect();

/** @brief FontEffectNotAccepted：上层未接受必然出现的字体连带变化，无必备参数。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId fontEffectNotAccepted();

/** @brief ExpectedFontEffect：已接受预期字体变化，不表示已发生，无必备参数。 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT DiagnosticId expectedFontEffect();
} // namespace WidgetPaletteDiagnostics

/** @brief 一项具体画刷范围。多组须分别列出，不推断默认组或角色。 */
struct PaletteTarget final
{
    /** 显式给出颜色组与角色；空花括号不能代替任一参数。 */
    template <typename Group,
              typename Role,
              std::enable_if_t<std::is_convertible_v<Group, QPalette::ColorGroup> &&
                                   std::is_convertible_v<Role, QPalette::ColorRole>,
                               int> = 0>
    PaletteTarget(Group group, Role role) : m_group(group), m_role(role)
    {
    }

    QPalette::ColorGroup m_group; ///< 具体颜色组。
    QPalette::ColorRole m_role;   ///< 具体颜色角色。
};

/** @brief 上层本次明确授予的全局调色板权限，不能用样式或字体授权代替。 */
struct PaletteAuthorization final
{
    const QApplication *m_application = nullptr; ///< 借用本次获准的应用实例，调用期间须存活。
    std::vector<PaletteTarget> m_targets;        ///< 仅允许列出的具体目标；空表不授权任何画刷。
};

/** @brief 本次请求的作用范围，不将局部请求扩大为全局。 */
enum class PaletteScope
{
    Application, ///< 应用全局调色板。
    Local        ///< 仅指定区域，本适配层不支持。
};

/** @brief 宿主已知全局换色必然引起的连带变化，不是主动写入。 */
struct PaletteEffect final
{
    PaletteTarget m_target;  ///< 受影响的具体画刷。
    bool m_accepted = false; ///< 本次明确接受此影响，不扩大写入授权。
};

/** @brief 宿主对本次全局换色必然引起的字体连带变化的判断，不授权主动设置字体。 */
enum class PaletteFontEffect
{
    NotExpected, ///< 未预见必然的字体变化，不保证不变。
    NotAccepted, ///< 已预见且尚未接受。
    Accepted     ///< 已明确接受。
};

/** @brief 宿主明确判定的失效原因，对应同名无参数错误诊断。 */
enum class PaletteInvalidation
{
    WriteTargetInvalid,  ///< 外观写入目标已失效，不是指个别映射项。
    RequestReplaced,     ///< 宿主已改选另一请求，例如同一快照的另一映射。
    RequestExpired,      ///< 请求已过期。
    AuthorizationRevoked ///< 已撤销本次调色板授权。
};

/** @brief 写后由宿主提供的本次独立证据，不授予权限，也不能代替实际画刷回读。 */
struct PaletteEvidence final
{
    std::vector<PaletteTarget> m_styleChanges;  ///< 由样式处理记录确认造成最终差异的具体目标；不能仅凭预期或事件填写。
    std::vector<PaletteTarget> m_adapterWrites; ///< 审计确认本次适配层主动写入的具体画刷；不含样式或业务自行设置。
    bool m_adapterWroteFont = false;            ///< 仅审计确认本次适配层主动设置字体时为真，字体差异不构成证据。
    std::optional<QString> m_fontReadbackLimit = std::nullopt; ///< 应用字体无法可靠回读时填写原因标识。
};

/** @brief 由上层为本次检查提供的当前条件，不建立持续授权。 */
struct PaletteConditions final
{
    bool m_current = false;                              ///< 上层已确认本次请求和目标仍有效。
    std::optional<PaletteAuthorization> m_authorization; ///< 缺省不授权调色板写入。
    PaletteScope m_scope = PaletteScope::Application;    ///< 仅支持全局请求。
    bool m_requireIsolation = false;                     ///< 要求保证映射之外绝无连带变化；Qt 全局设置不能保证。
    std::optional<QString>
        m_requiredAdditionalWrite;        ///< 若环境要求主动改写映射外项目，提供其标识（例如 Font）；本适配层拒绝代写。
    std::vector<PaletteEffect> m_effects; ///< 由宿主根据业务样式等提供，不试写探测。
    std::vector<PaletteTarget> m_preserveGradients;                   ///< 要求保留渐变结构的目标，不能同时映射为纯色。
    std::optional<PaletteInvalidation> m_invalidation = std::nullopt; ///< 若指定，优先于有效性确认和授权，整组拒绝。
    /** @brief 仅使用写前复核返回的回调，在设置后同步查询所有具体画刷的业务观测限制（包括映射外画刷）。
     * 缺省或返回 std::nullopt 表示可按应用调色板复核；否则返回限制原因标识。
     * 返回空字符串或抛出异常时本项目标按 ReadbackCheckFailed 报告无法确认，仍复核其他目标。
     * 只报告限制，不提供画刷或判定完成情况。回调不得修改外观或启动事件循环。
     */
    std::function<std::optional<QString>(PaletteTarget)> m_readbackLimit = {};
    bool m_preserveFont = false;                          ///< 要求应用字体不变；复核不可撤销初始要求。
    bool m_canPreserveFont = false;                       ///< 宿主确认当前环境能保证字体不变，两个时点须分别确认。
    std::vector<PaletteTarget> m_preserveBrushes = {};    ///< 要求严格不变的映射外画刷，复核可追加、不可撤销。
    std::vector<PaletteTarget> m_canPreserveBrushes = {}; ///< 宿主按当前环境保证能隔离的具体画刷，不代表授权。
    /** @brief 仅使用复核时提供的回调，在实际设置后同步读取证据。不得修改外观或启动事件循环。
     * 缺省无额外归因，字体按应用值比较。仅填写具体组和角色。主动越权写入和样式导致最终差异的证据独立记录，可以并存。
     * 空字体限制原因按 ReadbackCheckFailed 处理。抛出异常时无法确认审计及字体（EvidenceCheckFailed），
     * 证据目标不具体时报 InvalidConstraintTarget；两者均不宣称成功，仍保留可观测画刷结果。
     */
    std::function<PaletteEvidence()> m_evidence = {};
    PaletteFontEffect m_fontEffect = PaletteFontEffect::NotExpected; ///< 当前预期的字体影响，与字体隔离要求不能冲突。
};

/** @brief 在 QApplication 所在线程预检一次明确的应用换色请求。
 * 映射规则与 generatePalette 相同。成功只返回去重后的映射，不授予权限，
 * 不写入外观、不提交主题。执行前仍须按当时条件重新核对整组请求。
 *
 * @param snapshot 就绪快照，不要求已提交。
 * @param mapping 显式列出具体目标；空表合法，未请求换色时无需调用本函数。
 * @param conditions 由调用方重新确认的本次条件；函数不持有应用指针或授权。
 * @return 映射错误沿用 PaletteDiagnostics。以下诊断域为 `x76c.style.widgets.palette`：
 * - ApplicationRequired、GuiThreadRequired：缺少 QApplication 或未在 GUI 线程。
 * - 指定 m_invalidation 时返回与 PaletteInvalidation 枚举项同名的错误，无必备参数。
 * - PaletteAuthorizationRequired、ApplicationNotAuthorized、RequestNotCurrent：缺少本次调色板权限、
 *   权限与实际应用不符或未确认请求有效。
 * - ApplicationScopeOnly、IsolationUnavailable：不支持局部请求或无法保证严格隔离。具体画刷无法隔离时附
 * group、role（qint64）。
 * - AdditionalWriteRequired：须另行授权主动修改其他项目，requiredWrite（QString）为传入的标识。
 * - TargetNotAuthorized、GradientNotPreservable：目标未授权或不能同时保留渐变，
 *   必含 tokenId（QString 完整标识）、group、role（qint64 枚举值）。
 * - InvalidConstraintTarget、EffectNotAccepted、ExpectedEffect：约束目标不具体、未接受或已接受的
 *   预期连带影响，必含 group、role（qint64 枚举值）。
 * - FontEffectNotAccepted、ExpectedFontEffect：未接受或已接受必然的字体连带变化，无必备参数。
 * - ApplicationPalettePropagation：全局设置可能重置类调色板并通知控件。
 *   此项和 ExpectedEffect 是预先提示，不表示已发生变化。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT Result<std::vector<PaletteMappingEntry>> preflightPalette(
    const ThemeSnapshot &snapshot,
    const std::vector<PaletteMappingEntry> &mapping,
    const PaletteConditions &conditions);
} // namespace x76c::style::widgets
#endif // X76C_STYLE_WIDGETS_PALETTEPREFLIGHT_H
