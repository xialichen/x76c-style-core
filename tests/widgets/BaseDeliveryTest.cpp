#include "BaseDeliveryTest.h"
#include "BaseDelivery.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"
#include "PreviewTheme.h"
#include <QCoreApplication>
#include <QEvent>
#include <QUuid>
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

QSize menuSize(QStyle &style)
{
    QStyleOptionMenuItem menu;
    menu.text = QStringLiteral("Open");
    return style.sizeFromContents(QStyle::CT_MenuItem, &menu, QSize(96, 16));
}

void supplyOwned(PreviewAppearance &appearance, std::unique_ptr<MenuBase> &&base)
{
    const quint64 created = OutlineStyle::constructionCount();
    Lifetime baseLife(*base);
    const QPointer<MenuBase> observed = base.get();
    const quint64 calls = observed->lastMenuCall().m_count;
    BaseDelivery delivery = deliverBase(std::move(base));
    CHECK(!base && observed && delivery.m_candidate);
    CHECK(OutlineStyle::constructionCount() == created + 1);
    Lifetime proxyLife(*delivery.m_candidate);
    CHECK(delivery.m_report.qualified() && delivery.m_report.accepted() && delivery.m_report.delivered());
    CHECK(!delivery.m_report.diagnostic());
    CHECK(delivery.m_candidate->baseStyle() == observed && !delivery.m_candidate->ready());
    CHECK(menuSize(*delivery.m_candidate) == QSize(96, 24));
    CHECK(observed->lastMenuCall().m_count == calls + 1 && observed->lastMenuCall().m_output == QSize(96, 24));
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
    CHECK(delivery.m_report.qualified() && delivery.m_report.accepted() && delivery.m_report.delivered());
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
        const quint64 calls = base->lastMenuCall().m_count;
        CHECK(menuSize(*preview) == QSize(96, 24) && base->lastMenuCall().m_count == calls + 1);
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
    CHECK(!omitted.m_candidate && !omitted.m_report.qualified() && !omitted.m_report.accepted() &&
          !omitted.m_report.delivered());
    const std::optional<Diagnostic> problem = omitted.m_report.diagnostic();
    CHECK(problem && problem->id() == BaseDiagnostics::missingBase());
    appearance.verify("missing-base");
    retainPreview(appearance);
}
} // namespace x76c::style::examples
