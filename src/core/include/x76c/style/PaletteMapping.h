#ifndef X76C_STYLE_PALETTEMAPPING_H
#define X76C_STYLE_PALETTEMAPPING_H

#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/TokenId.h>

#include <QPalette>

#include <type_traits>
#include <vector>

namespace x76c::style
{
class ThemeSnapshot;

/** @brief x76c.style.palette 域。所有诊断必含 tokenId（QString 完整标识）、
 * group 和 role（qint64，分别为传入的 QPalette 颜色组与角色枚举值）。
 */
namespace PaletteDiagnostics
{
/** @brief MissingValue：快照中没有可用值，不推断缺值原因。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingValue();

/** @brief TypeMismatch：已有值不满足内置颜色类型。必含 QString 参数 expectedNamespace、
 * expectedLocalName（x76c.style、Color），设计值另含 actualNamespace、actualLocalName（实际类型标识）。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId typeMismatch();

/** @brief InvalidTarget：颜色组或角色不具体；诊断中的原始枚举值不能用作画刷索引。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidTarget();

/** @brief SourceConflict：同一目标指定不同来源。tokenId 和必含的 otherTokenId（QString）
 * 按 TokenId 升序给出两个冲突来源的完整标识。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId sourceConflict();
} // namespace PaletteDiagnostics

/** @brief 从一个颜色 Token 到一个具体画刷的映射，不含写入授权。 */
struct PaletteMappingEntry final
{
    /** @brief 显式指定来源、单个颜色组和角色，不接受空花括号代替组或角色。
     * 生成候选时检查枚举值是否为具体目标。
     */
    template <typename Group,
              typename Role,
              std::enable_if_t<std::is_convertible_v<Group, QPalette::ColorGroup> &&
                                   std::is_convertible_v<Role, QPalette::ColorRole>,
                               int> = 0>
    PaletteMappingEntry(const TokenId &source, Group group, Role role) : m_source(source), m_group(group), m_role(role)
    {
    }

    TokenId m_source;             ///< 快照中内置 Color 的完整标识。
    QPalette::ColorGroup m_group; ///< Active、Inactive 或 Disabled。
    QPalette::ColorRole m_role;   ///< 具体颜色角色，不接受 NoRole。
};

/** @brief 以 input 为底，只将指定画刷替换为快照颜色的纯色画刷。
 * 整项替换目标，不沿用原渐变、纹理、图案或无填充状态。未映射画刷保留完整内容与变换。
 * 逐分量保留 sRGB 的 16 位 RGBA，不与背景合成。完全透明时仍保留 RGB 和纯色填充。
 * 快照无需生效，不要求应用对象，不修改输入或应用外观。失败不交付候选。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT Result<QPalette> generatePalette(const ThemeSnapshot &snapshot,
                                                                     const PaletteMappingEntry &mapping,
                                                                     const QPalette &input);

/** @brief 逐项列出具体目标，整组成功才交付完整候选。失败返回问题项的诊断。
 * 每项与单项映射一样，以保留完整 16 位 RGBA 的纯色画刷替换目标，未映射画刷不变。
 * 多组或全部组分别列出各组，不接受 QPalette::All 作为单组。
 * 同一目标按完整 TokenId 合并重复来源。不同标识即使同色或存在引用关系也冲突，
 * 在读取快照颜色前拒绝；同一目标有多个冲突来源时报告标识升序的前两个。映射不可省略；
 * 显式空映射原样返回 input，仍须提供就绪快照（可以为空）。不修改输入或应用外观。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT Result<QPalette> generatePalette(const ThemeSnapshot &snapshot,
                                                                     const std::vector<PaletteMappingEntry> &mapping,
                                                                     const QPalette &input);
} // namespace x76c::style
#endif // X76C_STYLE_PALETTEMAPPING_H
