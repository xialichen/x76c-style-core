#ifndef X76C_TESTS_THEMERUNTIMEHOST_RUNTIME_H
#define X76C_TESTS_THEMERUNTIMEHOST_RUNTIME_H

#include <x76c/style/ThemeState.h>

namespace runtime
{
/** @brief 仅交接两份就绪快照和共用外观，由宿主调度上下文操作。 */
void run(const x76c::style::ThemeSnapshot &blue,
         const x76c::style::ThemeSnapshot &green,
         x76c::style::EffectiveAppearance appearance);
/** @brief 用两份单色就绪快照核对预览订阅的跨线程交付与取消。 */
void verifySlowCancellation(const x76c::style::ThemeSnapshot &blue, const x76c::style::ThemeSnapshot &green);
} // namespace runtime
#endif
