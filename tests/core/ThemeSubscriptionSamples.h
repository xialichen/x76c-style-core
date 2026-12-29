#ifndef X76C_TESTS_THEMESUBSCRIPTIONSAMPLES_H
#define X76C_TESTS_THEMESUBSCRIPTIONSAMPLES_H

#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemePreparation.h>

#include <QCoreApplication>
#include <QEvent>
#include <QThread>
#include <QtGlobal>

#include <functional>
#include <initializer_list>
#include <optional>
#include <vector>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace x76c::style::tests::subscriptionSamples
{
struct Receiver final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(&context,
                      &ThemeContext::sig_stateChanged,
                      this,
                      [this](ThemeStateChangePtr change) { m_direct.push_back(change); }));
    }

    std::vector<ThemeStateChangePtr> m_direct;
};

struct Record final
{
    ThemeSubscription subscribe(ThemeContext &context, QObject &receiver)
    {
        return context.subscribe(
            receiver,
            [this, thread = receiver.thread()](ThemeState state, quint64 revision)
            {
                CHECK(QThread::currentThread() == thread);
                m_initial.push_back({state, revision});
            },
            [this, thread = receiver.thread()](ThemeStateChangePtr change)
            {
                CHECK(QThread::currentThread() == thread);
                CHECK(m_initial.size() == 1);
                m_changes.push_back(change);
                if (m_onChange)
                {
                    m_onChange();
                }
            });
    }

    struct Initial final
    {
        ThemeState m_state;
        quint64 m_revision;
    };

    std::function<void()> m_onChange;
    std::vector<Initial> m_initial;
    std::vector<ThemeStateChangePtr> m_changes;
};

inline void checkState(const ThemeState &actual, const ThemeState &expected)
{
    CHECK(actual.appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(actual.snapshot(), expected.snapshot()).isEmpty());
}

inline void checkStart(const Record &record, const ThemeState &state, quint64 revision)
{
    CHECK(record.m_initial.size() == 1);
    CHECK(record.m_initial.front().m_revision == revision);
    checkState(record.m_initial.front().m_state, state);
}

inline void deliverQueuedCalls()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
}

inline ThemeSnapshot accentSnapshot(const QString &color)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    return ThemePreparation::prepareDeclarations(
               {{X76C_TOKEN_ID("accent"), TokenDefinition::literal(color, type.value())}})
        .snapshot()
        .value();
}

inline void submitChanged(ThemeContext &context, const ThemeState &state, quint64 revision)
{
    const ThemeSubmissionResult result = context.submit(state);
    CHECK(result.status() == ThemeSubmissionResult::Status::Changed);
    CHECK(result.confirmedRevision() == revision);
    CHECK(context.revision() == revision);
    checkState(context.state(), state);
}

struct Preview final
{
    Preview()
    {
        for (quint64 revision = 1; revision <= 10; ++revision)
        {
            submit(revision % 2 == 0 ? m_blue : m_green, revision);
        }
    }

    void submit(const ThemeState &state, quint64 revision)
    {
        submitChanged(m_context, state, revision);
    }

    const ThemeState m_blue{accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light};
    const ThemeState m_green{accentSnapshot(QStringLiteral("#00ff00")), EffectiveAppearance::Light};
    const ThemeState m_dark{m_green.snapshot(), EffectiveAppearance::Dark};
    ThemeContext m_context{m_blue};
};

enum class ChangeKind
{
    ColorOnly,
    AppearanceOnly,
    ColorAndAppearance
};

inline void checkAccentChange(const ThemeStateChangePtr &change,
                              const ThemeState &state,
                              quint64 revision,
                              ChangeKind kind)
{
    CHECK(change);
    CHECK(change->previousRevision() == revision - 1);
    CHECK(change->currentRevision() == revision);
    checkState(change->state(), state);
    CHECK(change->appearanceChanged() == (kind != ChangeKind::ColorOnly));
    const ThemeChangeSet changes = change->changes();
    if (kind != ChangeKind::AppearanceOnly)
    {
        CHECK(changes.entries().size() == 1);
        CHECK(changes.kind(X76C_TOKEN_ID("accent")) == ThemeChangeSet::Kind::Modified);
    }
    else
    {
        CHECK(changes.isEmpty());
    }
}

inline void checkChange(const ThemeStateChangePtr &change, const ThemeState &state, quint64 revision)
{
    CHECK(revision >= 11 && revision <= 13);
    constexpr ChangeKind expected[] = {
        ChangeKind::ColorOnly, ChangeKind::AppearanceOnly, ChangeKind::ColorAndAppearance};
    checkAccentChange(change, state, revision, expected[revision - 11]);
}

struct Handover final
{
    void join()
    {
        CHECK(!m_three);
        CHECK(m_preview.m_context.revision() == 11);
        checkState(m_preview.m_context.state(), m_preview.m_green);
        m_three.emplace(m_third.subscribe(m_preview.m_context, m_receiver));
    }

    void finish()
    {
        CHECK(m_three);
        m_preview.submit(m_preview.m_dark, 12);
        deliverQueuedCalls();
        for (const Record *record : {&m_first, &m_second})
        {
            checkStart(*record, m_preview.m_blue, 10);
            CHECK(record->m_changes.size() == 2);
            checkChange(record->m_changes.front(), m_preview.m_green, 11);
            checkChange(record->m_changes.back(), m_preview.m_dark, 12);
        }
        checkStart(m_third, m_preview.m_green, 11);
        CHECK(m_third.m_changes.size() == 1);
        checkChange(m_third.m_changes.front(), m_preview.m_dark, 12);
    }

    Preview m_preview;
    Record m_first;
    Record m_second;
    Record m_third;
    QObject m_receiver;
    ThemeSubscription m_one = m_first.subscribe(m_preview.m_context, m_receiver);
    ThemeSubscription m_two = m_second.subscribe(m_preview.m_context, m_receiver);
    std::optional<ThemeSubscription> m_three;
};

} // namespace x76c::style::tests::subscriptionSamples
#endif // X76C_TESTS_THEMESUBSCRIPTIONSAMPLES_H
