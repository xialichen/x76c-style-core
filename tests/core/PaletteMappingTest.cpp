#include <x76c/style/Color.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeSnapshot.h>

#include "PaletteMappingSamples.h"

#include <QBrush>
#include <QColor>
#include <QGradient>
#include <QImage>
#include <QLinearGradient>
#include <QPalette>
#include <QPointF>
#include <QRgba64>
#include <QTransform>

#include <type_traits>
#include <utility>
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
using namespace x76c::style::tests::samples;

// 空花括号不能把缺失的组或角色静默初始化为枚举值 0。
template <typename Entry, typename = void> constexpr bool ACCEPTS_EMPTY_GROUP = false;
template <typename Entry>
constexpr bool ACCEPTS_EMPTY_GROUP<Entry, std::void_t<decltype(Entry(ACCENT, {}, QPalette::Highlight))>> = true;

template <typename Entry, typename = void> constexpr bool ACCEPTS_EMPTY_ROLE = false;
template <typename Entry>
constexpr bool ACCEPTS_EMPTY_ROLE<Entry, std::void_t<decltype(Entry(ACCENT, QPalette::Active, {}))>> = true;

static_assert(!ACCEPTS_EMPTY_GROUP<PaletteMappingEntry>);
static_assert(!ACCEPTS_EMPTY_ROLE<PaletteMappingEntry>);
static_assert(!std::is_default_constructible_v<PaletteMappingEntry>);
static_assert(!std::is_constructible_v<PaletteMappingEntry, TokenId, QPalette::ColorRole>);
static_assert(!std::is_constructible_v<PaletteMappingEntry, TokenId, QPalette::ColorGroup>);
static_assert(
    !std::is_constructible_v<PaletteMappingEntry, TokenId, std::vector<QPalette::ColorGroup>, QPalette::ColorRole>);

template <typename... Args>
auto canGenerate(int) -> decltype(generatePalette(std::declval<Args>()...), std::true_type{});
template <typename... Args> std::false_type canGenerate(...);

static_assert(!decltype(canGenerate<ThemeSnapshot, QPalette>(0))::value);
static_assert(!decltype(canGenerate<std::vector<PaletteMappingEntry>, QPalette>(0))::value);
static_assert(!std::is_default_constructible_v<ThemeSnapshot>);

ThemeSnapshot forest()
{
    const TypeId color = builtIn(QStringLiteral("Color"));
    return ThemePreparation::prepareDeclarations(
               {{X76C_TOKEN_ID("Accent"), TokenDefinition::literal(QStringLiteral("#800080"))},
                {RADIUS, TokenDefinition::literal(6, builtIn(QStringLiteral("Dimension")))},
                {ACCENT, TokenDefinition::literal(QStringLiteral("#800080"), color)},
                {X76C_TOKEN_ID("window.text"), TokenDefinition::literal(QStringLiteral("#00ff00"), color)},
                {X76C_TOKEN_ID("window.background"), TokenDefinition::literal(QStringLiteral("#ff0000"), color)},
                {X76C_TOKEN_ID("selection.text"), TokenDefinition::literal(QStringLiteral("#ffffff"), color)}})
        .snapshot()
        .value();
}

template <typename T> void checkLevels(const T &actual, QRgba64 expected)
{
    CHECK(actual.red() == expected.red());
    CHECK(actual.green() == expected.green());
    CHECK(actual.blue() == expected.blue());
    CHECK(actual.alpha() == expected.alpha());
}

void checkHighlight(const ThemeSnapshot &snapshot, QRgba64 expected, const QPalette &input = lightPalette())
{
    checkLevels(snapshot.designValue(ACCENT).value().asColor().value(), expected);
    const PaletteMappingEntry mapping(ACCENT, QPalette::Active, QPalette::Highlight);
    const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
    CHECK(preview.hasValue());
    const QBrush brush = preview.value().brush(QPalette::Active, QPalette::Highlight);
    CHECK(brush.style() == Qt::SolidPattern);
    checkLevels(brush.color().rgba64(), expected);
}

void previewFullPrecision()
{
    const QRgba64 levels = QRgba64::fromRgba64(12345, 23456, 34567, 45678);
    checkHighlight(accentSnapshot16(levels), levels);
}

void distinguishAdjacentLevels()
{
    const ThemeSnapshot baseline = accentSnapshot16(MID_LEVELS);
    for (const QRgba64 levels : ADJACENT_LEVELS)
    {
        checkHighlight(baseline, MID_LEVELS);
        checkHighlight(accentSnapshot16(levels), levels);
    }
}

void distinguishAlphaInputs()
{
    checkHighlight(accentSnapshot(ColorInput<long double>{1, 0, 0, 0.5}), QRgba64::fromRgba64(65535, 0, 0, 32768));
    checkHighlight(accentSnapshot(ColorInput<ColorInteger>{255, 0, 0, 128}), QRgba64::fromRgba64(65535, 0, 0, 32896));
}

void replaceBlueWithoutBlending()
{
    const ThemeSnapshot red = accentSnapshot(ColorInput<long double>{1, 0, 0, 0.5});
    for (const Qt::GlobalColor background : {Qt::black, Qt::white})
    {
        QPalette input = lightPalette();
        input.setColor(QPalette::Active, QPalette::Window, background);
        input.setColor(QPalette::Active, QPalette::Base, background);
        checkHighlight(red, QRgba64::fromRgba64(65535, 0, 0, 32768), input);
        CHECK(input.color(QPalette::Active, QPalette::Highlight) == QColor(Qt::blue));
    }
}

void preserveTransparentSolidColors()
{
    checkHighlight(accentSnapshot(ColorInput<ColorInteger>{255, 0, 0, 0}), TRANSPARENT_RED);
    checkHighlight(accentSnapshot(ColorInput<ColorInteger>{0, 0, 255, 0}), TRANSPARENT_BLUE);
}

void previewHighlightRanges()
{
    const ThemeSnapshot snapshot = selectionSnapshot();
    for (const HighlightCase &sample : highlightCases())
    {
        const QPalette input = lightPalette();
        const Result<QPalette> result = generatePalette(snapshot, sample.m_mapping, input);
        QPalette expected = lightPalette();
        expected.setColor(QPalette::Active, QPalette::Highlight, sample.m_active);
        expected.setColor(QPalette::Inactive, QPalette::Highlight, sample.m_inactive);
        expected.setColor(QPalette::Disabled, QPalette::Highlight, sample.m_disabled);
        CHECK(result.hasValue() && result.value() == expected);
        CHECK(input == lightPalette());
    }
}

void previewActiveHighlight()
{
    const ThemeSnapshot snapshot = forest();
    const PaletteMappingEntry mapping(ACCENT, QPalette::Active, QPalette::Highlight);
    const QPalette input = lightPalette();
    const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
    CHECK(preview.hasValue());
    QPalette expected = lightPalette();
    expected.setBrush(QPalette::Active, QPalette::Highlight, QBrush(QColor(128, 0, 128)));
    CHECK(preview.value() == expected);
    CHECK(input == lightPalette());
    CHECK(mapping.m_source == ACCENT && mapping.m_group == QPalette::Active && mapping.m_role == QPalette::Highlight);
    CHECK(ThemeChangeSet::compare(forest(), snapshot).isEmpty());
}

void replaceEntireHighlightBrush()
{
    const ThemeSnapshot snapshot = selectionSnapshot();
    const PaletteMappingEntry mapping(ACCENT, QPalette::Active, QPalette::Highlight);
    for (const QBrush &original : highlightBrushes())
    {
        QPalette input = lightPalette();
        input.setBrush(QPalette::Active, QPalette::Highlight, original);
        const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
        CHECK(preview.hasValue());
        const QBrush brush = preview.value().brush(QPalette::Active, QPalette::Highlight);
        CHECK(brush.style() == Qt::SolidPattern);
        CHECK(brush.color() == QColor(128, 0, 128));
        CHECK(brush.transform().isIdentity());
        CHECK(input.brush(QPalette::Active, QPalette::Highlight) == original);
    }
}

void replaceGradientWithTransparentRed()
{
    QPalette input = lightPalette();
    input.setBrush(QPalette::Active, QPalette::Highlight, blueGradient());
    checkHighlight(accentSnapshot16(TRANSPARENT_RED), TRANSPARENT_RED, input);
}

void preserveWindowGradient()
{
    const QPalette input = texturedPalette();
    const PaletteMappingEntry mapping(ACCENT, QPalette::Active, QPalette::Highlight);
    const Result<QPalette> preview = generatePalette(selectionSnapshot(), mapping, input);
    CHECK(preview.hasValue());
    const QBrush window = preview.value().brush(QPalette::Active, QPalette::Window);
    CHECK(window.style() == Qt::LinearGradientPattern);
    CHECK(window.transform() == QTransform::fromScale(2, 3));
    const QGradient *gradient = window.gradient();
    CHECK(gradient && gradient->type() == QGradient::LinearGradient);
    CHECK(gradient->spread() == QGradient::ReflectSpread);
    CHECK(gradient->coordinateMode() == QGradient::ObjectBoundingMode);
    const QGradientStops stops = {{0, QColor(180, 220, 255)}, {0.35, Qt::blue}, {1, Qt::darkBlue}};
    CHECK(gradient->stops() == stops);
    QLinearGradient linear;
    static_cast<QGradient &>(linear) = *gradient;
    CHECK(linear.start() == QPointF(0.1, 0.2));
    CHECK(linear.finalStop() == QPointF(0.9, 0.8));
}

void checkTile(const QBrush &brush, const QColor &accent)
{
    CHECK(brush.style() == Qt::TexturePattern);
    CHECK(brush.transform() == QTransform::fromTranslate(3, 5));
    const QImage tile = brush.textureImage();
    CHECK(tile.width() == 2 && tile.height() == 2);
    CHECK(tile.pixelColor(0, 0) == QColor(Qt::white));
    CHECK(tile.pixelColor(1, 1) == QColor(Qt::white));
    CHECK(tile.pixelColor(0, 1) == accent);
    CHECK(tile.pixelColor(1, 0) == QColor(10, 20, 30, 128));
}

void preserveUnmappedSelectionAndButton()
{
    const QPalette input = texturedPalette();
    const PaletteMappingEntry mapping(ACCENT, QPalette::Active, QPalette::Highlight);
    const Result<QPalette> preview = generatePalette(selectionSnapshot(), mapping, input);
    CHECK(preview.hasValue());
    const QPalette &candidate = preview.value();
    CHECK(candidate.brush(QPalette::Active, QPalette::Highlight) == QBrush(QColor(128, 0, 128)));
    checkTile(candidate.brush(QPalette::Active, QPalette::Button), Qt::green);
    checkTile(candidate.brush(QPalette::Inactive, QPalette::Highlight), Qt::red);
    const QBrush disabled = candidate.brush(QPalette::Disabled, QPalette::Highlight);
    CHECK(disabled.style() == Qt::DiagCrossPattern);
    CHECK(disabled.color() == QColor(Qt::blue));
    CHECK(candidate.brush(QPalette::Active, QPalette::HighlightedText) == QBrush(QColor(129, 0, 128)));
}

void preserveUnmappedPlaceholder()
{
    const QPalette input = lightPalette();
    for (const QPalette::ColorRole role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
    {
        const PaletteMappingEntry mapping(ACCENT, QPalette::Active, role);
        const Result<QPalette> preview = generatePalette(selectionSnapshot(), mapping, input);
        CHECK(preview.hasValue());
        CHECK(preview.value().brush(QPalette::Active, role) == QBrush(QColor(128, 0, 128)));
        CHECK(preview.value().brush(QPalette::Active, QPalette::PlaceholderText) ==
              input.brush(QPalette::Active, QPalette::PlaceholderText));
        CHECK(preview.value().isBrushSet(QPalette::Active, QPalette::PlaceholderText) ==
              input.isBrushSet(QPalette::Active, QPalette::PlaceholderText));
    }
}

void respectExplicitPlaceholder()
{
    QPalette input = lightPalette();
    input.setBrush(QPalette::Active, QPalette::PlaceholderText, tileBrush(Qt::green));
    const PaletteMappingEntry text(ACCENT, QPalette::Active, QPalette::Text);
    const PaletteMappingEntry placeholder(INACTIVE_SELECTION, QPalette::Active, QPalette::PlaceholderText);
    const ThemeSnapshot snapshot = selectionSnapshot();
    const Result<QPalette> single = generatePalette(snapshot, text, input);
    CHECK(single.hasValue());
    checkTile(single.value().brush(QPalette::Active, QPalette::PlaceholderText), Qt::green);
    const Result<QPalette> both = generatePalette(snapshot, {placeholder, text}, input);
    CHECK(both.hasValue());
    CHECK(both.value().brush(QPalette::Active, QPalette::PlaceholderText) == QBrush(Qt::green));
    CHECK(both.value().brush(QPalette::Active, QPalette::Text) == QBrush(QColor(128, 0, 128)));
}

void previewExplicitTextColor()
{
    const QPalette input = lightPalette();
    const PaletteMappingEntry mapping(X76C_TOKEN_ID("selection.text"), QPalette::Active, QPalette::HighlightedText);
    const Result<QPalette> preview = generatePalette(forest(), mapping, input);
    QPalette expected = input;
    expected.setColor(QPalette::Active, QPalette::HighlightedText, Qt::white);
    CHECK(preview.hasValue() && preview.value() == expected);
}

void reuseMappingWithDifferentInputs()
{
    const ThemeSnapshot snapshot = forest();
    const PaletteMappingEntry mapping(ACCENT, QPalette::Active, QPalette::Highlight);
    const QPalette light = lightPalette();
    QPalette dark = light;
    dark.setColor(QPalette::Active, QPalette::WindowText, Qt::white);
    dark.setColor(QPalette::Active, QPalette::Window, Qt::darkGray);
    const QPalette originalDark = dark;
    const Result<QPalette> first = generatePalette(snapshot, mapping, light);
    const Result<QPalette> second = generatePalette(snapshot, mapping, dark);
    QPalette expected = originalDark;
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    CHECK(second.hasValue() && second.value() == expected);
    CHECK(dark == originalDark);
    expected.setColor(QPalette::Active, QPalette::WindowText, Qt::black);
    expected.setColor(QPalette::Active, QPalette::Window, Qt::white);
    CHECK(first.hasValue() && first.value() == expected);
}

template <typename T> T argument(const Diagnostic &report, const QString &name)
{
    const DiagnosticArgumentValue *value = report.arguments().find(name);
    CHECK(value && value->getIf<T>());
    return *value->getIf<T>();
}

Diagnostic checkRejection(const Result<QPalette> &result, const DiagnosticId &reason, const PaletteMappingEntry &target)
{
    CHECK(!result.hasValue() && result.failureReason());
    const Diagnostic &report = *result.failureReason();
    CHECK(report.id() == reason);
    CHECK(argument<QString>(report, QStringLiteral("tokenId")) == target.m_source.toString());
    CHECK(argument<qint64>(report, QStringLiteral("group")) == target.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == target.m_role);
    return report;
}

void rejectBatchWithoutStrippingTexture()
{
    const QPalette input = texturedPalette();
    const PaletteMappingEntry invalid(RADIUS, QPalette::Inactive, QPalette::Highlight);
    const PaletteMappingEntry button(ACCENT, QPalette::Active, QPalette::Button);
    checkRejection(generatePalette(forest(), {button, invalid}, input), PaletteDiagnostics::typeMismatch(), invalid);
    checkTile(input.brush(QPalette::Active, QPalette::Button), Qt::green);
    checkTile(input.brush(QPalette::Inactive, QPalette::Highlight), Qt::red);
}

void previewSelectionAsAWhole()
{
    const ThemeSnapshot snapshot = forest();
    const QPalette input = lightPalette();
    const TokenId missing = X76C_TOKEN_ID("selection.foreground");
    std::vector<PaletteMappingEntry> mapping{{ACCENT, QPalette::Active, QPalette::Highlight},
                                             {missing, QPalette::Active, QPalette::HighlightedText}};
    for (const TokenId &source : {missing, RADIUS})
    {
        mapping.back().m_source = source;
        for (int order = 0; order < 2; ++order)
        {
            const Result<QPalette> result = generatePalette(snapshot, mapping, input);
            const DiagnosticId reason =
                source == missing ? PaletteDiagnostics::missingValue() : PaletteDiagnostics::typeMismatch();
            checkRejection(result, reason, {source, QPalette::Active, QPalette::HighlightedText});
            CHECK(input == lightPalette());
            std::swap(mapping.front(), mapping.back());
        }
    }
    mapping.back().m_source = X76C_TOKEN_ID("selection.text");
    const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
    QPalette expected = lightPalette();
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    expected.setColor(QPalette::Active, QPalette::HighlightedText, Qt::white);
    CHECK(preview.hasValue() && preview.value() == expected);
    CHECK(input == lightPalette());
    CHECK(ThemeChangeSet::compare(forest(), snapshot).isEmpty());
}

Diagnostic rejected(const TokenId &source, QPalette::ColorGroup group, QPalette::ColorRole role)
{
    const ThemeSnapshot snapshot = forest();
    const PaletteMappingEntry mapping(source, group, role);
    const QPalette input = lightPalette();
    const Result<QPalette> result = generatePalette(snapshot, mapping, input);
    CHECK(!result.hasValue() && result.failureReason());
    const Diagnostic &report = *result.failureReason();
    CHECK(report.severity() == DiagnosticSeverity::Error);
    CHECK(report.id().domain() == QStringLiteral("x76c.style.palette"));
    CHECK(argument<QString>(report, QStringLiteral("tokenId")) == source.toString());
    CHECK(argument<qint64>(report, QStringLiteral("group")) == group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == role);
    CHECK(input == lightPalette());
    CHECK(mapping.m_source == source && mapping.m_group == group && mapping.m_role == role);
    CHECK(ThemeChangeSet::compare(forest(), snapshot).isEmpty());
    return report;
}

void missingSource()
{
    const Diagnostic report =
        rejected(X76C_TOKEN_ID("selection.foreground"), QPalette::Active, QPalette::HighlightedText);
    CHECK(report.id().code() == QStringLiteral("MissingValue"));
    CHECK(!report.arguments().find(QStringLiteral("actualLocalName")));
}

void dimensionIsNotAColor()
{
    const Diagnostic report = rejected(RADIUS, QPalette::Active, QPalette::HighlightedText);
    CHECK(report.id().code() == QStringLiteral("TypeMismatch"));
    CHECK(argument<QString>(report, QStringLiteral("expectedNamespace")) == QStringLiteral("x76c.style"));
    CHECK(argument<QString>(report, QStringLiteral("expectedLocalName")) == QStringLiteral("Color"));
    CHECK(argument<QString>(report, QStringLiteral("actualNamespace")) == QStringLiteral("x76c.style"));
    CHECK(argument<QString>(report, QStringLiteral("actualLocalName")) == QStringLiteral("Dimension"));
}

void nativeTextIsNotParsedAsColor()
{
    const Diagnostic report = rejected(X76C_TOKEN_ID("Accent"), QPalette::Inactive, QPalette::Highlight);
    CHECK(report.id() == PaletteDiagnostics::typeMismatch());
    CHECK(argument<QString>(report, QStringLiteral("expectedLocalName")) == QStringLiteral("Color"));
    CHECK(!report.arguments().find(QStringLiteral("actualNamespace")));
    CHECK(!report.arguments().find(QStringLiteral("actualLocalName")));
}

void explicitEmptyMappingPreservesInput()
{
    const ThemeSnapshot empty = ThemePreparation::prepareDeclarations({}).snapshot().value();
    CHECK(empty.isEmpty());
    QPalette input = lightPalette();
    input.setCurrentColorGroup(QPalette::Inactive);
    input.setBrush(QPalette::Disabled, QPalette::Button, QBrush(Qt::cyan, Qt::Dense3Pattern));
    const QPalette original = input;
    for (const ThemeSnapshot &snapshot : {forest(), empty})
    {
        const Result<QPalette> result = generatePalette(snapshot, std::vector<PaletteMappingEntry>{}, input);
        CHECK(result.hasValue() && result.value() == original);
        CHECK(result.value().currentColorGroup() == QPalette::Inactive);
        CHECK(input == original && input.currentColorGroup() == QPalette::Inactive);
    }
}

void rejectIncompleteTargetInBatch()
{
    const QPalette input = lightPalette();
    const PaletteMappingEntry text(X76C_TOKEN_ID("selection.text"), QPalette::Active, QPalette::HighlightedText);
    for (const PaletteMappingEntry &invalid : {PaletteMappingEntry(ACCENT, QPalette::Current, QPalette::Highlight),
                                               PaletteMappingEntry(ACCENT, QPalette::NColorGroups, QPalette::Highlight),
                                               PaletteMappingEntry(ACCENT, QPalette::Active, QPalette::NoRole)})
    {
        const Result<QPalette> result = generatePalette(forest(), {text, invalid}, input);
        checkRejection(result, PaletteDiagnostics::invalidTarget(), invalid);
        CHECK(input == lightPalette());
    }
}

void rejectConflictingSources()
{
    const QPalette input = lightPalette();
    const std::vector<PaletteMappingEntry> mapping{
        {ACCENT, QPalette::Active, QPalette::Highlight},
        {X76C_TOKEN_ID("selection.text"), QPalette::Active, QPalette::Highlight}};
    const Result<QPalette> result = generatePalette(forest(), mapping, input);
    CHECK(!result.hasValue() && result.failureReason());
    const Diagnostic &report = *result.failureReason();
    CHECK(report.id().domain() == QStringLiteral("x76c.style.palette"));
    CHECK(report.id().code() == QStringLiteral("SourceConflict"));
    CHECK(argument<QString>(report, QStringLiteral("tokenId")) == QStringLiteral("accent"));
    CHECK(argument<QString>(report, QStringLiteral("otherTokenId")) == QStringLiteral("selection.text"));
    CHECK(argument<qint64>(report, QStringLiteral("group")) == QPalette::Active);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == QPalette::Highlight);
    CHECK(input == lightPalette());
}

void checkConflict(const ThemeSnapshot &snapshot,
                   const std::vector<PaletteMappingEntry> &mapping,
                   const PaletteMappingEntry &first,
                   const TokenId &other)
{
    const QPalette input = lightPalette();
    const Diagnostic report =
        checkRejection(generatePalette(snapshot, mapping, input), PaletteDiagnostics::sourceConflict(), first);
    CHECK(argument<QString>(report, QStringLiteral("otherTokenId")) == other.toString());
    CHECK(input == lightPalette());
}

void rejectHighlightConflicts()
{
    for (const HighlightConflict &sample : highlightConflicts())
    {
        checkConflict(sample.m_snapshot, sample.m_mapping, sample.m_first, sample.m_other);
    }
}

void conflictPrecedesMissingValue()
{
    const PaletteMappingEntry accent(ACCENT, QPalette::Inactive, QPalette::Highlight);
    const PaletteMappingEntry missing(INACTIVE_SELECTION, QPalette::Inactive, QPalette::Highlight);
    checkConflict(forest(), {accent, missing}, accent, missing.m_source);
    checkConflict(forest(), {missing, accent}, accent, missing.m_source);
}

void rejectUnavailableRepeatedSource()
{
    const QPalette input = lightPalette();
    for (const TokenId &source : {INACTIVE_SELECTION, RADIUS})
    {
        const PaletteMappingEntry entry(source, QPalette::Inactive, QPalette::Highlight);
        const DiagnosticId reason =
            source == RADIUS ? PaletteDiagnostics::typeMismatch() : PaletteDiagnostics::missingValue();
        checkRejection(generatePalette(forest(), {entry, entry}, input), reason, entry);
        CHECK(input == lightPalette());
    }
}

void rejectNonConcreteTargets()
{
    for (const QPalette::ColorGroup group : {QPalette::Current, QPalette::All, QPalette::NColorGroups})
    {
        const Diagnostic report = rejected(ACCENT, group, QPalette::Highlight);
        CHECK(report.id().code() == QStringLiteral("InvalidTarget"));
    }
    for (const QPalette::ColorRole role : {QPalette::NoRole, QPalette::NColorRoles})
    {
        const Diagnostic report = rejected(ACCENT, QPalette::Active, role);
        CHECK(report.id().code() == QStringLiteral("InvalidTarget"));
    }
}
} // namespace

int main()
{
    previewSelectionAsAWhole();
    previewActiveHighlight();
    previewHighlightRanges();
    previewFullPrecision();
    distinguishAdjacentLevels();
    distinguishAlphaInputs();
    replaceBlueWithoutBlending();
    preserveTransparentSolidColors();
    replaceEntireHighlightBrush();
    replaceGradientWithTransparentRed();
    preserveWindowGradient();
    preserveUnmappedSelectionAndButton();
    preserveUnmappedPlaceholder();
    respectExplicitPlaceholder();
    rejectBatchWithoutStrippingTexture();
    previewExplicitTextColor();
    reuseMappingWithDifferentInputs();
    missingSource();
    dimensionIsNotAColor();
    nativeTextIsNotParsedAsColor();
    rejectNonConcreteTargets();
    explicitEmptyMappingPreservesInput();
    rejectIncompleteTargetInBatch();
    rejectConflictingSources();
    rejectHighlightConflicts();
    conflictPrecedesMissingValue();
    rejectUnavailableRepeatedSource();
}
