#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Color.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QtGlobal>

#include "AcrylicMaterial.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>
#include <stdexcept>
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

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

static_assert(!std::is_invocable_v<decltype(&ThemePatch::apply), const ThemePatch &, EffectiveThemeDefinition *>);

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const TypeId COLOR = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const Color BLUE = valid(Color::from8Bit({0, 0, 255}));
const Color GREEN = valid(Color::from8Bit({0, 255, 0}));
const Color PURPLE = valid(Color::from8Bit({128, 0, 128}));

const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TypeId DIMENSION = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
const TypeId DURATION = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration")));

const TokenId DELAY = X76C_TOKEN_ID("delay");

template <typename CheckReason>
void rejectEveryOrder(const std::vector<ThemePatch> &operations, CheckReason checkReason)
{
    ThemeLayer layer = valid(ThemeLayer::create({{DELAY, TokenDefinition::literal(150, DURATION)}}));
    CHECK(valid(ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE, COLOR)).apply(&layer)) == PatchChange::Changed);
    std::vector<std::size_t> order(operations.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    do
    {
        std::vector<ThemePatch> batch;
        for (std::size_t index : order)
        {
            batch.push_back(operations[index]);
        }
        const Result<PatchChange> result = ThemePatch::batch(batch).apply(&layer);
        CHECK(!result.hasValue() && result.failureReason());
        CHECK(result.failureReason()->severity() == DiagnosticSeverity::Error);
        checkReason(*result.failureReason());
        CHECK(layer.find(ACCENT).value().literalValue<Color>() == BLUE);
        CHECK(layer.find(ACCENT).value().declaredType() == COLOR);
        CHECK(layer.find(DELAY).value().literalValue<int>() == 150);
        CHECK(layer.find(DELAY).value().declaredType() == DURATION);
        CHECK(!layer.find(RADIUS) && !layer.find(BACKGROUND));
    } while (std::next_permutation(order.begin(), order.end()));
}

void stablePatchDiagnostics()
{
    const auto checkCode = [](const DiagnosticId &id, const QString &code)
    {
        CHECK(id.domain() == QStringLiteral("x76c.style.theme"));
        CHECK(id.code() == code);
    };
    checkCode(ThemeDiagnostics::patchConflict(), QStringLiteral("PatchConflict"));
    checkCode(ThemeDiagnostics::invalidPatchToken(), QStringLiteral("InvalidPatchToken"));
    checkCode(ThemeDiagnostics::missingPatchDefinition(), QStringLiteral("MissingPatchDefinition"));
    checkCode(ThemeDiagnostics::invalidPatchReference(), QStringLiteral("InvalidPatchReference"));
}

void rejectConflictingOperations()
{
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN));
    const ThemePatch clear = ThemePatch::remove(ACCENT);
    const auto conflict = [](const Diagnostic &reason)
    {
        CHECK(reason.id() == ThemeDiagnostics::patchConflict());
        CHECK(ThemeDiagnostics::patchConflictDetails(reason) == ACCENT);
    };
    rejectEveryOrder({paint, paint}, conflict);
    rejectEveryOrder({paint, ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE))}, conflict);
    rejectEveryOrder({clear, clear}, conflict);
    rejectEveryOrder({paint, clear}, conflict);
    rejectEveryOrder({paint, clear, ThemePatch::set(RADIUS, TokenDefinition::literal(8)), ThemePatch::remove(DELAY)},
                     conflict);
}

void rejectMalformedOperation(const ThemePatch &operation, const DiagnosticId &id, const QString &token)
{
    rejectEveryOrder({ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN)), operation, ThemePatch::remove(DELAY)},
                     [&id, &token](const Diagnostic &reason)
                     {
                         CHECK(reason.id() == id);
                         CHECK(ThemeDiagnostics::patchOperationDetails(reason).value().m_tokenId == token);
                         CHECK(!ThemeDiagnostics::patchConflictDetails(reason));
                     });
}

void rejectMismatchedPatchDiagnostics()
{
    const auto args = DiagnosticArguments::create(
        {{QStringLiteral("tokenId"), BACKGROUND.toString()}, {QStringLiteral("referenceTarget"), quint64{0}}});
    for (const DiagnosticId &id : {ThemeDiagnostics::invalidPatchReference(),
                                   ThemeDiagnostics::invalidPatchToken(),
                                   ThemeDiagnostics::duplicateToken()})
    {
        const Diagnostic report =
            Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Invalid input."), *args.valueOrNull())
                .value();
        CHECK(!ThemeDiagnostics::patchOperationDetails(report));
        CHECK(!ThemeDiagnostics::patchConflictDetails(report));
    }
}

void rejectInvalidToken()
{
    QString buffer = QStringLiteral("button..radius");
    const QString input = QString::fromRawData(buffer.constData(), buffer.size());
    const ThemePatch set = ThemePatch::set(input, TokenDefinition::literal(8));
    const ThemePatch remove = ThemePatch::remove(input);
    buffer.fill(QLatin1Char('x'));
    for (const ThemePatch &operation : {set, remove})
    {
        rejectMalformedOperation(operation, ThemeDiagnostics::invalidPatchToken(), QStringLiteral("button..radius"));
    }
}

void rejectMissingDefinition()
{
    rejectMalformedOperation(ThemePatch::set(RADIUS.toString(), std::nullopt),
                             ThemeDiagnostics::missingPatchDefinition(),
                             RADIUS.toString());
}

void rejectInvalidReference()
{
    const ThemePatch invalid = ThemePatch::setReference(BACKGROUND, QStringLiteral("color..primary"), COLOR);
    rejectEveryOrder({ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN)), invalid, ThemePatch::remove(DELAY)},
                     [](const Diagnostic &reason)
                     {
                         CHECK(reason.id() == ThemeDiagnostics::invalidPatchReference());
                         const auto details = ThemeDiagnostics::patchOperationDetails(reason);
                         CHECK(details && details->m_tokenId == BACKGROUND.toString());
                         CHECK(details->m_referenceTarget == QStringLiteral("color..primary"));
                     });
}

void preserveFailuresAcrossBatches()
{
    const ThemePatch invalid = ThemePatch::batch(
        {ThemePatch::remove(QStringLiteral("button..radius")), ThemePatch::set(BACKGROUND.toString(), std::nullopt)});
    ThemeDefinition base = valid(ThemeDefinition::create({}));
    const Result<PatchChange> result =
        ThemePatch::batch({ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE)), invalid}).apply(&base);
    CHECK(!result.hasValue() && !base.find(ACCENT));
    CHECK(result.failureReason() && result.failureReason()->id() == ThemeDiagnostics::invalidPatchToken());
    bool missing = false;
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::missingPatchDefinition())
        {
            missing = ThemeDiagnostics::patchOperationDetails(report).value().m_tokenId == BACKGROUND.toString();
        }
        if (const auto details = TokenDiagnostics::emptySegmentDetails(report))
        {
            located = details->m_offset == 7;
        }
    }
    CHECK(missing && located);
}

void applyIndependentNames()
{
    const TokenId upper = X76C_TOKEN_ID("Accent");
    const TokenId parent = X76C_TOKEN_ID("button");
    ThemePatch patch = ThemePatch::batch({ThemePatch::remove(ACCENT.toString()),
                                          ThemePatch::set(upper.toString(), TokenDefinition::literal(GREEN)),
                                          ThemePatch::set(parent, TokenDefinition::literal(1)),
                                          ThemePatch::setReference(BACKGROUND, upper.toString(), COLOR)});
    const ThemePatch moved = std::move(patch);
    // 移动后源补丁仍可复用。
    for (const ThemePatch &copy : {moved, patch}) // NOLINT(bugprone-use-after-move)
    {
        ThemeLayer layer = valid(ThemeLayer::create({{ACCENT, TokenDefinition::literal(BLUE)}}));
        CHECK(valid(copy.apply(&layer)) == PatchChange::Changed);
        CHECK(!layer.find(ACCENT));
        CHECK(layer.find(upper).value().literalValue<Color>() == GREEN);
        CHECK(layer.find(parent).value().literalValue<int>() == 1);
        CHECK(layer.find(BACKGROUND).value().referenceTarget() == upper);
        CHECK(layer.find(BACKGROUND).value().declaredType() == COLOR);
    }
}

void replayMixedPatch()
{
    ThemeDefinition base = valid(ThemeDefinition::create(
        {{ACCENT, TokenDefinition::literal(BLUE, COLOR)}, {RADIUS, TokenDefinition::literal(6, DIMENSION)}}));
    const ThemePatch patch = ThemePatch::batch({ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE, COLOR)),
                                                ThemePatch::set(RADIUS, TokenDefinition::literal(8, DIMENSION)),
                                                ThemePatch::remove(DELAY)});
    for (PatchChange expected : {PatchChange::Changed, PatchChange::Unchanged})
    {
        CHECK(valid(patch.apply(&base)) == expected);
        CHECK(base.find(ACCENT).value().literalValue<Color>() == BLUE);
        CHECK(base.find(ACCENT).value().declaredType() == COLOR);
        CHECK(base.find(RADIUS).value().literalValue<int>() == 8);
        CHECK(base.find(RADIUS).value().declaredType() == DIMENSION);
        CHECK(!base.find(DELAY));
    }
}

void applyEmptyPatch()
{
    const ThemePatch empty = ThemePatch::batch({});
    ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE)}}));
    ThemeLayer layer = valid(ThemeLayer::create({{BACKGROUND, TokenDefinition::reference(ACCENT)}}));
    CHECK(valid(empty.apply(&base)) == PatchChange::Unchanged);
    CHECK(valid(empty.apply(&layer)) == PatchChange::Unchanged);
    CHECK(base.find(ACCENT).value().literalValue<Color>() == BLUE);
    CHECK(layer.find(BACKGROUND).value().referenceTarget() == ACCENT);
    const Result<PatchChange> rejected = empty.apply(nullptr);
    CHECK(rejected.failureReason() && rejected.failureReason()->id() == ThemeDiagnostics::invalidPatchTarget());
}

void editIntegerDeclaration()
{
    ThemeDefinition base = valid(ThemeDefinition::create({{RADIUS, TokenDefinition::literal(6)}}));
    const ThemePatch size = ThemePatch::set(RADIUS, TokenDefinition::literal(6, DIMENSION));
    CHECK(valid(size.apply(&base)) == PatchChange::Changed);
    CHECK(valid(size.apply(&base)) == PatchChange::Unchanged);
    CHECK(base.find(RADIUS).value().declaredType() == DIMENSION);
    CHECK(base.find(RADIUS).value().literalValue<int>() == 6);
    CHECK(valid(ThemePatch::set(RADIUS, TokenDefinition::literal(6)).apply(&base)) == PatchChange::Changed);
    CHECK(!base.find(RADIUS).value().declaredType());
    CHECK(valid(ThemePatch::set(RADIUS, TokenDefinition::literal(150, DIMENSION)).apply(&base)) ==
          PatchChange::Changed);
    CHECK(valid(ThemePatch::set(RADIUS, TokenDefinition::literal(150, DURATION)).apply(&base)) == PatchChange::Changed);
    CHECK(base.find(RADIUS).value().declaredType() == DURATION);
    CHECK(base.find(RADIUS).value().literalValue<int>() == 150);
}

void editReferenceWithoutResolution()
{
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const TokenId brand = X76C_TOKEN_ID("color.brand");
    ThemeLayer layer = valid(ThemeLayer::create({{BACKGROUND, TokenDefinition::reference(primary, COLOR)}}));
    const ThemePatch follow = ThemePatch::set(BACKGROUND, TokenDefinition::reference(primary, COLOR));
    CHECK(valid(follow.apply(&layer)) == PatchChange::Unchanged);
    const TypeId other = valid(TypeId::create(QStringLiteral("other"), QStringLiteral("Color")));
    CHECK(valid(ThemePatch::set(BACKGROUND, TokenDefinition::reference(primary, other)).apply(&layer)) ==
          PatchChange::Changed);
    CHECK(layer.find(BACKGROUND).value().declaredType() == other);
    CHECK(valid(follow.apply(&layer)) == PatchChange::Changed);
    for (const TokenId &id : {primary, brand})
    {
        CHECK(valid(ThemePatch::set(id, TokenDefinition::literal(BLUE, COLOR)).apply(&layer)) == PatchChange::Changed);
    }
    const ThemePatch redirect = ThemePatch::set(BACKGROUND, TokenDefinition::reference(brand, COLOR));
    CHECK(valid(redirect.apply(&layer)) == PatchChange::Changed);
    CHECK(layer.find(BACKGROUND).value().referenceTarget() == brand);
}

template <typename T> void replaceAndRepeat(ThemeLayer &layer, const TokenId &id, const TypeId &type, const T &value)
{
    CHECK(valid(ThemePatch::set(id, TokenDefinition::literal(value, type)).apply(&layer)) == PatchChange::Changed);
    CHECK(valid(ThemePatch::set(id, TokenDefinition::literal(value, type)).apply(&layer)) == PatchChange::Unchanged);
}

void editNativeNumbers()
{
    ThemeLayer layer = valid(ThemeLayer::create({{RADIUS, TokenDefinition::literal(6, DIMENSION)}}));
    const auto replace = [&layer](const auto &value)
    {
        using T = std::decay_t<decltype(value)>;
        replaceAndRepeat(layer, RADIUS, DIMENSION, value);
        CHECK(layer.find(RADIUS).value().literalValue<T>() == value);
    };
    replace(6.0);
    replace(std::nextafter(6.0, 7.0));
    replace(6.0F);
    replace(6.0L);
    replace(6U);
    replace(qint64{6});
    replace(quint64{6});
    replace(quint64{1} << 60);
    replace((quint64{1} << 60) + 1);
    replace(short{6});
    replace(0.0);
    replace(-0.0);
    CHECK(std::signbit(layer.find(RADIUS).value().literalValue<double>().value()));
}

void editRawTextAndBytes()
{
    ThemeLayer layer = valid(ThemeLayer::create({}));
    const auto replace = [&layer](const auto &value)
    {
        using T = std::decay_t<decltype(value)>;
        replaceAndRepeat(layer, ACCENT, COLOR, value);
        const T stored = layer.find(ACCENT).value().literalValue<T>().value();
        CHECK(stored == value && stored.isNull() == value.isNull());
    };
    replace(QStringLiteral("not-a-color"));
    replace(QStringLiteral("a\0b"));
    replace(QStringLiteral("a\0c"));
    replace(QByteArray("a\0c", 3));
    replace(QByteArray("a\0b", 3));
    replace(QByteArray());
    replace(QByteArray(""));
    replace(QStringLiteral(""));
    replace(QString());
}

void fixAndFollowSameColor()
{
    ThemeLayer layer = valid(ThemeLayer::create(
        {{ACCENT, TokenDefinition::literal(BLUE, COLOR)}, {BACKGROUND, TokenDefinition::literal(BLUE, COLOR)}}));
    const ThemePatch fix = ThemePatch::set(BACKGROUND, TokenDefinition::literal(BLUE, COLOR));
    const ThemePatch follow = ThemePatch::set(BACKGROUND, TokenDefinition::reference(ACCENT, COLOR));
    CHECK(valid(fix.apply(&layer)) == PatchChange::Unchanged);
    CHECK(valid(follow.apply(&layer)) == PatchChange::Changed);
    CHECK(layer.find(BACKGROUND).value().referenceTarget() == ACCENT);
    CHECK(valid(fix.apply(&layer)) == PatchChange::Changed);
    CHECK(layer.find(BACKGROUND).value().literalValue<Color>() == BLUE);
    CHECK(valid(follow.apply(&layer)) == PatchChange::Changed);
    CHECK(layer.find(BACKGROUND).value().referenceTarget() == ACCENT);
}

void repeatNativeValues()
{
    ThemeDefinition base = valid(ThemeDefinition::create({}));
    for (const TokenDefinition &item : {TokenDefinition::literal(valid(Dimension::fromPixels(6))),
                                        TokenDefinition::literal(valid(Duration::fromMilliseconds(6))),
                                        TokenDefinition::literal(ACCENT)})
    {
        const ThemePatch patch = ThemePatch::set(BACKGROUND, item);
        CHECK(valid(patch.apply(&base)) == PatchChange::Changed);
        CHECK(valid(patch.apply(&base)) == PatchChange::Unchanged);
    }
    CHECK(valid(ThemePatch::set(BACKGROUND, TokenDefinition::reference(ACCENT)).apply(&base)) == PatchChange::Changed);
    CHECK(base.find(BACKGROUND).value().referenceTarget() == ACCENT);
}

void preserveBinaryFields()
{
    ThemeLayer layer = valid(ThemeLayer::create({{RADIUS, TokenDefinition::literal(BinaryInput{6, 0}, DIMENSION)}}));
    const ThemePatch patch = ThemePatch::set(RADIUS, TokenDefinition::literal(BinaryInput{3, 1}, DIMENSION));
    CHECK(valid(patch.apply(&layer)) == PatchChange::Changed);
    CHECK(layer.find(RADIUS).value().literalValue<BinaryInput>()->m_exponent == 1);
    CHECK(valid(patch.apply(&layer)) == PatchChange::Unchanged);
}

void preserveColorFields()
{
    ThemeLayer layer = valid(ThemeLayer::create({}));
    const auto replace = [&layer](const auto &input) { replaceAndRepeat(layer, ACCENT, COLOR, input); };
    replace(ColorInput<ColorInteger>{0, 0, 255});
    replace(ColorInput<ColorInteger>{0, 0, 255, 255});
    replace(ColorInput<ColorInteger>{0, 0, 254, 255});
    replace(ColorInput<long double>{0, 0, 1});
    replace(ColorInput<long double>{0, 0, 1, {}, ColorSpace::Other});
    replace(ColorInput<ColorRatio>{ColorRatio{1, 2}});
    replace(ColorInput<ColorRatio>{ColorRatio{2, 4}});
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");

QJsonObject materialFields(int alpha)
{
    return {{QStringLiteral("radius"), 6},
            {QStringLiteral("tint"),
             QJsonObject{{QStringLiteral("color"), QStringLiteral("#8B5CF6")}, {QStringLiteral("alpha"), alpha}}},
            {QStringLiteral("samples"), QJsonArray{true, QJsonValue::Null, 0.25}}};
}

void editUnknownMaterial()
{
    ThemeLayer layer =
        valid(ThemeLayer::create({{MATERIAL, TokenDefinition::literal(materialFields(128), tests::acrylicId())}}));
    const ThemePatch repeat =
        ThemePatch::set(MATERIAL, TokenDefinition::literal(materialFields(128), tests::acrylicId()));
    CHECK(valid(repeat.apply(&layer)) == PatchChange::Unchanged);

    replaceAndRepeat(layer, MATERIAL, tests::acrylicId(), materialFields(129));
    CHECK(layer.find(MATERIAL).value().literalValue<QJsonObject>() == materialFields(129));
    const ThemeDefinition base = valid(ThemeDefinition::create({}));
    const EffectiveThemeDefinition before = valid(EffectiveThemeDefinition::compose(base, {layer}));
    CHECK(valid(ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN)).apply(&layer)) == PatchChange::Changed);
    const EffectiveThemeDefinition after = valid(EffectiveThemeDefinition::compose(base, {layer}));
    CHECK(!before.find(ACCENT) && after.find(ACCENT).value().literalValue<Color>() == GREEN);
    for (const TokenDefinition &item :
         {layer.find(MATERIAL).value(), before.find(MATERIAL).value(), after.find(MATERIAL).value()})
    {
        CHECK(item.declaredType() == tests::acrylicId());
        CHECK(item.literalValue<QJsonObject>() == materialFields(129));
    }
}

QJsonValue firstMaterialSample(const ThemeDefinition &theme)
{
    const std::optional<TokenDefinition> material = theme.find(MATERIAL);
    CHECK(material.has_value());
    const std::optional<QJsonObject> fields = material->literalValue<QJsonObject>();
    CHECK(fields.has_value());
    const QJsonArray samples = fields->value(QStringLiteral("samples")).toArray();
    CHECK(!samples.isEmpty());
    return samples.at(0);
}

void editJsonSamples()
{
    ThemeLayer layer = valid(ThemeLayer::create({}));
    const QString key = QStringLiteral("samples");
    const auto replace = [&layer, &key](const QJsonArray &samples)
    {
        replaceAndRepeat(layer, MATERIAL, tests::acrylicId(), QJsonObject{{key, samples}});
        return firstMaterialSample(layer);
    };
    CHECK(replace({true}).isBool());
    CHECK(replace({true, 2}).isBool());
    CHECK(replace({1, 2}).isDouble());
    CHECK(replace({2, 1}).toInt() == 2);
    const double adjacent = std::nextafter(2.0, 3.0);
    CHECK(replace({adjacent, 1}).toDouble() == adjacent);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const qint64 large = qint64{1} << 60;
    CHECK(replace({large}).toInteger() == large);
    CHECK(replace({large + 1}).toInteger() == large + 1);
#endif
}

void editTopLevelJson()
{
    ThemeLayer layer = valid(ThemeLayer::create({}));
    const TypeId type = tests::acrylicId();
    replaceAndRepeat(layer, MATERIAL, type, QJsonArray{1, 2});
    replaceAndRepeat(layer, MATERIAL, type, QJsonArray{2, 1});
    // 内容相同，但顶层原生存储类型从数组变为 QJsonValue。
    replaceAndRepeat(layer, MATERIAL, type, QJsonValue(QJsonArray{2, 1}));
    replaceAndRepeat(layer, MATERIAL, type, QJsonValue(1));
    replaceAndRepeat(layer, MATERIAL, type, QJsonValue(true));
    const QJsonValue nan(std::numeric_limits<double>::quiet_NaN());
    const ThemePatch patch = ThemePatch::set(MATERIAL, TokenDefinition::literal(nan, type));
    CHECK(valid(patch.apply(&layer)) == PatchChange::Changed);
    CHECK(valid(patch.apply(&layer)) == PatchChange::Changed);
}

void cannotConfirmNestedNaN()
{
    const QString key = QStringLiteral("samples");
    const QJsonObject fields{{key, QJsonArray{std::numeric_limits<double>::quiet_NaN()}}};
    ThemeDefinition base = valid(ThemeDefinition::create({}));
    const ThemePatch patch = ThemePatch::set(MATERIAL, TokenDefinition::literal(fields, tests::acrylicId()));
    CHECK(valid(patch.apply(&base)) == PatchChange::Changed);
    CHECK(valid(patch.apply(&base)) == PatchChange::Changed);
    CHECK(std::isnan(firstMaterialSample(base).toDouble()));
}

struct UnreliableInput
{
    bool operator==(const UnreliableInput &other) const
    {
        ++m_calls;
        if (m_throws || other.m_throws)
        {
            throw std::logic_error("Unexpected extension comparison");
        }
        return true;
    }

    inline static int m_calls = 0;
    int m_value;
    bool m_throws;
};

struct StoredCopyFailure
{
};

struct ThrowOnRead
{
    ThrowOnRead() = default;

    ThrowOnRead(const ThrowOnRead &other) : m_stored(true)
    {
        if (other.m_stored)
        {
            throw StoredCopyFailure{};
        }
    }

    bool m_stored = false;
};

void checkReadFailure(const ThemeDefinition &theme, const TokenId &id)
{
    const std::optional<TokenDefinition> item = theme.find(id);
    CHECK(item.has_value());
    try
    {
        (void)item->literalValue<ThrowOnRead>();
        CHECK(false);
    }
    catch (const StoredCopyFailure &)
    {
    }
}

void keepBatchAcrossReadException()
{
    ThemeDefinition base = valid(ThemeDefinition::create({{DELAY, TokenDefinition::literal(150)}}));
    const ThemePatch patch = ThemePatch::batch(
        {ThemePatch::remove(DELAY), ThemePatch::set(MATERIAL, TokenDefinition::literal(ThrowOnRead{}))});
    CHECK(valid(patch.apply(&base)) == PatchChange::Changed);
    checkReadFailure(base, MATERIAL);
    CHECK(!base.find(DELAY) && base.find(MATERIAL).value().storageType() == typeid(ThrowOnRead));
    CHECK(valid(patch.apply(&base)) == PatchChange::Changed);
}

void replayUnknownInputs()
{
    const TypeId unknown = tests::acrylicId();
    ThemeLayer layer = valid(ThemeLayer::create(
        {{DELAY, TokenDefinition::literal(150)}, {MATERIAL, TokenDefinition::literal(materialFields(128), unknown)}}));
    const ThemePatch fields = ThemePatch::batch(
        {ThemePatch::remove(DELAY), ThemePatch::set(MATERIAL, TokenDefinition::literal(materialFields(129), unknown))});
    CHECK(valid(fields.apply(&layer)) == PatchChange::Changed);
    CHECK(valid(fields.apply(&layer)) == PatchChange::Unchanged);
    const ThemePatch opaque = ThemePatch::batch(
        {fields, ThemePatch::set(RADIUS, TokenDefinition::literal(UnreliableInput{8, true}, unknown))});
    CHECK(valid(opaque.apply(&layer)) == PatchChange::Changed);
    CHECK(valid(opaque.apply(&layer)) == PatchChange::Changed);
    CHECK(!layer.find(DELAY));
    CHECK(layer.find(MATERIAL).value().declaredType() == unknown);
    CHECK(layer.find(MATERIAL).value().literalValue<QJsonObject>() == materialFields(129));
    CHECK(layer.find(RADIUS).value().literalValue<UnreliableInput>().value().m_value == 8);
}

void replaceUnsupportedInputs()
{
    struct Opaque
    {
        int m_value;
    };

    const auto replace = [](const auto &oldValue, const auto &newValue)
    {
        using T = std::decay_t<decltype(oldValue)>;
        const TypeId type = tests::acrylicId();
        ThemeDefinition base = valid(ThemeDefinition::create({{MATERIAL, TokenDefinition::literal(oldValue, type)}}));
        const ThemePatch patch = ThemePatch::set(MATERIAL, TokenDefinition::literal(newValue, type));
        CHECK(valid(patch.apply(&base)) == PatchChange::Changed);
        const TokenDefinition item = base.find(MATERIAL).value();
        CHECK(item.declaredType() == type);
        return item.literalValue<T>().value();
    };
    CHECK(replace(Opaque{1}, Opaque{2}).m_value == 2);
    CHECK(replace(std::vector<Opaque>{{1}}, std::vector<Opaque>{{2}}).at(0).m_value == 2);
    for (bool throws : {false, true})
    {
        CHECK(replace(UnreliableInput{1, throws}, UnreliableInput{2, throws}).m_value == 2);
        CHECK(UnreliableInput::m_calls == 0);
    }
}

void sharedPayloadDoesNotProveEquality()
{
    struct Opaque
    {
    };

    ThemeLayer layer = valid(ThemeLayer::create({}));
    for (const TokenDefinition &item :
         {TokenDefinition::literal(std::numeric_limits<double>::quiet_NaN()), TokenDefinition::literal(Opaque{})})
    {
        const ThemePatch patch = ThemePatch::set(RADIUS, item);
        CHECK(valid(patch.apply(&layer)) == PatchChange::Changed);
        CHECK(valid(patch.apply(&layer)) == PatchChange::Changed);
        CHECK(layer.find(RADIUS).value().storageType() == item.storageType());
    }
}

void setOnEmptyLayer()
{
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(PURPLE));
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    CHECK(user.find(ACCENT).value().literalValue<Color>() == PURPLE);
}

void setReplacesWholeDefinition()
{
    ThemeLayer user = valid(ThemeLayer::create(
        {{ACCENT, TokenDefinition::literal(PURPLE, COLOR)}, {BACKGROUND, TokenDefinition::literal(BLUE)}}));
    const EffectiveThemeDefinition before = valid(EffectiveThemeDefinition::compose(user));
    const ThemePatch follow = ThemePatch::set(BACKGROUND, TokenDefinition::reference(ACCENT, COLOR));
    CHECK(valid(follow.apply(&user)) == PatchChange::Changed);
    const TokenDefinition reference = user.find(BACKGROUND).value();
    CHECK(reference.referenceTarget() == ACCENT && !reference.storageType());
    CHECK(reference.declaredType() == COLOR);

    const ThemePatch fix = ThemePatch::set(BACKGROUND, TokenDefinition::literal(BLUE));
    CHECK(valid(fix.apply(&user)) == PatchChange::Changed);
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    const TokenDefinition fixed = user.find(BACKGROUND).value();
    CHECK(!fixed.referenceTarget() && !fixed.declaredType() && fixed.literalValue<Color>() == BLUE);
    const TokenDefinition accent = user.find(ACCENT).value();
    CHECK(accent.literalValue<Color>() == GREEN && !accent.declaredType());
    CHECK(before.find(ACCENT).value().literalValue<Color>() == PURPLE);
}

void setDoesNotMergeFields()
{
    using namespace x76c::style::tests;
    std::atomic<int> calls{0};
    const auto record = [&calls](const AcrylicInput &lower, const AcrylicInput &upper)
    {
        ++calls;
        return mergeAcrylic(lower, upper);
    };
    const DesignType type = valid(DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parseAcrylic, equalAcrylic, record, validateAcrylicInput));
    const TokenId material = X76C_TOKEN_ID("window.material");
    const AcrylicInput old{valid(Dimension::fromPixels(8)), BLUE, 21};
    const AcrylicInput tint{{}, GREEN, {}};
    ThemeDefinition base = valid(ThemeDefinition::create({{material, TokenDefinition::literal(old, type.id())}}));
    const ThemePatch replace = ThemePatch::set(material, TokenDefinition::literal(tint, type.id()));
    CHECK(valid(replace.apply(&base)) == PatchChange::Changed);
    const TokenDefinition item = base.find(material).value();
    CHECK(item.declaredType() == type.id());
    const AcrylicInput fields = item.literalValue<AcrylicInput>().value();
    CHECK(!fields.m_radius && fields.m_tint == GREEN && !fields.m_noise);
    CHECK(calls == 0);
    CHECK(type.mergeCustom(old, tint).hasValue() && calls == 1);
}

void removeOnlyFromSelectedTarget()
{
    const ThemePatch remove = ThemePatch::remove(ACCENT);
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(GREEN));
    ThemeDefinition base = valid(ThemeDefinition::create({{ACCENT, TokenDefinition::literal(BLUE)}}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(remove.apply(&user)) == PatchChange::Unchanged);
    CHECK(!user.find(ACCENT) && base.find(ACCENT).value().literalValue<Color>() == BLUE);

    const TokenId other = X76C_TOKEN_ID("Accent");
    user = valid(
        ThemeLayer::create({{other, TokenDefinition::literal(PURPLE)}, {ACCENT, TokenDefinition::literal(BLUE)}}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    CHECK(user.find(ACCENT).value().literalValue<Color>() == GREEN);
    CHECK(valid(remove.apply(&user)) == PatchChange::Changed);
    CHECK(!user.find(ACCENT));
    CHECK(valid(remove.apply(&user)) == PatchChange::Unchanged);
    CHECK(user.find(other).value().literalValue<Color>() == PURPLE);
    CHECK(base.find(ACCENT).value().literalValue<Color>() == BLUE);
    CHECK(valid(remove.apply(&base)) == PatchChange::Changed);
    CHECK(!base.find(ACCENT));
}

void rejectMissingTarget()
{
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE));
    const ThemePatch remove = ThemePatch::remove(ACCENT);
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    for (const ThemePatch &patch : {remove, paint})
    {
        const Result<PatchChange> rejected = patch.apply(nullptr);
        CHECK(!rejected.hasValue() && rejected.failureReason());
        const Diagnostic &reason = *rejected.failureReason();
        CHECK(reason.id() == ThemeDiagnostics::invalidPatchTarget());
        CHECK(reason.id().domain() == QStringLiteral("x76c.style.theme"));
        CHECK(reason.id().code() == QStringLiteral("InvalidPatchTarget"));
        CHECK(reason.severity() == DiagnosticSeverity::Error && reason.arguments().isEmpty());
        CHECK(user.find(ACCENT).value().literalValue<Color>() == BLUE);
    }
    ThemeLayer empty = valid(ThemeLayer::create({}));
    CHECK(valid(remove.apply(&empty)) == PatchChange::Unchanged);
    CHECK(!empty.find(ACCENT));
}

void preserveRawLiteralAcrossReadFailure()
{
    // 原生 TokenId 字面值不是引用；编辑另一项也不应尝试复制扩展载荷。
    const ThemePatch paint = ThemePatch::set(ACCENT, TokenDefinition::literal(ThrowOnRead{}));
    ThemeLayer user = valid(ThemeLayer::create({}));
    CHECK(valid(paint.apply(&user)) == PatchChange::Changed);
    checkReadFailure(user, ACCENT);
    const ThemePatch label = ThemePatch::set(BACKGROUND, TokenDefinition::literal(ACCENT));
    CHECK(valid(label.apply(&user)) == PatchChange::Changed);
    CHECK(user.find(ACCENT).value().storageType() == typeid(ThrowOnRead));
    const TokenDefinition item = user.find(BACKGROUND).value();
    CHECK(!item.referenceTarget() && item.literalValue<TokenId>() == ACCENT);
}
} // namespace

int main()
{
    stablePatchDiagnostics();
    rejectConflictingOperations();
    rejectMismatchedPatchDiagnostics();
    rejectInvalidToken();
    rejectMissingDefinition();
    rejectInvalidReference();
    preserveFailuresAcrossBatches();
    applyIndependentNames();
    replayMixedPatch();
    applyEmptyPatch();
    editIntegerDeclaration();
    editReferenceWithoutResolution();
    editNativeNumbers();
    editRawTextAndBytes();
    fixAndFollowSameColor();
    repeatNativeValues();
    preserveBinaryFields();
    preserveColorFields();
    editUnknownMaterial();
    editJsonSamples();
    editTopLevelJson();
    cannotConfirmNestedNaN();
    keepBatchAcrossReadException();
    replayUnknownInputs();
    replaceUnsupportedInputs();
    sharedPayloadDoesNotProveEquality();
    setOnEmptyLayer();
    setReplacesWholeDefinition();
    setDoesNotMergeFields();
    removeOnlyFromSelectedTarget();
    rejectMissingTarget();
    preserveRawLiteralAcrossReadFailure();
}
