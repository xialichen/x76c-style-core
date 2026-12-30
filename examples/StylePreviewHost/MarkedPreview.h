#ifndef X76C_STYLE_EXAMPLES_MARKEDPREVIEW_H
#define X76C_STYLE_EXAMPLES_MARKEDPREVIEW_H

#include "BaseDelivery.h"
#include "BusinessSupply.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include <QImage>
#include <QString>
#include <QVariant>
#include <functional>
#include <memory>
#include <utility>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>

namespace x76c::style::examples
{
using BadgeSource = std::function<QImage(const OutlineStyle &)>;

/** @brief 只有这款紧凑预览要求标记图。GUI 线程同步加载，加载方只在回调内借用已接管 B 的 P。
 *  准备方先持有 P；标记不可用时放弃 P，不把其基础实例返还给提供方。
 */
[[nodiscard]] inline BaseDelivery prepareMarkedPreview(std::unique_ptr<MenuBase> &&base, const BadgeSource &load)
{
    if (!load)
    {
        return rejectBase(BaseDiagnostics::missingBadgeSource(), QStringLiteral("A preview badge source is required."));
    }
    const MenuBase::Density required = MenuBase::Density::Compact;
    BaseDelivery preparation = deliverBusiness(std::move(base), {required, {}});
    if (!preparation.m_candidate)
    {
        return preparation;
    }
    const QImage badge = load(*preparation.m_candidate);
    if (badge.isNull())
    {
        const DiagnosticArgumentsCreationResult details =
            DiagnosticArguments::create({{QStringLiteral("resource"), QStringLiteral("previewBadge")},
                                         {QStringLiteral("implementation"), QStringLiteral("BusinessStyle")},
                                         {QStringLiteral("requiredDensity"), densityName(required)}});
        const Diagnostic problem = Diagnostic::create(BaseDiagnostics::initializationFailed(),
                                                      DiagnosticSeverity::Error,
                                                      QStringLiteral("Could not initialize the proxy preview badge."),
                                                      *details.valueOrNull())
                                       .value();
        return {DeliveryReport(DeliveryReport::Stage::InitializationFailed, problem), {}};
    }
    // 这是宿主特有的预览标记，不改变常规描边样式或基础菜单的绘制。
    preparation.m_candidate->setProperty("previewBadge", QVariant::fromValue(badge));
    return preparation;
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_MARKEDPREVIEW_H
