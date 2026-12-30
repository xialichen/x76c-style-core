#ifndef X76C_STYLE_TESTS_BASEDELIVERYTEST_H
#define X76C_STYLE_TESTS_BASEDELIVERYTEST_H

#include <x76c/style/ThemeSubmissionResult.h>

namespace x76c::style
{
class ThemeContext;
class ThemeState;
} // namespace x76c::style

namespace x76c::style::examples
{
class PreviewAppearance;

/** @brief 由宿主显式计数并提交；不向候选提供此入口。 */
struct HostSubmissions final
{
    [[nodiscard]] ThemeSubmissionResult submit(ThemeContext &context, const ThemeState &state);
    int m_count = 0;
};

void testCurrentImplementation();
void testRequiredSettings();
void testIndependentDensity();
void testActiveMenu();
void testBaseDelivery(PreviewAppearance &appearance);
} // namespace x76c::style::examples
#endif // X76C_STYLE_TESTS_BASEDELIVERYTEST_H
