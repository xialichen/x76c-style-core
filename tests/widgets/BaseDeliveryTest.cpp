#include "BaseDeliveryTest.h"
#include "BaseDelivery.h"
#include "ButtonPreview.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"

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
    const Lifetime baseLife(*base);
    const QPointer<MenuBase> observed = base.get();
    const quint64 calls = observed->lastMenuCall().m_count;
    BaseDelivery delivery = deliverBase(std::move(base));
    CHECK(!base && observed && delivery.m_candidate);
    CHECK(OutlineStyle::constructionCount() == created + 1);
    const Lifetime proxyLife(*delivery.m_candidate);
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
}
} // namespace x76c::style::examples
