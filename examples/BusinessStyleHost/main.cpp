#include <x76c/style/Color.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>
#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>
#include <x76c/style/widgets/PaletteSwitch.h>

#include "PaletteChecks.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QEventLoop>
#include <QFont>
#include <QImage>
#include <QListWidget>
#include <QListWidgetItem>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPixmapCache>
#include <QPointer>
#include <QProxyStyle>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyleOption>
#include <QTimer>
#include <QTransform>
#include <QWidget>
#include <QWindow>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <stdexcept>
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
using x76c::style::examples::matchesSubmission;

struct BusinessStyle final : QCommonStyle
{
    using QCommonStyle::polish;

    void polish(QPalette &palette) override
    {
        ++m_polishes;
        QCommonStyle::polish(palette);
    }

    void drawControl(ControlElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget) const override
    {
        if (element == CE_ItemViewItem && option->state.testFlag(State_Selected))
        {
            // 业务选区固定用绿色，不依赖窗口是否获得焦点，也不修改控件调色板。
            const QColor fill(Qt::green);
            painter->fillRect(option->rect, fill);
            m_highlight = option->palette.brush(QPalette::Active, QPalette::Highlight);
            m_selectionFill = fill;
            return;
        }
        QCommonStyle::drawControl(element, option, painter, widget);
    }

    int m_polishes = 0;
    mutable QBrush m_highlight;
    mutable QColor m_selectionFill;
};

enum class Write
{
    Style,
    Font,
    Palette
};

struct BusinessWindow final : QWidget
{
    void deliverRequests()
    {
        QCoreApplication::sendPostedEvents(this, QEvent::LayoutRequest);
        QCoreApplication::sendPostedEvents(this, QEvent::UpdateRequest);
    }

    bool event(QEvent *event) override
    {
        switch (event->type())
        {
            case QEvent::ApplicationPaletteChange:
            case QEvent::ApplicationFontChange:
            case QEvent::StyleChange:
                m_appearanceEvents.push_back(event->type());
                break;
            case QEvent::LayoutRequest:
            case QEvent::UpdateRequest:
                m_refreshEvents.push_back(event->type());
                break;
            default:
                break;
        }
        return QWidget::event(event);
    }

    std::vector<Write> m_requests;
    std::vector<QEvent::Type> m_appearanceEvents;
    std::vector<QEvent::Type> m_refreshEvents;
};

struct Appearance final
{
    explicit Appearance(const BusinessWindow &window)
        : m_requests(window.m_requests), m_appearanceEvents(window.m_appearanceEvents)
    {
    }

    void checkUnchanged(BusinessWindow &window) const
    {
        window.deliverRequests();
        CHECK(m_style && QApplication::style() == m_style.data());
        CHECK(QApplication::font() == m_font);
        CHECK(QApplication::palette() == m_palette);
        CHECK(window.m_requests == m_requests);
        CHECK(window.m_appearanceEvents == m_appearanceEvents);
    }

    QPointer<QStyle> m_style = QApplication::style();
    QFont m_font = QApplication::font();
    QPalette m_palette = QApplication::palette();
    std::vector<Write> m_requests;
    std::vector<QEvent::Type> m_appearanceEvents;
};

void installBusinessAppearance(BusinessWindow &window)
{
    window.m_requests.push_back(Write::Style);
    QApplication::setStyle(new BusinessStyle);
    QFont font = QApplication::font();
    font.setPixelSize(17);
    window.m_requests.push_back(Write::Font);
    QApplication::setFont(font);

    QPalette palette = QApplication::palette();
    palette.setColor(QPalette::Text, QColor(20, 30, 40));
    palette.setColor(QPalette::Base, QColor(240, 245, 250));
    palette.setColor(QPalette::Active, QPalette::Highlight, QColor(0, 90, 200));
    palette.setColor(QPalette::Inactive, QPalette::Highlight, QColor(90, 110, 140));
    palette.setColor(QPalette::Disabled, QPalette::Highlight, QColor(130, 130, 130));
    palette.setColor(QPalette::HighlightedText, QColor(250, 245, 230));
    QImage texture(2, 1, QImage::Format_RGB32);
    texture.fill(Qt::cyan);
    texture.setPixelColor(1, 0, Qt::blue);
    palette.setBrush(QPalette::Button, QBrush(texture));
    window.m_requests.push_back(Write::Palette);
    QApplication::setPalette(palette);
}

void checkBusinessAppearance()
{
    CHECK(dynamic_cast<BusinessStyle *>(QApplication::style()));
    CHECK(QApplication::font().pixelSize() == 17);
    const QPalette palette = QApplication::palette();
    CHECK(palette.color(QPalette::Active, QPalette::Highlight) == QColor(0, 90, 200));
    CHECK(palette.color(QPalette::Inactive, QPalette::Highlight) == QColor(90, 110, 140));
    CHECK(palette.color(QPalette::Disabled, QPalette::Highlight) == QColor(130, 130, 130));
    for (QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
    {
        CHECK(palette.color(group, QPalette::Text) == QColor(20, 30, 40));
        CHECK(palette.color(group, QPalette::Base) == QColor(240, 245, 250));
        CHECK(palette.color(group, QPalette::HighlightedText) == QColor(250, 245, 230));
        const QImage texture = palette.brush(group, QPalette::Button).textureImage();
        CHECK(texture.size() == QSize(2, 1));
        CHECK(texture.pixelColor(0, 0) == QColor(Qt::cyan));
        CHECK(texture.pixelColor(1, 0) == QColor(Qt::blue));
    }
}

template <typename T> T checked(const Result<T> &result)
{
    CHECK(result.hasValue());
    return result.value();
}

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId DEPTH = X76C_TOKEN_ID("panel.depth");
const TypeId COLOR = checked(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const TypeId ELEVATION = checked(TypeId::create(QStringLiteral("business"), QStringLiteral("Elevation")));
const QString BLUE = QStringLiteral("#005ac8");
const QString PURPLE = QStringLiteral("#800080");
const Color EXPECTED_BLUE = checked(Color::from8Bit({0, 90, 200}));
const Color EXPECTED_PURPLE = checked(Color::from8Bit({128, 0, 128}));
std::atomic<int> parseCalls{0};

struct Inputs final
{
    Inputs()
    {
        TypeRegistryBuilder builder;
        checked(builder.registerType(m_elevation));
        m_registry = builder.build();
        TokenContract contract;
        contract.m_items = {{ACCENT, {COLOR, true}}, {DEPTH, {ELEVATION, true}}};
        m_options.m_contract = contract;
    }

    void checkUnchanged() const
    {
        CHECK(!m_base.find(ACCENT).value().declaredType() && !m_base.find(DEPTH).value().declaredType());
        CHECK(!m_user.find(ACCENT).value().declaredType());
        CHECK(m_base.find(ACCENT).value().literalValue<QString>() == BLUE);
        CHECK(m_base.find(DEPTH).value().literalValue<int>() == 3);
        CHECK(m_user.find(ACCENT).value().literalValue<QString>() == PURPLE);
        CHECK(!m_user.find(DEPTH));
        const TokenContract &contract = m_options.m_contract.value();
        CHECK(contract.m_items.size() == 2 && m_options.m_requiredTokens.empty());
        CHECK(contract.m_items.at(ACCENT).m_required && contract.m_items.at(ACCENT).m_type == COLOR);
        CHECK(contract.m_items.at(DEPTH).m_required && contract.m_items.at(DEPTH).m_type == ELEVATION);
        CHECK(checked(m_registry.find(ELEVATION)).sameIdentity(m_elevation));
        CHECK(checked(m_registry.find(COLOR)).sameIdentity(checked(TypeRegistry().find(COLOR))));
    }

    DesignType m_elevation = checked(DesignType::custom<int, int>(
        ELEVATION,
        [](int depth)
        {
            ++parseCalls;
            return Result<int>::success(depth);
        },
        [](int a, int b) { return a == b; }));
    TypeRegistry m_registry;
    ThemePreparationOptions m_options;
    ThemeDefinition m_base = checked(
        ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE)}, {DEPTH, TokenDefinition::literal(3)}}));
    ThemeLayer m_user = checked(ThemeLayer::create({{ACCENT, TokenDefinition::literal(PURPLE)}}));
};

ThemeSnapshot ready(const ThemePreparationResult &result, const Color &accent)
{
    const int prepared = parseCalls.load();
    CHECK(prepared > 0);
    CHECK(result.succeeded() && result.compatibility() == ContractCompatibility::Compatible);
    CHECK(result.diagnostics().empty() && result.snapshot());
    const ThemeSnapshot snapshot = result.snapshot().value();
    CHECK(snapshot.designValue(ACCENT).value().asColor() == accent);
    CHECK(parseCalls.load() == prepared);
    return snapshot;
}

void checkAccentChanged(const ThemeChangeSet &changes)
{
    CHECK(changes.entries().size() == 1 && changes.kind(ACCENT) == ThemeChangeSet::Kind::Modified);
}

struct Subscriber final : QObject
{
    ThemeSubscription subscribe(ThemeContext &context)
    {
        return context.subscribe(
            *this,
            [this](ThemeState state, quint64 revision) { initial(state, revision); },
            [this](ThemeStateChangePtr change) { m_changes.push_back(change); });
    }

    void initial(const ThemeState &state, quint64 revision)
    {
        CHECK(revision == 0 && m_changes.empty());
        CHECK(state.appearance() == EffectiveAppearance::Light);
        CHECK(state.snapshot().designValue(ACCENT).value().asColor() == EXPECTED_BLUE);
        ++m_initials;
    }

    void checkInitialOnly() const
    {
        CHECK(m_initials == 1 && m_changes.empty());
    }

    void checkPublished(const ThemeSnapshot &purple) const
    {
        CHECK(m_initials == 1 && m_changes.size() == 1);
        const ThemeStateChangePtr &change = m_changes.front();
        CHECK(change && change->previousRevision() == 0 && change->currentRevision() == 1);
        CHECK(!change->appearanceChanged() && change->state().appearance() == EffectiveAppearance::Light);
        CHECK(ThemeChangeSet::compare(change->state().snapshot(), purple).isEmpty());
        checkAccentChanged(change->changes());
    }

    int m_initials = 0;
    std::vector<ThemeStateChangePtr> m_changes;
};

void checkRejectedDraft(const Inputs &inputs)
{
    const TokenId missing = X76C_TOKEN_ID("missing.color");
    const ThemeLayer draft = checked(ThemeLayer::create({{ACCENT, TokenDefinition::reference(missing)}}));
    const ThemePreparationResult rejected =
        ThemePreparation::prepare(inputs.m_base, {draft}, inputs.m_registry, inputs.m_options);
    CHECK(!rejected.succeeded() && !rejected.snapshot());
    CHECK(rejected.diagnostics().size() == 1);
    const Diagnostic report = rejected.diagnostics().front();
    CHECK(report.id() == ThemeDiagnostics::missingReferenceTarget() && report.severity() == DiagnosticSeverity::Error);
    const std::optional<ThemeDiagnostics::MissingReferenceTargetDetails> details =
        ThemeDiagnostics::missingReferenceTargetDetails(report);
    CHECK(details && details->m_tokenId == ACCENT && details->m_referenceTarget == missing);
    CHECK(draft.find(ACCENT).value().referenceTarget() == missing);
    CHECK(!draft.find(missing) && !inputs.m_base.find(missing));
}

void inspect(const ThemeSnapshot &blue, const ThemeSnapshot &purple, const DesignType &elevation)
{
    const int prepared = parseCalls.load();
    for (const ThemeSnapshot *snapshot : {&blue, &purple})
    {
        const std::vector<TokenId> ids = snapshot->tokenIds();
        CHECK(ids.size() == 2 && std::count(ids.begin(), ids.end(), ACCENT) == 1 &&
              std::count(ids.begin(), ids.end(), DEPTH) == 1);
        CHECK(snapshot->designValue(DEPTH).value().asCustom<int>(elevation) == 3);
        CHECK(parseCalls.load() == prepared);
    }
    checkAccentChanged(ThemeChangeSet::compare(blue, purple));
    CHECK(parseCalls.load() == prepared);
    CHECK(blue.designValue(ACCENT).value().asColor() == EXPECTED_BLUE);
    CHECK(purple.designValue(ACCENT).value().asColor() == EXPECTED_PURPLE);
}

widgets::PaletteConditions authorizeHighlight(QApplication &app)
{
    widgets::PaletteConditions conditions;
    conditions.m_current = true;
    conditions.m_authorization = widgets::PaletteAuthorization{&app, {{QPalette::Active, QPalette::Highlight}}};
    return conditions;
}

void verifyPreflight(QApplication &app, BusinessWindow &window)
{
    const Appearance before(window);
    const Inputs inputs;
    const ThemeSnapshot blue =
        ready(ThemePreparation::prepare(inputs.m_base, {}, inputs.m_registry, inputs.m_options), EXPECTED_BLUE);
    const ThemeSnapshot purple =
        ready(ThemePreparation::prepare(inputs.m_base, {inputs.m_user}, inputs.m_registry, inputs.m_options),
              EXPECTED_PURPLE);
    ThemeContext context(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber subscriber;
    const ThemeSubscription subscription = subscriber.subscribe(context);
    const std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight}};
    widgets::PaletteConditions conditions = authorizeHighlight(app);
    CHECK(widgets::preflightPalette(purple, mapping, conditions).hasValue());
    before.checkUnchanged(window);
    conditions.m_authorization.reset();
    const Result<std::vector<PaletteMappingEntry>> rejected = widgets::preflightPalette(blue, mapping, conditions);
    CHECK(!rejected.hasValue() && rejected.failureReason());
    CHECK(rejected.failureReason()->id() == widgets::WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    before.checkUnchanged(window);
    CHECK(context.revision() == 0 && ThemeChangeSet::compare(context.state().snapshot(), blue).isEmpty());
    subscriber.checkInitialOnly();
}

struct SelectionList final : QListWidget
{
    void paintEvent(QPaintEvent *event) override
    {
        QListWidget::paintEvent(event);
        m_painted = windowHandle() && windowHandle()->isExposed();
    }

    bool m_painted = false;
};

void verifySelectionPainting(const QPalette &candidate, const BusinessStyle &style)
{
    const QString platform = QApplication::platformName();
    CHECK(platform == QStringLiteral("xcb") || platform == QStringLiteral("windows") ||
          platform.startsWith(QStringLiteral("wayland")));
    SelectionList list;
    list.setAttribute(Qt::WA_ShowWithoutActivating);
    list.setFocusPolicy(Qt::NoFocus);
    list.resize(240, 100);
    QListWidgetItem *item = new QListWidgetItem(&list);
    item->setSizeHint(QSize(160, 48));
    item->setSelected(true);
    list.show();
    QTimer timeout;
    timeout.setSingleShot(true);
    timeout.start(5000);
    while (!list.windowHandle()->isExposed() && timeout.isActive())
    {
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
    }
    list.viewport()->update();
    while (!list.m_painted && timeout.isActive())
    {
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
    }
    CHECK(list.m_painted && list.windowHandle()->isExposed());
    CHECK(list.style() == &style);
    const QBrush preview = candidate.brush(QPalette::Active, QPalette::Highlight);
    const QBrush readback = QApplication::palette().brush(QPalette::Active, QPalette::Highlight);
    CHECK(preview == QBrush(QColor(PURPLE)) && readback == preview);
    CHECK(list.viewport()->palette().brush(QPalette::Active, QPalette::Highlight) == preview);
    // grab 会触发另一次绘制，先核对显示窗口时样式实际收到的画刷与采用的颜色。
    const QColor painted = style.m_selectionFill;
    CHECK(style.m_highlight == preview && painted == QColor(Qt::green));
    const QRect selection = list.visualItemRect(item);
    CHECK(!selection.isEmpty() && list.viewport()->rect().contains(selection));
    const QImage pixels = list.viewport()->grab(selection).toImage();
    CHECK(!pixels.isNull());
    const QColor pixel = pixels.pixelColor(pixels.rect().center());
    CHECK(pixel == QColor(Qt::green));
    std::printf("PAL-56 Qt=%s platform=%s exposed=%d candidate=solid:%s readback=solid:%s style=%s pixel=%s\n",
                qVersion(),
                qPrintable(platform),
                list.windowHandle()->isExposed(),
                qPrintable(preview.color().name()),
                qPrintable(readback.color().name()),
                qPrintable(painted.name()),
                qPrintable(pixel.name()));
}

void verifyApplication(QApplication &app, BusinessWindow &window)
{
    using namespace x76c::style::widgets;
    const Inputs inputs;
    const ThemeSnapshot blue =
        ready(ThemePreparation::prepare(inputs.m_base, {}, inputs.m_registry, inputs.m_options), EXPECTED_BLUE);
    const ThemeSnapshot purple =
        ready(ThemePreparation::prepare(inputs.m_base, {inputs.m_user}, inputs.m_registry, inputs.m_options),
              EXPECTED_PURPLE);
    ThemeContext context(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber subscriber;
    const ThemeSubscription subscription = subscriber.subscribe(context);
    const std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight}};
    const auto authorize = [&app]() { return authorizeHighlight(app); };
    const Appearance before(window);
    BusinessStyle &style = dynamic_cast<BusinessStyle &>(*QApplication::style());
    const int polishes = style.m_polishes;
    const PaletteApplicationResult empty = applyPalette(purple, {}, authorize(), authorize);
    CHECK(!empty.wrotePalette() && empty.m_targets.empty());
    CHECK(empty.m_status == PaletteApplicationResult::Status::NoTargets);
    CHECK(style.m_polishes == polishes);
    before.checkUnchanged(window);
    CHECK(context.revision() == 0);
    subscriber.checkInitialOnly();
    const auto checkExpired = [&mapping, &window, &style](const ThemeSnapshot &next)
    {
        const Appearance appearance(window);
        const int count = style.m_polishes;
        PaletteConditions missing;
        missing.m_current = true;
        bool rechecked = false;
        const PaletteApplicationResult denied = applyPalette(next,
                                                             mapping,
                                                             missing,
                                                             [&rechecked]()
                                                             {
                                                                 rechecked = true;
                                                                 return PaletteConditions{};
                                                             });
        CHECK(!rechecked);
        CHECK(!denied.wrotePalette() && denied.m_status == PaletteApplicationResult::Status::Rejected);
        CHECK(denied.m_diagnostics.size() == 1 &&
              denied.m_diagnostics.front().id() == WidgetPaletteDiagnostics::paletteAuthorizationRequired());
        CHECK(style.m_polishes == count);
        appearance.checkUnchanged(window);
    };
    checkExpired(purple);
    const QBrush target(QColor(128, 0, 128));
    QPalette expected = before.m_palette;
    expected.setBrush(QPalette::Active, QPalette::Highlight, target);
    const QPalette candidate = checked(generatePalette(purple, mapping, before.m_palette));
    CHECK(expected != before.m_palette && candidate == expected);
    const PaletteApplicationResult applied = applyPalette(purple, mapping, authorize(), authorize);
    CHECK(applied.m_status == PaletteApplicationResult::Status::Applied && applied.wrotePalette());
    CHECK(applied.m_targets.size() == 1);
    const PaletteObservation &observation = applied.m_targets.front();
    CHECK(observation.m_mapping.m_source == ACCENT && observation.m_mapping.m_group == QPalette::Active &&
          observation.m_mapping.m_role == QPalette::Highlight);
    CHECK(observation.m_expected == target && observation.m_actual == target);
    CHECK(QApplication::style() == before.m_style.data() && QApplication::font() == before.m_font);
    CHECK(style.m_polishes > polishes);
    for (std::size_t index = before.m_appearanceEvents.size(); index < window.m_appearanceEvents.size(); ++index)
    {
        CHECK(window.m_appearanceEvents[index] == QEvent::ApplicationPaletteChange);
    }
    CHECK(matchesSubmission(applied.m_submitted, expected));
    CHECK(QApplication::palette() == expected);
    verifySelectionPainting(candidate, style);
    CHECK(QApplication::style() == before.m_style.data() && QApplication::font() == before.m_font);
    CHECK(QApplication::palette() == expected);
    CHECK(context.revision() == 0);
    subscriber.checkInitialOnly();
    const Appearance after(window);
    const int count = style.m_polishes;
    const PaletteApplicationResult satisfied = applyPalette(purple, mapping, authorize(), authorize);
    CHECK(!satisfied.wrotePalette() && style.m_polishes == count);
    CHECK(satisfied.m_status == PaletteApplicationResult::Status::AlreadySatisfied);
    CHECK(satisfied.m_targets.size() == 1 && satisfied.m_targets.front().m_actual == target);
    after.checkUnchanged(window);
    checkExpired(blue);
    CHECK(context.revision() == 0 && ThemeChangeSet::compare(context.state().snapshot(), blue).isEmpty());
    subscriber.checkInitialOnly();
}

widgets::PaletteAuthorization authorizeSelectionPair(QApplication &app)
{
    return {&app, {{QPalette::Active, QPalette::Highlight}, {QPalette::Inactive, QPalette::Highlight}}};
}

void checkPair(QApplication &app,
               BusinessWindow &window,
               const ThemeSnapshot &forest,
               const std::vector<PaletteMappingEntry> &mapping,
               widgets::PaletteApplicationResult::Status status,
               const ThemeContext *context = nullptr)
{
    using namespace x76c::style::widgets;
    const auto authorize = [&app, context, &forest]()
    {
        PaletteConditions conditions;
        conditions.m_current =
            !context || (context->revision() == 6 && context->state().appearance() == EffectiveAppearance::Light &&
                         ThemeChangeSet::compare(context->state().snapshot(), forest).isEmpty());
        conditions.m_authorization = authorizeSelectionPair(app);
        return conditions;
    };
    const Appearance before(window);
    BusinessStyle &style = dynamic_cast<BusinessStyle &>(*QApplication::style());
    const int polishes = style.m_polishes;
    QPalette expected = before.m_palette;
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    expected.setColor(QPalette::Inactive, QPalette::Highlight, QColor(128, 96, 144));
    CHECK(checked(generatePalette(forest, mapping, before.m_palette)) == expected);
    const PaletteApplicationResult result = applyPalette(forest, mapping, authorize(), authorize);
    CHECK(result.m_status == status && result.m_targets.size() == mapping.size());
    CHECK(QApplication::style() == before.m_style.data() && QApplication::font() == before.m_font);
    CHECK(QApplication::palette() == expected);
    for (const PaletteMappingEntry &entry : mapping)
    {
        const auto found = std::find_if(result.m_targets.begin(),
                                        result.m_targets.end(),
                                        [&entry](const PaletteObservation &target)
                                        { return target.m_mapping.m_group == entry.m_group; });
        CHECK(found != result.m_targets.end() && found->m_mapping.m_source == entry.m_source &&
              found->m_mapping.m_role == entry.m_role);
        CHECK(found->satisfied() && found->m_expected == expected.brush(entry.m_group, entry.m_role));
        CHECK(found->m_actual == found->m_expected);
    }
    if (status == PaletteApplicationResult::Status::Applied)
    {
        CHECK(result.wrotePalette() && matchesSubmission(result.m_submitted, expected) && style.m_polishes > polishes);
    }
    else
    {
        CHECK(!result.wrotePalette() && style.m_polishes == polishes);
        before.checkUnchanged(window);
    }
}

struct SwitchObserver final : QObject
{
    SwitchObserver(ThemeContext &context, const ThemeState &forest, const QPalette &expected)
        : m_context(context), m_forest(forest), m_expected(expected)
    {
    }

    void checkForest(const ThemeState &state) const
    {
        CHECK(m_context.revision() == 6 && state.appearance() == m_forest.appearance());
        CHECK(ThemeChangeSet::compare(state.snapshot(), m_forest.snapshot()).isEmpty());
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!m_joined && event->type() == QEvent::ApplicationPaletteChange && QApplication::palette() == m_expected)
        {
            CHECK(m_rechecks == 1 && !m_backend && !m_published);
            checkForest(m_context.state());
            CHECK(m_context.submit(m_forest).failure() == ThemeSubmissionResult::Failure::ReentrantSubmission);
            m_joined = m_context.subscribe(
                *this,
                [this](ThemeState state, quint64 revision)
                {
                    CHECK(revision == 6);
                    checkForest(state);
                    ++m_initials;
                },
                [](ThemeStateChangePtr) { CHECK(false); });
            // 仅在实际观测到完整写入后干预一次；重试不再改色。
            if (m_partial)
            {
                QApplication::setPalette(*m_partial);
            }
        }
        return QObject::eventFilter(watched, event);
    }

    static void checkInactiveFailure(const widgets::PaletteApplicationResult &result)
    {
        bool propagated = false;
        int failures = 0;
        for (const Diagnostic &report : result.m_diagnostics)
        {
            if (report.severity() == DiagnosticSeverity::Info)
            {
                propagated |= report.id() == widgets::WidgetPaletteDiagnostics::applicationPalettePropagation();
                continue;
            }
            ++failures;
            CHECK(report.id() == widgets::WidgetPaletteDiagnostics::targetNotSatisfied() &&
                  report.severity() == DiagnosticSeverity::Error);
            const DiagnosticArgumentValue *token = report.arguments().find(QStringLiteral("tokenId"));
            const DiagnosticArgumentValue *group = report.arguments().find(QStringLiteral("group"));
            const DiagnosticArgumentValue *role = report.arguments().find(QStringLiteral("role"));
            CHECK(token && token->getIf<QString>() && *token->getIf<QString>() == QStringLiteral("selection.inactive"));
            CHECK(group && group->getIf<qint64>() && *group->getIf<qint64>() == QPalette::Inactive);
            CHECK(role && role->getIf<qint64>() && *role->getIf<qint64>() == QPalette::Highlight);
        }
        CHECK(propagated && failures == 1);
    }

    void checkBackend(const widgets::PaletteApplicationResult &result) const
    {
        CHECK(result.wrotePalette() && matchesSubmission(result.m_submitted, m_expected));
        if (m_partial)
        {
            CHECK(result.m_status == widgets::PaletteApplicationResult::Status::PartiallyApplied);
            CHECK(result.m_targets.size() == 2 && result.m_impacts.empty() && result.m_fontChanged == false);
            for (const widgets::PaletteObservation &target : result.m_targets)
            {
                const QPalette::ColorGroup group = target.m_mapping.m_group;
                CHECK(group == QPalette::Active || group == QPalette::Inactive);
                CHECK(target.m_mapping.m_source ==
                      (group == QPalette::Active ? ACCENT : X76C_TOKEN_ID("selection.inactive")));
                CHECK(target.m_mapping.m_role == QPalette::Highlight && !target.m_readbackLimit);
                CHECK(target.m_expected == m_expected.brush(group, QPalette::Highlight));
                CHECK(target.m_actual == m_partial->brush(group, QPalette::Highlight));
                CHECK(target.satisfied() == (group == QPalette::Active));
            }
            CHECK(result.m_targets[0].m_mapping.m_group != result.m_targets[1].m_mapping.m_group);
            checkInactiveFailure(result);
            return;
        }
        CHECK(result.m_status == widgets::PaletteApplicationResult::Status::Applied);
        CHECK(result.m_targets.size() == 2 && result.m_targets[0].satisfied() && result.m_targets[1].satisfied());
    }

    void completed(const widgets::PaletteApplicationResult &result)
    {
        CHECK(m_joined && !m_backend && !m_published);
        checkBackend(result);
        m_backend = result;
    }

    void published(const ThemeStateChangePtr &change)
    {
        CHECK(!m_published && m_backend && m_initials == 1);
        CHECK(change->previousRevision() == 5 && change->currentRevision() == 6);
        checkBackend(*m_backend);
        checkForest(change->state());
        checkForest(m_context.state());
        CHECK(QApplication::palette() == m_partial.value_or(m_expected));
        m_published = true;
    }

    ThemeContext &m_context;
    ThemeState m_forest;
    QPalette m_expected;
    std::optional<QPalette> m_partial;
    int m_rechecks = 0;
    int m_initials = 0;
    std::optional<ThemeSubscription> m_joined;
    std::optional<widgets::PaletteApplicationResult> m_backend;
    bool m_published = false;
};

enum class SwitchScenario
{
    Normal,
    PartialThenRetry
};

void verifySwitch(QApplication &app,
                  BusinessWindow &window,
                  const ThemeSnapshot &forest,
                  std::vector<PaletteMappingEntry> mapping,
                  SwitchScenario scenario)
{
    using namespace x76c::style::widgets;
    const bool partial = scenario == SwitchScenario::PartialThenRetry;
    installBusinessAppearance(window);
    checkBusinessAppearance();
    const Appearance original(window);
    const ThemeSnapshot ocean =
        ThemePreparation::prepareDeclarations(
            {{ACCENT, TokenDefinition::literal(BLUE, COLOR)},
             {mapping.back().m_source, TokenDefinition::literal(QStringLiteral("#5a6e8c"), COLOR)}})
            .snapshot()
            .value();
    ThemeContext context(ThemeState(ocean, EffectiveAppearance::Dark));
    for (quint64 next = 1; next <= 5; ++next)
    {
        const ThemeState state(ocean, next % 2 ? EffectiveAppearance::Light : EffectiveAppearance::Dark);
        CHECK(context.submit(state).confirmedRevision() == next);
    }
    QPalette expected = original.m_palette;
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    expected.setColor(QPalette::Inactive, QPalette::Highlight, QColor(128, 96, 144));
    ThemeState candidate(forest, EffectiveAppearance::Light);
    SwitchObserver observer(context, candidate, expected);
    app.installEventFilter(&observer);
    int initialSyncs = 0;
    const ThemeSubscription subscription = context.subscribe(
        observer,
        [&ocean, &initialSyncs](ThemeState state, quint64 revision)
        {
            CHECK(revision == 5 && ThemeChangeSet::compare(state.snapshot(), ocean).isEmpty());
            ++initialSyncs;
        },
        [&observer](ThemeStateChangePtr change) { observer.published(change); });
    CHECK(initialSyncs == 1);
    if (partial)
    {
        const QPalette preview = checked(generatePalette(forest, mapping, original.m_palette));
        CHECK(preview == expected);
        original.checkUnchanged(window);
        QImage texture = original.m_palette.button().textureImage();
        texture.setPixelColor(1, 0, Qt::yellow);
        QPalette revised = original.m_palette;
        revised.setBrush(QPalette::Button, QBrush(texture));
        QApplication::setPalette(revised);
        CHECK(QApplication::palette() == revised && preview == expected);
        CHECK(preview.button().textureImage().pixelColor(1, 0) == QColor(Qt::blue));
        CHECK(QApplication::palette().button().textureImage().pixelColor(1, 0) == QColor(Qt::yellow));
        CHECK(context.revision() == 5 && !observer.m_published && !observer.m_backend);
        CHECK(ThemeChangeSet::compare(context.state().snapshot(), ocean).isEmpty());
        expected.setBrush(QPalette::Button, QBrush(texture));
        observer.m_expected = expected;
        observer.m_partial = revised;
        observer.m_partial->setColor(QPalette::Active, QPalette::Highlight, QColor(PURPLE));
    }
    const Appearance before(window);
    CHECK(before.m_style == original.m_style && before.m_font == original.m_font);
    PaletteConditions conditions;
    conditions.m_current = true;
    conditions.m_authorization = authorizeSelectionPair(app);
    const std::vector<PaletteMappingEntry> retryMapping = mapping;
    const auto recheck = [&observer, &context, &before, &candidate, &mapping, &conditions]()
    {
        CHECK(++observer.m_rechecks == 1 && !observer.m_published && QApplication::palette() == before.m_palette);
        observer.checkForest(context.state());
        candidate = ThemeState(candidate.snapshot(), EffectiveAppearance::Dark);
        mapping.clear();
        return conditions;
    };
    const PaletteSwitchResult result =
        switchPalette(context,
                      candidate,
                      mapping,
                      conditions,
                      recheck,
                      [&observer](const PaletteApplicationResult &backend) { observer.completed(backend); });
    CHECK(initialSyncs == 1 && observer.m_published && observer.m_rechecks == 1 && observer.m_initials == 1);
    CHECK(result.m_preflight.hasValue() && result.m_preflight.value().size() == 2);
    CHECK(result.m_submission && result.m_submission->status() == ThemeSubmissionResult::Status::Changed);
    CHECK(result.m_submission->confirmedRevision() == 6 && result.m_application);
    observer.checkBackend(*result.m_application);
    observer.checkForest(context.state());
    CHECK(result.isPartialSuccess() == partial);
    CHECK(QApplication::palette() == observer.m_partial.value_or(expected) &&
          QApplication::style() == before.m_style.data() && QApplication::font() == before.m_font);
    if (partial)
    {
        // Forest 仍是应用选择的目标。每次都重新授权，只调用后端，不重复提交。
        using Status = PaletteApplicationResult::Status;
        for (Status status : {Status::Applied, Status::AlreadySatisfied})
        {
            checkPair(app, window, forest, retryMapping, status, &context);
            observer.checkForest(context.state());
            CHECK(observer.m_published && observer.m_initials == 1 && result.isPartialSuccess());
            observer.checkBackend(*result.m_application);
            CHECK(QApplication::palette() == expected && QApplication::style() == original.m_style.data() &&
                  QApplication::font() == original.m_font);
        }
        std::printf("Ocean -> Forest 5->6 notifications=1 texture=A->B PartiallyApplied (Inactive/Highlight), retry "
                    "Applied, AlreadySatisfied (no write)\n");
    }
}

void verifySelectionPair(QApplication &app, BusinessWindow &window)
{
    using Status = widgets::PaletteApplicationResult::Status;
    const TokenId inactive = X76C_TOKEN_ID("selection.inactive");
    const ThemeSnapshot forest =
        ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(PURPLE, COLOR)},
                                               {inactive, TokenDefinition::literal(QStringLiteral("#806090"), COLOR)}})
            .snapshot()
            .value();
    const std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight},
                                                   {inactive, QPalette::Inactive, QPalette::Highlight}};
    installBusinessAppearance(window);
    checkBusinessAppearance();
    // PAL-81、85：两次终态相同，只有首次需要写入。
    checkPair(app, window, forest, mapping, Status::Applied);
    checkPair(app, window, forest, mapping, Status::AlreadySatisfied);
    // PAL-68、69：先只改未映射项，再让其中一个目标不满足。
    QPalette changed = QApplication::palette();
    changed.setColor(QPalette::Disabled, QPalette::HighlightedText, Qt::magenta);
    QApplication::setPalette(changed);
    CHECK(QApplication::palette() == changed);
    checkPair(app, window, forest, mapping, Status::AlreadySatisfied);
    changed.setColor(QPalette::Inactive, QPalette::Highlight, Qt::blue);
    QApplication::setPalette(changed);
    CHECK(QApplication::palette() == changed);
    checkPair(app, window, forest, mapping, Status::Applied);
    verifySwitch(app, window, forest, mapping, SwitchScenario::Normal);
    verifySwitch(app, window, forest, mapping, SwitchScenario::PartialThenRetry);
}

widgets::PaletteApplicationResult applyAfterHostChange(QApplication &app,
                                                       BusinessWindow &window,
                                                       const std::vector<PaletteMappingEntry> &mapping,
                                                       const QPalette &input,
                                                       const ThemeSnapshot &snapshot,
                                                       const QPalette &output)
{
    using namespace x76c::style::widgets;
    const auto authorize = [&app]() { return authorizeHighlight(app); };
    window.m_requests.push_back(Write::Palette);
    QApplication::setPalette(input);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(QApplication::palette() == input);
    const Appearance before(window);
    const BusinessStyle &style = dynamic_cast<BusinessStyle &>(*before.m_style);
    const int count = style.m_polishes;
    const std::size_t events = window.m_appearanceEvents.size();
    const PaletteApplicationResult result = applyPalette(snapshot, mapping, authorize(), authorize);
    CHECK(result.m_status == PaletteApplicationResult::Status::Applied && result.wrotePalette());
    CHECK(matchesSubmission(result.m_submitted, output) && result.m_targets.size() == 1);
    const PaletteObservation &item = result.m_targets.front();
    CHECK(item.m_mapping.m_source == ACCENT && item.m_mapping.m_group == QPalette::Active &&
          item.m_mapping.m_role == QPalette::Highlight);
    CHECK(item.m_expected == output.brush(QPalette::Active, QPalette::Highlight) && item.m_actual == item.m_expected);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(QApplication::palette() == output && QApplication::font() == before.m_font);
    CHECK(before.m_style && QApplication::style() == before.m_style.data() && style.m_polishes > count);
    CHECK(window.m_appearanceEvents.size() > events);
    for (std::size_t i = events; i < window.m_appearanceEvents.size(); ++i)
    {
        CHECK(window.m_appearanceEvents[i] == QEvent::ApplicationPaletteChange);
    }
    return result;
}

void verifyPreview(QApplication &app, BusinessWindow &window)
{
    using namespace x76c::style::widgets;
    const Inputs inputs;
    const ThemeSnapshot blue =
        ready(ThemePreparation::prepare(inputs.m_base, {}, inputs.m_registry, inputs.m_options), EXPECTED_BLUE);
    const ThemeSnapshot purple =
        ready(ThemePreparation::prepare(inputs.m_base, {inputs.m_user}, inputs.m_registry, inputs.m_options),
              EXPECTED_PURPLE);
    ThemeContext context(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber subscriber;
    const ThemeSubscription subscription = subscriber.subscribe(context);
    const std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight}};
    QPalette light = QApplication::palette();
    light.setColor(QPalette::Active, QPalette::WindowText, Qt::black);
    light.setColor(QPalette::Active, QPalette::Window, Qt::white);
    light.setColor(QPalette::Active, QPalette::Highlight, Qt::blue);
    window.m_requests.push_back(Write::Palette);
    QApplication::setPalette(light);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationFontChange);
    const Appearance before(window);
    CHECK(before.m_palette == light);
    const BusinessStyle &style = dynamic_cast<BusinessStyle &>(*before.m_style);
    const int polishes = style.m_polishes;
    QPalette dark = light;
    dark.setColor(QPalette::Active, QPalette::WindowText, Qt::white);
    dark.setColor(QPalette::Active, QPalette::Window, QColor(48, 48, 48));
    const QPalette original = dark;
    const QBrush target(QColor(128, 0, 128));
    QPalette expected = dark;
    expected.setBrush(QPalette::Active, QPalette::Highlight, target);
    const auto checkTheme = [&context, &blue, &subscriber]()
    {
        CHECK(context.revision() == 0 && context.state().appearance() == EffectiveAppearance::Light);
        CHECK(ThemeChangeSet::compare(context.state().snapshot(), blue).isEmpty());
        subscriber.checkInitialOnly();
    };
    const auto checkPreviewOnly =
        [&blue, &purple, &inputs, &mapping, &window, &before, &style, polishes, &dark, &original, &checkTheme]()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationFontChange);
        before.checkUnchanged(window);
        CHECK(style.m_polishes == polishes && dark == original);
        inspect(blue, purple, inputs.m_elevation);
        CHECK(mapping.size() == 1 && mapping.front().m_source == ACCENT &&
              mapping.front().m_group == QPalette::Active && mapping.front().m_role == QPalette::Highlight);
        checkTheme();
    };
    const auto checkNoWriteAccess = [&purple, &mapping, &checkPreviewOnly]()
    {
        checkPreviewOnly();
        PaletteConditions denied;
        denied.m_current = true;
        const PaletteApplicationResult refused = applyPalette(purple, mapping, denied, {});
        CHECK(refused.m_status == PaletteApplicationResult::Status::Rejected && !refused.wrotePalette());
        CHECK(refused.m_diagnostics.size() == 1 &&
              refused.m_diagnostics.front().id() == WidgetPaletteDiagnostics::paletteAuthorizationRequired());
        checkPreviewOnly();
    };
    // PAL-05、09：应用使用浅色，设置页显式预览深色，不提供写入权限。
    {
        const QPalette candidate = checked(generatePalette(purple, mapping, dark));
        CHECK(candidate == expected);
        checkNoWriteAccess();
    }
    checkNoWriteAccess();

    // PAL-15：放弃候选后再生成错误映射，不交付部分结果。
    const TokenId missing = X76C_TOKEN_ID("selection.missing");
    const std::vector<PaletteMappingEntry> invalid{mapping.front(), {missing, QPalette::Inactive, QPalette::Highlight}};
    const Result<QPalette> failed = generatePalette(purple, invalid, dark);
    CHECK(invalid.size() == 2);
    CHECK(invalid[0].m_source == ACCENT && invalid[0].m_group == QPalette::Active &&
          invalid[0].m_role == QPalette::Highlight);
    CHECK(invalid[1].m_source == missing && invalid[1].m_group == QPalette::Inactive &&
          invalid[1].m_role == QPalette::Highlight);
    CHECK(!failed.hasValue() && failed.failureReason());
    const Diagnostic &reason = *failed.failureReason();
    CHECK(reason.id() == PaletteDiagnostics::missingValue() && reason.severity() == DiagnosticSeverity::Error);
    const DiagnosticArgumentValue *token = reason.arguments().find(QStringLiteral("tokenId"));
    const DiagnosticArgumentValue *group = reason.arguments().find(QStringLiteral("group"));
    const DiagnosticArgumentValue *role = reason.arguments().find(QStringLiteral("role"));
    CHECK(token && token->getIf<QString>() && *token->getIf<QString>() == missing.toString());
    CHECK(group && group->getIf<qint64>() && *group->getIf<qint64>() == QPalette::Inactive);
    CHECK(role && role->getIf<qint64>() && *role->getIf<qint64>() == QPalette::Highlight);
    checkNoWriteAccess();

    // PAL-14：确认时只复用映射，不复用预览时的底色。
    QPalette previewExpected = light;
    previewExpected.setBrush(QPalette::Active, QPalette::Highlight, target);
    const QPalette preview = checked(generatePalette(purple, mapping, light));
    CHECK(preview == previewExpected && light == before.m_palette);
    checkPreviewOnly();
    const PaletteApplicationResult first = applyAfterHostChange(app, window, mapping, dark, purple, expected);
    checkTheme();
    CHECK(preview == previewExpected && !matchesSubmission(first.m_submitted, preview));

    // PAL-55：宿主只换按钮纹理，重新授权时将选区从紫色换回蓝色。
    QImage tile(2, 1, QImage::Format_RGB32);
    tile.fill(Qt::yellow);
    tile.setPixelColor(1, 0, Qt::red);
    QBrush replacement(tile);
    replacement.setTransform(QTransform::fromScale(2, 3));
    QPalette changed = QApplication::palette();
    const QBrush previous = changed.brush(QPalette::Active, QPalette::Button);
    CHECK(previous.style() == Qt::TexturePattern && previous.textureImage() != tile);
    CHECK(previous.transform() != replacement.transform());
    changed.setBrush(QPalette::Active, QPalette::Button, replacement);
    QPalette finalPalette = changed;
    finalPalette.setColor(QPalette::Active, QPalette::Highlight, QColor(0, 90, 200));
    const PaletteApplicationResult second = applyAfterHostChange(app, window, mapping, changed, blue, finalPalette);
    for (const QPalette &palette : {*second.m_submitted, QApplication::palette()})
    {
        const QBrush button = palette.brush(QPalette::Active, QPalette::Button);
        CHECK(button.style() == Qt::TexturePattern && button.textureImage() == tile);
        CHECK(button.transform() == replacement.transform());
    }
    checkTheme();
    CHECK(matchesSubmission(first.m_submitted, expected) && first.m_targets.front().m_actual == target);
    CHECK(preview == previewExpected && dark == original);
}

void verifyRequestChoice(QApplication &app, BusinessWindow &window)
{
    using namespace x76c::style::widgets;
    const Inputs inputs;
    const ThemeSnapshot blue =
        ready(ThemePreparation::prepare(inputs.m_base, {}, inputs.m_registry, inputs.m_options), EXPECTED_BLUE);
    const ThemeSnapshot purple =
        ready(ThemePreparation::prepare(inputs.m_base, {inputs.m_user}, inputs.m_registry, inputs.m_options),
              EXPECTED_PURPLE);
    ThemeContext main(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber subscriber;
    const ThemeSubscription subscription = subscriber.subscribe(main);
    const ThemeSubmissionResult commit = main.submit(ThemeState(purple, EffectiveAppearance::Light));
    CHECK(commit.status() == ThemeSubmissionResult::Status::Changed && commit.confirmedRevision() == 1);

    struct Request final
    {
        ThemeContext &m_source;
        PaletteMappingEntry m_entry;
    };

    const Request original{main, {ACCENT, QPalette::Active, QPalette::Highlight}};
    const Request alternative{main, {ACCENT, QPalette::Inactive, QPalette::Highlight}};
    const Request *selected = &original;
    const auto conditions = [&app, &selected](const Request &request)
    {
        PaletteConditions current = authorizeHighlight(app);
        current.m_authorization->m_targets.emplace_back(QPalette::Inactive, QPalette::Highlight);
        if (selected != &request)
        {
            current.m_invalidation = PaletteInvalidation::RequestReplaced;
        }
        return current;
    };
    const auto checkRejected = [](const PaletteApplicationResult &result, const DiagnosticId &reason)
    {
        CHECK(result.m_status == PaletteApplicationResult::Status::Rejected && !result.wrotePalette());
        CHECK(result.m_targets.empty() && result.m_diagnostics.size() == 1);
        CHECK(result.m_diagnostics.front().id() == reason);
        CHECK(result.m_diagnostics.front().severity() == DiagnosticSeverity::Error);
    };
    installBusinessAppearance(window);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const Appearance before(window);
    const BusinessStyle &style = dynamic_cast<BusinessStyle &>(*before.m_style);
    const int polishes = style.m_polishes;
    const auto applyOriginal = [&original, &conditions](const auto &recheck)
    { return applyPalette(original.m_source.state().snapshot(), {original.m_entry}, conditions(original), recheck); };
    // PAL-59：只撤销本次授权，原映射及来源版本未变。
    const auto revoke = [&conditions, &original]()
    {
        PaletteConditions latest = conditions(original);
        latest.m_authorization.reset();
        latest.m_invalidation = PaletteInvalidation::AuthorizationRevoked;
        return latest;
    };
    checkRejected(applyOriginal(revoke), WidgetPaletteDiagnostics::authorizationRevoked());
    CHECK(main.revision() == 1 && style.m_polishes == polishes);
    before.checkUnchanged(window);
    // PAL-65：预检后只换映射，来源、版本、授权均未变化。
    const auto replace = [&original, &selected, &alternative, &conditions]()
    {
        selected = &alternative;
        return conditions(original);
    };
    checkRejected(applyOriginal(replace), WidgetPaletteDiagnostics::requestReplaced());
    CHECK(selected == &alternative && style.m_polishes == polishes);
    before.checkUnchanged(window);
    CHECK(main.revision() == 1 && ThemeChangeSet::compare(main.state().snapshot(), purple).isEmpty());
    subscriber.checkPublished(purple);

    // 同一应用目标：版本 0 的预览先完成，版本 1 的主界面请求迟到，不能覆盖宿主的选择。
    ThemeContext preview(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber previewSubscriber;
    const ThemeSubscription previewSubscription = previewSubscriber.subscribe(preview);
    const Request chosen{preview, original.m_entry};
    QPalette input = before.m_palette;
    input.setColor(QPalette::Active, QPalette::Highlight, Qt::green);
    QApplication::setPalette(input);
    selected = &original;
    std::optional<PaletteApplicationResult> winner;
    const auto choosePreview = [&selected, &chosen, &conditions, &winner, &original]()
    {
        selected = &chosen;
        winner = applyPalette(chosen.m_source.state().snapshot(),
                              {chosen.m_entry},
                              conditions(chosen),
                              [&conditions, &chosen]() { return conditions(chosen); });
        return conditions(original);
    };
    checkRejected(applyOriginal(choosePreview), WidgetPaletteDiagnostics::requestReplaced());
    CHECK(winner && winner->m_status == PaletteApplicationResult::Status::Applied && winner->wrotePalette());
    CHECK(matchesSubmission(winner->m_submitted, before.m_palette) && QApplication::palette() == before.m_palette);
    CHECK(main.revision() == 1 && ThemeChangeSet::compare(main.state().snapshot(), purple).isEmpty());
    CHECK(preview.revision() == 0 && ThemeChangeSet::compare(preview.state().snapshot(), blue).isEmpty());
    subscriber.checkPublished(purple);
    previewSubscriber.checkInitialOnly();
}

struct HostStyleChange final
{
    void install(const QPalette &palette)
    {
        m_base = new BusinessStyle;
        m_style = new QProxyStyle(m_base.data());
        QApplication::setStyle(m_style.data());
        QFont font = QApplication::font();
        font.setPixelSize(23);
        QApplication::setFont(font);
        QApplication::setPalette(palette);
        CHECK(QApplication::palette() == palette && QApplication::font().pixelSize() == 23);
        m_font = QApplication::font();
        m_polishes = m_base->m_polishes;
    }

    void checkRetained(bool wrote) const
    {
        CHECK(m_style && QApplication::style() == m_style.data() && QApplication::font() == m_font);
        CHECK(m_base && (m_base->m_polishes > m_polishes) == wrote);
    }

    QPointer<QStyle> m_style;
    QPointer<BusinessStyle> m_base;
    QFont m_font;
    int m_polishes = 0;
};

void verifyLateAppearance(QApplication &app, BusinessWindow &window)
{
    using namespace x76c::style::widgets;
    installBusinessAppearance(window);
    const ThemeSnapshot purple =
        ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(PURPLE, COLOR)}}).snapshot().value();
    const std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight}};
    QImage texture(2, 1, QImage::Format_RGB32);
    texture.fill(Qt::yellow);
    texture.setPixelColor(1, 0, Qt::red);
    QBrush button(texture);
    button.setTransform(QTransform::fromScale(2, 3));
    QPalette latest = QApplication::palette();
    latest.setColor(QPalette::Active, QPalette::Text, Qt::white);
    latest.setBrush(QPalette::Active, QPalette::Button, button);
    const auto recheck = [&app, &latest]()
    {
        QApplication::setPalette(latest);
        CHECK(QApplication::palette() == latest);
        return authorizeHighlight(app);
    };
    const PaletteApplicationResult result = applyPalette(purple, mapping, authorizeHighlight(app), recheck);
    QPalette expected = latest;
    const QBrush target(QColor(128, 0, 128));
    expected.setBrush(QPalette::Active, QPalette::Highlight, target);
    CHECK(result.m_status == PaletteApplicationResult::Status::Applied &&
          matchesSubmission(result.m_submitted, expected));
    CHECK(result.m_targets.size() == 1 && result.m_targets.front().m_actual == target);
    CHECK(QApplication::palette() == expected);
    const QBrush actual = QApplication::palette().brush(QPalette::Active, QPalette::Button);
    CHECK(actual.textureImage() == texture && actual.transform() == button.transform());

    // PAL-63、64：预检时已满足的目标可能又需要写入，反之亦然。
    for (bool needsWrite : {true, false})
    {
        QPalette initial = expected;
        if (!needsWrite)
        {
            initial.setColor(QPalette::Active, QPalette::Highlight, Qt::green);
        }
        QApplication::setPalette(initial);
        CHECK(QApplication::palette() == initial);
        QPalette finalPalette = expected;
        finalPalette.setColor(QPalette::Active, QPalette::Text, Qt::cyan);
        QPalette changed = finalPalette;
        if (needsWrite)
        {
            changed.setColor(QPalette::Active, QPalette::Highlight, Qt::green);
        }
        HostStyleChange host;
        const auto changeStyle = [&app, &host, &changed]()
        {
            host.install(changed);
            return authorizeHighlight(app);
        };
        const PaletteApplicationResult applied = applyPalette(purple, mapping, authorizeHighlight(app), changeStyle);
        host.checkRetained(needsWrite);
        CHECK(QApplication::palette() == finalPalette);
        CHECK(applied.m_targets.size() == 1 && applied.m_targets.front().m_actual == target);
        if (needsWrite)
        {
            CHECK(applied.m_status == PaletteApplicationResult::Status::Applied &&
                  matchesSubmission(applied.m_submitted, finalPalette));
        }
        else
        {
            CHECK(applied.m_status == PaletteApplicationResult::Status::AlreadySatisfied && !applied.wrotePalette());
        }
    }

    // 样式已换，但宿主无法完成复核：不沿用旧授权，也不撤销宿主操作。
    HostStyleChange host;
    const auto interrupted = [&host, &latest]() -> PaletteConditions
    {
        host.install(latest);
        throw std::runtime_error("conditions unavailable");
    };
    const PaletteApplicationResult rejected = applyPalette(purple, mapping, authorizeHighlight(app), interrupted);
    CHECK(rejected.m_status == PaletteApplicationResult::Status::Rejected && !rejected.wrotePalette());
    CHECK(rejected.m_targets.empty() && rejected.m_diagnostics.size() == 1);
    CHECK(rejected.m_diagnostics.front().id() == WidgetPaletteDiagnostics::requestNotCurrent());
    CHECK(rejected.m_diagnostics.front().severity() == DiagnosticSeverity::Error);
    host.checkRetained(false);
    CHECK(QApplication::palette() == latest);
}

void verifyFreshAuthorization(QApplication &app, BusinessWindow &window)
{
    using namespace x76c::style::widgets;
    installBusinessAppearance(window);
    checkBusinessAppearance();
    const Appearance before(window);
    const Inputs inputs;
    const ThemeSnapshot blue =
        ready(ThemePreparation::prepare(inputs.m_base, {}, inputs.m_registry, inputs.m_options), EXPECTED_BLUE);
    before.checkUnchanged(window);
    ThemeContext context(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber subscriber;
    const ThemeSubscription subscription = subscriber.subscribe(context);
    subscriber.checkInitialOnly();
    const ThemeSnapshot purple =
        ready(ThemePreparation::prepare(inputs.m_base, {inputs.m_user}, inputs.m_registry, inputs.m_options),
              EXPECTED_PURPLE);
    before.checkUnchanged(window);
    const ThemeSubmissionResult submitted = context.submit(ThemeState(purple, EffectiveAppearance::Light));
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 1);
    subscriber.checkPublished(purple);
    before.checkUnchanged(window);
    const auto authorize = [&app]() { return authorizeHighlight(app); };
    const std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight}};
    QPalette expected = QApplication::palette();
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    CHECK(checked(generatePalette(context.state().snapshot(), mapping, before.m_palette)) == expected);
    before.checkUnchanged(window);
    const PaletteApplicationResult first = applyPalette(context.state().snapshot(), mapping, authorize(), authorize);
    CHECK(first.m_status == PaletteApplicationResult::Status::Applied &&
          matchesSubmission(first.m_submitted, expected));
    CHECK(first.m_targets.size() == 1 && first.m_targets.front().satisfied());
    CHECK(first.m_impacts.empty() && first.m_fontChanged == false);
    CHECK(QApplication::style() == before.m_style.data() && QApplication::font() == before.m_font);
    CHECK(QApplication::palette() == expected);

    expected.setColor(QPalette::Active, QPalette::Text, Qt::white);
    QPalette changed = expected;
    changed.setColor(QPalette::Active, QPalette::Highlight, Qt::green);
    HostStyleChange host;
    host.install(changed);
    QCoreApplication::processEvents();
    host.checkRetained(false);
    CHECK(QApplication::palette() == changed);
    CHECK(context.revision() == 1);
    subscriber.checkPublished(purple);

    const PaletteApplicationResult next = applyPalette(context.state().snapshot(), mapping, authorize(), authorize);
    CHECK(next.m_status == PaletteApplicationResult::Status::Applied && matchesSubmission(next.m_submitted, expected));
    CHECK(next.m_targets.size() == 1 &&
          next.m_targets.front().m_actual == expected.brush(QPalette::Active, QPalette::Highlight));
    CHECK(QApplication::palette() == expected);
    CHECK(next.m_targets.front().satisfied() && next.m_impacts.empty() && next.m_fontChanged == false);
    host.checkRetained(true);
    CHECK(context.revision() == 1 && context.state().appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), purple).isEmpty());
    subscriber.checkPublished(purple);

    // B5：即使目标已满足，下一次请求仍须取得自己的授权。
    const Appearance after(window);
    const int polishes = host.m_base->m_polishes;
    const auto checkNoRenewal = [&purple, &mapping, &context, &subscriber, &after, &window, &host, polishes]()
    {
        PaletteConditions missing;
        missing.m_current = true;
        const PaletteApplicationResult denied = applyPalette(purple, mapping, missing, {});
        CHECK(!denied.wrotePalette() && denied.m_status == PaletteApplicationResult::Status::Rejected);
        CHECK(denied.m_diagnostics.size() == 1 &&
              denied.m_diagnostics.front().id() == WidgetPaletteDiagnostics::paletteAuthorizationRequired());
        CHECK(context.revision() == 1 && ThemeChangeSet::compare(context.state().snapshot(), purple).isEmpty());
        subscriber.checkPublished(purple);
        after.checkUnchanged(window);
        CHECK(host.m_base->m_polishes == polishes);
    };
    const ThemeSubmissionResult same = context.submit(ThemeState(purple, EffectiveAppearance::Light));
    CHECK(same.status() == ThemeSubmissionResult::Status::Unchanged && same.confirmedRevision() == 1);
    checkNoRenewal();
    const ThemeLayer invalid =
        checked(ThemeLayer::create({{ACCENT, TokenDefinition::literal(QStringLiteral("#gg0080"))}}));
    const ThemePreparationResult rejected =
        ThemePreparation::prepare(inputs.m_base, {invalid}, inputs.m_registry, inputs.m_options);
    CHECK(!rejected.succeeded() && !rejected.snapshot());
    bool located = false;
    for (const Diagnostic &report : rejected.diagnostics())
    {
        const std::optional<ThemeDiagnostics::InvalidDesignValueDetails> details =
            ThemeDiagnostics::invalidDesignValueDetails(report);
        located |= details && details->m_tokenId == ACCENT && details->m_type == COLOR && details->m_primary &&
                   details->m_cause == TypeDiagnostics::invalidInput();
    }
    CHECK(located);
    checkNoRenewal();
    std::printf("B1-B5 revision=1 notifications=1 Applied blue->purple, Applied green->purple, Unchanged, invalid "
                "accent rejected\n");
}

void verifyNarrowerMapping(QApplication &app, BusinessWindow &window)
{
    using namespace x76c::style::widgets;
    const TokenId body = X76C_TOKEN_ID("body");
    const auto theme = [&body](const QString &accent, const QString &text)
    {
        return ThemePreparation::prepareDeclarations(
                   {{ACCENT, TokenDefinition::literal(accent, COLOR)}, {body, TokenDefinition::literal(text, COLOR)}})
            .snapshot()
            .value();
    };
    const ThemeSnapshot blue = theme(BLUE, QStringLiteral("#0000ff"));
    const ThemeSnapshot redText = theme(PURPLE, QStringLiteral("#ff0000"));
    const PaletteMappingEntry highlight{ACCENT, QPalette::Active, QPalette::Highlight};
    const PaletteMappingEntry text{body, QPalette::Active, QPalette::Text};
    const auto both = [&app]()
    {
        PaletteConditions conditions = authorizeHighlight(app);
        conditions.m_authorization->m_targets.emplace_back(QPalette::Active, QPalette::Text);
        return conditions;
    };
    const auto onlyHighlight = [&app]() { return authorizeHighlight(app); };
    for (bool chooseWhite : {false, true})
    {
        installBusinessAppearance(window);
        QPalette expected = QApplication::palette();
        expected.setColor(QPalette::Active, QPalette::Highlight, Qt::green);
        expected.setColor(QPalette::Active, QPalette::Text, Qt::black);
        QApplication::setPalette(expected);
        CHECK(QApplication::palette() == expected);
        ThemeContext context(ThemeState(blue, EffectiveAppearance::Light));
        Subscriber subscriber;
        const ThemeSubscription subscription = subscriber.subscribe(context);
        const PaletteApplicationResult first = applyPalette(blue, {highlight, text}, both(), both);
        expected.setColor(QPalette::Active, QPalette::Highlight, QColor(0, 90, 200));
        // Qt 5 设置 Text 会派生占位符颜色，但 PlaceholderText 不在映射中。
        const QBrush placeholder = expected.brush(QPalette::Active, QPalette::PlaceholderText);
        expected.setColor(QPalette::Active, QPalette::Text, Qt::blue);
        expected.setBrush(QPalette::Active, QPalette::PlaceholderText, placeholder);
        CHECK(first.m_status == PaletteApplicationResult::Status::Applied && first.m_targets.size() == 2);
        CHECK(matchesSubmission(first.m_submitted, expected) && QApplication::palette() == expected);
        subscriber.checkInitialOnly();

        const BusinessStyle &style = dynamic_cast<BusinessStyle &>(*QApplication::style());
        const int polishes = style.m_polishes;
        const ThemeSubmissionResult result = context.submit(ThemeState(redText, EffectiveAppearance::Light));
        CHECK(result.status() == ThemeSubmissionResult::Status::Changed && result.confirmedRevision() == 1);
        CHECK(subscriber.m_changes.size() == 1 &&
              subscriber.m_changes.front()->changes().kind(body) == ThemeChangeSet::Kind::Modified);
        QCoreApplication::processEvents();
        CHECK(style.m_polishes == polishes && QApplication::palette() == expected);
        if (chooseWhite)
        {
            expected.setColor(QPalette::Active, QPalette::Text, Qt::white);
            QApplication::setPalette(expected);
            CHECK(QApplication::palette() == expected);
        }
        const PaletteApplicationResult next =
            applyPalette(context.state().snapshot(), {highlight}, onlyHighlight(), onlyHighlight);
        expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
        CHECK(next.m_status == PaletteApplicationResult::Status::Applied &&
              matchesSubmission(next.m_submitted, expected));
        CHECK(next.m_targets.size() == 1 && next.m_targets.front().m_mapping.m_role == QPalette::Highlight);
        CHECK(QApplication::palette() == expected);
        CHECK(context.revision() == 1 && ThemeChangeSet::compare(context.state().snapshot(), redText).isEmpty());
        CHECK(subscriber.m_changes.size() == 1);
    }
}

void verifyNoRequest(BusinessWindow &window)
{
    const Appearance before(window);
    // PREP-21、PAL-98：在已有业务外观上准备，随后在蓝色生效期间检查两种草稿。
    const QPixmapCache::Key cached = QPixmapCache::insert(QPixmap::fromImage(before.m_palette.button().textureImage()));
    CHECK(cached.isValid());
    const Inputs inputs;
    inputs.checkUnchanged();
    const ThemeSnapshot blue =
        ready(ThemePreparation::prepare(inputs.m_base, {}, inputs.m_registry, inputs.m_options), EXPECTED_BLUE);
    inputs.checkUnchanged();
    before.checkUnchanged(window);
    const int initialParses = parseCalls.load();
    ThemeContext context(ThemeState(blue, EffectiveAppearance::Light));
    Subscriber first;
    Subscriber second;
    const ThemeSubscription firstSubscription = first.subscribe(context);
    const ThemeSubscription secondSubscription = second.subscribe(context);
    const auto checkPending = [&context, &first, &second, &blue, &before, &window, &inputs]()
    {
        const int prepared = parseCalls.load();
        CHECK(context.revision() == 0 && context.state().appearance() == EffectiveAppearance::Light);
        CHECK(ThemeChangeSet::compare(context.state().snapshot(), blue).isEmpty());
        CHECK(parseCalls.load() == prepared);
        first.checkInitialOnly();
        second.checkInitialOnly();
        inputs.checkUnchanged();
        before.checkUnchanged(window);
    };
    checkPending();
    CHECK(parseCalls.load() == initialParses);
    checkRejectedDraft(inputs);
    checkPending();
    const ThemeSnapshot purple =
        ready(ThemePreparation::prepare(inputs.m_base, {inputs.m_user}, inputs.m_registry, inputs.m_options),
              EXPECTED_PURPLE);
    checkPending();

    // DIFF-41：只检查已就绪的两份快照，解析计数不含准备阶段。
    const int prepared = parseCalls.load();
    CHECK(cached.isValid());
    inspect(context.state().snapshot(), purple, inputs.m_elevation);
    checkPending();
    CHECK(parseCalls.load() == prepared && cached.isValid());

    // PAL-57：直接提交，不创建换色请求，也不构造后端结果。
    const ThemeSubmissionResult result = context.submit(ThemeState(purple, EffectiveAppearance::Light));
    CHECK(result.status() == ThemeSubmissionResult::Status::Changed && !result.failure());
    CHECK(result.confirmedRevision() == 1 && context.revision() == 1);
    CHECK(context.state().appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), purple).isEmpty());
    first.checkPublished(purple);
    second.checkPublished(purple);
    before.checkUnchanged(window);
    CHECK(parseCalls.load() == prepared);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    qInfo("Qt build=%s runtime=%s platform=%s", QT_VERSION_STR, qVersion(), qPrintable(QApplication::platformName()));
    BusinessWindow window;
    window.ensurePolished();
    installBusinessAppearance(window);
    window.deliverRequests();
    const std::vector<Write> expected{Write::Style, Write::Font, Write::Palette};
    CHECK(window.m_requests == expected);
    CHECK(!window.m_appearanceEvents.empty());
    checkBusinessAppearance();
    window.m_refreshEvents.clear();
    // 业务自行排队的刷新不能归因于随后发生的主题操作。
    QCoreApplication::postEvent(&window, new QEvent(QEvent::LayoutRequest));
    QCoreApplication::postEvent(&window, new QEvent(QEvent::UpdateRequest));
    verifyNoRequest(window);
    for (QEvent::Type request : {QEvent::LayoutRequest, QEvent::UpdateRequest})
    {
        CHECK(std::find(window.m_refreshEvents.begin(), window.m_refreshEvents.end(), request) !=
              window.m_refreshEvents.end());
    }
    verifyPreflight(application, window);
    verifyApplication(application, window);
    verifySelectionPair(application, window);
    verifyPreview(application, window);
    verifyRequestChoice(application, window);
    verifyLateAppearance(application, window);
    verifyFreshAuthorization(application, window);
    verifyNarrowerMapping(application, window);
}
