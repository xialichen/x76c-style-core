#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Color.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <QtGlobal>

#include "AcrylicMaterial.h"

#include <functional>
#include <limits>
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

namespace
{
using namespace x76c::style;

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TypeId COLOR = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const TypeId DIMENSION = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
const TypeId DURATION = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration")));
using Composition = Result<EffectiveThemeDefinition>;

void invalidDimensionBeforeRetyping()
{
    const ThemeDefinition base = valid(ThemeDefinition::create(
        {{RADIUS, TokenDefinition::literal(std::numeric_limits<double>::quiet_NaN(), DIMENSION)}}));
    const ThemeLayer upper = valid(
        ThemeLayer::create({{RADIUS, TokenDefinition::literal(valid(Duration::fromMilliseconds(150)), DURATION)}}));
    const Composition result = EffectiveThemeDefinition::compose(base, {upper});
    CHECK(!result.valueOrNull() && result.failureReason());
    CHECK(result.failureReason()->id() == DimensionDiagnostics::nonFinite());
    CHECK(EffectiveThemeDefinition::compose(upper, {}).hasValue());
}

template <typename T> T argument(const Diagnostic &report, const QString &name)
{
    const DiagnosticArgumentValue *value = report.arguments().find(name);
    CHECK(value && value->getIf<T>());
    return *value->getIf<T>();
}

void selectedDuplicateDraft()
{
    const Color green = valid(Color::from8Bit({0, 255, 0}));
    const Color purple = valid(Color::from8Bit({128, 0, 128}));
    const Result<ThemeDefinition> base = ThemeDefinition::create({});
    const ThemeLayer::Entry entry{ACCENT, TokenDefinition::literal(green, COLOR)};
    const Result<ThemeLayer> brand = ThemeLayer::create({entry});
    const Result<ThemeLayer> draft = ThemeLayer::create({entry, entry});
    const Result<ThemeLayer> user = ThemeLayer::create({{ACCENT, TokenDefinition::literal(purple, COLOR)}});
    const EffectiveThemeDefinition mainTheme = valid(EffectiveThemeDefinition::compose(base, {brand}));
    CHECK(mainTheme.find(ACCENT).value().literalValue<Color>() == green);
    const Composition result = EffectiveThemeDefinition::compose(base, {brand, draft, user});
    CHECK(!result.valueOrNull() && result.failureReason());
    CHECK(result.failureReason()->id() == ThemeDiagnostics::duplicateToken());
    CHECK(ThemeDiagnostics::duplicateTokenDetails(*result.failureReason()) == ACCENT);
    CHECK(!ThemeDiagnostics::invalidInputDetails(*result.failureReason()));
    CHECK(result.diagnostics().size() == 2);
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(argument<QString>(report, QStringLiteral("tokenId")) == ACCENT.toString());
        if (&report != result.failureReason())
        {
            CHECK(argument<quint64>(report, QStringLiteral("inputIndex")) == 2);
        }
    }
    CHECK(valid(EffectiveThemeDefinition::compose(base, {brand, user})).find(ACCENT).value().literalValue<Color>() ==
          purple);
}

void repeatedNamesInOneInput()
{
    const ThemeLayer::Entry accent{ACCENT, TokenDefinition::literal(7)};
    const ThemeLayer::Entry radius{RADIUS, TokenDefinition::literal(8)};
    const Result<ThemeDefinition> input = ThemeDefinition::create({accent, accent, radius, radius});
    CHECK(!input.hasValue() && input.diagnostics().size() == 2);
    const Composition result = EffectiveThemeDefinition::compose(ThemeDefinition::create({}), {input});
    CHECK(!result.hasValue());
    bool foundAccent = false;
    bool foundRadius = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::invalidInput())
        {
            CHECK(argument<quint64>(report, QStringLiteral("inputIndex")) == 1);
            const QString token = argument<QString>(report, QStringLiteral("tokenId"));
            foundAccent |= token == ACCENT.toString();
            foundRadius |= token == RADIUS.toString();
        }
    }
    CHECK(foundAccent && foundRadius);
}

void multipleIssuesInRawLayer()
{
    const ThemeLayer::Entry accent{ACCENT, TokenDefinition::literal(7)};
    const ThemeLayer::Entry radius{RADIUS,
                                   TokenDefinition::literal(std::numeric_limits<double>::quiet_NaN(), DIMENSION)};
    const Composition rejected =
        EffectiveThemeDefinition::composeDeclarations({}, {{accent, accent, radius}, {accent}});
    CHECK(!rejected.hasValue());
    bool duplicate = false;
    bool badRadius = false;
    for (const Diagnostic &report : rejected.diagnostics())
    {
        if (const std::optional<ThemeDiagnostics::InvalidInputDetails> info =
                ThemeDiagnostics::invalidInputDetails(report))
        {
            CHECK(info->m_inputIndex == 1);
            duplicate |= info->m_tokenId == ACCENT && info->m_cause == ThemeDiagnostics::duplicateToken();
            badRadius |= info->m_tokenId == RADIUS && info->m_cause == DimensionDiagnostics::nonFinite();
        }
    }
    CHECK(duplicate && badRadius);
    const Composition fixed = EffectiveThemeDefinition::composeDeclarations({}, {{accent}});
    CHECK(fixed.hasValue() && fixed.value().find(ACCENT));
}

void independentFailures()
{
    const ThemeLayer::Entry entry{ACCENT, TokenDefinition::literal(1)};
    const Result<ThemeDefinition> base = ThemeDefinition::create({entry, entry});
    const TokenId border = X76C_TOKEN_ID("border.color");
    const Result<ThemeLayer> layer =
        ThemeLayer::create({{border, TokenDefinition::literal(QStringLiteral("not-a-color"), COLOR)},
                            {RADIUS, TokenDefinition::literal(std::numeric_limits<double>::infinity(), DURATION)}});
    const Composition result = EffectiveThemeDefinition::compose(base, {layer});
    CHECK(!result.valueOrNull() && result.failureReason()->id() == ThemeDiagnostics::duplicateToken());
    CHECK(result.diagnostics().size() == 6);
    bool duplicateFound = false;
    bool colorFound = false;
    bool durationFound = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() != ThemeDiagnostics::invalidInput())
        {
            continue;
        }
        const QString token = argument<QString>(report, QStringLiteral("tokenId"));
        const quint64 index = argument<quint64>(report, QStringLiteral("inputIndex"));
        if (token == ACCENT.toString())
        {
            CHECK(index == 0);
            duplicateFound = true;
            continue;
        }
        CHECK(index == 1 && argument<QString>(report, QStringLiteral("namespace")) == COLOR.nameSpace());
        const bool color = token == border.toString();
        CHECK(color || token == RADIUS.toString());
        CHECK(argument<QString>(report, QStringLiteral("localName")) == (color ? COLOR : DURATION).localName());
        const DiagnosticId cause = color ? TypeDiagnostics::invalidInput() : DurationDiagnostics::nonFinite();
        CHECK(argument<QString>(report, QStringLiteral("causeDomain")) == cause.domain());
        CHECK(argument<QString>(report, QStringLiteral("causeCode")) == cause.code());
        colorFound |= color;
        durationFound |= !color;
    }
    CHECK(duplicateFound && colorFound && durationFound);
}

template <typename T> Result<ThemeDefinition> literalInput(const TypeId &type, const T &raw)
{
    return ThemeDefinition::create({{ACCENT, TokenDefinition::literal(raw, type)}});
}

void rejects(const Result<DesignValue> &result, const DiagnosticId &reason)
{
    CHECK(!result.hasValue() && result.failureReason() && result.failureReason()->id() == reason);
}

void parseColorLiterals()
{
    const DesignType type = valid(TypeRegistry().find(COLOR));
    const auto check = [&type](const auto &raw, const Color &expected)
    {
        const Result<DesignValue> result = type.parseLiteral(TokenDefinition::literal(raw));
        CHECK(result.hasValue() && result.value().type().sameIdentity(type));
        CHECK(result.value().asColor() == expected);
    };
    check(QStringLiteral("#FFFFFF"), valid(Color::from8Bit({255, 255, 255, 255})));
    check(QStringLiteral("#8B5cf6"), valid(Color::from8Bit({139, 92, 246})));
    const Color exact = valid(Color::from16Bit({1, 2, 3, 0}));
    check(exact, exact);
    check(ColorInput<ColorInteger>{1, 2, 3, 4}, valid(Color::from16Bit({257, 514, 771, 1028})));
    check(ColorInput<long double>{0.5, 0, 1}, valid(Color::from16Bit({32768, 0, 65535})));
    check(ColorInput<ColorRatio>{{ColorRatio{1, 65535}}, {ColorRatio{0, 1}}, {ColorRatio{1, 1}}},
          valid(Color::from16Bit({1, 0, 65535})));
    for (const QString &text : {QStringLiteral("white"), QStringLiteral("#FFF"), QStringLiteral("#12+456")})
    {
        rejects(type.parseLiteral(TokenDefinition::literal(text)), TypeDiagnostics::invalidInput());
    }
    rejects(type.parseLiteral(TokenDefinition::literal(ColorInput<ColorInteger>{256, 0, 0})),
            ColorDiagnostics::invalidComponent());
    rejects(type.parseLiteral(TokenDefinition::reference(ACCENT, COLOR)), TypeDiagnostics::invalidInput());
}

void parseQuantityLiterals()
{
    const DesignType dimension = valid(TypeRegistry().find(DIMENSION));
    const DesignType duration = valid(TypeRegistry().find(DURATION));
    const TokenDefinition raw = TokenDefinition::literal(8, DURATION);
    const Dimension length = valid(Dimension::fromPixels(8));
    const Duration interval = valid(Duration::fromMilliseconds(150));
    const Result<DesignValue> pixels = dimension.parseLiteral(raw);
    CHECK(pixels.hasValue() && pixels.value().type().sameIdentity(dimension) && pixels.value().asDimension() == length);
    CHECK(raw.literalValue<int>() == 8 && raw.declaredType() == DURATION);
    CHECK(valid(dimension.parseLiteral(TokenDefinition::literal(length))) == pixels.value());
    const Result<DesignValue> time = duration.parseLiteral(TokenDefinition::literal(150));
    CHECK(time.hasValue() && time.value().type().sameIdentity(duration) && time.value().asDuration() == interval);
    CHECK(valid(duration.parseLiteral(TokenDefinition::literal(interval))) == time.value());
    const auto checkPixels = [&dimension](const auto &input, double expected)
    {
        const DesignValue value = valid(dimension.parseLiteral(TokenDefinition::literal(input)));
        CHECK(value.asDimension() == valid(Dimension::fromPixels(expected)));
    };
    const auto checkMilliseconds = [&duration](const auto &input, double expected)
    {
        const DesignValue value = valid(duration.parseLiteral(TokenDefinition::literal(input)));
        CHECK(value.asDuration() == valid(Duration::fromMilliseconds(expected)));
    };
    checkMilliseconds(-1.25, -1.25);
    checkPixels(BinaryInput{1, -1074}, std::numeric_limits<double>::denorm_min());
    checkPixels(9007199254740995ULL, 9007199254740996.0);
    checkMilliseconds((std::numeric_limits<qint64>::min)(), -0x1p63);
    rejects(duration.parseLiteral(TokenDefinition::literal(BinaryInput{1, -1075})),
            DurationDiagnostics::roundsToZero());
    rejects(dimension.parseLiteral(TokenDefinition::literal(std::numeric_limits<double>::infinity())),
            DimensionDiagnostics::nonFinite());
    rejects(duration.parseLiteral(TokenDefinition::literal(length)), TypeDiagnostics::invalidInput());
    rejects(dimension.parseLiteral(TokenDefinition::literal(true)), TypeDiagnostics::invalidInput());
    rejects(duration.parseLiteral(TokenDefinition::literal(1.0F)), TypeDiagnostics::invalidInput());
    rejects(dimension.parseLiteral(TokenDefinition::reference(RADIUS)), TypeDiagnostics::invalidInput());
}

void nativeLiterals()
{
    const auto accept = [](const TypeId &type, const auto &raw)
    {
        const Result<ThemeDefinition> input = literalInput(type, raw);
        const EffectiveThemeDefinition effective = valid(EffectiveThemeDefinition::compose(input));
        CHECK(effective.find(ACCENT).value().storageType() == typeid(raw));
    };
    const auto reject = [](const TypeId &type, const auto &raw, const DiagnosticId &expected)
    {
        const Result<ThemeDefinition> input = literalInput(type, raw);
        const Composition result = EffectiveThemeDefinition::compose(input);
        CHECK(!result.hasValue() && result.failureReason()->id() == expected);
    };
    const Dimension length = valid(Dimension::fromPixels(-1.5));
    accept(DIMENSION, length);
    accept(DIMENSION, std::numeric_limits<quint64>::max());
    accept(DURATION, -12.25);
    accept(DURATION, BinaryInput{1, -1074});
    reject(DURATION, BinaryInput{1, -1075}, DurationDiagnostics::roundsToZero());
    reject(DIMENSION, BinaryInput{1, 1024}, DimensionDiagnostics::outOfRange());
    reject(DURATION, length, TypeDiagnostics::invalidInput());
    reject(DIMENSION, true, TypeDiagnostics::invalidInput());
    reject(DIMENSION, QStringLiteral("6mm"), TypeDiagnostics::invalidInput());
    reject(DURATION, QStringLiteral("150"), TypeDiagnostics::invalidInput());
    accept(COLOR, QStringLiteral("#8B5cf6"));
    accept(COLOR, valid(Color::from16Bit({65535, 0, 0})));
    accept(COLOR, ColorInput<ColorInteger>{0, 255, 0});
    accept(COLOR, ColorInput<long double>{0.5, 0, 1});
    accept(COLOR, ColorInput<ColorRatio>{{ColorRatio{0, 1}}, {ColorRatio{1, 2}}, {ColorRatio{1, 1}}});
    reject(COLOR, ColorInput<ColorInteger>{0, 256, 0}, ColorDiagnostics::invalidComponent());
    reject(COLOR, ColorInput<long double>{}, ColorDiagnostics::missingRgb());
    reject(COLOR, QStringLiteral("#12+456"), TypeDiagnostics::invalidInput());
    reject(COLOR, QStringLiteral("#FFFFFF "), TypeDiagnostics::invalidInput());
    reject(COLOR, 0, TypeDiagnostics::invalidInput());
}

void selectedRegistryRules()
{
    using namespace x76c::style::tests;
    const TypeId type = acrylicId();
    const auto material = [&type](int radius)
    {
        const AcrylicInput fields{valid(Dimension::fromPixels(radius)), {}, {}};
        return ThemeLayer::create({{BACKGROUND, TokenDefinition::literal(fields, type)}});
    };
    const Result<ThemeLayer> draft = material(-1);
    const Result<ThemeLayer> correction = material(3);
    const EffectiveThemeDefinition unknown = valid(EffectiveThemeDefinition::compose(draft));
    const std::optional<TokenDefinition> original = unknown.find(BACKGROUND);
    CHECK(original && original->declaredType() == type);
    const std::optional<AcrylicInput> retained = original->literalValue<AcrylicInput>();
    CHECK(retained && retained->m_radius && retained->m_radius->pixels() == -1);
    TypeRegistryBuilder partial;
    valid(partial.registerType(valid(partialAcrylicType())));
    const Composition rejected = EffectiveThemeDefinition::compose(draft, {correction}, partial.build());
    const Diagnostic negative = acrylicError(QStringLiteral("NegativeRadius"));
    CHECK(!rejected.hasValue() && rejected.failureReason()->id() == negative.id());
    CHECK(EffectiveThemeDefinition::compose(correction, {}, partial.build()).hasValue());
    TypeRegistryBuilder strict;
    valid(strict.registerType(valid(acrylicType())));
    const Composition missing = EffectiveThemeDefinition::compose(correction.value(), {}, strict.build());
    const Diagnostic absent = acrylicError(QStringLiteral("MissingField"));
    CHECK(!missing.hasValue() && missing.failureReason()->id() == absent.id());
    const ThemeDefinition wrong = valid(ThemeDefinition::create({{BACKGROUND, TokenDefinition::literal(1, type)}}));
    const Composition mismatch = EffectiveThemeDefinition::compose(wrong, {}, partial.build());
    CHECK(!mismatch.hasValue() && mismatch.failureReason()->id() == TypeDiagnostics::invalidInput());
    CHECK(EffectiveThemeDefinition::compose(draft).hasValue());
}

void repeatedErrorCodeAcrossLayers()
{
    const TypeId type = tests::acrylicId();
    const Diagnostic refused = tests::acrylicError(QStringLiteral("Refused"));
    const DiagnosticId error = refused.id();
    const auto parse = [error](int number)
    {
        const DiagnosticArgumentsCreationResult details =
            DiagnosticArguments::create({{QStringLiteral("inputIndex"), qint64{number}}});
        return Result<int>::failure(
            Diagnostic::create(
                error, DiagnosticSeverity::Error, QStringLiteral("Number rejected."), *details.valueOrNull())
                .value());
    };
    TypeRegistryBuilder builder;
    valid(builder.registerType(valid(DesignType::custom<int, int>(type, parse, std::equal_to<int>{}))));
    const Result<ThemeLayer> first = ThemeLayer::create({{RADIUS, TokenDefinition::literal(17, type)}});
    const Result<ThemeLayer> second = ThemeLayer::create({{RADIUS, TokenDefinition::literal(31, type)}});
    const Composition result =
        EffectiveThemeDefinition::compose(ThemeDefinition::create({}), {first, second}, builder.build());
    CHECK(!result.hasValue() && result.failureReason()->id() == error);
    bool firstLocated = false;
    bool secondLocated = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::invalidInput())
        {
            const std::optional<ThemeDiagnostics::InvalidInputDetails> details =
                ThemeDiagnostics::invalidInputDetails(report);
            CHECK(details && details->m_cause == error && details->m_tokenId == RADIUS && details->m_type == type);
            const quint64 index = details->m_inputIndex;
            const DiagnosticArgumentValue *raw = details->m_causeArguments.find(QStringLiteral("inputIndex"));
            CHECK(raw && raw->getIf<qint64>());
            const qint64 number = *raw->getIf<qint64>();
            firstLocated |= index == 1 && number == 17;
            secondLocated |= index == 2 && number == 31;
        }
    }
    CHECK(firstLocated && secondLocated);
}

void malformedLocation()
{
    const auto invalid = [](const DiagnosticId &id, const DiagnosticArguments &arguments)
    {
        const Diagnostic report =
            Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Invalid."), arguments).value();
        CHECK(!ThemeDiagnostics::invalidInputDetails(report));
        CHECK(!ThemeDiagnostics::duplicateTokenDetails(report));
    };
    invalid(ThemeDiagnostics::duplicateToken(), {});
    invalid(ThemeDiagnostics::invalidInput(), {});
    const auto bad = [](const DiagnosticArgumentEntry &field)
    {
        return DiagnosticArguments::create({{QStringLiteral("inputIndex"), quint64{1}},
                                            {QStringLiteral("causeDomain"), QStringLiteral("vendor")},
                                            {QStringLiteral("causeCode"), QStringLiteral("Fault")},
                                            field});
    };
    const DiagnosticArgumentsCreationResult partial = bad({QStringLiteral("namespace"), QStringLiteral("vendor")});
    const DiagnosticArgumentsCreationResult mismatch = bad({QStringLiteral("tokenId"), quint64{42}});
    const DiagnosticArgumentsCreationResult malformed = bad({QStringLiteral("tokenId"), QStringLiteral("a..b")});
    invalid(ThemeDiagnostics::invalidInput(), *partial.valueOrNull());
    invalid(ThemeDiagnostics::invalidInput(), *mismatch.valueOrNull());
    invalid(ThemeDiagnostics::invalidInput(), *malformed.valueOrNull());
    const DiagnosticArgumentsCreationResult conflict =
        DiagnosticArguments::create({{QStringLiteral("inputIndex"), quint64{2}},
                                     {QStringLiteral("causeDomain"), QStringLiteral("vendor")},
                                     {QStringLiteral("causeCode"), QStringLiteral("Fault")},
                                     {QStringLiteral("tokenId"), QStringLiteral("a")},
                                     {QStringLiteral("cause.tokenId"), QStringLiteral("b")}});
    invalid(ThemeDiagnostics::invalidInput(), *conflict.valueOrNull());

    const Diagnostic cause = Diagnostic::create(ThemeDiagnostics::duplicateToken(),
                                                DiagnosticSeverity::Error,
                                                QStringLiteral("Bad external token."),
                                                *malformed.valueOrNull())
                                 .value();
    const Composition rejected =
        EffectiveThemeDefinition::compose(ThemeDefinition::create({}), {Result<ThemeLayer>::failure(cause)});
    bool located = false;
    for (const Diagnostic &report : rejected.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::invalidInput())
        {
            const std::optional<ThemeDiagnostics::InvalidInputDetails> details =
                ThemeDiagnostics::invalidInputDetails(report);
            CHECK(details && details->m_inputIndex == 1 && !details->m_tokenId);
            CHECK(argument<QString>(report, QStringLiteral("cause.tokenId")) == QStringLiteral("a..b"));
            located = true;
        }
    }
    CHECK(located);
}

void reentrantValidation()
{
    struct Exception
    {
    };

    const TypeId type = tests::acrylicId();
    const auto input = [&type](int number)
    { return valid(ThemeDefinition::create({{BACKGROUND, TokenDefinition::literal(number, type)}})); };
    ThemeDefinition base = input(1);
    std::vector<ThemeLayer> layers{input(2)};
    TypeRegistry registry;
    const Diagnostic reason = tests::acrylicError(QStringLiteral("Invalid"));
    const Diagnostic extra =
        Diagnostic::create(reason.id(), DiagnosticSeverity::Warning, QStringLiteral("Extra detail.")).value();
    const auto parse = [&base, &layers, &registry, reason, extra](const int &number)
    {
        base = valid(ThemeDefinition::create({}));
        layers.clear();
        registry = TypeRegistry();
        if (number == 1)
        {
            return Result<int>::success(number, {extra});
        }
        if (number == 2)
        {
            return Result<int>::failure(reason, {extra});
        }
        throw Exception{};
    };
    TypeRegistryBuilder builder;
    valid(builder.registerType(valid(DesignType::custom<int, int>(type, parse, std::equal_to<int>{}))));
    registry = builder.build();
    const Composition result = EffectiveThemeDefinition::compose(base, {layers.front()}, registry);
    CHECK(!result.hasValue() && result.failureReason()->message() == reason.message());
    CHECK(result.diagnostics().size() == 4);
    int warnings = 0;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == extra.id() && report.severity() == DiagnosticSeverity::Warning)
        {
            CHECK(report.message() == extra.message());
            ++warnings;
        }
    }
    CHECK(warnings == 2);
    const Composition success = EffectiveThemeDefinition::compose(input(1), {}, builder.build());
    CHECK(success.hasValue() && success.diagnostics().size() == 1);
    CHECK(success.value().find(BACKGROUND).value().literalValue<int>() == 1);
    try
    {
        (void)EffectiveThemeDefinition::compose(input(3), {}, builder.build());
        CHECK(false);
    }
    catch (const Exception &)
    {
    }
}
} // namespace

int main()
{
    invalidDimensionBeforeRetyping();
    selectedDuplicateDraft();
    repeatedNamesInOneInput();
    multipleIssuesInRawLayer();
    independentFailures();
    parseColorLiterals();
    parseQuantityLiterals();
    nativeLiterals();
    selectedRegistryRules();
    repeatedErrorCodeAcrossLayers();
    malformedLocation();
    reentrantValidation();
}
