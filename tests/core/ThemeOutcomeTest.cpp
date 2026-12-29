#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>

#include "ChangeSetSamples.h"
#include "FailingAccent.h"
#include "ThemeContextSamples.h"

#include <QtGlobal>

#include <algorithm>
#include <initializer_list>
#include <vector>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace
{
using namespace x76c::style;
using Status = ThemeSubmissionResult::Status;
namespace ctx = x76c::style::tests::contextSamples;

struct Observer final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(&context,
                      &ThemeContext::sig_stateChanged,
                      this,
                      [this](ThemeStateChangePtr change) { m_changes.push_back(change); }));
    }

    std::vector<ThemeStateChangePtr> m_changes;
};

void checkUnchanged(const ThemeContext &context, const ThemeState &expected, quint64 revision, const Observer &observer)
{
    CHECK(context.revision() == revision);
    CHECK(context.state().appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), expected.snapshot()).isEmpty());
    CHECK(observer.m_changes.empty());
}

void preparationStopsBeforeSubmission()
{
    const ThemeState initial(ctx::snapshotA(), EffectiveAppearance::Light);
    ThemeContext context(initial);
    Observer observer;
    observer.initConnections(context);
    const Result<ThemeDefinition> empty = ThemeDefinition::create({});
    const ThemePreparationResult ready = ThemePreparation::prepare(empty.value());
    CHECK(ready.succeeded() && ready.snapshot().value().isEmpty());
    checkUnchanged(context, initial, 0, observer);

    const TokenId &accent = tests::samples::ACCENT;
    for (const bool contracted : {true, false})
    {
        ThemePreparationOptions options;
        if (contracted)
        {
            options.m_contract.emplace().m_items.emplace(accent, TokenContract::Item{{}, true});
        }
        else
        {
            options.m_requiredTokens.insert(accent);
        }
        const ThemePreparationResult failed = ThemePreparation::prepare(empty.value(), {}, {}, options);
        CHECK(!failed.succeeded() && !failed.snapshot());
        CHECK(failed.compatibility() ==
              (contracted ? ContractCompatibility::Incompatible : ContractCompatibility::NotProvided));
        const QVector<Diagnostic> reports = failed.diagnostics();
        const auto details =
            contracted ? ThemeDiagnostics::missingContractTokenDetails : ThemeDiagnostics::missingRequiredTokenDetails;
        CHECK(std::any_of(reports.begin(),
                          reports.end(),
                          [details, &accent](const Diagnostic &report) { return details(report) == accent; }));
        checkUnchanged(context, initial, 0, observer);
    }
}

void inspectsCandidateWithoutSubmission()
{
    using namespace tests::samples;
    const ThemeState initial(snapshotA(), EffectiveAppearance::Light);
    ThemeContext context(initial);
    Observer observer;
    observer.initConnections(context);
    const ThemeSnapshot candidate = snapshotB();
    checkUnchanged(context, initial, 0, observer);

    const ThemeSnapshot current = context.state().snapshot();
    CHECK(current.tokenIds().size() == 4 && candidate.tokenIds().size() == 4);
    const Color blue = current.designValue(ACCENT).value().asColor().value();
    const Color purple = candidate.designValue(ACCENT).value().asColor().value();
    CHECK(blue != purple);
    CHECK(ThemeChangeSet::compare(current, candidate).kind(ACCENT) == ThemeChangeSet::Kind::Modified);
    checkUnchanged(context, initial, 0, observer);
}

void checkInternalFailure(const ThemeSubmissionResult &failed)
{
    CHECK(failed.status() == Status::Failed);
    CHECK(failed.failure() == ThemeSubmissionResult::Failure::InternalError);
    CHECK(!failed.confirmedRevision());
}

void preservesStateOnInternalFailure(quint64 revision)
{
    tests::FailingAccent accent;
    const ThemeState blue(accent.snapshot({0, 0, 255}), EffectiveAppearance::Light);
    const ThemeState purple(accent.snapshot({128, 0, 128}), EffectiveAppearance::Dark);
    ThemeContext context(revision % 2 == 0 ? blue : purple);
    for (quint64 step = 1; step <= revision; ++step)
    {
        const ThemeSubmissionResult result = context.submit((revision - step) % 2 == 0 ? blue : purple);
        CHECK(result.status() == Status::Changed);
        CHECK(result.confirmedRevision() == step);
    }
    Observer observer;
    observer.initConnections(context);
    accent.failNextComparison();
    const ThemeSubmissionResult failed = context.submit(purple);
    checkInternalFailure(failed);
    checkUnchanged(context, blue, revision, observer);

    CHECK(context.submit(purple).confirmedRevision() == revision + 1);
    CHECK(observer.m_changes.size() == 1);
    CHECK(observer.m_changes.front() && observer.m_changes.front()->appearanceChanged());
    CHECK(observer.m_changes.front()->changes().kind(tests::samples::ACCENT) == ThemeChangeSet::Kind::Modified);
}

void submitAndCheckResults(ThemeContext &context,
                           tests::FailingAccent &accent,
                           const ThemeState &blue,
                           const ThemeState &purple)
{
    const ThemeSubmissionResult changed = context.submit(blue);
    const ThemeSubmissionResult repeated = context.submit(blue);
    accent.failNextComparison();
    const ThemeSubmissionResult failed = context.submit(purple);
    CHECK(changed.status() == Status::Changed && !changed.failure());
    CHECK(changed.confirmedRevision() == 1);
    CHECK(repeated.status() == Status::Unchanged && !repeated.failure());
    CHECK(repeated.confirmedRevision() == 1);
    checkInternalFailure(failed);
}

void distinguishesOutcomesFromResultsAlone()
{
    tests::FailingAccent accent;
    const ThemeState blue(accent.snapshot({0, 0, 255}), EffectiveAppearance::Light);
    const ThemeState purple(accent.snapshot({128, 0, 128}), EffectiveAppearance::Dark);
    ThemeContext context(purple);
    Observer observer;
    observer.initConnections(context);

    submitAndCheckResults(context, accent, blue, purple);

    CHECK(observer.m_changes.size() == 1);
    const ThemeStateChangePtr change = observer.m_changes.front();
    CHECK(change && change->previousRevision() == 0 && change->currentRevision() == 1);
    CHECK(change->state().appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(change->state().snapshot(), blue.snapshot()).isEmpty());
    CHECK(context.revision() == 1 && context.state().appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), blue.snapshot()).isEmpty());
}
} // namespace

int main()
{
    preparationStopsBeforeSubmission();
    inspectsCandidateWithoutSubmission();
    preservesStateOnInternalFailure(0);
    preservesStateOnInternalFailure(5);
    distinguishesOutcomesFromResultsAlone();
    return 0;
}
