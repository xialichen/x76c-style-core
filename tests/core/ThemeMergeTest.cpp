#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Color.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QByteArray>
#include <QString>
#include <QtGlobal>

#include "AcrylicMaterial.h"

#include <atomic>
#include <functional>
#include <mutex>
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

using namespace x76c::style::tests;
using Composition = Result<EffectiveThemeDefinition>;
const TokenId MATERIAL = X76C_TOKEN_ID("window.material");
const TypeId TYPE = acrylicId();
const AcrylicInput BASE{valid(Dimension::fromPixels(8)), valid(Color::from8Bit({0, 0, 255})), 21};
const AcrylicInput TINT{{}, valid(Color::from8Bit({255, 0, 0})), {}};

ThemeLayer layer(const AcrylicInput &input)
{
    return valid(ThemeLayer::create({{MATERIAL, TokenDefinition::literal(input, TYPE)}}));
}

void checkMaterial(const EffectiveThemeDefinition &theme,
                   const AcrylicInput &expected,
                   std::optional<TypeId> type = TYPE)
{
    const TokenDefinition item = theme.find(MATERIAL).value();
    CHECK(item.declaredType() == type);
    const AcrylicInput fields = item.literalValue<AcrylicInput>().value();
    CHECK(fields.m_radius == expected.m_radius && fields.m_tint == expected.m_tint &&
          fields.m_noise == expected.m_noise);
}

void materialOverrides()
{
    TypeRegistryBuilder builder;
    valid(builder.registerType(valid(partialAcrylicType())));
    const ThemeLayer upper = layer(TINT);
    const EffectiveThemeDefinition result =
        valid(EffectiveThemeDefinition::compose(layer(BASE), {upper}, builder.build()));
    checkMaterial(result, {BASE.m_radius, TINT.m_tint, BASE.m_noise});
    const Dimension radius = valid(Dimension::fromPixels(12));
    const ThemeLayer change = layer({radius, {}, {}});
    checkMaterial(valid(EffectiveThemeDefinition::compose(layer(BASE), {change}, builder.build())),
                  {radius, BASE.m_tint, BASE.m_noise});

    TypeRegistryBuilder strict;
    valid(strict.registerType(valid(acrylicType())));
    const AcrylicInput replacement{radius, TINT.m_tint, 7};
    const ThemeLayer full = layer(replacement);
    checkMaterial(valid(EffectiveThemeDefinition::compose(layer(BASE), {full}, strict.build())), replacement);
    const Composition missing = EffectiveThemeDefinition::compose(layer(BASE), {change}, strict.build());
    const Diagnostic error = acrylicError(QStringLiteral("MissingField"));
    CHECK(!missing.hasValue() && missing.failureReason()->id() == error.id());
}

using Policy = std::function<Result<AcrylicInput>(const AcrylicInput &, const AcrylicInput &)>;

DesignType materialType(const TypeId &type, const Policy &merge)
{
    return valid(DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        type, parseAcrylic, equalAcrylic, merge, validateAcrylicInput));
}

void ineligibleOverridesNeverCallPolicy()
{
    std::atomic<int> calls{0};
    const auto record = [&calls](const AcrylicInput &lower, const AcrylicInput &upper)
    {
        ++calls;
        return mergeAcrylic(lower, upper);
    };
    const TypeId other = valid(TypeId::create(QStringLiteral("other"), TYPE.localName()));
    const TypeId unknown = valid(TypeId::create(QStringLiteral("unknown"), TYPE.localName()));
    const TypeId plain = valid(TypeId::create(QStringLiteral("plain"), TYPE.localName()));
    TypeRegistryBuilder builder;
    valid(builder.registerType(materialType(TYPE, record)));
    valid(builder.registerType(materialType(other, record)));
    valid(builder.registerType(materialType(plain, {})));
    const TypeRegistry registry = builder.build();
    const TokenId target = X76C_TOKEN_ID("material.default");
    const auto compose = [&](const TokenDefinition &lower, const TokenDefinition &upper)
    {
        const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::composeDeclarations(
            {{target, TokenDefinition::literal(BASE, TYPE)}, {MATERIAL, lower}}, {{{MATERIAL, upper}}}, registry));
        CHECK(calls == 0);
        return result;
    };
    const TokenDefinition base = TokenDefinition::literal(BASE, TYPE);
    const TokenDefinition tint = TokenDefinition::literal(TINT, TYPE);
    const TokenDefinition reference = TokenDefinition::reference(target, TYPE);
    checkMaterial(compose(reference, tint), TINT);
    const TokenDefinition retained = compose(base, reference).find(MATERIAL).value();
    CHECK(retained.declaredType() == TYPE && retained.referenceTarget() == target);
    for (const std::optional<TypeId> &type : std::vector<std::optional<TypeId>>{{}, unknown, plain})
    {
        const TokenDefinition lower = TokenDefinition::literal(BASE, type);
        const TokenDefinition upper = TokenDefinition::literal(TINT, type);
        checkMaterial(compose(lower, upper), TINT, type);
        checkMaterial(compose(lower, tint), TINT);
        checkMaterial(compose(base, upper), TINT, type);
    }
    checkMaterial(compose(TokenDefinition::literal(BASE, other), tint), TINT);
    checkMaterial(compose(base, TokenDefinition::literal(TINT, other)), TINT, other);
    const EffectiveThemeDefinition reset = valid(EffectiveThemeDefinition::composeDeclarations(
        {{MATERIAL, base}}, {{{MATERIAL, TokenDefinition::literal(BASE)}}, {{MATERIAL, tint}}}, registry));
    CHECK(calls == 0);
    checkMaterial(reset, TINT);
    const AcrylicInput negative{valid(Dimension::fromPixels(-1)), {}, {}};
    const ThemeLayer upper = layer(TINT);
    const ThemeLayer invalid = layer(negative);
    const Composition rejected = EffectiveThemeDefinition::compose(layer(BASE), {upper, invalid}, registry);
    const Diagnostic error = acrylicError(QStringLiteral("NegativeRadius"));
    CHECK(!rejected.hasValue() && rejected.failureReason()->id() == error.id());
    CHECK(calls == 0);
    CHECK(EffectiveThemeDefinition::compose(layer(BASE), {upper}, registry).hasValue() && calls == 1);
}

TypeRegistry registryFor(const Policy &policy)
{
    TypeRegistryBuilder builder;
    valid(builder.registerType(materialType(TYPE, policy)));
    return builder.build();
}

void checkIncompleteMaterial(const ThemePreparationResult &result, std::optional<TypeId> declared)
{
    CHECK(!result.succeeded() && !result.snapshot() && result.definition());
    checkMaterial(result.definition().value(), TINT, declared);
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    for (const Diagnostic &report : result.diagnostics())
    {
        const auto details = ThemeDiagnostics::invalidDesignValueDetails(report);
        if (details && details->m_tokenId == MATERIAL && details->m_type == TYPE && details->m_cause == missing.id())
        {
            return;
        }
    }
    qFatal("Expected incomplete material after whole replacement");
}

void contractDoesNotEnableFieldMerging()
{
    std::atomic<int> calls{0};
    const TypeRegistry registry = registryFor(
        [&calls](const AcrylicInput &lower, const AcrylicInput &upper)
        {
            ++calls;
            return mergeAcrylic(lower, upper);
        });
    const ThemeDefinition base = layer(BASE);
    const ThemeLayer untyped = valid(ThemeLayer::create({{MATERIAL, TokenDefinition::literal(TINT)}}));
    const ThemePreparationResult raw = ThemePreparation::prepare(base, {untyped}, registry);
    CHECK(raw.succeeded() && raw.definition() && calls == 0);
    checkMaterial(raw.definition().value(), TINT, std::nullopt);
    const AcrylicInput saved = raw.snapshot().value().nativeValue<AcrylicInput>(MATERIAL).value();
    CHECK(!saved.m_radius && saved.m_tint == TINT.m_tint && !saved.m_noise);

    TokenContract contract;
    contract.m_items = {{MATERIAL, {TYPE, true}}};
    checkIncompleteMaterial(ThemePreparation::prepare(base, {untyped}, registry, {{}, contract}), std::nullopt);
    CHECK(calls == 0);

    const ThemeLayer declared = layer(TINT);
    const ThemeDefinition native = valid(ThemeDefinition::create({{MATERIAL, TokenDefinition::literal(BASE)}}));
    checkIncompleteMaterial(ThemePreparation::prepare(native, {declared}, registry), TYPE);
    CHECK(calls == 0);
    const TokenId target = X76C_TOKEN_ID("material.default");
    const ThemeDefinition linked = valid(ThemeDefinition::create(
        {{target, TokenDefinition::literal(BASE, TYPE)}, {MATERIAL, TokenDefinition::reference(target, TYPE)}}));
    checkIncompleteMaterial(ThemePreparation::prepare(linked, {declared}, registry), TYPE);
    CHECK(calls == 0);

    // 上层引用只取新目标的完整材质，不能与下层混合。
    const AcrylicInput replacement{valid(Dimension::fromPixels(14)), TINT.m_tint, 9};
    const ThemeLayer redirect = valid(ThemeLayer::create(
        {{target, TokenDefinition::literal(replacement, TYPE)}, {MATERIAL, TokenDefinition::reference(target, TYPE)}}));
    const ThemePreparationResult redirected = ThemePreparation::prepare(base, {redirect}, registry);
    CHECK(redirected.succeeded() && calls == 0);
    CHECK(redirected.definition().value().find(MATERIAL).value().referenceTarget() == target);
    const DesignType type = valid(registry.find(TYPE));
    const DesignValue value = redirected.snapshot().value().designValue(MATERIAL).value();
    CHECK(equalAcrylic(value.asCustom<AcrylicMaterial>(type).value(), valid(parseAcrylic(replacement))));

    // 仅把原上层改回显式声明，两层才具备合并条件。
    const ThemePreparationResult merged = ThemePreparation::prepare(base, {declared}, registry);
    CHECK(merged.succeeded() && calls == 1);
    const AcrylicInput expected{BASE.m_radius, TINT.m_tint, BASE.m_noise};
    checkMaterial(merged.definition().value(), expected);
    const DesignValue material = merged.snapshot().value().designValue(MATERIAL).value();
    CHECK(equalAcrylic(material.asCustom<AcrylicMaterial>(type).value(), valid(parseAcrylic(expected))));
}

void partialResultsAndRegistryScope()
{
    const Diagnostic note =
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example"), QStringLiteral("Merged")).value(),
                           DiagnosticSeverity::Info,
                           QStringLiteral("Merged fields."))
            .value();
    std::atomic<int> calls{0};
    const TypeRegistry fields = registryFor(
        [&calls, note](const AcrylicInput &lower, const AcrylicInput &upper)
        {
            ++calls;
            AcrylicInput result = lower;
            if (upper.m_noise)
            {
                result.m_noise = upper.m_noise;
            }
            if (upper.m_tint)
            {
                result.m_tint = upper.m_tint;
            }
            return Result<AcrylicInput>::success(result, {note});
        });
    const ThemeDefinition base = layer({BASE.m_radius, {}, {}});
    const ThemeLayer noise = layer({{}, {}, 10});
    const ThemeLayer tint = layer(TINT);
    const Composition partial = EffectiveThemeDefinition::compose(base, {noise}, fields);
    CHECK(partial.hasValue() && calls == 1);
    checkMaterial(partial.value(), {BASE.m_radius, {}, 10});
    const Composition complete = EffectiveThemeDefinition::compose(base, {noise, tint}, fields);
    CHECK(complete.hasValue() && calls == 3);
    checkMaterial(complete.value(), {BASE.m_radius, TINT.m_tint, 10});
    std::atomic<int> replacements{0};
    const TypeRegistry alternate = registryFor(
        [&replacements](const AcrylicInput &, const AcrylicInput &upper)
        {
            ++replacements;
            return Result<AcrylicInput>::success(upper);
        });
    CHECK(!valid(fields.find(TYPE)).sameIdentity(valid(alternate.find(TYPE))));
    checkMaterial(valid(EffectiveThemeDefinition::compose(base, {noise, tint}, alternate)), TINT);
    CHECK(replacements == 2 && calls == 3);
    CHECK(complete.diagnostics().size() == 2);
    for (const Diagnostic &report : complete.diagnostics())
    {
        CHECK(report.id() == note.id() && report.message() == note.message());
    }
}

void rejectedMergeIsAtomic()
{
    const Diagnostic reason = acrylicError(QStringLiteral("Refused"));
    const Diagnostic warning =
        Diagnostic::create(reason.id(), DiagnosticSeverity::Warning, QStringLiteral("Extra detail.")).value();
    const TypeRegistry registry = registryFor(
        [reason, warning](const AcrylicInput &lower, const AcrylicInput &upper)
        {
            CHECK(parseAcrylic(lower).hasValue() && parseAcrylic(upper).hasValue());
            if (upper.m_noise == 99)
            {
                return Result<AcrylicInput>::failure(reason, {warning});
            }
            return Result<AcrylicInput>::success(upper, {warning});
        });
    const Result<ThemeDefinition> base = ThemeDefinition::create({{MATERIAL, TokenDefinition::literal(BASE, TYPE)}});
    const AcrylicInput complete{BASE.m_radius, TINT.m_tint, 99};
    const Result<ThemeLayer> upper = ThemeLayer::create(
        {{MATERIAL, TokenDefinition::literal(complete, TYPE)},
         {X76C_TOKEN_ID("accent"),
          TokenDefinition::literal(*BASE.m_tint,
                                   valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"))))}});
    const Composition result = EffectiveThemeDefinition::compose(base, {base, upper}, registry);
    CHECK(!result.valueOrNull() && result.failureReason());
    CHECK(result.failureReason()->id() == reason.id() && result.failureReason()->message() == reason.message());
    int warnings = 0;
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (const auto details = ThemeDiagnostics::invalidInputDetails(report))
        {
            CHECK(details->m_inputIndex == 2 && details->m_tokenId == MATERIAL && details->m_type == TYPE);
            located = details->m_cause == reason.id();
        }
        else if (&report != result.failureReason())
        {
            CHECK(report.id() == warning.id() && report.message() == warning.message());
            ++warnings;
        }
    }
    CHECK(located && warnings == 2);
}

void reentrantMergeOwnsItsResult()
{
    struct Exception
    {
    };

    const auto input = [](char byte)
    { return valid(ThemeLayer::create({{MATERIAL, TokenDefinition::literal(QByteArray(1, byte), TYPE)}})); };
    ThemeDefinition base = input('a');
    std::vector<ThemeLayer> layers{input('b')};
    TypeRegistry registry;
    char storage[] = {'a', 'b'};
    std::mutex hostMutex;
    const auto merge =
        [&base, &layers, &registry, &storage, &hostMutex, &input](const QByteArray &lower, const QByteArray &upper)
    {
        const std::lock_guard<std::mutex> lock(hostMutex);
        base = input('x');
        layers.clear();
        registry = TypeRegistry{};
        CHECK(lower == "a");
        if (upper == "!")
        {
            throw Exception{};
        }
        CHECK(upper == "b");
        return Result<QByteArray>::success(QByteArray::fromRawData(storage, 2));
    };
    const auto build = [&merge]()
    {
        TypeRegistryBuilder builder;
        const auto parse = [](const QByteArray &bytes) { return Result<QByteArray>::success(bytes); };
        valid(builder.registerType(
            valid(DesignType::custom<QByteArray, QByteArray>(TYPE, parse, std::equal_to<QByteArray>{}, merge))));
        return builder.build();
    };
    registry = build();
    const EffectiveThemeDefinition result = valid(EffectiveThemeDefinition::compose(base, {layers.front()}, registry));
    CHECK(layers.empty() && !registry.find(TYPE).hasValue());
    const ThemeLayer invalid = input('!');
    try
    {
        (void)EffectiveThemeDefinition::compose(input('a'), {invalid}, build());
        CHECK(false);
    }
    catch (const Exception &)
    {
    }
    storage[0] = 'x';
    CHECK(result.find(MATERIAL).value().literalValue<QByteArray>() == QByteArray("ab"));
}
} // namespace

int main()
{
    materialOverrides();
    ineligibleOverridesNeverCallPolicy();
    contractDoesNotEnableFieldMerging();
    partialResultsAndRegistryScope();
    rejectedMergeIsAtomic();
    reentrantMergeOwnsItsResult();
}
