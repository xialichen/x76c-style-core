#include "BaseDeliveryTest.h"
#include "BaseDelivery.h"
#include "BusinessSupply.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"
#include "PreviewTheme.h"
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QUuid>
#include <initializer_list>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QApplication>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyleOptionMenuItem>
#include <QtGlobal>
#include <memory>
#include <optional>
#include <utility>
#include <x76c/style/Diagnostic.h>

namespace x76c::style::examples
{
namespace
{
class Lifetime final : public QObject
{
public:
    explicit Lifetime(QObject &instance)
    {
        initConnections(instance);
    }

    int count() const
    {
        return m_count;
    }

private:
    void initConnections(QObject &instance)
    {
        QObject::connect(&instance, &QObject::destroyed, this, [this]() { ++m_count; });
    }

    int m_count = 0;
};

QSize menuSize(QStyle &style, const QSize &input = QSize(96, 16))
{
    QStyleOptionMenuItem menu;
    menu.text = QStringLiteral("Open");
    return style.sizeFromContents(QStyle::CT_MenuItem, &menu, input);
}

void checkMenuDelegation(OutlineStyle &proxy, MenuBase &base, int minimum)
{
    const QPointer<MenuBase> current = dynamic_cast<MenuBase *>(QApplication::style());
    CHECK(current && current != &base && proxy.baseStyle() == &base);
    for (int height : {16, 37})
    {
        const QSize input(96, height);
        const QSize expected(96, height == 16 ? minimum : height);
        const quint64 originalCalls = current->lastMenuCall().m_count;
        const quint64 calls = base.lastMenuCall().m_count;
        CHECK(menuSize(proxy, input) == expected);
        const MenuBase::Call record = base.lastMenuCall();
        CHECK(record.m_count == calls + 1 && record.m_label == QStringLiteral("Open"));
        CHECK(record.m_input == input && record.m_output == expected);
        CHECK(current && QApplication::style() == current && current->lastMenuCall().m_count == originalCalls);
    }
}

void checkRejected(const BaseDelivery &delivery, const DiagnosticId &reason)
{
    CHECK(!delivery.m_candidate && !delivery.m_report.qualified() && !delivery.m_report.accepted() &&
          !delivery.m_report.delivered());
    const std::optional<Diagnostic> diagnostic = delivery.m_report.diagnostic();
    CHECK(diagnostic && diagnostic->id() == reason);
}

void checkDelivered(const BaseDelivery &delivery)
{
    CHECK(delivery.m_candidate && delivery.m_report.qualified() && delivery.m_report.accepted() &&
          delivery.m_report.delivered() && !delivery.m_report.diagnostic());
}

void supplyOwned(PreviewAppearance &appearance, std::unique_ptr<MenuBase> &&base)
{
    const quint64 created = OutlineStyle::constructionCount();
    Lifetime baseLife(*base);
    const QPointer<MenuBase> observed = base.get();

    BaseDelivery delivery = deliverBase(std::move(base));
    CHECK(!base && observed && delivery.m_candidate);
    CHECK(OutlineStyle::constructionCount() == created + 1);
    Lifetime proxyLife(*delivery.m_candidate);
    checkDelivered(delivery);
    CHECK(delivery.m_candidate->baseStyle() == observed && !delivery.m_candidate->ready());
    checkMenuDelegation(*delivery.m_candidate, *observed, 24);
    CHECK(menuSize(*QApplication::style()) == QSize(96, 32));
    appearance.verify("base-transfer");
    CHECK(proxyLife.count() == 0 && baseLife.count() == 0);
    delivery.m_candidate.reset();
    CHECK(proxyLife.count() == 1 && baseLife.count() == 1);
    CHECK(!observed && delivery.m_report.accepted() && delivery.m_report.delivered());
    appearance.verify("base-released");
}

class ThemeChanges final : public QObject
{
public:
    explicit ThemeChanges(ThemeContext &context)
    {
        initConnections(context);
    }

    int count() const
    {
        return m_count;
    }

private:
    void initConnections(ThemeContext &context)
    {
        QObject::connect(&context, &ThemeContext::sig_stateChanged, this, [this]() { ++m_count; });
    }

    int m_count = 0;
};

void checkState(const ThemeContext &context, const ThemeState &expected)
{
    CHECK(context.state().appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), expected.snapshot()).isEmpty());
}

void retainPreview(PreviewAppearance &appearance)
{
    const ThemeState initial = previewTheme(QStringLiteral("#0000ff"), 2);
    ThemeContext context(initial);
    ThemeChanges changes(context);
    HostSubmissions host;
    const auto unchanged = [&appearance, &context, &changes, &initial, &host](const char *stage)
    {
        appearance.verify(stage);
        CHECK(menuSize(*QApplication::style()) == QSize(96, 32));
        CHECK(host.m_count == 0 && context.revision() == 0 && changes.count() == 0);
        checkState(context, initial);
    };
    std::unique_ptr<MenuBase> supplied = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    const QPointer<MenuBase> base = supplied.get();
    Lifetime baseLife(*base);
    unchanged("owned");
    BaseDelivery delivery = deliverBase(std::move(supplied));
    checkDelivered(delivery);
    CHECK(!supplied && delivery.m_candidate && base && delivery.m_candidate->baseStyle() == base);
    Lifetime proxyLife(*delivery.m_candidate);
    unchanged("accepted");
    delivery.m_candidate->bind(context, QUuid::createUuid(), OutlineStyle::Delivery::Queued);
    CHECK(delivery.m_candidate->bound() && !delivery.m_candidate->ready());
    CHECK(proxyLife.count() == 0 && baseLife.count() == 0);
    unchanged("waiting");

    // 取消安装计划，将同一候选移给预览持有者，不交给 QApplication。
    std::unique_ptr<OutlineStyle> preview = std::move(delivery.m_candidate);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(preview->ready() && base && preview->baseStyle() == base);
    const std::shared_ptr<const quint64> callbacks = preview->observeCallbacks();
    CHECK(*callbacks == 1);
    {
        ButtonPreview button(*preview);
        checkOutline(button, Qt::blue, 2, Qt::white);
        CHECK(preview->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 8);
        checkMenuDelegation(*preview, *base, 24);
    }
    unchanged("preview-only");
    CHECK(proxyLife.count() == 0 && baseLife.count() == 0);
    preview.reset();
    CHECK(!supplied && !base && proxyLife.count() == 1 && baseLife.count() == 1);
    unchanged("discarded");

    const ThemeState next = previewTheme(QStringLiteral("#00ff00"), 4);
    CHECK(host.submit(context, next).confirmedRevision() == 1 && host.m_count == 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(context.revision() == 1 && changes.count() == 1 && *callbacks == 1);
    checkState(context, next);
    appearance.verify("separate-host-change");
}

void checkMenuOptions(const QStyle &style, MenuBase::Settings expected)
{
    QImage canvas(96, 24, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::white);
    QPixmap icon(12, 12);
    const QColor marker(245, 17, 161);
    icon.fill(marker);
    QStyleOptionMenuItem item;
    item.state = QStyle::State_Enabled;
    item.menuItemType = QStyleOptionMenuItem::Normal;
    item.rect = canvas.rect();
    item.icon = QIcon(icon);
    QPainter painter(&canvas);
    style.drawControl(QStyle::CE_MenuItem, &item, &painter);
    painter.end();
    bool painted = false;
    for (int y = 0; y < canvas.height(); ++y)
    {
        for (int x = 0; x < canvas.width(); ++x)
        {
            painted |= canvas.pixelColor(x, y) == marker;
        }
    }
    CHECK(painted == expected.m_icons);
    CHECK(style.styleHint(QStyle::SH_Widget_Animation_Duration, &item) == (expected.m_animations ? 180 : 0));
}

class ObservedMenu final
{
public:
    std::unique_ptr<MenuBase> create(MenuBase::Settings settings)
    {
        CHECK(!m_lifetime);
        std::unique_ptr<MenuBase> instance = std::make_unique<MenuBase>(settings);
        m_base = instance.get();
        m_lifetime.emplace(*instance);
        return instance;
    }

    void checkCleared() const
    {
        CHECK(!m_base && m_lifetime && m_lifetime->count() == 1);
    }

    void checkCompactPreviewAndRelease(BaseDelivery &delivery, bool icons) const
    {
        checkDelivered(delivery);
        CHECK(m_base && m_lifetime && m_lifetime->count() == 0);
        CHECK(!m_base->settings().m_animations && m_base->settings().m_icons == icons);
        Lifetime proxyLife(*delivery.m_candidate);
        MenuBase::Settings expected;
        expected.m_animations = false;
        expected.m_icons = icons;
        checkMenuOptions(*m_base, expected);
        checkMenuOptions(*delivery.m_candidate, expected);
        checkMenuDelegation(*delivery.m_candidate, *m_base, 24);
        delivery.m_candidate.reset();
        CHECK(proxyLife.count() == 1);
        checkCleared();
    }

private:
    QPointer<MenuBase> m_base;
    std::optional<Lifetime> m_lifetime;
};

template <typename T> void checkArgument(const BaseDelivery &delivery, const QString &name, const T &expected)
{
    const std::optional<Diagnostic> problem = delivery.m_report.diagnostic();
    CHECK(problem);
    const DiagnosticArgumentValue *value = problem->arguments().find(name);
    CHECK(value && value->getIf<T>() && *value->getIf<T>() == expected);
}

void checkSavedDensity(PreviewAppearance &appearance, QPointer<MenuBase> current, MenuBase::Settings saved)
{
    using Density = MenuBase::Density;
    const quint64 count = OutlineStyle::constructionCount();
    int calls = 0;
    const auto fail = [&calls, saved](Density requested) -> std::unique_ptr<QStyle>
    {
        ++calls;
        CHECK(requested == saved.m_density);
        return {};
    };
    const BaseDelivery missing = rebuildSavedDensity(current, {}, fail);
    checkRejected(missing, BaseDiagnostics::savedDensityMissing());
    CHECK(calls == 0);
    appearance.verify("missing-setting");
    const BaseDelivery absent = rebuildSavedDensity(current, saved.m_density, {});
    checkRejected(absent, BaseDiagnostics::cannotRebuildBusiness());
    checkArgument(absent, QStringLiteral("required"), QStringLiteral("Compact"));
    CHECK(OutlineStyle::constructionCount() == count && calls == 0);
    appearance.verify("no-density-creator");
    const BaseDelivery failed = rebuildSavedDensity(current, saved.m_density, fail);
    checkRejected(failed, BaseDiagnostics::densityRebuildFailed());
    checkArgument(failed, QStringLiteral("required"), QStringLiteral("Compact"));
    CHECK(calls == 1);
    appearance.verify("rebuild-failed");
    ObservedMenu unverified;
    const BaseDelivery unknown = rebuildSavedDensity(
        current,
        saved.m_density,
        [&unverified](Density value) { return unverified.create({value, false, false}); },
        DensityEvidence::Unavailable);
    checkRejected(unknown, BaseDiagnostics::densityUnconfirmed());
    checkArgument(unknown, QStringLiteral("required"), QStringLiteral("Compact"));
    CHECK(!unknown.m_report.diagnostic()->arguments().find(QStringLiteral("actual")));
    unverified.checkCleared();
    CHECK(OutlineStyle::constructionCount() == count);
    appearance.verify("unconfirmed");
    ObservedMenu restored;
    BaseDelivery preview =
        rebuildSavedDensity(current,
                            saved.m_density,
                            [&restored, saved](Density requested)
                            {
                                CHECK(requested == saved.m_density);
                                return restored.create({requested, saved.m_animations, saved.m_icons});
                            });
    restored.checkCompactPreviewAndRelease(preview, false);
    CHECK(current && menuSize(*current) == QSize(96, 24));
    appearance.verify("saved-density");
}

void checkCompactRequest(PreviewAppearance &appearance, QPointer<MenuBase> current, int originalHeight)
{
    ObservedMenu compact;
    const BusinessRequirements required{MenuBase::Density::Compact, false};
    CHECK(current && menuSize(*current) == QSize(96, originalHeight));
    BaseDelivery preview = rebuildBusiness(
        current, [&compact]() { return compact.create({MenuBase::Density::Compact, false}); }, required);
    compact.checkCompactPreviewAndRelease(preview, true);
    CHECK(current && menuSize(*current) == QSize(96, originalHeight));
    appearance.verify("requested-compact");
}

} // namespace

void testBaseDelivery(PreviewAppearance &appearance)
{
    std::unique_ptr<MenuBase> prepared = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    CHECK(menuSize(*prepared) == QSize(96, 24));
    supplyOwned(appearance, std::make_unique<MenuBase>(MenuBase::Density::Compact));
    supplyOwned(appearance, std::move(prepared));
    const quint64 created = OutlineStyle::constructionCount();
    const BaseDelivery omitted = deliverBase(std::unique_ptr<MenuBase>{});
    CHECK(OutlineStyle::constructionCount() == created);
    checkRejected(omitted, BaseDiagnostics::missingBase());
    appearance.verify("missing-base");
    checkMenuOptions(*QApplication::style(), {});
    checkCompactRequest(appearance, dynamic_cast<MenuBase *>(QApplication::style()), 32);
    retainPreview(appearance);
}

void testCurrentImplementation()
{
    PreviewAppearance appearance;
    const QPointer<MenuBase> current = appearance.establish(MenuBase::Density::Compact);
    CHECK(current && menuSize(*current) == QSize(96, 24));
    current->setObjectName(QStringLiteral("Modern"));
    const quint64 created = OutlineStyle::constructionCount();
    const BaseDelivery unavailable = rebuildBusiness(current, {});
    checkRejected(unavailable, BaseDiagnostics::cannotRebuildBusiness());
    CHECK(OutlineStyle::constructionCount() == created && current && menuSize(*current) == QSize(96, 24));
    appearance.verify("observe-only");

    std::unique_ptr<QCommonStyle> other = std::make_unique<QCommonStyle>();
    other->setObjectName(current->objectName());
    Lifetime otherLife(*other);
    const BaseDelivery sameName = rebuildBusiness(current, [&other]() { return std::move(other); });
    checkRejected(sameName, BaseDiagnostics::businessImplementationMismatch());
    CHECK(!other && otherLife.count() == 1 && OutlineStyle::constructionCount() == created);
    CHECK(current && current->objectName() == QStringLiteral("Modern") && menuSize(*current) == QSize(96, 24));
    appearance.verify("same-name");

    QPointer<MenuBase> base;
    std::optional<Lifetime> baseLife;
    const auto createStandard = [&base, &baseLife]()
    {
        CHECK(!baseLife);
        std::unique_ptr<MenuBase> instance = std::make_unique<MenuBase>(MenuBase::Density::Standard);
        base = instance.get();
        baseLife.emplace(*instance);
        return instance;
    };
    BaseDelivery delivery = rebuildBusiness(current, createStandard);
    checkDelivered(delivery);
    CHECK(base && base != current && delivery.m_candidate->baseStyle() == base);
    CHECK(baseLife && baseLife->count() == 0 && OutlineStyle::constructionCount() == created + 1);
    Lifetime proxyLife(*delivery.m_candidate);
    checkMenuDelegation(*delivery.m_candidate, *base, 32);
    CHECK(menuSize(*current) == QSize(96, 24));
    appearance.verify("same-implementation");
    delivery.m_candidate.reset();
    CHECK(!base && proxyLife.count() == 1 && baseLife->count() == 1);
    appearance.verify("rebuilt-released");
}

void testRequiredSettings()
{
    using Density = MenuBase::Density;
    PreviewAppearance appearance;
    MenuBase::Settings saved;
    saved.m_density = Density::Compact;
    saved.m_animations = false;
    saved.m_icons = false;
    const QPointer<MenuBase> current = appearance.establish(saved);
    CHECK(current && !current->settings().m_animations && !current->settings().m_icons);
    CHECK(menuSize(*current) == QSize(96, 24));
    checkMenuOptions(*current, saved);
    const BusinessRequirements required{saved.m_density, false};
    const quint64 count = OutlineStyle::constructionCount();
    ObservedMenu standard;
    MenuBase::Settings standardSettings;
    standardSettings.m_animations = false;
    const BaseDelivery wrong = rebuildBusiness(
        current, [&standard, standardSettings]() { return standard.create(standardSettings); }, required);
    checkRejected(wrong, BaseDiagnostics::densityMismatch());
    standard.checkCleared();
    checkArgument(wrong, QStringLiteral("required"), QStringLiteral("Compact"));
    checkArgument(wrong, QStringLiteral("actual"), QStringLiteral("Standard"));
    appearance.verify("density-refused");
    ObservedMenu animations;
    const BaseDelivery animated =
        rebuildBusiness(current, [&animations]() { return animations.create({Density::Compact}); }, required);
    checkRejected(animated, BaseDiagnostics::animationMismatch());
    animations.checkCleared();
    checkArgument(animated, QStringLiteral("required"), false);
    checkArgument(animated, QStringLiteral("actual"), true);
    CHECK(OutlineStyle::constructionCount() == count);
    appearance.verify("settings-refused");
    checkSavedDensity(appearance, current, saved);
    checkCompactRequest(appearance, current, 24);
}

} // namespace x76c::style::examples
