#include "OutlineStyle.h"

#include <QApplication>
#include <QColor>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRect>
#include <QString>
#include <QStyleOptionButton>
#include <QThread>
#include <algorithm>
#include <cmath>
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
constexpr int PADDING = 6;

// 以下读取只用于已通过两项颜色和宽度检查的完整快照。
QColor outlineColor(const ThemeSnapshot &snapshot, const TokenId &token)
{
    const Color color = snapshot.designValue(token).value().asColor().value();
    return QColor::fromRgba64(color.red(), color.green(), color.blue(), color.alpha());
}

int logicalWidth(const ThemeSnapshot &snapshot, const TokenId &widthToken)
{
    const Dimension width = snapshot.designValue(widthToken).value().asDimension().value();
    // 示例用整逻辑像素绘制，负宽度不画边；留出度量加法的空间。
    return qRound(std::clamp(width.pixels(), 0.0, double(std::numeric_limits<int>::max() - PADDING)));
}

DesignType builtIn(const QString &name)
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("x76c.style"), name);
    const Result<DesignType> type = TypeRegistry{}.find(id.value());
    return type.value();
}

Diagnostic insufficientWidth(const TokenId &widthToken, double actual, double minimum)
{
    const DiagnosticArgumentsCreationResult arguments =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), widthToken.toString()},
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

OutlineStyle::Owner OutlineStyle::knownOwner(const QStyle &base)
{
    if (&base == QApplication::style())
    {
        return Owner::Application;
    }
    if (base.proxy() != &base)
    {
        return Owner::Proxy;
    }
    if (base.parent())
    {
        return Owner::Parent;
    }
    return Owner::Unconfirmed;
}

bool OutlineStyle::canAccept(const QStyle *base)
{
    return base && qApp && QThread::currentThread() == qApp->thread() && base->thread() == qApp->thread() &&
           knownOwner(*base) == Owner::Unconfirmed;
}

OutlineStyle::OutlineStyle(std::unique_ptr<QStyle> base, const ButtonTokens &tokens)
    : QProxyStyle(base.release()), m_tokens(tokens)
{
    ++m_constructions;
}

void OutlineStyle::bind(ThemeContext &context, const QUuid &source, Delivery delivery)
{
    unbind();
    m_context = &context;
    m_source = source;
    const auto initial = [this, source, count = m_subscriptionCallbackCount](ThemeState state, quint64 revision)
    {
        ++*count;
        consider(state, {source, revision}, std::nullopt);
    };
    const auto changed = [this, source, count = m_subscriptionCallbackCount](ThemeStateChangePtr change)
    {
        ++*count;
        consider(change->state(), {source, change->currentRevision()}, change->previousRevision());
    };
    m_subscription = delivery == Delivery::Queued ? context.subscribeQueued(*this, initial, changed)
                                                  : context.subscribe(*this, initial, changed);
}

void OutlineStyle::unbind()
{
    m_subscription.reset();
    m_context.clear();
    m_deferNext = false;
    if (m_pending)
    {
        // 即使重订同一来源、同一版本，也不是原来的接收关系。
        m_pending->m_current = false;
    }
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

void OutlineStyle::consider(const ThemeState &state, const Revision &attempt, std::optional<quint64> previous)
{
    if (!bound())
    {
        return;
    }
    if (m_pending)
    {
        m_pending->m_current = false;
    }
    m_lastDelivery = state;
    m_deliveryLog.recordDelivery(previous);
    m_deliveryLog.m_attempt = attempt;
    static const DesignType COLOR = builtIn(QStringLiteral("Color"));
    static const DesignType DIMENSION = builtIn(QStringLiteral("Dimension"));
    const ConsumerCheck check = ConsumerCheck::evaluate(
        state.snapshot(), {{m_tokens.m_accent, COLOR}, {m_tokens.m_text, COLOR}, {m_tokens.m_width, DIMENSION}});
    Preparation work{state, m_deliveryLog, m_minimumWidth};
    work.m_report.m_diagnostics = check.diagnostics();
    if (std::exchange(m_deferNext, false))
    {
        m_pending = std::move(work);
        return;
    }
    complete(std::move(work));
}

std::optional<OutlineStyle::Completion> OutlineStyle::finishPendingAdoption()
{
    if (!m_pending)
    {
        return std::nullopt;
    }
    Preparation work = std::move(*m_pending);
    m_pending.reset();
    return complete(std::move(work));
}

OutlineStyle::Completion OutlineStyle::complete(Preparation work)
{
    Adoption &result = work.m_report;
    if (result.m_diagnostics.isEmpty() && work.m_minimum)
    {
        const Dimension width = work.m_state.snapshot().designValue(m_tokens.m_width).value().asDimension().value();
        if (width.pixels() < work.m_minimum->pixels())
        {
            result.m_diagnostics.append(insufficientWidth(m_tokens.m_width, width.pixels(), work.m_minimum->pixels()));
        }
    }
    const Completion completion{result.m_diagnostics.isEmpty(), work.m_current && bound()};
    if (!completion.m_current)
    {
        return completion;
    }
    if (m_adoption)
    {
        result.m_active = m_adoption->m_active;
    }
    if (completion.m_compatible)
    {
        refresh(work.m_state, result);
        m_state = std::move(work.m_state);
        result.m_active = result.m_attempt;
        result.m_status = Adoption::Status::Adopted;
    }
    else
    {
        result.m_status = ready() ? Adoption::Status::Retained : Adoption::Status::Unavailable;
    }
    m_adoption = std::move(result);
    return completion;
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
    if (!m_recoveryDifference || m_recoveryDifference->m_changes.kind(m_tokens.m_width))
    {
        m_width = logicalWidth(state.snapshot(), m_tokens.m_width);
    }
    if (!m_recoveryDifference || m_recoveryDifference->m_appearanceChanged)
    {
        m_highlight = state.appearance() == EffectiveAppearance::Dark;
    }
}

std::optional<ButtonShadow::Inputs> OutlineStyle::shadowInputs() const
{
    const ShadowTarget &target = m_shadowTarget;
    const qreal scale = target.m_devicePixelRatio;
    // 仅为预览按钮分配有限图像，转换到整数像素前先检查范围。
    constexpr int MAX_SIDE = 4096;
    if (!target.m_authorized || !target.m_provider || !m_state || !m_adoption || !m_adoption->m_active ||
        !std::isfinite(scale) || scale <= 0 || target.m_size.isEmpty() || target.m_size.width() * scale > MAX_SIDE ||
        target.m_size.height() * scale > MAX_SIDE)
    {
        return std::nullopt;
    }
    const QUuid &source = m_adoption->m_active->m_source;
    if (source.isNull() || (bound() && source != m_source))
    {
        return std::nullopt;
    }
    const ThemeSnapshot &snapshot = m_state->snapshot();
    const std::optional<DesignValue> color = snapshot.designValue(X76C_TOKEN_ID("shadow.color"));
    const std::optional<DesignValue> radius = snapshot.designValue(X76C_TOKEN_ID("shadow.radius"));
    const std::optional<Color> tint = color ? color->asColor() : std::nullopt;
    const std::optional<Dimension> extent = radius ? radius->asDimension() : std::nullopt;
    if (!tint || !extent)
    {
        return std::nullopt;
    }
    const double pixels = extent->pixels();
    if (pixels <= 0 || pixels > target.m_size.height())
    {
        return std::nullopt;
    }
    const QColor rgba = QColor::fromRgba64(tint->red(), tint->green(), tint->blue(), tint->alpha());
    return ButtonShadow::Inputs{target, source, rgba, pixels};
}

std::optional<ButtonShadow> OutlineStyle::startShadow() const
{
    const std::optional<ButtonShadow::Inputs> inputs = shadowInputs();
    if (!inputs)
    {
        return std::nullopt;
    }
    ButtonShadow shadow(*inputs);
    if (shadow.m_image.isNull())
    {
        return std::nullopt;
    }
    return shadow;
}

bool OutlineStyle::acceptShadow(const ButtonShadow &shadow)
{
    const std::optional<ButtonShadow::Inputs> inputs = shadowInputs();
    if (!inputs || !shadow.matches(*inputs))
    {
        return false;
    }
    m_shadow = shadow;
    return true;
}

QImage OutlineStyle::cachedShadow() const
{
    const std::optional<ButtonShadow::Inputs> inputs = shadowInputs();
    return m_shadow && inputs && m_shadow->matches(*inputs) ? m_shadow->m_image : QImage();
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
        if (m_shadow && rect.size() == m_shadowTarget.m_size &&
            painter->device()->devicePixelRatioF() == m_shadowTarget.m_devicePixelRatio)
        {
            const QImage shadow = cachedShadow();
            if (!shadow.isNull())
            {
                painter->save();
                painter->setClipRect(inside, Qt::IntersectClip);
                painter->drawImage(rect.topLeft(), shadow);
                painter->restore();
            }
        }
        if (m_highlight)
        {
            // 只装饰按钮内部，不改变边框厚度和度量。
            const QRect strip(rect.left() + rect.width() / 4, rect.top() + PADDING, rect.width() / 2, 3);
            painter->fillRect(strip.intersected(inside), Qt::white);
        }
    }
    painter->fillPath(frame, outlineColor(snapshot, m_tokens.m_accent));
    painter->save();
    painter->setPen(outlineColor(snapshot, m_tokens.m_text));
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
