#ifndef X76C_STYLE_WIDGETS_PALETTEPREFLIGHT_H
#define X76C_STYLE_WIDGETS_PALETTEPREFLIGHT_H

#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/widgets/StyleWidgetsExport.h>

#include <QPalette>
#include <QString>

#include <optional>
#include <type_traits>
#include <vector>

class QApplication;

namespace x76c::style::widgets
{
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
    std::vector<PaletteTarget> m_preserveGradients; ///< 要求保留渐变结构的目标，不能同时映射为纯色。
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
 * - PaletteAuthorizationRequired、ApplicationNotAuthorized、RequestNotCurrent：缺少本次调色板权限、
 *   权限与实际应用不符或未确认请求有效。
 * - ApplicationScopeOnly、IsolationUnavailable：不支持局部请求或无法保证严格隔离。
 * - AdditionalWriteRequired：须另行授权主动修改其他项目，requiredWrite（QString）为传入的标识。
 * - TargetNotAuthorized、GradientNotPreservable：目标未授权或不能同时保留渐变，
 *   必含 tokenId（QString 完整标识）、group、role（qint64 枚举值）。
 * - InvalidConstraintTarget、EffectNotAccepted、ExpectedEffect：约束目标不具体、未接受或已接受的
 *   预期连带影响，必含 group、role（qint64 枚举值）。
 * - ApplicationPalettePropagation：全局设置可能重置类调色板并通知控件。
 *   此项和 ExpectedEffect 是预先提示，不表示已发生变化。
 */
[[nodiscard]] X76C_STYLEWIDGETS_EXPORT Result<std::vector<PaletteMappingEntry>> preflightPalette(
    const ThemeSnapshot &snapshot,
    const std::vector<PaletteMappingEntry> &mapping,
    const PaletteConditions &conditions);
} // namespace x76c::style::widgets
#endif // X76C_STYLE_WIDGETS_PALETTEPREFLIGHT_H
