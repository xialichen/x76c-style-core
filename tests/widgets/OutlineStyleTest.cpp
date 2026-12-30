#include "OutlineStyle.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "MenuBase.h"
#include "PreviewTheme.h"
#include <QColor>
#include <QSize>
#include <QString>
#include <QStyleOptionButton>
#include <QStyleOptionMenuItem>
#include <QUuid>
#include <optional>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QApplication>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QObject>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QStringList>
#include <QStyle>
#include <QTranslator>
#include <QVector>
#include <QtGlobal>
#include <variant>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <memory>
#include <utility>

namespace
{
using namespace x76c::style;
using namespace x76c::style::examples;
using namespace x76c::style::tests;

void independentBase()
{
    QStyle *const installed = QApplication::style();
    std::unique_ptr<QStyle> missing;
    CHECK(!OutlineStyle::create(std::move(missing)));
    std::unique_ptr<QCommonStyle> owned = std::make_unique<QCommonStyle>();
    QPointer<QStyle> observed = owned.get();
    {
        std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::move(owned));
        CHECK(!owned && style && !style->ready());
        CHECK(observed && observed != installed && style->baseStyle() == observed);
        CHECK(observed->parent() == style.get());
    }
    CHECK(!observed && QApplication::style() == installed);
}

void initialStroke()
{
    const QUuid source = QUuid::createUuid();
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style && !style->ready() && !style->adoption());
    style->bind(context, source);
    CHECK(style->ready());
    const Adoption initial = style->adoption().value();
    CHECK(initial.m_status == Adoption::Status::Adopted && !initial.m_instance.isNull());
    CHECK(initial.m_attempt.m_source == source && initial.m_attempt.m_revision == 0);
    CHECK(initial.m_active && initial.m_active->m_source == source && initial.m_active->m_revision == 0);
    CHECK(style->state()->appearance() == EffectiveAppearance::Light);

    CHECK(context.submit(previewTheme(QStringLiteral("#0000ff"), std::nullopt)).confirmedRevision() == 1);
    std::unique_ptr<OutlineStyle> other = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(other && other->baseStyle() != style->baseStyle());
    other->bind(context, source);
    CHECK(!other->ready() && !other->state());
    const Adoption refused = other->adoption().value();
    CHECK(refused.m_instance != initial.m_instance && refused.m_status == Adoption::Status::Unavailable);
    CHECK(!refused.m_active && !refused.m_diagnostics.isEmpty());
    CHECK(style->ready() && style->adoption()->m_status == Adoption::Status::Retained);
}

void paintAndMeasure()
{
    prepareButtonPalette();
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style);
    style->bind(context, QUuid::createUuid());
    CHECK(style->ready());
    ButtonPreview button(*style);
    QStyleOptionButton option;
    option.initFrom(&button);
    checkOutline(button, Qt::blue, 2, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, &option, &button) == 8);

    CHECK(context.submit(previewTheme(QStringLiteral("#0000ff"), 4)).confirmedRevision() == 1);
    checkOutline(button, Qt::blue, 4, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, &option, &button) == 10);

    // 半透明底色不能遮住错误的整块蓝色填充，改用透明画布核对内部。
    option.rect = button.rect();
    const QColor inside(0, 0, 0, 128);
    option.palette.setColor(QPalette::Button, inside);
    QImage canvas(button.size(), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    button.style()->drawControl(QStyle::CE_PushButton, &option, &painter, &button);
    painter.end();
    CHECK(canvas.pixelColor(0, 40) == QColor(Qt::blue));
    CHECK(canvas.pixelColor(50, 40) == inside);
}

void menuDelegation()
{
    // 宿主只安装 A，代理只用于局部按钮预览。
    QPointer<MenuBase> installed = new MenuBase(MenuBase::Density::Standard);
    QApplication::setStyle(installed);
    QStyleOptionMenuItem menu;
    menu.text = QStringLiteral("Open");
    const QSize input(96, 16);
    CHECK(QApplication::style()->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    std::unique_ptr<MenuBase> base = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    QPointer<MenuBase> compact = base.get();
    std::unique_ptr<OutlineStyle> proxy = OutlineStyle::create(std::move(base));
    CHECK(proxy && compact && compact != installed && proxy->baseStyle() == compact);
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    proxy->bind(context, QUuid::createUuid());
    CHECK(proxy->ready());
    const quint64 previous = compact->lastMenuCall().m_count;
    const quint64 standardCalls = installed->lastMenuCall().m_count;
    const QSize measured = proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr);
    const MenuBase::Call record = compact->lastMenuCall();
    CHECK(record.m_count == previous + 1 && record.m_label == menu.text && record.m_input == input);
    CHECK(record.m_output == QSize(96, 24) && measured == record.m_output);
    CHECK(installed && installed->lastMenuCall().m_count == standardCalls);
    CHECK(QApplication::style() == installed);
    CHECK(QApplication::style()->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    qInfo("ADOPT-94 CT_MenuItem input=%dx%d A=%d P=%d B=%d B-calls=%llu",
          input.width(),
          input.height(),
          installed->lastMenuCall().m_output.height(),
          measured.height(),
          record.m_output.height(),
          static_cast<unsigned long long>(record.m_count - previous));
    // 同一 B 遇到更高的内容时不再返回 24，排除代理只转发调用却写死返回值。
    const QSize tall(96, 37);
    CHECK(proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, tall, nullptr) == tall);
    CHECK(compact->lastMenuCall().m_input == tall && compact->lastMenuCall().m_output == tall);
    CHECK(record.m_input == input && record.m_output == measured);

    ButtonPreview button(*proxy);
    checkOutline(button, Qt::blue, 2, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 8);
    CHECK(context.submit(previewTheme(QStringLiteral("#00ff00"), 4)).confirmedRevision() == 1);
    checkOutline(button, Qt::green, 4, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 10);
    CHECK(proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 24));
    CHECK(installed && QApplication::style() == installed && compact && proxy->baseStyle() == compact);
}

void checkMissingWidth(const Adoption &received)
{
    CHECK(received.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> cause =
        ConsumerDiagnostics::missingValueDetails(received.m_diagnostics.front());
    CHECK(cause && cause->m_token == X76C_TOKEN_ID("border.width") &&
          cause->m_expected == previewType(QStringLiteral("Dimension")));
}

void checkUnavailable(const OutlineStyle &candidate, const Adoption &result)
{
    CHECK(result.m_status == Adoption::Status::Unavailable && !result.m_active);
    CHECK(!candidate.ready() && !candidate.state());
    CHECK(candidate.pixelMetric(QStyle::PM_ButtonMargin) == -1);
    checkMissingWidth(result);
}

void advanceToMissingWidth(ThemeContext &context)
{
    CHECK(context.submit(previewTheme(QStringLiteral("#00ff00"), 2)).confirmedRevision() == 1);
    CHECK(context.submit(previewTheme(QStringLiteral("#800080"), std::nullopt)).confirmedRevision() == 2);
}

void delayedFirstDelivery()
{
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    advanceToMissingWidth(context);
    QPointer<QStyle> installed = QApplication::style();
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate && !candidate->bound());
    candidate->bind(context, source, OutlineStyle::Delivery::Queued);
    CHECK(candidate->bound() && !candidate->adoption() && !candidate->lastDelivery());
    CHECK(!candidate->state() && !candidate->ready());
    CHECK(candidate->pixelMetric(QStyle::PM_ButtonMargin) == -1);
    CHECK(installed && QApplication::style() == installed);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(candidate->bound() && candidate->adoption());
    const std::optional<ThemeState> delivered = candidate->lastDelivery();
    CHECK(delivered && delivered->appearance() == EffectiveAppearance::Light);
    const ThemeState expected = previewTheme(QStringLiteral("#800080"), std::nullopt);
    CHECK(ThemeChangeSet::compare(expected.snapshot(), delivered->snapshot()).isEmpty());
    const Adoption received = candidate->adoption().value();
    CHECK(received.m_initialCount == 1 && received.m_changeCount == 0 && !received.m_previousRevision);
    CHECK(received.m_attempt.m_source == source && received.m_attempt.m_revision == 2);
    checkUnavailable(*candidate, received);
    CHECK(installed && QApplication::style() == installed);
    CHECK(context.submit(previewTheme(QStringLiteral("#ff0000"), std::nullopt)).confirmedRevision() == 3);
    CHECK(candidate->adoption() && candidate->adoption()->m_changeCount == 0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(candidate->bound() && candidate->adoption());
    CHECK(candidate->lastDelivery());
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), candidate->lastDelivery()->snapshot()).isEmpty());
    CHECK(ThemeChangeSet::compare(expected.snapshot(), delivered->snapshot()).isEmpty());
    const Adoption repeated = candidate->adoption().value();
    CHECK(repeated.m_instance == received.m_instance && repeated.m_initialCount == 1 && repeated.m_changeCount == 1);
    CHECK(repeated.m_previousRevision == 2 && repeated.m_attempt.m_revision == 3 &&
          repeated.m_attempt.m_source == source);
    checkUnavailable(*candidate, repeated);
    CHECK(installed && QApplication::style() == installed);
}

void firstDeliveryAtSix()
{
    const ThemeState blue = previewTheme(QStringLiteral("#0000ff"), 2);
    const ThemeState green = previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#000000"));
    ThemeContext context(blue);
    for (quint64 revision = 1; revision <= 5; ++revision)
    {
        CHECK(context.submit(revision % 2 == 1 ? green : blue).confirmedRevision() == revision);
    }
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> existing = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(existing);
    existing->bind(context, source);
    CHECK(existing->ready());
    const ThemeState purple = previewTheme(QStringLiteral("#800080"), std::nullopt);
    CHECK(context.submit(ThemeState(purple.snapshot(), EffectiveAppearance::Dark)).confirmedRevision() == 6);
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate);
    candidate->bind(context, source);
    CHECK(existing->adoption() && candidate->adoption() && candidate->bound());
    CHECK(candidate->lastDelivery() && candidate->lastDelivery()->appearance() == EffectiveAppearance::Dark);
    CHECK(ThemeChangeSet::compare(purple.snapshot(), candidate->lastDelivery()->snapshot()).isEmpty());
    const Adoption older = existing->adoption().value();
    const Adoption first = candidate->adoption().value();
    CHECK(older.m_active && older.m_active->m_revision == 5 && older.m_status == Adoption::Status::Retained);
    CHECK(first.m_instance != older.m_instance && first.m_initialCount == 1 && first.m_changeCount == 0);
    CHECK(first.m_attempt.m_source == source && first.m_attempt.m_revision == 6 && !first.m_previousRevision);
    checkUnavailable(*candidate, first);
}

void destroyBeforeFirstAdoption()
{
    ThemeContext fallback(previewTheme(QStringLiteral("#0000ff"), 2));
    const QUuid source = QUuid::createUuid();
    QPointer<QStyle> installed = QApplication::style();
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate);
    {
        ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
        advanceToMissingWidth(context);
        candidate->bind(context, source, OutlineStyle::Delivery::Queued);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
        CHECK(candidate->bound() && candidate->adoption() && !candidate->ready());
        checkMissingWidth(candidate->adoption().value());
        // 兼容状态已排队，但接收关系将先于交付失效。
        CHECK(context.submit(previewTheme(QStringLiteral("#800080"), 4)).confirmedRevision() == 3);
    }
    CHECK(!candidate->bound());
    CHECK(fallback.submit(previewTheme(QStringLiteral("#ff0000"), 4)).confirmedRevision() == 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(!candidate->bound() && !candidate->ready() && !candidate->state() && candidate->adoption());
    const Adoption last = candidate->adoption().value();
    CHECK(last.m_initialCount == 1 && last.m_changeCount == 0 && !last.m_active);
    CHECK(last.m_attempt.m_source == source && last.m_attempt.m_revision == 2);
    checkUnavailable(*candidate, last);
    CHECK(installed && QApplication::style() == installed);
}

void instanceWidthRequirement()
{
    prepareButtonPalette();
    ThemeContext context(previewTheme(QStringLiteral("#00ff00"), 2));
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> ordinary = OutlineStyle::create(std::make_unique<QCommonStyle>());
    std::unique_ptr<OutlineStyle> strict = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(ordinary && strict);
    ordinary->setObjectName(QStringLiteral("Outline"));
    strict->setObjectName(ordinary->objectName());
    const Result<Dimension> minimum = Dimension::fromPixels(2);
    strict->setMinimumWidth(minimum.value());
    ordinary->bind(context, source);
    strict->bind(context, source);
    CHECK(ordinary->ready() && strict->ready() && ordinary->adoption() && strict->adoption());
    const QUuid regularId = ordinary->adoption()->m_instance;
    const QUuid strictId = strict->adoption()->m_instance;
    CHECK(regularId != strictId);
    const ThemeState narrow = previewTheme(QStringLiteral("#800080"), 1);
    const ThemeSubmissionResult submitted = context.submit(narrow);
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 1);
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), narrow.snapshot()).isEmpty());
    CHECK(ordinary->adoption() && strict->adoption());
    const Adoption accepted = ordinary->adoption().value();
    const Adoption refused = strict->adoption().value();
    CHECK(accepted.m_instance == regularId && accepted.m_status == Adoption::Status::Adopted && accepted.m_active);
    CHECK(accepted.m_active->m_source == source && accepted.m_active->m_revision == 1);
    CHECK(refused.m_instance == strictId && refused.m_status == Adoption::Status::Retained && refused.m_active);
    CHECK(refused.m_active->m_source == source && refused.m_active->m_revision == 0);
    CHECK(refused.m_attempt.m_source == source && refused.m_attempt.m_revision == 1);
    CHECK(!refused.m_diagnostics.isEmpty());
    for (const Diagnostic &problem : refused.m_diagnostics)
    {
        CHECK(problem.id() == OutlineStyle::belowMinimumWidth());
    }
    ButtonPreview normal(*ordinary);
    ButtonPreview limited(*strict);
    checkOutline(normal, QColor(128, 0, 128), 1, Qt::white);
    checkOutline(limited, Qt::green, 2, Qt::white);
    CHECK(normal.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &normal) == 7);
    CHECK(limited.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &limited) == 8);
}

ThemeState durationInsteadOfWidth()
{
    const TypeId color = previewType(QStringLiteral("Color"));
    const TypeId duration = previewType(QStringLiteral("Duration"));
    const ThemePreparationResult prepared = ThemePreparation::prepareDeclarations(
        {{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(QStringLiteral("#800080"), color)},
         {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#ffffff"), color)},
         {X76C_TOKEN_ID("border.width"), TokenDefinition::literal(1, duration)}});
    CHECK(prepared.succeeded() && prepared.compatibility() == ContractCompatibility::NotProvided &&
          prepared.snapshot());
    const std::optional<DesignValue> width = prepared.snapshot()->designValue(X76C_TOKEN_ID("border.width"));
    CHECK(width && width->asDuration() && width->asDuration()->milliseconds() == 1);
    return ThemeState(prepared.snapshot().value(), EffectiveAppearance::Light);
}

std::unique_ptr<OutlineStyle> strictOutline(ThemeContext &context, const QUuid &source)
{
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style);
    const Result<Dimension> minimum = Dimension::fromPixels(2);
    style->setMinimumWidth(minimum.value());
    style->bind(context, source);
    CHECK(style->ready() && style->adoption());
    return style;
}

void durationIsNotBelowMinimum()
{
    ThemeContext context(previewTheme(QStringLiteral("#00ff00"), 2));
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> style = strictOutline(context, source);
    const QUuid instance = style->adoption()->m_instance;
    CHECK(context.submit(durationInsteadOfWidth()).confirmedRevision() == 1);
    CHECK(style->adoption());
    const Adoption refusal = style->adoption().value();
    CHECK(refusal.m_instance == instance && refusal.m_status == Adoption::Status::Retained && refusal.m_active);
    CHECK(refusal.m_attempt.m_revision == 1 && refusal.m_attempt.m_source == source);
    CHECK(refusal.m_active->m_revision == 0 && refusal.m_active->m_source == source);
    CHECK(!refusal.m_diagnostics.isEmpty());
    for (const Diagnostic &report : refusal.m_diagnostics)
    {
        const std::optional<ConsumerDiagnostics::TypeMismatchDetails> details =
            ConsumerDiagnostics::typeMismatchDetails(report);
        CHECK(details && details->m_token == X76C_TOKEN_ID("border.width"));
        CHECK(details->m_expected == previewType(QStringLiteral("Dimension")));
        CHECK(std::get<TypeId>(details->m_actual) == previewType(QStringLiteral("Duration")));
    }
}

class WidthTranslator final : public QTranslator
{
public:
    bool isEmpty() const override
    {
        return false;
    }

    QString translate(const char *context, const char *source, const char *, int) const override
    {
        if (qstrcmp(context, "OutlinePreview") != 0)
        {
            return {};
        }
        if (qstrcmp(source, "No width") == 0)
        {
            return QStringLiteral("没有可用宽度");
        }
        if (qstrcmp(source, "Wrong type") == 0)
        {
            return QStringLiteral("宽度类型不符");
        }
        return qstrcmp(source, "Too narrow") == 0 ? QStringLiteral("低于局部下限") : QString();
    }
};

// 根据结构化身份和参数分类；展示译文只用于核实语言确实切换了。
QString checkAndDisplay(const Diagnostic &problem, const DiagnosticId &expected)
{
    CHECK(problem.id() == expected && problem.severity() == DiagnosticSeverity::Error);
    const TokenId width = X76C_TOKEN_ID("border.width");
    if (const std::optional<ConsumerDiagnostics::MissingValueDetails> missing =
            ConsumerDiagnostics::missingValueDetails(problem))
    {
        CHECK(missing->m_token == width && missing->m_expected == previewType(QStringLiteral("Dimension")));
        return QCoreApplication::translate("OutlinePreview", "No width");
    }
    if (const std::optional<ConsumerDiagnostics::TypeMismatchDetails> mismatch =
            ConsumerDiagnostics::typeMismatchDetails(problem))
    {
        CHECK(mismatch->m_token == width && mismatch->m_expected == previewType(QStringLiteral("Dimension")));
        CHECK(std::get<TypeId>(mismatch->m_actual) == previewType(QStringLiteral("Duration")));
        return QCoreApplication::translate("OutlinePreview", "Wrong type");
    }
    CHECK(problem.id() == OutlineStyle::belowMinimumWidth());
    const DiagnosticArgumentValue *token = problem.arguments().find(QStringLiteral("tokenId"));
    const DiagnosticArgumentValue *actual = problem.arguments().find(QStringLiteral("actualPixels"));
    const DiagnosticArgumentValue *minimum = problem.arguments().find(QStringLiteral("minimumPixels"));
    CHECK(token && token->getIf<QString>() && *token->getIf<QString>() == width.toString());
    CHECK(actual && actual->getIf<double>() && *actual->getIf<double>() == 1.0);
    CHECK(minimum && minimum->getIf<double>() && *minimum->getIf<double>() == 2.0);
    return QCoreApplication::translate("OutlinePreview", "Too narrow");
}

QStringList rejectionLabels()
{
    ThemeContext context(previewTheme(QStringLiteral("#00ff00"), 2));
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> style = strictOutline(context, source);
    const QUuid instance = style->adoption()->m_instance;

    struct Sample
    {
        ThemeState m_state;
        DiagnosticId m_cause;
    };

    const Sample samples[] = {
        {previewTheme(QStringLiteral("#800080"), std::nullopt), ConsumerDiagnostics::missingValue()},
        {durationInsteadOfWidth(), ConsumerDiagnostics::typeMismatch()},
        {previewTheme(QStringLiteral("#800080"), 1), OutlineStyle::belowMinimumWidth()}};
    QStringList labels;
    quint64 revision = 0;
    for (const Sample &sample : samples)
    {
        ++revision;
        CHECK(context.submit(sample.m_state).confirmedRevision() == revision);
        CHECK(style->adoption());
        const Adoption result = style->adoption().value();
        CHECK(result.m_instance == instance && result.m_status == Adoption::Status::Retained && result.m_active);
        CHECK(result.m_attempt.m_source == source && result.m_attempt.m_revision == revision);
        CHECK(result.m_active->m_source == source && result.m_active->m_revision == 0);
        QString label;
        for (const Diagnostic &problem : result.m_diagnostics)
        {
            label = checkAndDisplay(problem, sample.m_cause);
        }
        CHECK(!label.isEmpty());
        labels.append(label);
    }
    return labels;
}

void localizedRefusals()
{
    const QtMessageHandler original =
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &) {});
    const QStringList english = rejectionLabels();
    WidthTranslator chinese;
    CHECK(QCoreApplication::installTranslator(&chinese));
    const QStringList translated = rejectionLabels();
    CHECK(QCoreApplication::removeTranslator(&chinese));
    qInstallMessageHandler(original);
    CHECK(english.size() == 3 && translated.size() == english.size());
    for (int index = 0; index < 3; ++index)
    {
        CHECK(english.at(index) != translated.at(index));
    }
}

ThemeState blueA()
{
    return previewTheme(QStringLiteral("#0000ff"), 2, QStringLiteral("#000000"));
}

ThemeState purpleB(std::optional<int> width)
{
    return ThemeState(previewTheme(QStringLiteral("#800080"), width).snapshot(), EffectiveAppearance::Dark);
}

void advanceToEight(ThemeContext &context)
{
    const ThemeState target = context.state();
    const ThemeState other = previewTheme(QStringLiteral("#00ff00"), 2);
    for (quint64 revision = 1; revision <= 8; ++revision)
    {
        CHECK(context.submit(revision % 2 == 0 ? target : other).confirmedRevision() == revision);
    }
}

struct OutlineAtEight final
{
    explicit OutlineAtEight(OutlineStyle::Delivery delivery = OutlineStyle::Delivery::Immediate)
    {
        advanceToEight(m_context);
        CHECK(m_style && !m_style->receivingSource());
        m_style->bind(m_context, m_source, delivery);
        if (delivery == OutlineStyle::Delivery::Queued)
        {
            CHECK(m_style->subscriptionCallbackCount() == 0);
            QCoreApplication::sendPostedEvents(m_style.get(), QEvent::MetaCall);
        }
        CHECK(m_style->receivingSource() == m_source && m_style->subscriptionCallbackCount() == 1);
        CHECK(m_style->adoption() && m_style->adoption()->m_active);
        CHECK(m_style->adoption()->m_active->m_revision == 8 && m_style->adoption()->m_active->m_source == m_source);
    }

    ThemeContext m_context{blueA()};
    const QUuid m_source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> m_style = OutlineStyle::create(std::make_unique<QCommonStyle>());
};

void checkNewBinding(const OutlineStyle &style, const QUuid &source, quint64 revision)
{
    CHECK(style.receivingSource() == source && style.subscriptionCallbackCount() == 2);
    const std::optional<Adoption> report = style.adoption();
    CHECK(report && report->m_status == Adoption::Status::Adopted && report->m_active);
    CHECK(report->m_initialCount == 2 && !report->m_previousRevision && report->m_changeCount == 0);
    CHECK(report->m_attempt.m_source == source && report->m_attempt.m_revision == revision);
    CHECK(report->m_active->m_source == source && report->m_active->m_revision == revision);
}

struct ButtonAppearance final
{
    QColor m_border;
    int m_width;
    QColor m_text;
    int m_margin;
    QColor m_highlight;
};

void checkBoundAppearance(OutlineStyle &style,
                          const Revision &activeRevision,
                          const ThemeState &expected,
                          const ButtonAppearance &buttonAppearance)
{
    const std::optional<Adoption> report = style.adoption();
    CHECK(report && report->m_active && report->m_active->m_source == activeRevision.m_source &&
          report->m_active->m_revision == activeRevision.m_revision);
    const std::optional<ThemeState> active = style.state();
    CHECK(style.ready() && active && active->appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(active->snapshot(), expected.snapshot()).isEmpty());
    ButtonPreview button(style);
    checkOutline(button, buttonAppearance.m_border, buttonAppearance.m_width, buttonAppearance.m_text);
    CHECK(style.pixelMetric(QStyle::PM_ButtonMargin) == buttonAppearance.m_margin);
    const QImage pixels = button.capture();
    CHECK(pixels.pixelColor(pixels.width() / 2, qRound(7 * pixels.devicePixelRatio())) == buttonAppearance.m_highlight);
}

void checkPurple(OutlineStyle &style, const QUuid &source, quint64 revision)
{
    checkBoundAppearance(style, {source, revision}, purpleB(4), {QColor(128, 0, 128), 4, Qt::white, 10, Qt::white});
}

void checkBlue(OutlineStyle &style, const QUuid &source, quint64 revision)
{
    checkBoundAppearance(style, {source, revision}, blueA(), {Qt::blue, 2, Qt::black, 8, QColor(128, 128, 128)});
}

void compatibleSource(quint64 start)
{
    OutlineAtEight sample;
    ThemeContext b(purpleB(4));
    if (start == 8)
    {
        advanceToEight(b);
    }
    const QUuid idB = QUuid::createUuid();
    OutlineStyle &style = *sample.m_style;
    checkBlue(style, sample.m_source, 8);
    style.bind(b, idB);
    checkNewBinding(style, idB, start);
    checkPurple(style, idB, start);
    style.unbind();
    CHECK(!style.receivingSource());
}

void pendingNewSource()
{
    OutlineAtEight sample;
    ThemeContext &a = sample.m_context;
    ThemeContext b(purpleB(std::nullopt));
    const QUuid idA = sample.m_source;
    const QUuid idB = QUuid::createUuid();
    OutlineStyle *const style = sample.m_style.get();
    ButtonPreview button(*style);
    checkOutline(button, Qt::blue, 2, Qt::black);
    CHECK(style->subscriptionCallbackCount() == 1);
    style->bind(b, idB, OutlineStyle::Delivery::Queued);
    CHECK(style->receivingSource() == idB && style->subscriptionCallbackCount() == 1);
    CHECK(style->adoption() && style->adoption()->m_active);
    CHECK(style->adoption()->m_active->m_source == idA && style->adoption()->m_active->m_revision == 8);
    // 同步重画已有按钮，不进入事件循环，避免在观察前启动 B 的初始回调。
    const QImage pixels = button.grab().toImage();
    CHECK(!pixels.isNull() && pixels.pixelColor(0, pixels.height() / 2) == Qt::blue);
    CHECK(pixels.pixelColor(qRound(2 * pixels.devicePixelRatio()), pixels.height() / 2) == QColor(128, 128, 128));
    const QString label = button.text();
    button.setText(QString());
    const QImage blank = button.grab().toImage();
    button.setText(label);
    CHECK(blank.size() == pixels.size());
    int black = 0;
    for (int y = pixels.height() / 4; y < 3 * pixels.height() / 4; ++y)
    {
        for (int x = 2 * pixels.width() / 5; x < 3 * pixels.width() / 5; ++x)
        {
            if (pixels.pixelColor(x, y) == Qt::black && blank.pixelColor(x, y) != Qt::black)
            {
                ++black;
            }
        }
    }
    CHECK(black > 0);
    CHECK(style->pixelMetric(QStyle::PM_ButtonMargin) == 8 && style->subscriptionCallbackCount() == 1);
    QCoreApplication::sendPostedEvents(style, QEvent::MetaCall);
    CHECK(style->receivingSource() == idB && style->subscriptionCallbackCount() == 2 && style->adoption());
    const Adoption rejected = style->adoption().value();
    CHECK(rejected.m_status == Adoption::Status::Retained && rejected.m_attempt.m_source == idB &&
          rejected.m_attempt.m_revision == 0);
    CHECK(rejected.m_active && rejected.m_active->m_source == idA && rejected.m_active->m_revision == 8);
    checkMissingWidth(rejected);
    checkBlue(*style, idA, 8);

    CHECK(a.submit(previewTheme(QStringLiteral("#ff0000"), 3)).confirmedRevision() == 9);
    CHECK(a.submit(previewTheme(QStringLiteral("#00ff00"), 4)).confirmedRevision() == 10);
    QCoreApplication::sendPostedEvents(style, QEvent::MetaCall);
    CHECK(style->receivingSource() == idB && style->subscriptionCallbackCount() == 2);
    checkBlue(*style, idA, 8);

    ThemeStateChangePtr update;
    QObject observer;
    const ThemeSubscription recording = b.subscribe(
        observer,
        [](ThemeState, quint64 revision) { CHECK(revision == 0); },
        [&update](ThemeStateChangePtr change) { update = change; });
    const ThemeSubmissionResult result = b.submit(purpleB(4));
    CHECK(result.confirmedRevision() == 1 && update && update->previousRevision() == 0 &&
          update->currentRevision() == 1);
    CHECK(!update->appearanceChanged() && update->changes().entries().size() == 1);
    CHECK(update->changes().kind(X76C_TOKEN_ID("border.width")) == ThemeChangeSet::Kind::Added);
    CHECK(style->assessCurrent(*update) == ThemeStateReconciliation::Continuity::DifferentSource);
    CHECK(style->subscriptionCallbackCount() == 2 && style->state());
    const ThemeStateReconciliation::Difference effective =
        ThemeStateReconciliation::compare(style->state().value(), update->state());
    CHECK(effective.m_appearanceChanged && effective.m_changes.entries().size() == 3);
    CHECK(effective.m_changes.kind(X76C_TOKEN_ID("border.width")) == ThemeChangeSet::Kind::Modified);
    CHECK(effective.m_changes.kind(X76C_TOKEN_ID("color.accent")) == ThemeChangeSet::Kind::Modified);
    CHECK(effective.m_changes.kind(X76C_TOKEN_ID("color.text")) == ThemeChangeSet::Kind::Modified);
    QCoreApplication::sendPostedEvents(style, QEvent::MetaCall);
    CHECK(style->receivingSource() == idB && style->subscriptionCallbackCount() == 3);
    checkPurple(*style, idB, 1);
    CHECK(style->adoption() && style->adoption()->m_status == Adoption::Status::Adopted);
    CHECK(style->adoption()->m_initialCount == 2 && style->adoption()->m_changeCount == 1);
    checkMissingWidth(rejected);
}

void cancelQueuedBeforeSwitch()
{
    OutlineAtEight sample(OutlineStyle::Delivery::Queued);
    OutlineStyle &style = *sample.m_style;
    CHECK(sample.m_context.submit(previewTheme(QStringLiteral("#00ff00"), 3)).confirmedRevision() == 9);
    CHECK(style.subscriptionCallbackCount() == 1);
    ThemeContext b(purpleB(4));
    const QUuid source = QUuid::createUuid();
    style.unbind();
    style.bind(b, source);
    checkNewBinding(style, source, 0);
    QCoreApplication::sendPostedEvents(&style, QEvent::MetaCall);
    checkNewBinding(style, source, 0);
    checkPurple(style, source, 0);
}

void renewAtEight()
{
    OutlineAtEight sample;
    OutlineStyle &style = *sample.m_style;
    style.unbind();
    style.bind(sample.m_context, sample.m_source);
    checkNewBinding(style, sample.m_source, 8);
    checkBlue(style, sample.m_source, 8);
    const Adoption accepted = style.adoption().value();
    style.unbind();
    const Result<Dimension> minimum = Dimension::fromPixels(3);
    style.setMinimumWidth(minimum.value());
    style.bind(sample.m_context, sample.m_source);
    CHECK(style.adoption() && style.subscriptionCallbackCount() == 3);
    const Adoption refused = style.adoption().value();
    CHECK(refused.m_status == Adoption::Status::Retained);
    CHECK(refused.m_instance == accepted.m_instance && refused.m_initialCount == 3 && refused.m_changeCount == 0);
    CHECK(!refused.m_previousRevision && refused.m_attempt.m_source == sample.m_source &&
          refused.m_attempt.m_revision == 8);
    CHECK(refused.m_diagnostics.size() == 1 && refused.m_diagnostics.front().id() == OutlineStyle::belowMinimumWidth());
    CHECK(accepted.m_diagnostics.isEmpty() && sample.m_context.revision() == 8);
    checkBlue(style, sample.m_source, 8);
}

void renewAfterSeveralChanges()
{
    OutlineAtEight sample;
    OutlineStyle &style = *sample.m_style;
    style.unbind();
    CHECK(sample.m_context.submit(purpleB(std::nullopt)).confirmedRevision() == 9);
    CHECK(sample.m_context.submit(previewTheme(QStringLiteral("#00ff00"), 2)).confirmedRevision() == 10);
    CHECK(sample.m_context.submit(purpleB(4)).confirmedRevision() == 11);
    CHECK(style.subscriptionCallbackCount() == 1 && !style.bound());
    checkBlue(style, sample.m_source, 8);
    style.bind(sample.m_context, sample.m_source);
    checkNewBinding(style, sample.m_source, 11);
    checkPurple(style, sample.m_source, 11);
    checkNewBinding(style, sample.m_source, 11);
}

void cancelQueuedBeforeRenewal()
{
    OutlineAtEight sample(OutlineStyle::Delivery::Queued);
    OutlineStyle &style = *sample.m_style;
    CHECK(sample.m_context.submit(purpleB(4)).confirmedRevision() == 9);
    CHECK(style.subscriptionCallbackCount() == 1);
    style.unbind();
    style.bind(sample.m_context, sample.m_source);
    checkNewBinding(style, sample.m_source, 9);
    QCoreApplication::sendPostedEvents(&style, QEvent::MetaCall);
    checkNewBinding(style, sample.m_source, 9);
    checkPurple(style, sample.m_source, 9);
    CHECK(sample.m_context.submit(blueA()).confirmedRevision() == 10);
    QCoreApplication::sendPostedEvents(&style, QEvent::MetaCall);
    CHECK(style.subscriptionCallbackCount() == 3 && style.adoption());
    const Adoption active = style.adoption().value();
    CHECK(active.m_status == Adoption::Status::Adopted && active.m_initialCount == 2 && active.m_changeCount == 1);
    CHECK(active.m_previousRevision == 9 && active.m_attempt.m_source == sample.m_source &&
          active.m_attempt.m_revision == 10);
    checkBlue(style, sample.m_source, 10);
}

ThemeState shadowTheme(int radius,
                       const QString &text = QStringLiteral("#000000"),
                       const QString &color = QStringLiteral("#000000"))
{
    const TokenId shadowColor = X76C_TOKEN_ID("shadow.color");
    const TokenId shadowRadius = X76C_TOKEN_ID("shadow.radius");
    ThemePreparationOptions options = previewOptions();
    options.m_contract->m_items[shadowColor] = {previewType(QStringLiteral("Color")), true};
    options.m_contract->m_items[shadowRadius] = {previewType(QStringLiteral("Dimension")), true};
    const ThemePreparationResult prepared = ThemePreparation::prepareDeclarations(
        {{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(QStringLiteral("#0000ff"))},
         {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(text)},
         {X76C_TOKEN_ID("border.width"), TokenDefinition::literal(2)},
         {shadowColor, TokenDefinition::literal(color)},
         {shadowRadius, TokenDefinition::literal(radius)}},
        {},
        {},
        options);
    CHECK(prepared.snapshot());
    return ThemeState(prepared.snapshot().value(), EffectiveAppearance::Light);
}

struct ShadowPreview final
{
    ShadowPreview()
    {
        CHECK(m_style);
        m_style->bind(m_context, m_source);
        m_style->setShadowTarget(m_target);
    }

    void checkRevision(quint64 revision) const
    {
        const std::optional<Adoption> report = m_style->adoption();
        CHECK(report && report->m_active && report->m_active->m_source == m_source &&
              report->m_active->m_revision == revision);
        CHECK(m_context.revision() == revision);
    }

    ThemeContext m_context{shadowTheme(4)};
    const QUuid m_source = QUuid::createUuid();
    QObject m_provider;
    ShadowTarget m_target{QSize(200, 80), 1, &m_provider, true, false};
    std::unique_ptr<OutlineStyle> m_style = OutlineStyle::create(std::make_unique<QCommonStyle>());
};

// 通过真实按钮的样式入口在指定 DPR 的绘制设备上取样，不改变全局缩放或复用截图。
QImage shadowPixels(OutlineStyle &style, const ShadowTarget &target)
{
    ButtonPreview button(style);
    button.resize(target.m_size);
    QStyleOptionButton option;
    option.initFrom(&button);
    option.rect = button.rect();
    option.text = button.text();
    QImage pixels(target.m_size * target.m_devicePixelRatio, QImage::Format_ARGB32_Premultiplied);
    pixels.setDevicePixelRatio(target.m_devicePixelRatio);
    pixels.fill(Qt::transparent);
    QPainter painter(&pixels);
    painter.setFont(button.font());
    style.drawControl(QStyle::CE_PushButton, &option, &painter, &button);
    painter.end();
    return pixels;
}

QColor shadowSample(const QImage &image, int height)
{
    return image.pixelColor(image.width() / 4, image.height() - qRound(height * image.devicePixelRatio()));
}

void lateRadius()
{
    ShadowPreview preview;
    OutlineStyle &style = *preview.m_style;
    std::optional<ButtonShadow> old = style.startShadow();
    CHECK(old);
    CHECK(preview.m_context.submit(shadowTheme(16)).confirmedRevision() == 1);
    std::optional<ButtonShadow> current = style.startShadow();
    CHECK(current);
    current->finish();
    CHECK(style.acceptShadow(*current));
    const QImage cached = style.cachedShadow();
    CHECK(!cached.isNull());
    const QImage active = shadowPixels(style, preview.m_target);
    CHECK(shadowSample(active, 10).red() < 100 && shadowSample(active, 18) == QColor(128, 128, 128));
    old->finish();
    CHECK(!style.acceptShadow(*old));
    CHECK(style.cachedShadow().cacheKey() == cached.cacheKey());
    CHECK(active == shadowPixels(style, preview.m_target));
    preview.checkRevision(1);
}

void reuseAfterTextChange()
{
    ShadowPreview preview;
    OutlineStyle &style = *preview.m_style;
    std::optional<ButtonShadow> work = style.startShadow();
    CHECK(work && !style.acceptShadow(*work));
    CHECK(preview.m_context.submit(shadowTheme(4, QStringLiteral("#ffffff"))).confirmedRevision() == 1);
    work->finish();
    CHECK(style.acceptShadow(*work));
    const QImage pixels = shadowPixels(style, preview.m_target);
    CHECK(shadowSample(pixels, 3).red() < 100);
    ButtonPreview button(style);
    checkOutline(button, Qt::blue, 2, Qt::white);
    CHECK(style.state() &&
          ThemeChangeSet::compare(preview.m_context.state().snapshot(), style.state()->snapshot()).isEmpty());
    preview.checkRevision(1);
}

void deviceChangeWithoutSubmission()
{
    ShadowPreview preview;
    OutlineStyle &style = *preview.m_style;
    std::optional<ButtonShadow> old = style.startShadow();
    std::optional<ButtonShadow> initial = style.startShadow();
    CHECK(old && initial);
    initial->finish();
    CHECK(style.acceptShadow(*initial));
    CHECK(shadowSample(shadowPixels(style, preview.m_target), 3).red() < 100);

    ShadowTarget doubled = preview.m_target;
    doubled.m_devicePixelRatio = 2;
    const QColor background(128, 128, 128);
    // 即使宿主还没来得及更新目标，实际绘制设备也不能消费旧图。
    CHECK(shadowSample(shadowPixels(style, doubled), 3) == background);
    style.setShadowTarget(doubled);
    CHECK(style.cachedShadow().isNull() && shadowSample(shadowPixels(style, doubled), 3) == background);
    std::optional<ButtonShadow> current = style.startShadow();
    CHECK(current);
    current->finish();
    CHECK(style.acceptShadow(*current));
    const QImage cached = style.cachedShadow();
    CHECK(cached.devicePixelRatio() == 2 && cached.size() == QSize(400, 160));
    const QImage active = shadowPixels(style, doubled);
    CHECK(shadowSample(active, 3).red() < 110 && shadowSample(active, 5) == background);
    old->finish();
    CHECK(!style.acceptShadow(*old));
    CHECK(style.cachedShadow().cacheKey() == cached.cacheKey());
    CHECK(active == shadowPixels(style, doubled));
    preview.checkRevision(0);
}

void shadowColorAndSize()
{
    ShadowPreview preview;
    OutlineStyle &style = *preview.m_style;
    std::optional<ButtonShadow> original = style.startShadow();
    CHECK(original);
    original->finish();
    CHECK(style.acceptShadow(*original));
    CHECK(preview.m_context.submit(shadowTheme(4, QStringLiteral("#000000"), QStringLiteral("#ff0000")))
              .confirmedRevision() == 1);
    CHECK(!style.acceptShadow(*original) && style.cachedShadow().isNull());
    std::optional<ButtonShadow> red = style.startShadow();
    CHECK(red);
    red->finish();
    CHECK(style.acceptShadow(*red));
    const QColor sample = shadowSample(shadowPixels(style, preview.m_target), 3);
    CHECK(sample.red() > 128 && sample.green() < 128 && sample.blue() < 128);
    preview.m_target.m_size.setWidth(220);
    CHECK(shadowSample(shadowPixels(style, preview.m_target), 3) == QColor(128, 128, 128));
    style.setShadowTarget(preview.m_target);
    CHECK(!style.acceptShadow(*red) && style.cachedShadow().isNull());
    preview.checkRevision(1);
}

void lateStateAfterSwitch()
{
    OutlineAtEight sample;
    OutlineStyle &style = *sample.m_style;
    const Result<Dimension> minimum = Dimension::fromPixels(2);
    style.setMinimumWidth(minimum.value());
    style.deferNextAdoption();
    CHECK(sample.m_context.submit(previewTheme(QStringLiteral("#00ff00"), 3)).confirmedRevision() == 9);
    CHECK(style.subscriptionCallbackCount() == 2 && style.hasPendingAdoption());
    CHECK(style.lastDelivery() &&
          ThemeChangeSet::compare(sample.m_context.state().snapshot(), style.lastDelivery()->snapshot()).isEmpty());
    checkBlue(style, sample.m_source, 8);

    ThemeContext b(purpleB(4));
    const QUuid idB = QUuid::createUuid();
    style.bind(b, idB);
    checkPurple(style, idB, 0);
    const std::optional<OutlineStyle::Completion> ended = style.finishPendingAdoption();
    CHECK(ended && ended->m_compatible && !ended->m_current);
    CHECK(!style.hasPendingAdoption() && !style.finishPendingAdoption());
    CHECK(style.receivingSource() == idB && style.subscriptionCallbackCount() == 3);
    CHECK(sample.m_context.submit(blueA()).confirmedRevision() == 10);
    CHECK(style.receivingSource() == idB && style.subscriptionCallbackCount() == 3);
    CHECK(style.adoption() && style.adoption()->m_attempt.m_source == idB &&
          style.adoption()->m_attempt.m_revision == 0);
    checkPurple(style, idB, 0);
}
enum class SourceChange
{
    Switch,
    Renew
};

void independentResult(SourceChange change, bool regenerate)
{
    ShadowPreview preview;
    OutlineStyle &style = *preview.m_style;
    std::optional<ButtonShadow> task = style.startShadow();
    CHECK(task);
    const ThemeState white = shadowTheme(4, QStringLiteral("#ffffff"));
    ThemeContext b(white);
    const QUuid idB = QUuid::createUuid();
    const bool cross = change == SourceChange::Switch;
    const QUuid current = cross ? idB : preview.m_source;
    const quint64 revision = cross ? 0 : 1;
    if (cross)
    {
        preview.m_target.m_allowOtherSources = true;
        style.setShadowTarget(preview.m_target);
        style.bind(b, idB);
    }
    else
    {
        style.deferNextAdoption();
        CHECK(preview.m_context.submit(white).confirmedRevision() == 1 && style.hasPendingAdoption());
        style.unbind();
        style.bind(preview.m_context, preview.m_source);
        const std::optional<OutlineStyle::Completion> ended = style.finishPendingAdoption();
        CHECK(ended && ended->m_compatible && !ended->m_current);
    }
    const quint64 callbacks = style.subscriptionCallbackCount();
    CHECK(callbacks == (cross ? 2 : 3));
    task->finish();
    if (regenerate)
    {
        task.reset();
        task = style.startShadow();
        CHECK(task);
        task->finish();
    }
    CHECK(style.acceptShadow(*task));
    CHECK(shadowSample(shadowPixels(style, preview.m_target), 3).red() < 100);
    CHECK(style.receivingSource() == current && style.subscriptionCallbackCount() == callbacks);
    const std::optional<Adoption> report = style.adoption();
    CHECK(report && report->m_active && report->m_active->m_source == current &&
          report->m_active->m_revision == revision);
    CHECK(style.state() && ThemeChangeSet::compare(white.snapshot(), style.state()->snapshot()).isEmpty());
    ButtonPreview button(style);
    checkOutline(button, Qt::blue, 2, Qt::white);
    if (cross)
    {
        CHECK(preview.m_context.submit(shadowTheme(16)).confirmedRevision() == 1);
        CHECK(style.subscriptionCallbackCount() == callbacks && style.receivingSource() == idB);
    }
    ThemeContext &active = cross ? b : preview.m_context;
    CHECK(active.submit(shadowTheme(4)).confirmedRevision() == revision + 1);
    CHECK(style.subscriptionCallbackCount() == callbacks + 1);
}

void oldWorkAcrossBindings()
{
    for (const SourceChange change : {SourceChange::Renew, SourceChange::Switch})
    {
        independentResult(change, false);
        independentResult(change, true);
    }
}
enum class InvalidInput
{
    UnknownScale,
    DifferentSourceDenied,
    Withdrawn,
    ProviderGone
};

void refuseIndependentResult(InvalidInput reason)
{
    ShadowPreview preview;
    OutlineStyle &style = *preview.m_style;
    std::unique_ptr<QObject> provider = std::make_unique<QObject>();
    ShadowTarget current = preview.m_target;
    current.m_provider = provider.get();
    style.setShadowTarget(current);
    std::optional<ButtonShadow> old = style.startShadow();
    CHECK(old);
    const QUuid id = QUuid::createUuid();
    ThemeContext b(shadowTheme(4, QStringLiteral("#ffffff")));
    style.bind(b, id);
    current.m_allowOtherSources = true;
    switch (reason)
    {
        case InvalidInput::UnknownScale:
            current.m_devicePixelRatio = 0;
            break;
        case InvalidInput::DifferentSourceDenied:
            current.m_allowOtherSources = false;
            break;
        case InvalidInput::Withdrawn:
            current.m_authorized = false;
            break;
        case InvalidInput::ProviderGone:
            provider.reset();
            CHECK(!current.m_provider);
            break;
    }
    style.setShadowTarget(current);
    old->finish();
    CHECK(!style.acceptShadow(*old));
    CHECK(style.cachedShadow().isNull());
    CHECK(shadowSample(shadowPixels(style, preview.m_target), 3) == QColor(128, 128, 128));
    CHECK(style.receivingSource() == id && style.subscriptionCallbackCount() == 2);
}

void unusableResults()
{
    refuseIndependentResult(InvalidInput::UnknownScale);
    refuseIndependentResult(InvalidInput::DifferentSourceDenied);
    refuseIndependentResult(InvalidInput::Withdrawn);
    refuseIndependentResult(InvalidInput::ProviderGone);
}

void finishCurrentAdoption()
{
    OutlineAtEight sample;
    OutlineStyle &style = *sample.m_style;
    style.deferNextAdoption();
    CHECK(sample.m_context.submit(purpleB(4)).confirmedRevision() == 9);
    checkBlue(style, sample.m_source, 8);
    const std::optional<OutlineStyle::Completion> ended = style.finishPendingAdoption();
    CHECK(ended && ended->m_compatible && ended->m_current);
    checkPurple(style, sample.m_source, 9);
}

// 在来源结束前开始观察，排空旧交付后再让宿主的默认上下文提交。
void destroySource(std::unique_ptr<ThemeContext> &context, OutlineStyle &style)
{
    ThemeContext fallback(blueA());
    const QPointer<ThemeContext> observed(context.get());
    const QPointer<QStyle> installed(QApplication::style());
    const QPointer<QStyle> base(style.baseStyle());
    const quint64 callbacks = style.subscriptionCallbackCount();
    int notifications = 0;
    QObject observer;
    QObject::connect(context.get(),
                     &ThemeContext::sig_stateChanged,
                     &observer,
                     [&notifications](ThemeStateChangePtr) { ++notifications; });
    context.reset();
    CHECK(!observed && !style.bound() && !style.receivingSource());
    QCoreApplication::sendPostedEvents(&style, QEvent::MetaCall);
    CHECK(notifications == 0 && style.subscriptionCallbackCount() == callbacks);
    CHECK(fallback.submit(previewTheme(QStringLiteral("#ff0000"), 6)).confirmedRevision() == 1);
    QCoreApplication::sendPostedEvents(&style, QEvent::MetaCall);
    CHECK(!style.bound() && style.ready() && style.subscriptionCallbackCount() == callbacks);
    CHECK(installed && QApplication::style() == installed && base && style.baseStyle() == base);
}

void destroyAfterAdoption()
{
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style);
    std::unique_ptr<ThemeContext> context = std::make_unique<ThemeContext>(purpleB(4));
    style->bind(*context, source);
    const std::optional<ThemeState> retained = style->state();
    CHECK(retained && style->bound() && style->subscriptionCallbackCount() == 1);
    destroySource(context, *style);
    CHECK(style->subscriptionCallbackCount() == 1);
    checkPurple(*style, source, 0);
    style.reset();
    CHECK(retained->appearance() == EffectiveAppearance::Dark);
    CHECK(ThemeChangeSet::compare(retained->snapshot(), purpleB(4).snapshot()).isEmpty());
}
enum class LastDelivery
{
    Rejected,
    Queued
};

void destroyAtSix(LastDelivery last)
{
    const ThemeState blue = blueA();
    const ThemeState green = previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#000000"));
    std::unique_ptr<ThemeContext> context = std::make_unique<ThemeContext>(blue);
    for (quint64 revision = 1; revision <= 5; ++revision)
    {
        CHECK(context->submit(revision % 2 == 0 ? blue : green).confirmedRevision() == revision);
    }
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style);
    const bool queued = last == LastDelivery::Queued;
    style->bind(*context, source, queued ? OutlineStyle::Delivery::Queued : OutlineStyle::Delivery::Immediate);
    QCoreApplication::sendPostedEvents(style.get(), QEvent::MetaCall);
    CHECK(style->subscriptionCallbackCount() == 1 && style->ready());
    const ThemeState six = queued ? purpleB(4) : purpleB(std::nullopt);
    CHECK(context->submit(six).confirmedRevision() == 6);
    CHECK(style->subscriptionCallbackCount() == (queued ? 1 : 2));
    const std::optional<ThemeState> state = style->state();
    const std::optional<Adoption> report = style->adoption();
    CHECK(state && report && report->m_active);
    const QVector<Diagnostic> causes = report->m_diagnostics;
    destroySource(context, *style);
    checkBoundAppearance(*style, {source, 5}, green, {Qt::green, 2, Qt::black, 8, QColor(128, 128, 128)});
    CHECK(style->subscriptionCallbackCount() == (queued ? 1 : 2));
    CHECK(style->adoption() && style->adoption()->m_instance == report->m_instance);
    CHECK(style->adoption()->m_attempt.m_revision == report->m_attempt.m_revision);
    style.reset();
    CHECK(state->appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(state->snapshot(), green.snapshot()).isEmpty());
    CHECK(!report->m_instance.isNull() && report->m_active->m_source == source && report->m_active->m_revision == 5);
    CHECK(report->m_attempt.m_source == source && report->m_initialCount == 1);
    if (queued)
    {
        CHECK(report->m_attempt.m_revision == 5 && report->m_changeCount == 0 && causes.isEmpty());
        CHECK(report->m_status == Adoption::Status::Adopted);
    }
    else
    {
        CHECK(report->m_attempt.m_revision == 6 && report->m_changeCount == 1 && report->m_previousRevision == 5);
        CHECK(report->m_status == Adoption::Status::Retained);
        checkMissingWidth(*report);
        CHECK(causes.size() == 1);
        const std::optional<ConsumerDiagnostics::MissingValueDetails> cause =
            ConsumerDiagnostics::missingValueDetails(causes.front());
        CHECK(cause && cause->m_token == X76C_TOKEN_ID("border.width") &&
              cause->m_expected == previewType(QStringLiteral("Dimension")));
    }
}

void retainVersionFive()
{
    destroyAtSix(LastDelivery::Rejected);
    destroyAtSix(LastDelivery::Queued);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    independentBase();
    initialStroke();
    paintAndMeasure();
    menuDelegation();
    delayedFirstDelivery();
    firstDeliveryAtSix();
    destroyBeforeFirstAdoption();
    instanceWidthRequirement();
    durationIsNotBelowMinimum();
    localizedRefusals();
    compatibleSource(0);
    compatibleSource(8);
    pendingNewSource();
    cancelQueuedBeforeSwitch();
    renewAtEight();
    renewAfterSeveralChanges();
    cancelQueuedBeforeRenewal();
    lateRadius();
    reuseAfterTextChange();
    deviceChangeWithoutSubmission();
    shadowColorAndSize();
    lateStateAfterSwitch();
    oldWorkAcrossBindings();
    unusableResults();
    finishCurrentAdoption();
    destroyAfterAdoption();
    retainVersionFive();
    return 0;
}
