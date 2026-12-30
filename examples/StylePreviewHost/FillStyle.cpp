#include "FillStyle.h"

#include <x76c/style/Color.h>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QStyleOptionButton>
#include <algorithm>
#include <optional>

namespace x76c::style::examples
{
namespace
{
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");

QColor buttonColor(const ThemeState &state, const TokenId &token)
{
    const Color color = state.snapshot().designValue(token).value().asColor().value();
    return QColor::fromRgba64(color.red(), color.green(), color.blue(), color.alpha());
}

DesignType colorType()
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    const Result<DesignType> type = TypeRegistry{}.find(id.value());
    return type.value();
}
} // namespace

FillStyle::FillStyle(ThemeContext &context, const QUuid &source, const ButtonTokens &tokens)
    : m_tokens(tokens), m_subscription(context.subscribe(
                            *this,
                            [this, source](ThemeState state, quint64 revision)
                            {
                                m_adoption.recordDelivery(std::nullopt);
                                consider(state, source, revision);
                            },
                            [this, source](ThemeStateChangePtr change)
                            {
                                m_adoption.recordDelivery(change->previousRevision());
                                consider(change->state(), source, change->currentRevision(), change.get());
                            }))
{
}

void FillStyle::unbind() noexcept
{
    m_subscription.cancel();
}

void FillStyle::consider(const ThemeState &state, const QUuid &source, quint64 revision, const ThemeStateChange *change)
{
    static const DesignType COLOR = colorType();
    const ConsumerCheck check =
        ConsumerCheck::evaluate(state.snapshot(), {{m_tokens.m_accent, COLOR}, {m_tokens.m_text, COLOR}});
    m_adoption.m_attempt = {source, revision};
    m_adoption.m_diagnostics = check.diagnostics();
    if (!check.satisfied())
    {
        m_adoption.m_status = m_state ? Adoption::Status::Retained : Adoption::Status::Unavailable;
        return;
    }
    // 只有从本实例已采用版本出发的通知，才能用于增量更新。断档后重新读取两项颜色。
    std::optional<ThemeChangeSet> changes;
    if (change && m_adoption.m_active && m_adoption.m_active->m_source == source &&
        m_adoption.m_active->m_revision == change->previousRevision())
    {
        changes = change->changes();
    }
    if (!changes || changes->kind(m_tokens.m_accent))
    {
        m_background = buttonColor(state, m_tokens.m_accent);
    }
    if (!changes || changes->kind(m_tokens.m_text))
    {
        m_text = buttonColor(state, m_tokens.m_text);
    }
    if (!changes || changes->kind(RADIUS))
    {
        const std::optional<DesignValue> value = state.snapshot().designValue(RADIUS);
        const std::optional<Dimension> radius = value ? value->asDimension() : std::nullopt;
        m_radius = radius ? radius->pixels() : 0.0;
    }
    m_state = state;
    m_adoption.m_status = Adoption::Status::Adopted;
    m_adoption.m_active = m_adoption.m_attempt;
}

void FillStyle::drawControl(ControlElement element,
                            const QStyleOption *option,
                            QPainter *painter,
                            const QWidget *widget) const
{
    if (element != CE_PushButton)
    {
        QCommonStyle::drawControl(element, option, painter, widget);
        return;
    }
    const QStyleOptionButton *button = qstyleoption_cast<const QStyleOptionButton *>(option);
    if (!button || !m_state)
    {
        return;
    }
    if (m_radius > 0.0)
    {
        const QRectF rect(button->rect);
        const qreal radius = std::min(m_radius, std::min(rect.width(), rect.height()) / 2.0);
        QPainterPath path;
        path.addRoundedRect(rect, radius, radius);
        painter->fillPath(path, m_background);
    }
    else
    {
        painter->fillRect(button->rect, m_background);
    }
    painter->save();
    painter->setPen(m_text);
    painter->drawText(button->rect, Qt::AlignCenter, button->text);
    painter->restore();
}
} // namespace x76c::style::examples
