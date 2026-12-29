#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemeChangeSet.h>

#include "ChangeSetSamples.h"

#include <QBrush>
#include <QColor>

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

QPalette lightPalette()
{
    QPalette input;
    input.setColor(QPalette::Active, QPalette::WindowText, Qt::black);
    input.setColor(QPalette::Active, QPalette::Window, Qt::white);
    input.setColor(QPalette::Active, QPalette::Highlight, Qt::blue);
    input.setColor(QPalette::Inactive, QPalette::Highlight, Qt::gray);
    input.setColor(QPalette::Disabled, QPalette::Highlight, Qt::darkGray);
    input.setColor(QPalette::Active, QPalette::HighlightedText, Qt::yellow);
    return input;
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
    previewActiveHighlight();
    previewExplicitTextColor();
    reuseMappingWithDifferentInputs();
    missingSource();
    dimensionIsNotAColor();
    nativeTextIsNotParsedAsColor();
    rejectNonConcreteTargets();
}
