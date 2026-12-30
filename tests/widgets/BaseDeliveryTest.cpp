#include "BaseDeliveryTest.h"
#include "Adoption.h"
#include "BaseDelivery.h"
#include "BaseSelection.h"
#include "BusinessSupply.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "ButtonTokens.h"
#include "FillStyle.h"
#include "Lifetime.h"
#include "MarkedPreview.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"
#include "PreviewSequence.h"
#include "PreviewTheme.h"
#include <QAbstractAnimation>
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QIcon>
#include <QIconEngine>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QRect>
#include <QUuid>
#include <QVariant>
#include <QVariantAnimation>
#include <functional>
#include <initializer_list>
#include <vector>
#include <x76c/style/Color.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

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

    QPointer<MenuBase> instance() const
    {
        return m_base;
    }

    void checkAlive() const
    {
        CHECK(m_base && m_lifetime && m_lifetime->count() == 0);
    }

    void checkCleared() const
    {
        CHECK(!m_base && m_lifetime && m_lifetime->count() == 1);
    }

    void checkCompactPreviewAndRelease(BaseDelivery &delivery, bool icons) const
    {
        checkDelivered(delivery);
        checkAlive();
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

template <typename T> void checkDiagnosticValue(const Diagnostic &diagnostic, const QString &name, const T &expected)
{
    const DiagnosticArgumentValue *value = diagnostic.arguments().find(name);
    CHECK(value && value->getIf<T>() && *value->getIf<T>() == expected);
}

template <typename T> void checkArgument(const BaseDelivery &delivery, const QString &name, const T &expected)
{
    const std::optional<Diagnostic> problem = delivery.m_report.diagnostic();
    CHECK(problem);
    checkDiagnosticValue(*problem, name, expected);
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

// 给正在工作的样式附加真实的业务状态；仅宿主知道这些关联。
class ActiveMenu final
{
public:
    ActiveMenu(MenuBase &current, PreviewAppearance &window, ThemeContext &context)
        : m_animation(new QVariantAnimation(&current)), m_widgetPreview(&window)
    {
        m_animation->setStartValue(0);
        m_animation->setEndValue(100);
        m_animation->setDuration(2000);
        m_animation->setLoopCount(-1);
        m_animation->start();
        m_animation->setCurrentTime(600);
        current.setProperty("previewWindow", QVariant::fromValue(m_widgetPreview));
        QImage cached(96, 24, QImage::Format_ARGB32);
        cached.fill(Qt::blue);
        current.setProperty("menuCache", cached);
        current.setProperty("refreshCount", 0);
        initConnections(current, context);
    }

    void verify(const MenuBase &current, int updates) const
    {
        checkMenuOptions(current, {MenuBase::Density::Compact, false, false});
        CHECK(m_animation && m_animation->parent() == &current && m_animation->state() == QAbstractAnimation::Running);
        CHECK(m_animation->currentTime() == 600 && m_animation->currentValue().toInt() == 30);
        CHECK(m_widgetPreview && m_widgetPreview->style() == &current);
        CHECK(current.property("previewWindow").value<QPointer<QWidget>>() == m_widgetPreview);
        const QImage cache = current.property("menuCache").value<QImage>();
        CHECK(cache.size() == QSize(96, 24) && cache.pixelColor(0, 0) == Qt::blue);
        CHECK(current.property("refreshCount").isValid() && current.property("refreshCount").toInt() == updates);
    }

    static void checkFresh(const MenuBase &base)
    {
        CHECK(!base.findChild<QVariantAnimation *>());
        CHECK(!base.property("previewWindow").isValid() && !base.property("menuCache").isValid());
        CHECK(!base.property("refreshCount").isValid());
    }

private:
    static void initConnections(MenuBase &current, ThemeContext &context)
    {
        QObject::connect(&context,
                         &ThemeContext::sig_stateChanged,
                         &current,
                         [&current]()
                         { current.setProperty("refreshCount", current.property("refreshCount").toInt() + 1); });
    }

    QPointer<QVariantAnimation> m_animation;
    QPointer<QWidget> m_widgetPreview;
};

class SelectedCreation final
{
public:
    SelectedCreator operator()(PreviewImplementation implementation)
    {
        ++m_lookups;
        return [this, implementation](std::optional<MenuBase::Density> density)
        { return create(implementation, density); };
    }

    SuppliedBase create(PreviewImplementation implementation, std::optional<MenuBase::Density> density)
    {
        CHECK(!m_life);
        std::unique_ptr<QStyle> style;
        if (implementation == PreviewImplementation::Fusion)
        {
            ++m_fusion;
            CHECK(!density);
            style = createHostStyle(QStringLiteral("Fusion"));
        }
        else
        {
            ++m_business;
            style = std::make_unique<MenuBase>(density.value_or(MenuBase::Density::Standard));
        }
        CHECK(style);
        m_instance = style.get();
        m_life.emplace(*style);
        return {std::move(style),
                implementation == PreviewImplementation::Fusion ? CreationOrigin::QtFusion
                                                                : CreationOrigin::Unspecified};
    }

    void checkUnused(quint64 previous) const
    {
        CHECK(m_lookups == 0 && m_fusion == 0 && m_business == 0 && !m_life &&
              OutlineStyle::constructionCount() == previous);
    }

    void checkRejectedInstance(quint64 previous) const
    {
        CHECK(m_lookups == 1 && m_life && m_life->count() == 1 && !m_instance &&
              OutlineStyle::constructionCount() == previous);
    }

    void release(BaseDelivery &delivery) const
    {
        CHECK(m_instance && m_life && m_life->count() == 0);
        CHECK(delivery.m_candidate && delivery.m_candidate->baseStyle() == m_instance);
        Lifetime proxy(*delivery.m_candidate);
        delivery.m_candidate.reset();
        CHECK(!m_instance && proxy.count() == 1 && m_life->count() == 1);
    }

    int m_fusion = 0;
    int m_lookups = 0;
    int m_business = 0;
    QPointer<QStyle> m_instance;

private:
    std::optional<Lifetime> m_life;
};

void requiredFusion(PreviewAppearance &appearance)
{
    SelectedCreation creator;
    PreviewRequest request;
    request.m_proxy.m_implementation = PreviewImplementation::Fusion;
    BaseDelivery delivery = supplySelected(request, std::ref(creator));
    checkDelivered(delivery);
    CHECK(creator.m_fusion == 1 && creator.m_business == 0);
    CHECK(creator.m_instance && creator.m_instance != QApplication::style());
    CHECK(delivery.m_candidate->baseStyle() == creator.m_instance);
    CHECK(menuSize(*delivery.m_candidate) == menuSize(*creator.m_instance));
    appearance.verify("required-fusion");
    creator.release(delivery);
    appearance.verify("released-fusion");
}

void conflictingSelection(PreviewAppearance &appearance)
{
    using Implementation = PreviewImplementation;
    const quint64 created = OutlineStyle::constructionCount();
    SelectedCreation creator;
    PreviewRequest request;
    request.m_proxy.m_implementation = Implementation::Fusion;
    request.m_application.m_implementation = Implementation::Business;
    const BaseDelivery conflict = supplySelected(request, std::ref(creator));
    checkRejected(conflict, BaseDiagnostics::implementationConflict());
    checkArgument(conflict, QStringLiteral("proxy"), QStringLiteral("Fusion"));
    checkArgument(conflict, QStringLiteral("application"), QStringLiteral("BusinessStyle"));
    creator.checkUnused(created);
    appearance.verify("implementation-conflict");
    request.m_proxy = {Implementation::Business, MenuBase::Density::Compact};
    request.m_application.m_density = MenuBase::Density::Standard;
    const BaseDelivery density = supplySelected(request, std::ref(creator));
    checkRejected(density, BaseDiagnostics::densityConflict());
    checkArgument(density, QStringLiteral("proxy"), QStringLiteral("Compact"));
    checkArgument(density, QStringLiteral("application"), QStringLiteral("Standard"));
    creator.checkUnused(created);
    appearance.verify("density-conflict");
    request.m_proxy = {Implementation::Fusion, {}};
    request.m_application = {{}, MenuBase::Density::Compact};
    for (int direction = 0; direction < 2; ++direction)
    {
        const BaseDelivery unsupported = supplySelected(request, std::ref(creator));
        checkRejected(unsupported, BaseDiagnostics::incompatibleDensity());
        checkArgument(unsupported, QStringLiteral("implementation"), QStringLiteral("Fusion"));
        checkArgument(unsupported, QStringLiteral("density"), QStringLiteral("Compact"));
        checkArgument(unsupported, QStringLiteral("proxyRequiresImplementation"), direction == 0);
        checkArgument(unsupported, QStringLiteral("proxyRequiresDensity"), direction == 1);
        checkArgument(unsupported, QStringLiteral("applicationRequiresImplementation"), direction == 1);
        checkArgument(unsupported, QStringLiteral("applicationRequiresDensity"), direction == 0);
        creator.checkUnused(created);
        appearance.verify("unsupported-density");
        std::swap(request.m_proxy, request.m_application);
    }
}

void recommendedFusion(PreviewAppearance &appearance)
{
    SelectedCreation creator;
    PreviewRequest request;
    request.m_recommendation = PreviewImplementation::Fusion;
    const quint64 before = OutlineStyle::constructionCount();
    const BaseDelivery omitted = supplySelected(request, std::ref(creator));
    checkRejected(omitted, BaseDiagnostics::missingBase());
    creator.checkUnused(before);
    appearance.verify("no-implicit-recommendation");
    request.m_application = {PreviewImplementation::Business, MenuBase::Density::Compact};
    BaseDelivery delivery = supplySelected(request, std::ref(creator));
    checkDelivered(delivery);
    CHECK(creator.m_business == 1 && creator.m_fusion == 0);
    MenuBase *base = dynamic_cast<MenuBase *>(creator.m_instance.data());
    CHECK(base && delivery.m_candidate->baseStyle() == base);
    checkMenuDelegation(*delivery.m_candidate, *base, 24);
    appearance.verify("business-over-recommendation");
    creator.release(delivery);
    appearance.verify("released-business");
}

// Qt 图标可以有引擎，但无法为菜单生成像素。
class UnreadableIcon final : public QIconEngine
{
public:
    QIconEngine *clone() const override
    {
        return new UnreadableIcon;
    }

    void paint(QPainter *, const QRect &, QIcon::Mode, QIcon::State) override {}

    QPixmap pixmap(const QSize &, QIcon::Mode, QIcon::State) override
    {
        return {};
    }
};

void requireMenuIcons(PreviewAppearance &appearance)
{
    const quint64 created = OutlineStyle::constructionCount();
    IconMenuSupply creator;
    const BaseDelivery missing = creator.supply({});
    checkRejected(missing, BaseDiagnostics::missingIconService());
    checkArgument(missing, QStringLiteral("input"), QStringLiteral("iconService"));
    CHECK(creator.attempts() == 0 && OutlineStyle::constructionCount() == created);
    appearance.verify("icons-not-provided");
    int reads = 0;
    const BaseDelivery unavailable = creator.supply(
        [&reads]()
        {
            ++reads;
            return QIcon();
        });
    checkRejected(unavailable, BaseDiagnostics::menuIconUnavailable());
    checkArgument(unavailable, QStringLiteral("resource"), QStringLiteral("openIcon"));
    checkArgument(unavailable, QStringLiteral("attempted"), true);
    CHECK(creator.attempts() == 1 && reads == 1 && OutlineStyle::constructionCount() == created);
    appearance.verify("icon-unavailable");
    const QIcon unreadable(new UnreadableIcon);
    CHECK(!unreadable.isNull() && unreadable.pixmap(16, 16).isNull());
    const BaseDelivery unusable = creator.supply(
        [&reads, &unreadable]()
        {
            ++reads;
            return unreadable;
        });
    checkRejected(unusable, BaseDiagnostics::menuIconUnavailable());
    checkArgument(unusable, QStringLiteral("resource"), QStringLiteral("openIcon"));
    checkArgument(unusable, QStringLiteral("attempted"), true);
    CHECK(creator.attempts() == 2 && reads == 2 && OutlineStyle::constructionCount() == created);
    appearance.verify("icon-unreadable");
}

void optionalMenuAnimation(PreviewAppearance &appearance)
{
    QPixmap image(12, 12);
    image.fill(Qt::magenta);
    const QIcon openIcon(image);
    IconMenuSupply creator;
    int reads = 0;
    const auto load = [&openIcon, &reads]()
    {
        ++reads;
        return openIcon;
    };
    BaseDelivery delivery = creator.supply(load);
    checkDelivered(delivery);
    CHECK(creator.attempts() == 1 && reads == 1);
    MenuBase *base = dynamic_cast<MenuBase *>(delivery.m_candidate->baseStyle());
    CHECK(base && base->settings().m_animations);
    Lifetime original(*base);
    Lifetime proxy(*delivery.m_candidate);
    CHECK(delivery.m_candidate->standardIcon(QStyle::SP_DialogOpenButton).cacheKey() == openIcon.cacheKey());
    checkMenuOptions(*delivery.m_candidate, {});
    checkMenuDelegation(*delivery.m_candidate, *base, 32);
    appearance.verify("animation-omitted");
    delivery.m_candidate.reset();
    CHECK(original.count() == 1 && proxy.count() == 1);
    appearance.verify("icon-menu-released");
    BaseDelivery quiet = creator.supply(load, false);
    checkDelivered(quiet);
    CHECK(creator.attempts() == 2 && reads == 2);
    Lifetime quietBase(*quiet.m_candidate->baseStyle());
    Lifetime quietProxy(*quiet.m_candidate);
    checkMenuOptions(*quiet.m_candidate, {MenuBase::Density::Standard, false});
    appearance.verify("animation-disabled");
    quiet.m_candidate.reset();
    CHECK(quietBase.count() == 1 && quietProxy.count() == 1);
    appearance.verify("quiet-released");
}

void creationWithoutInstance(PreviewAppearance &appearance)
{
    using Implementation = PreviewImplementation;
    const quint64 created = OutlineStyle::constructionCount();
    PreviewRequest request;
    request.m_application = {Implementation::Business, MenuBase::Density::Compact};
    request.m_recommendation = Implementation::Fusion;
    int attempts = 0;
    const auto fail = [&attempts](Implementation selected) -> SelectedCreator
    {
        CHECK(selected == Implementation::Business);
        return [&attempts](std::optional<MenuBase::Density> density) -> SuppliedBase
        {
            ++attempts;
            CHECK(density == MenuBase::Density::Compact);
            return {};
        };
    };
    const BaseDelivery empty = supplySelected(request, fail);
    checkRejected(empty, BaseDiagnostics::creationEmpty());
    checkArgument(empty, QStringLiteral("implementation"), QStringLiteral("BusinessStyle"));
    checkArgument(empty, QStringLiteral("attempted"), true);
    CHECK(!empty.m_report.diagnostic()->arguments().find(QStringLiteral("actual")));
    CHECK(attempts == 1 && OutlineStyle::constructionCount() == created);
    appearance.verify("attempted-without-instance");
}

// 仅宿主知道替代途径。它们真实可用，但都不属于本次指定的来源。
class OtherSources final
{
public:
    std::unique_ptr<QStyle> fusion()
    {
        ++m_fusion;
        return createHostStyle(QStringLiteral("Fusion"));
    }

    std::unique_ptr<QStyle> platform()
    {
        ++m_platform;
        return createHostStyle(QStringLiteral("Windows"));
    }

    std::unique_ptr<QStyle> sameName()
    {
        ++m_sameName;
        std::unique_ptr<QStyle> other = std::make_unique<QCommonStyle>();
        other->setObjectName(QStringLiteral("BusinessStyle"));
        return other;
    }

    SelectedCreator operator()(PreviewImplementation chosen)
    {
        ++m_lookups;
        if (chosen == PreviewImplementation::Fusion)
        {
            return [this](std::optional<MenuBase::Density>)
            { return SuppliedBase{fusion(), CreationOrigin::QtFusion}; };
        }
        return {};
    }

    int lookups() const noexcept
    {
        return m_lookups;
    }

    void checkCalls(int expected) const
    {
        CHECK(m_fusion == expected && m_platform == expected && m_sameName == expected);
    }

private:
    int m_fusion = 0;
    int m_lookups = 0;
    int m_platform = 0;
    int m_sameName = 0;
};

void unavailableImplementation(PreviewAppearance &appearance)
{
    const quint64 created = OutlineStyle::constructionCount();
    OtherSources alternatives;
    const QPointer<MenuBase> current = dynamic_cast<MenuBase *>(QApplication::style());
    CHECK(current && current->proxy() == current);
    const quint64 calls = current->lastMenuCall().m_count;
    PreviewRequest request;
    request.m_application.m_implementation = PreviewImplementation::Business;
    request.m_recommendation = PreviewImplementation::Fusion;
    const BaseDelivery unavailable = supplySelected(request, std::ref(alternatives));
    CHECK(alternatives.lookups() == 1);
    alternatives.checkCalls(0);
    checkRejected(unavailable, BaseDiagnostics::implementationUnavailable());
    checkArgument(unavailable, QStringLiteral("implementation"), QStringLiteral("BusinessStyle"));
    checkArgument(unavailable, QStringLiteral("attempted"), false);
    CHECK(!unavailable.m_report.diagnostic()->arguments().find(QStringLiteral("actual")));
    CHECK(OutlineStyle::constructionCount() == created);
    CHECK(current && current->proxy() == current && current->lastMenuCall().m_count == calls);
    CHECK(menuSize(*current) == QSize(96, 32));
    appearance.verify("business-unavailable");
    // 失败操作结束后，宿主单独调用三个正对照；不把这些实例交给代理。
    CHECK(alternatives(PreviewImplementation::Fusion)({}).m_instance);
    CHECK(alternatives.platform());
    const std::unique_ptr<QStyle> other = alternatives.sameName();
    CHECK(other && other->objectName() == QStringLiteral("BusinessStyle") && !dynamic_cast<MenuBase *>(other.get()));
    alternatives.checkCalls(1);
    checkRejected(unavailable, BaseDiagnostics::implementationUnavailable());
    appearance.verify("other-sources-available");
}

void wrongImplementation(PreviewAppearance &appearance)
{
    using Implementation = PreviewImplementation;
    const quint64 before = OutlineStyle::constructionCount();
    PreviewRequest request;
    request.m_proxy.m_implementation = Implementation::Business;
    request.m_application = request.m_proxy;
    SelectedCreation creator;
    const BaseDelivery received = supplySelected(request,
                                                 [&creator](Implementation asked)
                                                 {
                                                     CHECK(asked == Implementation::Business);
                                                     return creator(Implementation::Fusion);
                                                 });
    checkRejected(received, BaseDiagnostics::implementationMismatch());
    checkArgument(received, QStringLiteral("required"), QStringLiteral("BusinessStyle"));
    checkArgument(received, QStringLiteral("actual"), QStringLiteral("Fusion"));
    CHECK(creator.m_lookups == 1 && creator.m_business == 0 && creator.m_fusion == 1);
    creator.checkRejectedInstance(before);
    appearance.verify("received-fusion");
}

void unconfirmedImplementation(PreviewAppearance &appearance)
{
    PreviewRequest request;
    request.m_proxy.m_implementation = PreviewImplementation::Business;
    request.m_application = request.m_proxy;
    const quint64 before = OutlineStyle::constructionCount();
    OtherSources other;
    std::optional<Lifetime> lifetime;
    int lookups = 0;
    const BaseDelivery delivery =
        supplySelected(request,
                       [&lookups, &other, &lifetime](PreviewImplementation selected) -> SelectedCreator
                       {
                           ++lookups;
                           CHECK(lookups == 1 && selected == PreviewImplementation::Business);
                           return [&other, &lifetime](std::optional<MenuBase::Density>)
                           {
                               std::unique_ptr<QStyle> style = other.sameName();
                               CHECK(!lifetime);
                               lifetime.emplace(*style);
                               return SuppliedBase{std::move(style)};
                           };
                       });
    checkRejected(delivery, BaseDiagnostics::implementationUnconfirmed());
    checkArgument(delivery, QStringLiteral("required"), QStringLiteral("BusinessStyle"));
    CHECK(!delivery.m_report.diagnostic()->arguments().find(QStringLiteral("actual")));
    CHECK(lifetime && lifetime->count() == 1 && OutlineStyle::constructionCount() == before);
    appearance.verify("unknown-implementation");
}

void receivedDensity(PreviewAppearance &appearance)
{
    using Density = MenuBase::Density;
    PreviewRequest request;
    request.m_proxy = {PreviewImplementation::Business, Density::Compact};
    request.m_application = request.m_proxy;
    const quint64 before = OutlineStyle::constructionCount();
    for (DensityEvidence evidence : {DensityEvidence::FromInstance, DensityEvidence::Unavailable})
    {
        SelectedCreation creator;
        const BaseDelivery delivery =
            supplySelected(request,
                           [&creator, evidence](PreviewImplementation selected) -> SelectedCreator
                           {
                               CHECK(selected == PreviewImplementation::Business);
                               const SelectedCreator create = creator(selected);
                               return [create, evidence](std::optional<Density> requested)
                               {
                                   CHECK(requested == Density::Compact);
                                   SuppliedBase base = create(Density::Standard);
                                   base.m_density = evidence;
                                   return base;
                               };
                           });
        if (evidence == DensityEvidence::FromInstance)
        {
            checkRejected(delivery, BaseDiagnostics::densityMismatch());
            checkArgument(delivery, QStringLiteral("actual"), QStringLiteral("Standard"));
        }
        else
        {
            checkRejected(delivery, BaseDiagnostics::densityUnconfirmed());
            CHECK(!delivery.m_report.diagnostic()->arguments().find(QStringLiteral("actual")));
        }
        checkArgument(delivery, QStringLiteral("required"), QStringLiteral("Compact"));
        CHECK(creator.m_business == 1 && creator.m_fusion == 0);
        creator.checkRejectedInstance(before);
        appearance.verify("density-rejected");
    }
    SelectedCreation creator;
    BaseDelivery delivery = supplySelected(request, std::ref(creator));
    checkDelivered(delivery);
    CHECK(creator.m_business == 1 && creator.m_fusion == 0 && creator.m_lookups == 1);
    MenuBase *base = dynamic_cast<MenuBase *>(creator.m_instance.data());
    CHECK(base);
    checkMenuDelegation(*delivery.m_candidate, *base, 24);
    creator.release(delivery);
    appearance.verify("density-confirmed");
}

void checkUnavailableBusiness(const BaseDelivery &failure)
{
    checkRejected(failure, BaseDiagnostics::implementationUnavailable());
    checkArgument(failure, QStringLiteral("implementation"), QStringLiteral("BusinessStyle"));
    checkArgument(failure, QStringLiteral("attempted"), false);
    CHECK(!failure.m_report.diagnostic()->arguments().find(QStringLiteral("actual")));
}

void applicationReselects(PreviewAppearance &appearance)
{
    using Implementation = PreviewImplementation;
    for (bool mandatory : {false, true})
    {
        const quint64 before = OutlineStyle::constructionCount();
        PreviewRequest first;
        first.m_application.m_implementation = Implementation::Business;
        if (mandatory)
        {
            first.m_proxy.m_implementation = Implementation::Business;
        }
        OtherSources alternatives;
        const BaseDelivery failed = supplySelected(first, std::ref(alternatives));
        checkUnavailableBusiness(failed);
        const DeliveryReport saved = failed.m_report;
        CHECK(alternatives.lookups() == 1 && OutlineStyle::constructionCount() == before);
        alternatives.checkCalls(0);
        appearance.verify("first-request-ended");

        // 应用另发请求，只改应用选择。代理的硬性要求独立于这次改选。
        PreviewRequest next = first;
        next.m_application.m_implementation = Implementation::Fusion;
        SelectedCreation creator;
        BaseDelivery second = supplySelected(next, std::ref(creator));
        if (mandatory)
        {
            checkRejected(second, BaseDiagnostics::implementationConflict());
            checkArgument(second, QStringLiteral("proxy"), QStringLiteral("BusinessStyle"));
            checkArgument(second, QStringLiteral("application"), QStringLiteral("Fusion"));
            creator.checkUnused(before);
        }
        else
        {
            checkDelivered(second);
            CHECK(creator.m_lookups == 1 && creator.m_fusion == 1 && creator.m_business == 0);
            CHECK(creator.m_instance && creator.m_instance != QApplication::style());
            CHECK(OutlineStyle::constructionCount() == before + 1);
            CHECK(menuSize(*second.m_candidate) == menuSize(*creator.m_instance));
            appearance.verify("second-request-preview");
            creator.release(second);
        }
        CHECK(first.m_application.m_implementation == Implementation::Business);
        CHECK(next.m_application.m_implementation == Implementation::Fusion &&
              next.m_proxy.m_implementation == first.m_proxy.m_implementation);
        checkUnavailableBusiness(failed);
        checkUnavailableBusiness({saved, {}});
        CHECK(alternatives.lookups() == 1);
        alternatives.checkCalls(0);
        appearance.verify("second-request-ended");
    }
}

void checkConflict(QStyle &style, const QString &expected, const QStyle *retained = nullptr)
{
    const quint64 before = OutlineStyle::constructionCount();
    const QPointer<QStyle> observed = &style;
    QObject *parent = style.parent();
    const QStyle *proxy = style.proxy();
    for (TransferClaim claim : {TransferClaim::Unspecified, TransferClaim::Transferable})
    {
        const BaseDelivery rejected = offerReference(style, claim, retained);
        checkRejected(rejected, BaseDiagnostics::ownershipConflict());
        checkArgument(rejected, QStringLiteral("owner"), expected);
        checkArgument(rejected, QStringLiteral("claimed"), claim == TransferClaim::Transferable);
        CHECK(observed && observed->parent() == parent && observed->proxy() == proxy);
        CHECK(OutlineStyle::constructionCount() == before);
    }
}

void currentOwnership(PreviewAppearance &appearance)
{
    const QPointer<MenuBase> current = dynamic_cast<MenuBase *>(QApplication::style());
    CHECK(current && menuSize(*current) == QSize(96, 32));
    Lifetime applicationBase(*current);
    checkConflict(*current, QStringLiteral("application"));
    CHECK(current && current == QApplication::style() && applicationBase.count() == 0);
    CHECK(menuSize(*current) == QSize(96, 32));
    appearance.verify("application-retains-style");
}

void proxyOwnership(PreviewAppearance &appearance)
{
    ObservedMenu owned;
    std::unique_ptr<MenuBase> supplied = owned.create({MenuBase::Density::Compact});
    BaseDelivery first = deliverBase(std::move(supplied));
    CHECK(!supplied);
    checkDelivered(first);
    Lifetime firstLife(*first.m_candidate);
    const QPointer<MenuBase> base = owned.instance();
    CHECK(base && base->proxy() == first.m_candidate.get());
    checkMenuDelegation(*first.m_candidate, *base, 24);
    // 原提供方手上只剩观察，未安装并不授予取回或二次转交的权限。
    CHECK(QApplication::style() != first.m_candidate.get());
    checkConflict(*base, QStringLiteral("proxy"));
    CHECK(!supplied && first.m_report.accepted() && first.m_report.delivered());
    CHECK(base && firstLife.count() == 0 && base->proxy() == first.m_candidate.get());
    checkMenuDelegation(*first.m_candidate, *base, 24);
    appearance.verify("first-proxy-retains-base");
    first.m_candidate.reset();
    owned.checkCleared();
    CHECK(!supplied && firstLife.count() == 1);
    appearance.verify("first-proxy-released");
}

void externalOwnership(PreviewAppearance &appearance)
{
    std::unique_ptr<QObject> parent = std::make_unique<QObject>();
    const QPointer<MenuBase> child = new MenuBase(MenuBase::Density::Compact);
    child->setParent(parent.get());
    Lifetime childLife(*child);
    checkConflict(*child, QStringLiteral("parent"));
    CHECK(child && child->parent() == parent.get() && childLife.count() == 0);
    CHECK(menuSize(*child) == QSize(96, 24));
    appearance.verify("object-retains-base");
    parent.reset();
    CHECK(!child && childLife.count() == 1);
    appearance.verify("object-cleared");

    ObservedMenu owned;
    std::unique_ptr<MenuBase> managed = owned.create({MenuBase::Density::Compact});
    CHECK(!managed->parent());
    checkConflict(*managed, QStringLiteral("resource"), managed.get());
    CHECK(owned.instance() && managed.get() == owned.instance() && !managed->parent());
    CHECK(menuSize(*managed) == QSize(96, 24));
    appearance.verify("resource-retains-base");
    managed.reset();
    owned.checkCleared();
    appearance.verify("resource-cleared");
}

void checkReferenceOnly(PreviewAppearance &appearance, TransferClaim claim, const DiagnosticId &expected)
{
    ObservedMenu owner;
    std::unique_ptr<MenuBase> owned = owner.create({MenuBase::Density::Standard});
    const QPointer<MenuBase> observed = owner.instance();
    CHECK(!owned->parent() && owned->proxy() == owned.get());
    CHECK(menuSize(*observed) == QSize(96, 32));
    const quint64 before = OutlineStyle::constructionCount();
    const BaseDelivery rejected = offerReference(*observed, claim);
    checkRejected(rejected, expected);
    CHECK(OutlineStyle::constructionCount() == before);
    CHECK(observed && observed == owned.get() && !owned->parent() && owned->proxy() == owned.get());
    CHECK(menuSize(*owned) == QSize(96, 32));
    appearance.verify("rejected-reference");
    owned.reset();
    owner.checkCleared();
    appearance.verify("reference-released-by-owner");
}

void missingAuthority(PreviewAppearance &appearance)
{
    // 同样能得到 32，并不表示有权交付。A 的已知归属优先于声明。
    const QPointer<QStyle> current = QApplication::style();
    const quint64 before = OutlineStyle::constructionCount();
    const BaseDelivery installed = offerReference(*current, TransferClaim::BorrowOnly);
    checkRejected(installed, BaseDiagnostics::ownershipConflict());
    checkArgument(installed, QStringLiteral("owner"), QStringLiteral("application"));
    CHECK(current && menuSize(*current) == QSize(96, 32) && OutlineStyle::constructionCount() == before);
    appearance.verify("application-before-claim");
    checkReferenceOnly(appearance, TransferClaim::BorrowOnly, BaseDiagnostics::borrowOnly());
    checkReferenceOnly(appearance, TransferClaim::Unspecified, BaseDiagnostics::missingTransferAuthority());
    checkReferenceOnly(appearance, TransferClaim::Transferable, BaseDiagnostics::missingTransferAuthority());
    ObservedMenu owner;
    std::unique_ptr<MenuBase> owned = owner.create({MenuBase::Density::Standard});
    const QPointer<MenuBase> observer = owner.instance();
    BaseDelivery delivered = deliverBase(std::move(owned));
    checkDelivered(delivered);
    Lifetime proxy(*delivered.m_candidate);
    CHECK(!owned && observer && OutlineStyle::constructionCount() == before + 1);
    checkMenuDelegation(*delivered.m_candidate, *observer, 32);
    appearance.verify("transfer-with-observer");
    delivered.m_candidate.reset();
    owner.checkCleared();
    CHECK(!observer && proxy.count() == 1);
    appearance.verify("observer-cleared");
}

void checkStandardReport(const DeliveryReport &report)
{
    CHECK(!report.qualified() && !report.accepted() && !report.delivered());
    const std::optional<Diagnostic> refusal = report.diagnostic();
    CHECK(refusal && refusal->id() == BaseDiagnostics::densityMismatch());
    checkDiagnosticValue(*refusal, QStringLiteral("required"), QStringLiteral("Compact"));
    checkDiagnosticValue(*refusal, QStringLiteral("actual"), QStringLiteral("Standard"));
}

void checkStandardRefusal(const BaseDelivery &first)
{
    CHECK(!first.m_candidate);
    checkStandardReport(first.m_report);
}

void retryStandard(PreviewAppearance &appearance)
{
    using Density = MenuBase::Density;
    for (bool retry : {false, true})
    {
        const quint64 before = OutlineStyle::constructionCount();
        ObservedMenu owner;
        std::unique_ptr<MenuBase> owned = owner.create({Density::Standard, false});
        const QPointer<MenuBase> original = owner.instance();
        const BaseDelivery first = deliverBusiness(std::move(owned), {Density::Compact, false});
        checkStandardRefusal(first);
        CHECK(owned && original && owned.get() == original && !owned->parent() && owned->proxy() == owned.get());
        CHECK(menuSize(*owned) == QSize(96, 32) && OutlineStyle::constructionCount() == before);
        appearance.verify("owned-standard-rejected");
        if (!retry)
        {
            owned.reset();
        }
        else
        {
            BaseDelivery second = deliverBusiness(std::move(owned), {Density::Standard, false});
            checkDelivered(second);
            CHECK(!owned && original && second.m_candidate->baseStyle() == original);
            CHECK(OutlineStyle::constructionCount() == before + 1);
            Lifetime proxy(*second.m_candidate);
            checkMenuDelegation(*second.m_candidate, *original, 32);
            checkMenuOptions(*second.m_candidate, {Density::Standard, false});
            checkStandardRefusal(first);
            appearance.verify("same-base-accepted");
            second.m_candidate.reset();
            CHECK(!owned && proxy.count() == 1 && second.m_report.accepted());
        }
        owner.checkCleared();
        checkStandardRefusal(first);
        appearance.verify("owned-standard-released");
    }
}

void retryRequiresAnimation(PreviewAppearance &appearance)
{
    using Density = MenuBase::Density;
    const quint64 before = OutlineStyle::constructionCount();
    ObservedMenu owner;
    std::unique_ptr<MenuBase> owned = owner.create({Density::Standard, false});
    const BaseDelivery first = deliverBusiness(std::move(owned), {Density::Compact, false});
    checkStandardRefusal(first);
    const BaseDelivery second = deliverBusiness(std::move(owned), {Density::Standard, true});
    checkRejected(second, BaseDiagnostics::animationMismatch());
    checkArgument(second, QStringLiteral("required"), true);
    checkArgument(second, QStringLiteral("actual"), false);
    CHECK(owned && owner.instance() == owned.get() && OutlineStyle::constructionCount() == before);
    CHECK(menuSize(*owned) == QSize(96, 32));
    checkStandardRefusal(first);
    owned.reset();
    owner.checkCleared();
    appearance.verify("retry-checks-animation");
}

void checkStopped(const BaseDelivery &delivery, quint64 before)
{
    CHECK(delivery.m_report.qualified() && !delivery.m_report.accepted() && !delivery.m_report.delivered());
    CHECK(!delivery.m_candidate && OutlineStyle::constructionCount() == before);
    const std::optional<Diagnostic> reason = delivery.m_report.diagnostic();
    CHECK(reason && reason->id() == BaseDiagnostics::handoffCancelled());
}

void stopOwnedHandoff(PreviewAppearance &appearance)
{
    using Density = MenuBase::Density;
    const quint64 before = OutlineStyle::constructionCount();
    ObservedMenu owner;
    std::unique_ptr<MenuBase> owned = owner.create({Density::Standard, false});
    const QPointer<MenuBase> base = owner.instance();
    CHECK(base && owned.get() == base && menuSize(*owned) == QSize(96, 32));
    CHECK(!owned->parent() && owned->proxy() == owned.get() && OutlineStyle::constructionCount() == before);
    appearance.verify("created-before-handoff");
    const BaseDelivery mismatch =
        deliverBusiness(std::move(owned), {Density::Compact, false}, DensityEvidence::FromInstance, Handoff::Cancel);
    checkStandardRefusal(mismatch);
    CHECK(base && owned.get() == base);
    appearance.verify("mismatch-before-cancellation");
    const BaseDelivery stopped =
        deliverBusiness(std::move(owned), {Density::Standard, false}, DensityEvidence::FromInstance, Handoff::Cancel);
    checkStopped(stopped, before);
    CHECK(base && owned.get() == base && !base->parent() && base->proxy() == base);
    CHECK(menuSize(*owned) == QSize(96, 32));
    appearance.verify("owner-retains-cancelled-base");
    owned.reset();
    owner.checkCleared();
    checkStopped(stopped, before);
    appearance.verify("owner-released-cancelled-base");
}

void stopTemporaryHandoff(PreviewAppearance &appearance)
{
    const quint64 before = OutlineStyle::constructionCount();
    PreviewRequest request;
    request.m_application = {PreviewImplementation::Business, MenuBase::Density::Compact};
    const BaseDelivery missing = supplySelected(request, {}, Handoff::Cancel);
    checkUnavailableBusiness(missing);
    CHECK(OutlineStyle::constructionCount() == before);
    appearance.verify("no-creator-before-cancellation");
    SelectedCreation preparation;
    const BaseDelivery stopped = supplySelected(request, std::ref(preparation), Handoff::Cancel);
    checkStopped(stopped, before);
    CHECK(preparation.m_business == 1 && preparation.m_fusion == 0);
    preparation.checkRejectedInstance(before);
    appearance.verify("preparation-released-cancelled-base");
}

void checkInitializationReport(const DeliveryReport &report)
{
    CHECK(report.qualified() && report.accepted() && !report.delivered());
    const std::optional<Diagnostic> reason = report.diagnostic();
    CHECK(reason && reason->id() == BaseDiagnostics::initializationFailed());
    checkDiagnosticValue(*reason, QStringLiteral("resource"), QStringLiteral("previewBadge"));
    checkDiagnosticValue(*reason, QStringLiteral("implementation"), QStringLiteral("BusinessStyle"));
    checkDiagnosticValue(*reason, QStringLiteral("requiredDensity"), QStringLiteral("Compact"));
}

void checkInitializationFailure(const BaseDelivery &failed)
{
    CHECK(!failed.m_candidate);
    checkInitializationReport(failed.m_report);
}

void initializeAfterHandoff(PreviewAppearance &appearance)
{
    const quint64 before = OutlineStyle::constructionCount();
    ObservedMenu owner;
    std::unique_ptr<MenuBase> supplied = owner.create({MenuBase::Density::Compact});
    const QPointer<MenuBase> original = owner.instance();
    std::optional<Lifetime> proxy;
    const auto load = [&supplied, &proxy, original, before, &appearance](const OutlineStyle &candidate)
    {
        CHECK(!supplied && !proxy && original && OutlineStyle::constructionCount() == before + 1);
        CHECK(candidate.baseStyle() == original && original->proxy() == &candidate && original->parent() == &candidate);
        CHECK(QApplication::style() != &candidate && !candidate.bound());
        proxy.emplace(candidate);
        checkConflict(*original, QStringLiteral("proxy"));
        appearance.verify("owned-before-initialization");
        return QImage{};
    };
    const BaseDelivery missing = prepareMarkedPreview(std::unique_ptr<MenuBase>{}, load);
    checkRejected(missing, BaseDiagnostics::missingBase());
    CHECK(!proxy && OutlineStyle::constructionCount() == before);
    appearance.verify("missing-before-initialization");
    const BaseDelivery noSource = prepareMarkedPreview(std::move(supplied), {});
    checkRejected(noSource, BaseDiagnostics::missingBadgeSource());
    CHECK(supplied && supplied.get() == original && !proxy && OutlineStyle::constructionCount() == before);
    appearance.verify("missing-badge-source");
    const BaseDelivery failed = prepareMarkedPreview(std::move(supplied), load);
    checkInitializationFailure(failed);
    CHECK(!supplied && !original && proxy && proxy->count() == 1 && OutlineStyle::constructionCount() == before + 1);
    owner.checkCleared();
    appearance.verify("discarded-during-initialization");
}

QImage makeBadge(const OutlineStyle &candidate)
{
    CHECK(candidate.baseStyle() && candidate.baseStyle()->proxy() == &candidate);
    QImage image(8, 8, QImage::Format_ARGB32);
    image.fill(Qt::cyan);
    return image;
}

void previewWithBadge(PreviewAppearance &appearance)
{
    ObservedMenu owner;
    BaseDelivery delivery = prepareMarkedPreview(owner.create({MenuBase::Density::Compact}), makeBadge);
    checkDelivered(delivery);
    Lifetime proxy(*delivery.m_candidate);
    const QImage badge = delivery.m_candidate->property("previewBadge").value<QImage>();
    CHECK(badge.size() == QSize(8, 8) && badge.pixelColor(3, 3) == Qt::cyan);
    CHECK(owner.instance());
    checkMenuDelegation(*delivery.m_candidate, *owner.instance(), 24);
    appearance.verify("badge-initialized");
    delivery.m_candidate.reset();
    CHECK(proxy.count() == 1);
    owner.checkCleared();
    appearance.verify("badge-released");
}

// 入参约定：本次是应用亲自提供的自有实例，调用结束时没有取得 P。
// 只读报告，不回查句柄、观察者或已销毁对象；这个结论只针对返回时点。
enum class OwnerAction
{
    ReleaseOwnedBase,
    NoRelease
};

OwnerAction onFailedHandoff(const DeliveryReport &report)
{
    CHECK(!report.delivered());
    return report.accepted() ? OwnerAction::NoRelease : OwnerAction::ReleaseOwnedBase;
}

struct FailedPreviews final
{
    DeliveryReport m_refused;
    DeliveryReport m_abandoned;
};

struct PreviewInputs final
{
    MenuBase::Settings m_standard{MenuBase::Density::Standard};
    MenuBase::Settings m_compact{MenuBase::Density::Compact};
    QImage m_badge;
};

FailedPreviews saveFailures(PreviewAppearance &appearance, std::weak_ptr<PreviewInputs> &environment)
{
    const std::shared_ptr<PreviewInputs> inputs = std::make_shared<PreviewInputs>();
    environment = inputs;
    const quint64 before = OutlineStyle::constructionCount();
    ObservedMenu first;
    ObservedMenu second;
    std::optional<Lifetime> proxy;
    const auto load = [&proxy, inputs, &second](const OutlineStyle &candidate)
    {
        const QPointer<MenuBase> original = second.instance();
        CHECK(original && candidate.baseStyle() == original);
        CHECK(original->parent() == &candidate && original->proxy() == &candidate);
        CHECK(!proxy);
        proxy.emplace(candidate);
        return inputs->m_badge;
    };
    std::unique_ptr<MenuBase> supplied = first.create(inputs->m_standard);
    const BaseDelivery rejected = prepareMarkedPreview(std::move(supplied), load);
    const OwnerAction firstAction = onFailedHandoff(rejected.m_report);
    CHECK(firstAction == OwnerAction::ReleaseOwnedBase);
    CHECK(!proxy && first.instance() && supplied.get() == first.instance());
    CHECK(OutlineStyle::constructionCount() == before && menuSize(*supplied) == QSize(96, 32));
    checkStandardRefusal(rejected);
    supplied.reset();
    first.checkCleared();
    appearance.verify("application-disposed-first-base");

    supplied = second.create(inputs->m_compact);
    const BaseDelivery abandoned = prepareMarkedPreview(std::move(supplied), load);
    const OwnerAction secondAction = onFailedHandoff(abandoned.m_report);
    CHECK(secondAction == OwnerAction::NoRelease);
    CHECK(!supplied && proxy && proxy->count() == 1 && OutlineStyle::constructionCount() == before + 1);
    second.checkCleared();
    checkInitializationFailure(abandoned);
    appearance.verify("proxy-disposed-second-base");
    return {rejected.m_report, abandoned.m_report};
}

void checkSavedFailures(const FailedPreviews &history)
{
    checkStandardReport(history.m_refused);
    checkInitializationReport(history.m_abandoned);
}

void failedHandoffs(PreviewAppearance &appearance)
{
    std::weak_ptr<PreviewInputs> environment;
    const FailedPreviews history = saveFailures(appearance, environment);
    CHECK(environment.expired());
    checkSavedFailures(history);
    ObservedMenu replacement;
    std::unique_ptr<MenuBase> fresh = replacement.create({MenuBase::Density::Compact});
    const QPointer<MenuBase> current = replacement.instance();
    CHECK(current && current.data() == fresh.get() && !fresh->parent() && fresh->proxy() == fresh.get());
    BaseDelivery retry = prepareMarkedPreview(std::move(fresh), makeBadge);
    checkDelivered(retry);
    CHECK(!fresh && current && retry.m_candidate->baseStyle() == current);
    Lifetime proxy(*retry.m_candidate);
    checkMenuDelegation(*retry.m_candidate, *current, 24);
    checkSavedFailures(history);
    appearance.verify("fresh-candidate-after-failures");
    retry.m_candidate.reset();
    CHECK(!current && proxy.count() == 1 && retry.m_report.delivered());
    replacement.checkCleared();
    checkSavedFailures(history);
    appearance.verify("fresh-candidate-released");
}

void previewCompact(OutlineStyle &proxy, const ObservedMenu &menu, const ThemeState &expected)
{
    menu.checkAlive();
    const std::optional<ThemeState> state = proxy.state();
    CHECK(proxy.bound() && proxy.ready() && state && state->appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(state->snapshot(), expected.snapshot()).isEmpty());
    ButtonPreview button(proxy);
    checkOutline(button, Qt::blue, 2, Qt::white);
    checkMenuDelegation(proxy, *menu.instance(), 24);
}

void discardIndependently(PreviewAppearance &appearance)
{
    const ThemeState initial = previewTheme(QStringLiteral("#0000ff"), 2);
    ThemeContext context(initial);
    ThemeChanges changes(context);
    const QUuid source = QUuid::createUuid();
    const QPointer<QStyle> current = QApplication::style();
    Lifetime applicationLife(*current);
    const MenuBase::Settings settings{MenuBase::Density::Compact};
    ObservedMenu third;
    std::unique_ptr<MenuBase> outsider = third.create(settings);
    const auto unchanged =
        [&appearance, &current, &applicationLife, &third, &outsider, &context, &changes, &initial](const char *stage)
    {
        appearance.verify(stage);
        CHECK(current && current == QApplication::style() && applicationLife.count() == 0);
        CHECK(menuSize(*current) == QSize(96, 32));
        third.checkAlive();
        CHECK(outsider.get() == third.instance() && !outsider->parent() && outsider->proxy() == outsider.get());
        CHECK(menuSize(*outsider) == QSize(96, 24));
        CHECK(context.revision() == 0 && changes.count() == 0);
        checkState(context, initial);
    };
    unchanged("before-pair");
    ObservedMenu first;
    ObservedMenu second;
    BaseDelivery one = deliverBase(first.create(settings));
    checkDelivered(one);
    Lifetime firstLife(*one.m_candidate);
    one.m_candidate->bind(context, source);
    BaseDelivery two = deliverBase(second.create(settings));
    checkDelivered(two);
    Lifetime secondLife(*two.m_candidate);
    two.m_candidate->bind(context, source);
    CHECK(one.m_candidate != two.m_candidate && first.instance() != second.instance());
    first.checkAlive();
    second.checkAlive();
    const quint64 outsiderCalls = outsider->lastMenuCall().m_count;
    const quint64 beforeSecond = second.instance()->lastMenuCall().m_count;
    previewCompact(*one.m_candidate, first, initial);
    CHECK(second.instance()->lastMenuCall().m_count == beforeSecond);
    const quint64 beforeFirst = first.instance()->lastMenuCall().m_count;
    previewCompact(*two.m_candidate, second, initial);
    CHECK(first.instance()->lastMenuCall().m_count == beforeFirst);
    CHECK(firstLife.count() == 0 && secondLife.count() == 0);
    CHECK(outsider->lastMenuCall().m_count == outsiderCalls);
    unchanged("both-live");

    one.m_candidate.reset();
    first.checkCleared();
    CHECK(firstLife.count() == 1 && secondLife.count() == 0);
    const quint64 beforeThird = outsider->lastMenuCall().m_count;
    previewCompact(*two.m_candidate, second, initial);
    CHECK(outsider->lastMenuCall().m_count == beforeThird);
    unchanged("second-only");
    two.m_candidate.reset();
    first.checkCleared();
    second.checkCleared();
    CHECK(firstLife.count() == 1 && secondLife.count() == 1);
    unchanged("both-released");
    outsider.reset();
    third.checkCleared();
    CHECK(current && current == QApplication::style() && applicationLife.count() == 0);
    appearance.verify("outsider-released");
}

void checkButtonInputs(const ThemeSnapshot &snapshot, const QColor &accent)
{
    const ButtonTokens tokens;
    const auto color = [&snapshot](const TokenId &token)
    {
        const Color value = snapshot.designValue(token).value().asColor().value();
        return QColor::fromRgba64(value.red(), value.green(), value.blue(), value.alpha());
    };
    CHECK(color(tokens.m_accent) == accent && color(tokens.m_text) == Qt::white);
    CHECK(snapshot.designValue(tokens.m_width).value().asDimension().value().pixels() == 2);
}

enum class SubmissionPlan
{
    RequirePreview,
    AlreadyPublished
};

// 每次从真实版本 5 开始。预热提交不计入待验操作，A 自己持续接收状态。
class SwitchHost final
{
public:
    explicit SwitchHost(PreviewAppearance &appearance) : m_previewAppearance(appearance)
    {
        HostSubmissions setup;
        const ThemeState other = m_context.state();
        for (quint64 revision = 1; revision <= 5; ++revision)
        {
            CHECK(setup.submit(m_context, revision % 2 == 1 ? m_baselineState : other).confirmedRevision() == revision);
        }
        CHECK(m_current && setup.m_count == 5);
        initConnections();
        checkButtonInputs(m_baselineState.snapshot(), Qt::blue);
        check(false, "switch-start");
    }

    ThemeContext &context()
    {
        return m_context;
    }

    void publish()
    {
        CHECK(!m_result);
        m_result = m_host.submit(m_context, m_target);
        check(true, "switch-independent-publication");
    }

    void publishNext(const ThemeState &next)
    {
        check(true, "before-independent-next");
        const ThemeSubmissionResult result = m_host.submit(m_context, next);
        CHECK(result.status() == ThemeSubmissionResult::Status::Changed && result.confirmedRevision() == 7);
        CHECK(m_host.m_count == 2 && m_context.revision() == 7 && m_initial == 1 && m_changes.size() == 2);
        CHECK(m_changes.back() && m_changes.back()->previousRevision() == 6 &&
              m_changes.back()->currentRevision() == 7);
        CHECK(m_current && m_current->property("menuThemeRevision").toULongLong() == 7);
        checkState(m_context, next);
        CHECK(m_result && m_result->status() == ThemeSubmissionResult::Status::Changed &&
              m_result->confirmedRevision() == 6);
        m_previewAppearance.verify("switch-host-next");
    }

    void check(bool published, const char *stage) const
    {
        m_previewAppearance.verify(stage);
        CHECK(m_current && QApplication::style() == m_current && menuSize(*m_current) == QSize(96, 32));
        const quint64 revision = published ? 6 : 5;
        CHECK(m_initial == 1 && m_current->property("menuThemeRevision").toULongLong() == revision);
        CHECK(m_context.revision() == revision && m_host.m_count == (published ? 1 : 0));
        checkState(m_context, published ? m_target : m_baselineState);
        checkButtonInputs(m_saved, Qt::green);
        if (!published)
        {
            CHECK(!m_result && m_changes.empty());
            return;
        }
        CHECK(m_result && m_result->status() == ThemeSubmissionResult::Status::Changed);
        CHECK(!m_result->failure() && m_result->confirmedRevision() == 6);
        CHECK(m_changes.size() == 1 && m_changes.front());
        const ThemeStateChange &change = *m_changes.front();
        CHECK(change.previousRevision() == 5 && change.currentRevision() == 6 && change.appearanceChanged());
        CHECK(change.state().appearance() == EffectiveAppearance::Dark);
        CHECK(ThemeChangeSet::compare(change.state().snapshot(), m_saved).isEmpty());
    }

private:
    void initConnections()
    {
        const auto sync = [this](const ThemeState &state, quint64 revision)
        {
            CHECK(revision == 5 && state.appearance() == EffectiveAppearance::Light);
            CHECK(ThemeChangeSet::compare(state.snapshot(), m_baselineState.snapshot()).isEmpty());
            ++m_initial;
            m_current->setProperty("menuThemeRevision", QVariant::fromValue(revision));
        };
        const auto changed = [this](const ThemeStateChangePtr &change)
        {
            CHECK(change);
            m_changes.push_back(change);
            m_current->setProperty("menuThemeRevision", QVariant::fromValue(change->currentRevision()));
        };
        m_subscription.emplace(m_context.subscribe(*m_current, sync, changed));
    }

    PreviewAppearance &m_previewAppearance;
    const QPointer<QStyle> m_current = QApplication::style();
    const ThemeState m_baselineState = previewTheme(QStringLiteral("#0000ff"), 2);
    const ThemeSnapshot m_saved = previewTheme(QStringLiteral("#00ff00"), 2).snapshot();
    const ThemeState m_target{m_saved, EffectiveAppearance::Dark};
    ThemeContext m_context{previewTheme(QStringLiteral("#800080"), 2)};
    HostSubmissions m_host;
    std::optional<ThemeSubmissionResult> m_result;
    int m_initial = 0;
    std::vector<ThemeStateChangePtr> m_changes;
    std::optional<ThemeSubscription> m_subscription;
};

DeliveryReport failCandidate(SwitchHost &host, SubmissionPlan plan, MenuBase::Density density)
{
    const bool published = plan == SubmissionPlan::AlreadyPublished;
    host.check(published, "switch-before-candidate");
    const quint64 before = OutlineStyle::constructionCount();
    ObservedMenu owner;
    std::unique_ptr<MenuBase> supplied = owner.create({density});
    std::optional<Lifetime> proxy;
    const auto unavailable = [&owner, &proxy, &supplied](const OutlineStyle &candidate)
    {
        CHECK(!supplied && !proxy && owner.instance() && candidate.baseStyle() == owner.instance());
        CHECK(owner.instance()->parent() == &candidate && owner.instance()->proxy() == &candidate);
        proxy.emplace(candidate);
        return QImage{};
    };
    const BaseDelivery attempt = prepareMarkedPreview(std::move(supplied), unavailable);
    if (!published && attempt.m_report.delivered() && attempt.m_candidate)
    {
        host.publish();
    }
    host.check(published, "switch-failed");
    if (density == MenuBase::Density::Standard)
    {
        checkStandardRefusal(attempt);
        owner.checkAlive();
        CHECK(!proxy && OutlineStyle::constructionCount() == before);
        CHECK(supplied && supplied.get() == owner.instance() && menuSize(*supplied) == QSize(96, 32));
        supplied.reset();
    }
    else
    {
        checkInitializationFailure(attempt);
        CHECK(!supplied && proxy && proxy->count() == 1 && OutlineStyle::constructionCount() == before + 1);
    }
    owner.checkCleared();
    host.check(published, "switch-cleaned");
    return attempt.m_report;
}

void crossHandoffWithSubmission(PreviewAppearance &appearance)
{
    for (SubmissionPlan plan : {SubmissionPlan::RequirePreview, SubmissionPlan::AlreadyPublished})
    {
        for (MenuBase::Density density : {MenuBase::Density::Standard, MenuBase::Density::Compact})
        {
            SwitchHost host(appearance);
            if (plan == SubmissionPlan::AlreadyPublished)
            {
                host.publish();
            }
            failCandidate(host, plan, density);
        }
    }
}

void retryPublishedPreview(PreviewAppearance &appearance)
{
    SwitchHost host(appearance);
    const QUuid source = QUuid::createUuid();
    FillStyle fill(host.context(), source);
    checkAdopted(fill.adoption(), source, 5, 0);
    host.publish();
    checkAdopted(fill.adoption(), source, 6, 1);
    const DeliveryReport failed = failCandidate(host, SubmissionPlan::AlreadyPublished, MenuBase::Density::Compact);
    checkInitializationReport(failed);

    ObservedMenu fresh;
    std::unique_ptr<MenuBase> supplied = fresh.create({MenuBase::Density::Compact});
    BaseDelivery retry = prepareMarkedPreview(std::move(supplied), makeBadge);
    checkDelivered(retry);
    CHECK(!supplied && fresh.instance() && retry.m_candidate->baseStyle() == fresh.instance());
    Lifetime proxy(*retry.m_candidate);
    CHECK(!retry.m_candidate->bound() && !retry.m_candidate->ready() && !retry.m_candidate->adoption());
    CHECK(retry.m_candidate->subscriptionCallbackCount() == 0);
    host.check(true, "retry-before-initial");
    retry.m_candidate->bind(host.context(), source);
    CHECK(retry.m_candidate->subscriptionCallbackCount() == 1);
    CHECK(retry.m_candidate->ready() && retry.m_candidate->receivingSource() == source);
    const std::optional<Adoption> initial = retry.m_candidate->adoption();
    CHECK(initial && !initial->m_previousRevision);
    checkAdopted(*initial, source, 6, 0);
    const std::optional<ThemeState> active = retry.m_candidate->state();
    CHECK(active && active->appearance() == EffectiveAppearance::Dark);
    checkState(host.context(), *active);
    {
        ButtonPreview filled(fill);
        ButtonPreview outlined(*retry.m_candidate);
        checkPair(filled, outlined, Qt::green);
        fresh.checkAlive();
        checkMenuDelegation(*retry.m_candidate, *fresh.instance(), 24);
    }
    host.check(true, "retry-green-preview");
    CHECK(retry.m_candidate->subscriptionCallbackCount() == 1);
    checkAdopted(fill.adoption(), source, 6, 1);
    CHECK(fill.adoption().m_previousRevision == 5);
    retry.m_candidate.reset();
    CHECK(proxy.count() == 1);
    fresh.checkCleared();
    checkInitializationReport(failed);
    host.check(true, "retry-cleaned");

    // 另一次真实主题变更不属于恢复请求；保留原订阅独立验收。
    host.publishNext(previewTheme(QStringLiteral("#800080"), 2));
    checkAdopted(fill.adoption(), source, 7, 2);
    CHECK(fill.adoption().m_previousRevision == 6 && fill.state());
    checkState(host.context(), *fill.state());
    ButtonPreview following(fill);
    checkFill(following, QColor(128, 0, 128), Qt::white);
    checkInitializationReport(failed);
    appearance.verify("retry-following-fill");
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
    requiredFusion(appearance);
    conflictingSelection(appearance);
    recommendedFusion(appearance);
    requireMenuIcons(appearance);
    optionalMenuAnimation(appearance);
    creationWithoutInstance(appearance);
    unavailableImplementation(appearance);
    wrongImplementation(appearance);
    unconfirmedImplementation(appearance);
    receivedDensity(appearance);
    applicationReselects(appearance);
    currentOwnership(appearance);
    proxyOwnership(appearance);
    externalOwnership(appearance);
    missingAuthority(appearance);
    retryStandard(appearance);
    retryRequiresAnimation(appearance);
    stopOwnedHandoff(appearance);
    stopTemporaryHandoff(appearance);
    initializeAfterHandoff(appearance);
    previewWithBadge(appearance);
    failedHandoffs(appearance);
    discardIndependently(appearance);
    crossHandoffWithSubmission(appearance);
    retryPublishedPreview(appearance);
    retainPreview(appearance);
}

void testCurrentImplementation()
{
    PreviewAppearance appearance;
    const QPointer<MenuBase> current = appearance.establish({MenuBase::Density::Compact, false, false});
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

void testIndependentDensity()
{
    using Density = MenuBase::Density;
    PreviewAppearance appearance;
    const QPointer<MenuBase> current = appearance.establish({Density::Compact, false, false});
    Lifetime original(*current);
    CHECK(menuSize(*current) == QSize(96, 24));
    ObservedMenu observed;
    BaseDelivery delivery = rebuildBusiness(current, [&observed]() { return observed.create({Density::Compact}); });
    checkDelivered(delivery);
    Lifetime proxy(*delivery.m_candidate);
    const QPointer<MenuBase> base = observed.instance();
    CHECK(current && base && current->settings().m_density == Density::Compact);
    CHECK(menuSize(*current) == QSize(96, 24));
    checkMenuDelegation(*delivery.m_candidate, *base, 24);
    checkMenuOptions(*current, {Density::Compact, false, false});
    appearance.verify("before-host-density");
    current->setDensity(Density::Standard);
    CHECK(current && base && base->settings().m_density == Density::Compact);
    CHECK(menuSize(*current) == QSize(96, 32) && menuSize(*base) == QSize(96, 24));
    checkMenuDelegation(*delivery.m_candidate, *base, 24);
    checkMenuOptions(*current, {Density::Standard, false, false});
    appearance.verify("host-density-only");
    delivery.m_candidate.reset();
    observed.checkCleared();
    CHECK(proxy.count() == 1 && original.count() == 0 && current && menuSize(*current) == QSize(96, 32));
    appearance.verify("host-density-released");
}

void testActiveMenu()
{
    PreviewAppearance appearance;
    const QPointer<MenuBase> current = appearance.establish({MenuBase::Density::Compact, false, false});
    const ThemeState initial = previewTheme(QStringLiteral("#0000ff"), 2);
    ThemeContext context(initial);
    ThemeChanges changes(context);
    HostSubmissions host;
    ActiveMenu runtime(*current, appearance, context);
    runtime.verify(*current, 0);
    ObservedMenu observed;
    BaseDelivery delivery = rebuildBusiness(current, [&observed]() { return observed.create({}); });
    checkDelivered(delivery);
    Lifetime proxy(*delivery.m_candidate);
    const QPointer<MenuBase> base = observed.instance();
    CHECK(current && base && current != base);
    runtime.verify(*current, 0);
    ActiveMenu::checkFresh(*base);
    checkMenuDelegation(*delivery.m_candidate, *base, 32);
    CHECK(menuSize(*current) == QSize(96, 24));
    appearance.verify("active-current");
    CHECK(host.m_count == 0 && context.revision() == 0 && changes.count() == 0);
    checkState(context, initial);
    const ThemeState next = previewTheme(QStringLiteral("#00ff00"), 4);
    const auto verifyCommitted = [&host, &context, &changes, &next]()
    {
        CHECK(host.m_count == 1 && context.revision() == 1 && changes.count() == 1);
        checkState(context, next);
    };
    CHECK(host.submit(context, next).confirmedRevision() == 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(current && base);
    runtime.verify(*current, 1);
    ActiveMenu::checkFresh(*base);
    checkMenuDelegation(*delivery.m_candidate, *base, 32);
    verifyCommitted();
    appearance.verify("active-change");
    delivery.m_candidate.reset();
    observed.checkCleared();
    CHECK(proxy.count() == 1 && current && menuSize(*current) == QSize(96, 24));
    runtime.verify(*current, 1);
    verifyCommitted();
    appearance.verify("active-released");
}

} // namespace x76c::style::examples
