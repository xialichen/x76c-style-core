#ifndef X76C_STYLE_EXAMPLES_BUSINESSSUPPLY_H
#define X76C_STYLE_EXAMPLES_BUSINESSSUPPLY_H

#include "BaseDelivery.h"
#include "MenuBase.h"
#include <QIcon>
#include <QPixmap>
#include <optional>
#include <x76c/style/DiagnosticArguments.h>

#include <QApplication>
#include <QPointer>
#include <QString>
#include <QStyle>
#include <functional>
#include <memory>
#include <utility>

namespace x76c::style::examples
{
namespace BaseDiagnostics
{
inline DiagnosticId cannotRebuildBusiness()
{
    return identifier(QStringLiteral("CannotRebuildBusiness"));
}

inline DiagnosticId businessImplementationMismatch()
{
    return identifier(QStringLiteral("BusinessImplementationMismatch"));
}

inline DiagnosticId businessSourceChanged()
{
    return identifier(QStringLiteral("BusinessSourceChanged"));
}

inline DiagnosticId businessCreationEmpty()
{
    return identifier(QStringLiteral("BusinessCreationEmpty"));
}

inline DiagnosticId densityMismatch()
{
    return identifier(QStringLiteral("DensityMismatch"));
}

inline DiagnosticId animationMismatch()
{
    return identifier(QStringLiteral("AnimationMismatch"));
}

inline DiagnosticId savedDensityMissing()
{
    return identifier(QStringLiteral("SavedDensityMissing"));
}

inline DiagnosticId densityRebuildFailed()
{
    return identifier(QStringLiteral("DensityRebuildFailed"));
}

inline DiagnosticId densityUnconfirmed()
{
    return identifier(QStringLiteral("DensityUnconfirmed"));
}

inline DiagnosticId missingIconService()
{
    return identifier(QStringLiteral("MissingIconService"));
}

inline DiagnosticId menuIconUnavailable()
{
    return identifier(QStringLiteral("MenuIconUnavailable"));
}

} // namespace BaseDiagnostics

struct BusinessRequirements final
{
    std::optional<MenuBase::Density> m_density;
    std::optional<bool> m_animations;
};

inline QString densityName(MenuBase::Density density)
{
    return density == MenuBase::Density::Compact ? QStringLiteral("Compact") : QStringLiteral("Standard");
}

enum class DensityEvidence
{
    FromInstance,
    Unavailable
};

template <typename T>
inline BaseDelivery rejectMismatch(const DiagnosticId &reason,
                                   const QString &message,
                                   const T &required,
                                   const T &actual)
{
    const DiagnosticArgumentsCreationResult details =
        DiagnosticArguments::create({{QStringLiteral("required"), required}, {QStringLiteral("actual"), actual}});
    return rejectBase(reason, message, *details.valueOrNull());
}

inline BaseDelivery rejectDensity(const DiagnosticId &reason, const QString &message, MenuBase::Density required)
{
    const DiagnosticArgumentsCreationResult details =
        DiagnosticArguments::create({{QStringLiteral("required"), densityName(required)}});
    return rejectBase(reason, message, *details.valueOrNull());
}

/** @brief 对已持有的实例核对实际配置。拒绝时不消耗持有者的句柄。 */
template <typename Base>
[[nodiscard]] BaseDelivery deliverBusiness(std::unique_ptr<Base> &&supplied,
                                           BusinessRequirements required,
                                           DensityEvidence evidence = DensityEvidence::FromInstance,
                                           Handoff handoff = Handoff::Proceed)
{
    if (!supplied)
    {
        return deliverBase(std::move(supplied), handoff);
    }
    // MenuBase 是宿主自己的 final 实现。展示名称或 QObject 名称都不能证明实现身份。
    const MenuBase *business = dynamic_cast<MenuBase *>(supplied.get());
    if (!business)
    {
        return rejectBase(BaseDiagnostics::businessImplementationMismatch(),
                          QStringLiteral("The supplied style is not the requested business implementation."));
    }
    if (required.m_density && evidence == DensityEvidence::Unavailable)
    {
        return rejectDensity(BaseDiagnostics::densityUnconfirmed(),
                             QStringLiteral("The supplied density could not be confirmed."),
                             *required.m_density);
    }
    const MenuBase::Settings actual = business->settings();
    if (required.m_density && actual.m_density != *required.m_density)
    {
        return rejectMismatch(BaseDiagnostics::densityMismatch(),
                              QStringLiteral("The supplied menu density does not match."),
                              densityName(*required.m_density),
                              densityName(actual.m_density));
    }
    if (required.m_animations && actual.m_animations != *required.m_animations)
    {
        return rejectMismatch(BaseDiagnostics::animationMismatch(),
                              QStringLiteral("The supplied animation setting does not match."),
                              *required.m_animations,
                              actual.m_animations);
    }
    return deliverBase(std::move(supplied), handoff);
}

using BusinessCreator = std::function<std::unique_ptr<QStyle>()>;

/** @brief 宿主只借用当前业务样式。GUI 线程同步调用明确的创建途径，只接收可独占的新实例。 */
[[nodiscard]] inline BaseDelivery rebuildBusiness(QPointer<MenuBase> current,
                                                  const BusinessCreator &create,
                                                  BusinessRequirements required = {},
                                                  DensityEvidence evidence = DensityEvidence::FromInstance)
{
    if (!current || current != QApplication::style() || !create)
    {
        return rejectBase(BaseDiagnostics::cannotRebuildBusiness(),
                          QStringLiteral("No independent creation path for the current business style."));
    }
    std::unique_ptr<QStyle> supplied = create();
    if (!supplied)
    {
        if (required.m_density)
        {
            return rejectDensity(BaseDiagnostics::densityRebuildFailed(),
                                 QStringLiteral("No style was created for the required density."),
                                 *required.m_density);
        }
        return rejectBase(BaseDiagnostics::businessCreationEmpty(),
                          QStringLiteral("The business creator returned no style."));
    }
    if (!current || current != QApplication::style())
    {
        return rejectBase(BaseDiagnostics::businessSourceChanged(),
                          QStringLiteral("The current business style changed during creation."));
    }
    return deliverBusiness(std::move(supplied), required, evidence);
}

using DensityCreator = std::function<std::unique_ptr<QStyle>(MenuBase::Density)>;

/** @brief 仅按应用持有的原密度重建。缺失原值时不猜测；无可靠依据时不交付。 */
[[nodiscard]] inline BaseDelivery rebuildSavedDensity(QPointer<MenuBase> current,
                                                      std::optional<MenuBase::Density> saved,
                                                      const DensityCreator &create,
                                                      DensityEvidence evidence = DensityEvidence::FromInstance)
{
    if (!saved)
    {
        return rejectBase(BaseDiagnostics::savedDensityMissing(),
                          QStringLiteral("The original menu density is unavailable."));
    }
    if (!create)
    {
        return rejectDensity(BaseDiagnostics::cannotRebuildBusiness(),
                             QStringLiteral("No density-aware creation path is available."),
                             *saved);
    }
    return rebuildBusiness(current, [&create, saved]() { return create(*saved); }, {saved, {}}, evidence);
}

/** @brief 仅这条业务创建途径需要图标服务。直接交付成品不经过这里。 */
class IconMenuSupply final
{
public:
    using IconService = std::function<QIcon()>;

    [[nodiscard]] BaseDelivery supply(const IconService &icons, std::optional<bool> animations = {})
    {
        if (!icons)
        {
            const DiagnosticArgumentsCreationResult details =
                DiagnosticArguments::create({{QStringLiteral("input"), QStringLiteral("iconService")}});
            return rejectBase(BaseDiagnostics::missingIconService(),
                              QStringLiteral("The menu needs an icon service."),
                              *details.valueOrNull());
        }
        return create(icons, animations);
    }

    [[nodiscard]] int attempts() const noexcept
    {
        return m_attempts;
    }

private:
    BaseDelivery create(const IconService &icons, std::optional<bool> animations)
    {
        ++m_attempts;
        const QIcon openIcon = icons();
        // 延迟解码的图标即使非空，也未必能提供业务菜单所需的像素。
        if (openIcon.pixmap(16, 16).isNull())
        {
            const DiagnosticArgumentsCreationResult details = DiagnosticArguments::create(
                {{QStringLiteral("resource"), QStringLiteral("openIcon")}, {QStringLiteral("attempted"), true}});
            return rejectBase(BaseDiagnostics::menuIconUnavailable(),
                              QStringLiteral("Could not load the open icon."),
                              *details.valueOrNull());
        }
        MenuBase::Settings settings;
        if (animations)
        {
            settings.m_animations = *animations;
        }
        return deliverBase(std::make_unique<MenuBase>(settings, openIcon));
    }

    int m_attempts = 0;
};

} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUSINESSSUPPLY_H
