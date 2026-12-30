#include "OutlineStyle.h"

#include <QApplication>
#include <QColor>
#include <QMetaObject>
#include <QObject>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRect>
#include <QString>
#include <QStyleOptionButton>
#include <QThread>
#include <algorithm>
#include <limits>
#include <optional>
#include <x76c/style/Color.h>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

namespace x76c::style::examples
{
namespace
{
const TokenId ACCENT = X76C_TOKEN_ID("color.accent");
const TokenId TEXT = X76C_TOKEN_ID("color.text");
const TokenId WIDTH = X76C_TOKEN_ID("border.width");

constexpr int PADDING = 6;

// 以下读取只用于已通过两项颜色和宽度检查的完整快照。
QColor outlineColor(const ThemeSnapshot &snapshot, const TokenId &token)
{
    const Color color = snapshot.designValue(token).value().asColor().value();
    return QColor::fromRgba64(color.red(), color.green(), color.blue(), color.alpha());
}

int logicalWidth(const ThemeSnapshot &snapshot)
{
    const Dimension width = snapshot.designValue(WIDTH).value().asDimension().value();
    // 示例用整逻辑像素绘制，负宽度不画边；留出度量加法的空间。
    return qRound(std::clamp(width.pixels(), 0.0, double(std::numeric_limits<int>::max() - PADDING)));
}

DesignType builtIn(const QString &name)
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("x76c.style"), name);
    const Result<DesignType> type = TypeRegistry{}.find(id.value());
    return type.value();
}

Diagnostic insufficientWidth(double actual, double minimum)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), WIDTH.toString()},
                                     {QStringLiteral("minimumPixels"), minimum},
                                     {QStringLiteral("actualPixels"), actual}});
    return Diagnostic::create(OutlineStyle::belowMinimumWidth(),
                              DiagnosticSeverity::Error,
                              QStringLiteral("The stroke is narrower than this outline requires."),
                              *arguments.valueOrNull())
        .value();
}
} // namespace

DiagnosticId OutlineStyle::belowMinimumWidth()
{
    return DiagnosticId::create(QStringLiteral("x76c.example.outline"), QStringLiteral("BelowMinimumWidth")).value();
}

bool OutlineStyle::canAccept(const QStyle *base)
{
    return base && qApp && QThread::currentThread() == qApp->thread() && base->thread() == qApp->thread() &&
           !base->parent() && base != QApplication::style() && base->proxy() == base;
}

OutlineStyle::OutlineStyle(std::unique_ptr<QStyle> base) : QProxyStyle(base.release()) {}

void OutlineStyle::bind(ThemeContext &context, const QUuid &source, Delivery delivery)
{
    unbind();
    // 每次订阅使用独立接收者。销毁旧接收者时，Qt 一并移除其尚未处理的投递。
    m_inbox = std::make_unique<QObject>();
    m_source = source;
    m_context = &context;
    m_subscription = context.subscribe(
        *m_inbox,
        [this, source, delivery](ThemeState state, quint64 revision)
        {
            ++m_subscriptionCallbackCount;
            deliver(state, {source, revision}, std::nullopt, delivery);
        },
        [this, source, delivery](ThemeStateChangePtr change)
        {
            ++m_subscriptionCallbackCount;
            deliver(change->state(), {source, change->currentRevision()}, change->previousRevision(), delivery);
        });
}

void OutlineStyle::unbind()
{
    m_subscription.reset();
    m_context.clear();
    m_inbox.reset();
}

ThemeStateReconciliation::Continuity OutlineStyle::assessCurrent(const ThemeStateChange &change) const noexcept
{
    using namespace ThemeStateReconciliation;
    if (!bound())
    {
        return Continuity::Inapplicable;
    }
    std::optional<AdoptedRevision> adopted;
    if (m_adoption && m_adoption->m_active)
    {
        const Revision &active = *m_adoption->m_active;
        adopted = AdoptedRevision{active.m_source == m_source ? Source::Same : Source::Different, active.m_revision};
    }
    return assess(change, ThemeStateReconciliation::Delivery::Current, adopted);
}

void OutlineStyle::deliver(const ThemeState &state,
                           const Revision &attempt,
                           std::optional<quint64> previous,
                           Delivery delivery)
{
    QMetaObject::invokeMethod(
        m_inbox.get(),
        [this, state, attempt, previous]() { consider(state, attempt, previous); },
        delivery == Delivery::Queued ? Qt::QueuedConnection : Qt::DirectConnection);
}

void OutlineStyle::consider(const ThemeState &state, const Revision &attempt, std::optional<quint64> previous)
{
    if (!bound())
    {
        return;
    }
    if (!m_adoption)
    {
        m_adoption.emplace();
    }
    m_adoption->recordDelivery(previous);
    static const DesignType COLOR = builtIn(QStringLiteral("Color"));
    static const DesignType DIMENSION = builtIn(QStringLiteral("Dimension"));
    const ConsumerCheck check =
        ConsumerCheck::evaluate(state.snapshot(), {{ACCENT, COLOR}, {TEXT, COLOR}, {WIDTH, DIMENSION}});
    m_lastDelivery = state;
    Adoption &result = *m_adoption;
    result.m_attempt = attempt;
    result.m_diagnostics = check.diagnostics();
    if (check.satisfied() && m_minimumWidth)
    {
        const Dimension width = state.snapshot().designValue(WIDTH).value().asDimension().value();
        if (width.pixels() < m_minimumWidth->pixels())
        {
            result.m_diagnostics.append(insufficientWidth(width.pixels(), m_minimumWidth->pixels()));
        }
    }
    if (!result.m_diagnostics.isEmpty())
    {
        result.m_status = ready() ? Adoption::Status::Retained : Adoption::Status::Unavailable;
        return;
    }
    refresh(state, result);
    m_state = state;
    result.m_active = result.m_attempt;
    result.m_status = Adoption::Status::Adopted;
}

void OutlineStyle::refresh(const ThemeState &state, const Adoption &report)
{
    m_recoveryDifference.reset();
    if (m_recovery == Recovery::CompareEndpoints && m_state && report.m_active && report.m_previousRevision &&
        report.m_active->m_source == report.m_attempt.m_source &&
        report.m_active->m_revision < *report.m_previousRevision)
    {
        try
        {
            m_recoveryDifference = ThemeStateReconciliation::compare(*m_state, state);
        }
        catch (...)
        {
            // 第三方值的比较器可能抛出异常。新状态已通过局部检查，可直接完整刷新。
            m_recoveryDifference.reset();
        }
    }
    if (!m_recoveryDifference || m_recoveryDifference->m_changes.kind(WIDTH))
    {
        m_width = logicalWidth(state.snapshot());
    }
    if (!m_recoveryDifference || m_recoveryDifference->m_appearanceChanged)
    {
        m_highlight = state.appearance() == EffectiveAppearance::Dark;
    }
}

void OutlineStyle::drawControl(ControlElement element,
                               const QStyleOption *option,
                               QPainter *painter,
                               const QWidget *widget) const
{
    if (element != CE_PushButton)
    {
        QProxyStyle::drawControl(element, option, painter, widget);
        return;
    }
    const QStyleOptionButton *button = qstyleoption_cast<const QStyleOptionButton *>(option);
    if (!button || !ready())
    {
        return;
    }
    const ThemeSnapshot &snapshot = m_state->snapshot();
    const QRect rect = button->rect;
    QPainterPath frame;
    frame.setFillRule(Qt::OddEvenFill);
    frame.addRect(rect);
    if (m_width <= std::min(rect.width(), rect.height()) / 2)
    {
        // 边框与内部互不叠加，半透明底色也不受强调色影响。
        const QRect inside = rect.adjusted(m_width, m_width, -m_width, -m_width);
        frame.addRect(inside);
        painter->fillRect(inside, button->palette.brush(QPalette::Button));
        if (m_highlight)
        {
            // 只装饰按钮内部，不改变边框厚度和度量。
            const QRect strip(rect.left() + rect.width() / 4, rect.top() + PADDING, rect.width() / 2, 3);
            painter->fillRect(strip.intersected(inside), Qt::white);
        }
    }
    painter->fillPath(frame, outlineColor(snapshot, ACCENT));
    painter->save();
    painter->setPen(outlineColor(snapshot, TEXT));
    painter->drawText(rect, Qt::AlignCenter, button->text);
    painter->restore();
}

int OutlineStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    if (metric == PM_ButtonMargin)
    {
        return ready() ? PADDING + m_width : -1;
    }
    return QProxyStyle::pixelMetric(metric, option, widget);
}
} // namespace x76c::style::examples
