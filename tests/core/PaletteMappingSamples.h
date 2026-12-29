#ifndef X76C_TESTS_PALETTEMAPPINGSAMPLES_H
#define X76C_TESTS_PALETTEMAPPINGSAMPLES_H

#include "ChangeSetSamples.h"

#include <x76c/style/Color.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>

#include <QBrush>
#include <QColor>
#include <QGradient>
#include <QImage>
#include <QLinearGradient>
#include <QPalette>
#include <QRgba64>
#include <QString>
#include <QTransform>

#include <cstddef>
#include <vector>

namespace x76c::style::tests::samples
{
inline QPalette lightPalette()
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

inline QBrush blueGradient()
{
    QLinearGradient gradient(0.1, 0.2, 0.9, 0.8);
    gradient.setColorAt(0, QColor(180, 220, 255));
    gradient.setColorAt(0.35, Qt::blue);
    gradient.setColorAt(1, Qt::darkBlue);
    gradient.setSpread(QGradient::ReflectSpread);
    gradient.setCoordinateMode(QGradient::ObjectBoundingMode);
    QBrush brush(gradient);
    brush.setTransform(QTransform::fromScale(2, 3));
    return brush;
}

inline QBrush tileBrush(const QColor &accent)
{
    QImage tile(2, 2, QImage::Format_ARGB32);
    tile.fill(Qt::white);
    tile.setPixelColor(0, 1, accent);
    tile.setPixelColor(1, 0, QColor(10, 20, 30, 128));
    QBrush brush(tile);
    brush.setTransform(QTransform::fromTranslate(3, 5));
    return brush;
}

inline QPalette texturedPalette()
{
    QPalette input = lightPalette();
    input.setBrush(QPalette::Active, QPalette::Window, blueGradient());
    input.setBrush(QPalette::Active, QPalette::Button, tileBrush(Qt::green));
    input.setBrush(QPalette::Inactive, QPalette::Highlight, tileBrush(Qt::red));
    QBrush disabled(Qt::blue, Qt::DiagCrossPattern);
    disabled.setTransform(QTransform::fromScale(4, 2));
    input.setBrush(QPalette::Disabled, QPalette::Highlight, disabled);
    input.setColor(QPalette::Active, QPalette::HighlightedText, QColor(129, 0, 128));
    return input;
}

inline std::vector<QBrush> highlightBrushes()
{
    return {QBrush(Qt::blue),
            blueGradient(),
            tileBrush(Qt::red),
            QBrush(Qt::blue, Qt::DiagCrossPattern),
            QBrush(Qt::NoBrush)};
}

inline const TokenId INACTIVE_SELECTION = X76C_TOKEN_ID("selection.inactive");
inline const TokenId DISABLED_SELECTION = X76C_TOKEN_ID("selection.disabled");

inline TokenDefinition selectionColor(const QString &color)
{
    return TokenDefinition::literal(color, builtIn(QStringLiteral("Color")));
}

inline ThemeSnapshot selectionSnapshot(const TokenDefinition &inactive = selectionColor(QStringLiteral("#00ff00")))
{
    return ThemePreparation::prepareDeclarations(
               {{ACCENT, selectionColor(QStringLiteral("#800080"))},
                {INACTIVE_SELECTION, inactive},
                {X76C_TOKEN_ID("selection.same"), selectionColor(QColor(Qt::gray).name())},
                {DISABLED_SELECTION, selectionColor(QStringLiteral("#ff0000"))}})
        .snapshot()
        .value();
}

template <typename T> ThemeSnapshot accentSnapshot(const T &input)
{
    return ThemePreparation::prepareDeclarations(
               {{ACCENT, TokenDefinition::literal(input, builtIn(QStringLiteral("Color")))}})
        .snapshot()
        .value();
}

inline ThemeSnapshot accentSnapshot16(QRgba64 levels)
{
    const Result<Color> color = Color::from16Bit({levels.red(), levels.green(), levels.blue(), levels.alpha()});
    return accentSnapshot(color.value());
}

inline constexpr QRgba64 PRECISE_LEVELS = QRgba64::fromRgba64(12345, 23456, 34567, 45678);
inline const ColorInput<long double> HALF_RED{1, 0, 0, 0.5};
inline const ColorInput<ColorInteger> RED_ALPHA_128{255, 0, 0, 128};
inline const ColorInput<ColorInteger> CLEAR_RED_INPUT{255, 0, 0, 0};
inline const ColorInput<ColorInteger> CLEAR_BLUE_INPUT{0, 0, 255, 0};

inline constexpr QRgba64 MID_LEVELS = QRgba64::fromRgba64(32896, 32896, 32896, 32896);
inline constexpr QRgba64 ADJACENT_LEVELS[] = {QRgba64::fromRgba64(32897, 32896, 32896, 32896),
                                              QRgba64::fromRgba64(32896, 32897, 32896, 32896),
                                              QRgba64::fromRgba64(32896, 32896, 32897, 32896),
                                              QRgba64::fromRgba64(32896, 32896, 32896, 32897)};

inline constexpr QRgba64 TRANSPARENT_RED = QRgba64::fromRgba64(65535, 0, 0, 0);
inline constexpr QRgba64 TRANSPARENT_BLUE = QRgba64::fromRgba64(0, 0, 65535, 0);

struct HighlightCase
{
    std::vector<PaletteMappingEntry> m_mapping;
    QColor m_active;
    QColor m_inactive;
    QColor m_disabled;
    std::size_t m_targetCount;
};

inline std::vector<HighlightCase> highlightCases()
{
    const PaletteMappingEntry active(ACCENT, QPalette::Active, QPalette::Highlight);
    const PaletteMappingEntry inactive(ACCENT, QPalette::Inactive, QPalette::Highlight);
    const PaletteMappingEntry disabled(ACCENT, QPalette::Disabled, QPalette::Highlight);
    const QColor purple(128, 0, 128);
    return {{{active}, purple, Qt::gray, Qt::darkGray, 1},
            {{active, inactive}, purple, purple, Qt::darkGray, 2},
            {{active, {X76C_TOKEN_ID("selection.same"), QPalette::Inactive, QPalette::Highlight}},
             purple,
             Qt::gray,
             Qt::darkGray,
             2},
            {{active, inactive, disabled}, purple, purple, purple, 3},
            {{active,
              {INACTIVE_SELECTION, QPalette::Inactive, QPalette::Highlight},
              {DISABLED_SELECTION, QPalette::Disabled, QPalette::Highlight}},
             purple,
             Qt::green,
             Qt::red,
             3},
            {{active, active}, purple, Qt::gray, Qt::darkGray, 1},
            {{active, inactive, inactive, disabled}, purple, purple, purple, 3},
            {{inactive, disabled, active, inactive}, purple, purple, purple, 3},
            {{active, inactive, disabled, active}, purple, purple, purple, 3}};
}

struct HighlightConflict
{
    ThemeSnapshot m_snapshot;
    std::vector<PaletteMappingEntry> m_mapping;
    PaletteMappingEntry m_first;
    TokenId m_other;
};

inline std::vector<HighlightConflict> highlightConflicts()
{
    const PaletteMappingEntry active(ACCENT, QPalette::Active, QPalette::Highlight);
    const PaletteMappingEntry inactive(ACCENT, QPalette::Inactive, QPalette::Highlight);
    const PaletteMappingEntry alternate(INACTIVE_SELECTION, QPalette::Inactive, QPalette::Highlight);
    const PaletteMappingEntry disabled(INACTIVE_SELECTION, QPalette::Disabled, QPalette::Highlight);
    const PaletteMappingEntry upper(X76C_TOKEN_ID("Accent"), QPalette::Active, QPalette::Highlight);
    const TokenDefinition purple = selectionColor(QStringLiteral("#800080"));
    const TokenId alias = X76C_TOKEN_ID("selection.alias");
    const ThemeSnapshot indirect =
        ThemePreparation::prepareDeclarations({{ACCENT, purple},
                                               {alias, TokenDefinition::reference(ACCENT)},
                                               {INACTIVE_SELECTION, TokenDefinition::reference(alias)}})
            .snapshot()
            .value();
    const ThemeSnapshot caseSensitive =
        ThemePreparation::prepareDeclarations({{ACCENT, purple}, {upper.m_source, purple}}).snapshot().value();
    const ThemeSnapshot distinct = selectionSnapshot();
    const PaletteMappingEntry third(DISABLED_SELECTION, QPalette::Inactive, QPalette::Highlight);
    return {
        {distinct, {inactive, alternate}, inactive, INACTIVE_SELECTION},
        {selectionSnapshot(purple), {inactive, alternate}, inactive, INACTIVE_SELECTION},
        {selectionSnapshot(TokenDefinition::reference(ACCENT)), {inactive, alternate}, inactive, INACTIVE_SELECTION},
        {indirect, {inactive, alternate}, inactive, INACTIVE_SELECTION},
        {caseSensitive, {active, upper}, upper, ACCENT},
        {distinct, {active, inactive, alternate, disabled}, inactive, INACTIVE_SELECTION},
        {distinct, {alternate, disabled, active, inactive}, inactive, INACTIVE_SELECTION},
        {distinct, {inactive, third, alternate}, inactive, DISABLED_SELECTION},
        {distinct, {alternate, third, inactive}, inactive, DISABLED_SELECTION}};
}
} // namespace x76c::style::tests::samples
#endif // X76C_TESTS_PALETTEMAPPINGSAMPLES_H
