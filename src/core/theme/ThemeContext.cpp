#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>

#include "ThemeTransaction.h"

#include <QMetaType>

#include <atomic>
#include <limits>
#include <stdexcept>
#include <utility>

namespace x76c::style
{
struct ThemeSubscription::Delivery final
{
    static void initConnections(ThemeContext &context,
                                QObject &receiver,
                                const std::shared_ptr<Delivery> &delivery,
                                std::function<void(ThemeStateChangePtr)> changed,
                                Qt::ConnectionType connection)
    {
        // 建立时已生效的版本只属于初始同步，即使它的信号尚未发布。
        delivery->m_connection = QObject::connect(
            &context,
            &ThemeContext::sig_stateChanged,
            &receiver,
            [weak = std::weak_ptr<Delivery>(delivery), start = context.revision(), changed = std::move(changed)](
                ThemeStateChangePtr change)
            {
                const std::shared_ptr<Delivery> current = weak.lock();
                if (current && change->currentRevision() > start && current->active())
                {
                    changed(std::move(change));
                }
            },
            connection);
    }

    bool active() const
    {
        return !m_lifetime.expired() && !m_cancelled.load();
    }

    QMetaObject::Connection m_connection;
    // Qt 可以在发送端销毁后继续处理排队调用；只查存活标记，不跨线程解引用上下文。
    std::weak_ptr<void> m_lifetime;
    std::atomic<bool> m_cancelled{false};
};

ThemeSubscription::ThemeSubscription(const std::shared_ptr<Delivery> &delivery) : m_delivery(delivery) {}

ThemeSubscription &ThemeSubscription::operator=(ThemeSubscription &&other) noexcept
{
    if (this != &other)
    {
        cancel();
        m_delivery = std::move(other.m_delivery);
    }
    return *this;
}

ThemeSubscription::~ThemeSubscription()
{
    cancel();
}

void ThemeSubscription::cancel() noexcept
{
    const std::shared_ptr<Delivery> delivery = m_delivery;
    if (delivery && !delivery->m_cancelled.exchange(true))
    {
        QObject::disconnect(delivery->m_connection);
    }
}

ThemeSubscription ThemeContext::subscribe(QObject &receiver,
                                          std::function<void(ThemeState, quint64)> initial,
                                          std::function<void(ThemeStateChangePtr)> changed)
{
    return subscribeImpl(receiver, std::move(initial), std::move(changed), Qt::AutoConnection);
}

ThemeSubscription ThemeContext::subscribeQueued(QObject &receiver,
                                                std::function<void(ThemeState, quint64)> initial,
                                                std::function<void(ThemeStateChangePtr)> changed)
{
    return subscribeImpl(receiver, std::move(initial), std::move(changed), Qt::QueuedConnection);
}

ThemeSubscription ThemeContext::subscribeImpl(QObject &receiver,
                                              std::function<void(ThemeState, quint64)> initial,
                                              std::function<void(ThemeStateChangePtr)> changed,
                                              Qt::ConnectionType connection)
{
    if (!initial || !changed)
    {
        throw std::invalid_argument("Theme subscription requires both callbacks");
    }

    const auto delivery = std::make_shared<ThemeSubscription::Delivery>();
    delivery->m_lifetime = m_lifetime;
    ThemeSubscription subscription(delivery);
    // 同线程初始回调可重入提交，因此先接好后续变化；异线程两者进入同一个接收队列。
    ThemeSubscription::Delivery::initConnections(*this, receiver, delivery, std::move(changed), connection);
    QMetaObject::invokeMethod(
        &receiver,
        [delivery, initial = std::move(initial), state = m_state, revision = m_revision]()
        {
            if (delivery->active())
            {
                initial(state, revision);
            }
        },
        connection);
    return subscription;
}

ThemeContext::ThemeContext(const ThemeState &initialState) : m_state(initialState)
{
    qRegisterMetaType<ThemeStateChangePtr>("x76c::style::ThemeStateChangePtr");
}

ThemeSubmissionResult ThemeContext::submit(const ThemeState candidate)
{
    return ThemeTransaction::submit(*this, candidate, []() noexcept {});
}

ThemeSubmissionResult ThemeContext::commit(const ThemeState &previous,
                                           const ThemeState &candidate,
                                           ThemeStateChangePtr &change)
{
    using Status = ThemeSubmissionResult::Status;
    using Failure = ThemeSubmissionResult::Failure;
    if (m_submitting)
    {
        return Failure::ReentrantSubmission;
    }
    m_submitting = true;
    try
    {
        ThemeChangeSet changes = ThemeChangeSet::compare(previous.snapshot(), candidate.snapshot());
        const bool appearanceChanged = previous.appearance() != candidate.appearance();
        if (changes.isEmpty() && !appearanceChanged)
        {
            return {Status::Unchanged, m_revision};
        }
        if (m_revision == (std::numeric_limits<quint64>::max)())
        {
            return Failure::RevisionExhausted;
        }
        change.reset(new const ThemeStateChange(m_revision, candidate, std::move(changes), appearanceChanged));
    }
    catch (...)
    {
        return Failure::InternalError;
    }

    // 提交后不再捕获发布端异常，不能把已生效的变化报告成失败。
    m_state = candidate;
    ++m_revision;
    return {Status::Changed, m_revision};
}
} // namespace x76c::style
