#ifndef X76C_STYLE_THEMESTATE_H
#define X76C_STYLE_THEMESTATE_H

#include <x76c/style/ThemeSnapshot.h>

namespace x76c::style
{
/** @brief 由应用确定的有效外观，与快照中的 Token 无关。 */
enum class EffectiveAppearance
{
    Unspecified, ///< 不声明明暗，不触发自动检测或回退。
    Light,       ///< 浅色。
    Dark         ///< 深色。
};

/** @brief 可独立保留的只读主题状态。设计类型实现须保持可用，直至相关值使用和清理完毕。 */
class ThemeState final
{
public:
    /** @brief 将显式提供的就绪快照和有效外观组成完整状态。允许零项快照。 */
    ThemeState(const ThemeSnapshot &snapshot, EffectiveAppearance appearance)
        : m_snapshot(snapshot), m_appearance(appearance)
    {
    }

    /** @brief 按值取得共享只读数据的快照，不依赖本状态的寿命。 */
    [[nodiscard]] ThemeSnapshot snapshot() const
    {
        return m_snapshot;
    }

    /** @brief 返回创建状态时指定的有效外观。 */
    [[nodiscard]] EffectiveAppearance appearance() const
    {
        return m_appearance;
    }

private:
    ThemeSnapshot m_snapshot;
    EffectiveAppearance m_appearance;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMESTATE_H
