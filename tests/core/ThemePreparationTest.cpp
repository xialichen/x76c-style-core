#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QJsonObject>
#include <QtGlobal>

#include <algorithm>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "AcrylicMaterial.h"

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

const TokenId ACCENT = X76C_TOKEN_ID("accent");

void emptyThemeProducesBothArtifacts()
{
    const Result<ThemeDefinition> empty = ThemeDefinition::create({});
    const ThemePreparationResult result = ThemePreparation::prepare(empty.value(), {}, TypeRegistry{});
    CHECK(result.succeeded());
    CHECK(result.definition() && !result.definition()->find(ACCENT));
    CHECK(result.snapshot() && result.snapshot()->isEmpty());
    CHECK(result.diagnostics().isEmpty());
}

void selectedLayersPreserveNativeValues()
{
    const TokenId label = X76C_TOKEN_ID("button.label");
    const TokenId enabled = X76C_TOKEN_ID("button.enabled");
    const Result<ThemeDefinition> base = ThemeDefinition::create(
        {{ACCENT, TokenDefinition::literal(1)}, {label, TokenDefinition::literal(QStringLiteral("8"))}});
    const ThemeSnapshot snapshot = [&base, &enabled]()
    {
        const Result<ThemeLayer> first =
            ThemeLayer::create({{ACCENT, TokenDefinition::literal(2)}, {enabled, TokenDefinition::literal(false)}});
        const Result<ThemeLayer> last = ThemeLayer::create({{ACCENT, TokenDefinition::literal(8)}});
        const ThemePreparationResult selected = ThemePreparation::prepare(base.value(), {first.value(), last.value()});
        CHECK(selected.succeeded());
        CHECK(selected.definition()->find(ACCENT)->literalValue<int>() == 8);
        return selected.snapshot().value();
    }();
    CHECK(!snapshot.isEmpty() && snapshot.contains(ACCENT));
    CHECK(snapshot.storageType(ACCENT) == typeid(int));
    CHECK(snapshot.storageType(label) == typeid(QString));
    CHECK(snapshot.storageType(enabled) == typeid(bool));
    CHECK(snapshot.nativeValue<int>(ACCENT) == 8);
    CHECK(!snapshot.nativeValue<bool>(ACCENT));
    CHECK(!snapshot.nativeValue<double>(ACCENT));
    CHECK(snapshot.nativeValue<QString>(label) == QStringLiteral("8"));
    CHECK(!snapshot.nativeValue<int>(label));
    CHECK(snapshot.contains(enabled) && snapshot.nativeValue<bool>(enabled) == false);
    CHECK(!snapshot.nativeValue<int>(enabled));
    const ThemeSnapshot original = ThemePreparation::prepare(base.value()).snapshot().value();
    CHECK(original.nativeValue<int>(ACCENT) == 1);
    CHECK(!original.contains(enabled) && !original.nativeValue<bool>(enabled));
    CHECK(!original.storageType(enabled));
    CHECK(snapshot.nativeValue<int>(ACCENT) == 8);
}

void checkRejected(const ThemePreparationResult &result,
                   quint64 index,
                   const TokenId &token,
                   const DiagnosticId &cause,
                   std::optional<TypeId> type = {})
{
    CHECK(!result.succeeded() && !result.definition() && !result.snapshot());
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<ThemeDiagnostics::InvalidInputDetails> details =
            ThemeDiagnostics::invalidInputDetails(report);
        if (details && details->m_inputIndex == index && details->m_tokenId == token && details->m_cause == cause &&
            details->m_type == type)
        {
            return;
        }
    }
    qFatal("Missing diagnostic for selected input");
}

TypeId colorType()
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    return type.value();
}

void failedCompositionNeverPublishesPartialResults()
{
    const ThemeDefinition::Entry accent{ACCENT, TokenDefinition::literal(8)};
    const ThemeDefinition::Entry link{X76C_TOKEN_ID("button.background"),
                                      TokenDefinition::reference(X76C_TOKEN_ID("missing.color"))};
    checkRejected(ThemePreparation::prepareDeclarations({accent}, {{accent, accent}}),
                  1,
                  ACCENT,
                  ThemeDiagnostics::duplicateToken());

    const TokenId border = X76C_TOKEN_ID("border.color");
    const TypeId color = colorType();
    const ThemePreparationResult invalid = ThemePreparation::prepareDeclarations(
        {accent, accent}, {{link, {border, TokenDefinition::literal(QStringLiteral("not-a-color"), color)}}});
    checkRejected(invalid, 0, ACCENT, ThemeDiagnostics::duplicateToken());
    checkRejected(invalid, 1, border, TypeDiagnostics::invalidInput(), color);
    for (const Diagnostic &report : invalid.diagnostics())
    {
        CHECK(report.id() == ThemeDiagnostics::invalidInput() || report.id() == ThemeDiagnostics::duplicateToken() ||
              report.id() == TypeDiagnostics::invalidInput());
    }
}

void mergeRejectionOrExceptionDoesNotFallBack()
{
    using namespace x76c::style::tests;
    const TypeId color = colorType();
    const TokenId material = X76C_TOKEN_ID("window.material");
    const Diagnostic refusal = acrylicError(QStringLiteral("Refused"));

    struct Interrupted
    {
    };

    const auto merge = [refusal](const AcrylicInput &, const AcrylicInput &upper) -> Result<AcrylicInput>
    {
        if (upper.m_noise == 42)
        {
            throw Interrupted{};
        }
        return Result<AcrylicInput>::failure(refusal);
    };
    TypeRegistryBuilder builder;
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parseAcrylic, equalAcrylic, merge, validateAcrylicInput);
    CHECK(builder.registerType(type.value()).hasValue());
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const Result<Dimension> radius = Dimension::fromPixels(8);
    const auto entry = [&material, &radius, &blue](int noise)
    {
        return ThemeLayer::Entry{
            material, TokenDefinition::literal(AcrylicInput{radius.value(), blue.value(), noise}, acrylicId())};
    };
    const auto prepare = [&entry, &blue, &color, &builder](int noise)
    {
        return ThemePreparation::prepareDeclarations(
            {entry(1), {ACCENT, TokenDefinition::literal(blue.value(), color)}}, {{entry(noise)}}, builder.build());
    };
    checkRejected(prepare(2), 1, material, refusal.id(), acrylicId());
    // 第一项失败后不能再合并同一项（42 会抛出），但另一项的独立失败仍应被报告。
    const TokenId other = X76C_TOKEN_ID("panel.material");
    const ThemePreparationResult independent = ThemePreparation::prepareDeclarations(
        {entry(1), {other, entry(1).second}}, {{entry(2)}, {{other, entry(3).second}, entry(42)}}, builder.build());
    checkRejected(independent, 1, material, refusal.id(), acrylicId());
    checkRejected(independent, 2, other, refusal.id(), acrylicId());
    const ThemePreparationResult restarted = ThemePreparation::prepareDeclarations(
        {entry(1)},
        {{entry(2)}, {{material, TokenDefinition::reference(ACCENT)}}, {entry(3)}, {entry(4)}},
        builder.build());
    checkRejected(restarted, 1, material, refusal.id(), acrylicId());
    checkRejected(restarted, 4, material, refusal.id(), acrylicId());
    try
    {
        (void)prepare(42);
        CHECK(false);
    }
    catch (const Interrupted &)
    {
    }
}

void longChainResolvesDuration()
{
    const Result<TypeId> duration = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration"));
    std::vector<ThemeDefinition::Entry> entries;
    TokenId target = ACCENT;
    for (int index = 0; index < 4096; ++index)
    {
        const Result<TokenId> next = TokenId::parse(QStringLiteral("delay.step%1").arg(index, 4, 10, QLatin1Char('0')));
        entries.emplace_back(target, TokenDefinition::reference(next.value()));
        target = next.value();
    }
    entries.emplace_back(target, TokenDefinition::literal(8, duration.value()));
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(std::move(entries));
    CHECK(result.succeeded());
    const DesignValue value = result.snapshot().value().designValue(ACCENT).value();
    CHECK(value.asDuration().value().milliseconds() == 8 && !value.asDimension());
}

void referenceChainKeepsDefinitionsAndValues()
{
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const TokenId shape = X76C_TOKEN_ID("shape.small");
    const TokenId spacing = X76C_TOKEN_ID("spacing.small");
    const TokenId unit = X76C_TOKEN_ID("unit.base");
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    const auto prepare =
        [&](std::optional<TypeId> declared, std::optional<TypeId> target, ThemePreparationOptions options)
    {
        return ThemePreparation::prepareDeclarations({{radius, TokenDefinition::reference(shape, declared)},
                                                      {shape, TokenDefinition::reference(spacing)},
                                                      {spacing, TokenDefinition::reference(unit)},
                                                      {unit, TokenDefinition::literal(8, target)}},
                                                     {},
                                                     {},
                                                     options);
    };
    const ThemePreparationResult plain = prepare({}, {}, {});
    CHECK(plain.succeeded());
    for (const TokenId &id : {radius, shape, spacing, unit})
    {
        CHECK(plain.snapshot().value().nativeValue<int>(id) == 8);
        CHECK(!plain.snapshot().value().designValue(id));
    }
    const ThemePreparationResult sized = prepare(dimension.value(), dimension.value(), {});
    CHECK(sized.succeeded());
    const EffectiveThemeDefinition effective = sized.definition().value();
    CHECK(effective.find(radius).value().referenceTarget() == shape);
    CHECK(effective.find(radius).value().declaredType() == dimension.value());
    CHECK(effective.find(shape).value().referenceTarget() == spacing);
    CHECK(effective.find(spacing).value().referenceTarget() == unit);
    CHECK(!effective.find(shape).value().declaredType() && !effective.find(spacing).value().declaredType());
    CHECK(effective.find(unit).value().literalValue<int>() == 8);
    for (const TokenId &id : {radius, shape, spacing, unit})
    {
        CHECK(sized.snapshot().value().designValue(id).value().asDimension().value().pixels() == 8);
    }

    TokenContract contract;
    contract.m_items.emplace(radius, TokenContract::Item{dimension.value(), true});
    contract.m_extraTokenPolicy = ExtraTokenPolicy::Warn;
    const ThemePreparationResult contracted = prepare({}, dimension.value(), {{}, contract});
    CHECK(contracted.succeeded() && contracted.compatibility() == ContractCompatibility::Compatible);
    CHECK(!contracted.definition().value().find(radius).value().declaredType());
    CHECK(contracted.snapshot().value().designValue(radius).value().asDimension().value().pixels() == 8);
    std::set<TokenId> extras;
    for (const Diagnostic &report : contracted.diagnostics())
    {
        if (const std::optional<TokenId> extra = ThemeDiagnostics::extraTokenDetails(report))
        {
            CHECK(report.severity() == DiagnosticSeverity::Warning);
            extras.insert(*extra);
        }
    }
    CHECK(extras == std::set<TokenId>({shape, spacing, unit}));
    const ThemePreparationResult mismatch = prepare({}, {}, {{}, contract});
    CHECK(!mismatch.succeeded() && !mismatch.snapshot());
    CHECK(!mismatch.definition().value().find(unit).value().declaredType());

    contract.m_maxTokenSegments = 1;
    const ThemePreparationResult limited = prepare({}, dimension.value(), {{}, contract});
    CHECK(!limited.succeeded() && limited.compatibility() == ContractCompatibility::Incompatible);
    std::set<TokenId> exceeded;
    for (const Diagnostic &report : limited.diagnostics())
    {
        if (const std::optional<ThemeDiagnostics::TokenSegmentLimitDetails> details =
                ThemeDiagnostics::tokenSegmentLimitExceededDetails(report))
        {
            exceeded.insert(details->m_tokenId);
        }
    }
    CHECK(exceeded == std::set<TokenId>({radius, shape, spacing, unit}));
}

void selectedBrandChangesOnlyTheNewSnapshot()
{
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenDefinition blue = TokenDefinition::literal(QStringLiteral("#0000ff"), colorType());
    const TokenDefinition purple = TokenDefinition::literal(QStringLiteral("#800080"), colorType());
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{background, TokenDefinition::reference(ACCENT)}, {ACCENT, blue}});
    const Result<ThemeLayer> brand = ThemeLayer::create({{ACCENT, purple}});
    const ThemePreparationResult original = ThemePreparation::prepare(base.value());
    const ThemePreparationResult selected = ThemePreparation::prepare(base.value(), {brand.value()});
    CHECK(original.succeeded() && selected.succeeded());
    CHECK(selected.definition().value().find(background).value().referenceTarget() == ACCENT);
    CHECK(selected.definition().value().find(ACCENT).value().literalValue<QString>() == QStringLiteral("#800080"));
    CHECK(original.definition().value().find(ACCENT).value().literalValue<QString>() == QStringLiteral("#0000ff"));
    const Result<Color> expectedBlue = Color::from8Bit({0, 0, 255});
    const Result<Color> expectedPurple = Color::from8Bit({128, 0, 128});
    for (const TokenId &id : {background, ACCENT})
    {
        CHECK(selected.snapshot().value().designValue(id).value().asColor() == expectedPurple.value());
        CHECK(original.snapshot().value().designValue(id).value().asColor() == expectedBlue.value());
    }
}

void directReferenceFollowsActualType()
{
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const TokenId spacing = X76C_TOKEN_ID("spacing.small");
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    const Result<ThemeDefinition> base = ThemeDefinition::create(
        {{radius, TokenDefinition::reference(spacing)}, {spacing, TokenDefinition::literal(8, dimension.value())}});
    const Result<ThemeLayer> native = ThemeLayer::create({{spacing, TokenDefinition::literal(8)}});
    const ThemePreparationResult sized = ThemePreparation::prepare(base.value());
    CHECK(sized.succeeded());
    const ThemePreparationResult plain = ThemePreparation::prepare(base.value(), {native.value()});
    CHECK(plain.succeeded());
    for (const ThemePreparationResult *result : {&sized, &plain})
    {
        const TokenDefinition link = result->definition().value().find(radius).value();
        CHECK(link.referenceTarget() == spacing && !link.declaredType());
    }
    for (const TokenId &id : {radius, spacing})
    {
        CHECK(sized.snapshot().value().designValue(id).value().asDimension().value().pixels() == 8);
        CHECK(!sized.snapshot().value().storageType(id));
        CHECK(plain.snapshot().value().nativeValue<int>(id) == 8);
        CHECK(!plain.snapshot().value().designValue(id));
    }
}

void flatLiteralsPreserveActualTypes()
{
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const QString blue = QStringLiteral("#0000ff");
    const Result<ThemeDefinition> flat =
        ThemeDefinition::create({{ACCENT, TokenDefinition::literal(blue, colorType())},
                                 {radius, TokenDefinition::literal(8, dimension.value())}});
    const ThemePreparationResult prepared = ThemePreparation::prepare(flat.value());
    CHECK(prepared.succeeded());
    CHECK(prepared.definition()->find(radius)->declaredType() == dimension.value());
    CHECK(prepared.definition()->find(radius)->literalValue<int>() == 8);
    const ThemeSnapshot snapshot = prepared.snapshot().value();
    const Result<Color> expected = Color::from8Bit({0, 0, 255});
    CHECK(snapshot.designValue(ACCENT).value().asColor() == expected.value());
    CHECK(snapshot.designValue(radius).value().asDimension().value().pixels() == 8);
    CHECK(!snapshot.designValue(radius).value().asDuration());
    CHECK(snapshot.contains(radius) && !snapshot.storageType(radius) && !snapshot.nativeValue<int>(radius));
    CHECK(snapshot.contains(ACCENT) && !snapshot.storageType(ACCENT) && !snapshot.nativeValue<QString>(ACCENT));
}

TypeRegistry registryWith(const Result<DesignType> &type)
{
    TypeRegistryBuilder builder;
    CHECK(type.hasValue() && builder.registerType(type.value()).hasValue());
    return builder.build();
}

void sharedReferencesReuseCompleteParsing()
{
    using namespace x76c::style::tests;

    struct Interrupted
    {
    };

    int calls = 0;
    const auto parse = [&calls](const AcrylicInput &input)
    {
        ++calls;
        if (!input.m_noise)
        {
            throw Interrupted{};
        }
        return parseAcrylic(input);
    };
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parse, equalAcrylic, {}, validateAcrylicInput);
    const Result<Dimension> radius = Dimension::fromPixels(2);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    const TokenId panel = X76C_TOKEN_ID("panel");
    const TokenId dialog = X76C_TOKEN_ID("dialog.panel");
    const TokenId window = X76C_TOKEN_ID("window.panel");
    const auto prepare = [&](const AcrylicInput &input)
    {
        return ThemePreparation::prepareDeclarations({{panel, TokenDefinition::literal(input, acrylicId())},
                                                      {ACCENT, TokenDefinition::reference(panel)},
                                                      {dialog, TokenDefinition::reference(ACCENT, acrylicId())},
                                                      {window, TokenDefinition::reference(ACCENT)}},
                                                     {},
                                                     registryWith(type));
    };
    const ThemePreparationResult result = prepare({radius.value(), tint.value(), 9});
    CHECK(result.succeeded() && calls == 1);
    try
    {
        (void)prepare({radius.value(), tint.value(), {}});
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(calls == 2);
    }
    for (const TokenId &id : {dialog, window, ACCENT, panel})
    {
        const DesignValue value = result.snapshot().value().designValue(id).value();
        CHECK(value.type().sameIdentity(type.value()));
        CHECK(equalAcrylic(value.asCustom<AcrylicMaterial>(type.value()).value(), {radius.value(), tint.value(), 9}));
    }
}

void mixedSnapshotKeepsRegisteredIdentity()
{
    using namespace x76c::style::tests;
    const TokenId delay = X76C_TOKEN_ID("delay");
    const TokenId panel = X76C_TOKEN_ID("panel");
    const Result<TypeId> duration = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration"));
    const Result<DesignType> type = partialAcrylicType();
    const Result<Dimension> radius = Dimension::fromPixels(6);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    const AcrylicInput input{radius.value(), tint.value(), 9};
    const ThemeSnapshot snapshot = [&]()
    {
        const ThemePreparationResult result =
            ThemePreparation::prepareDeclarations({{panel, TokenDefinition::literal(input, acrylicId())},
                                                   {delay, TokenDefinition::literal(200, duration.value())},
                                                   {ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"))}},
                                                  {},
                                                  registryWith(type));
        CHECK(result.succeeded());
        return result.snapshot().value();
    }();
    CHECK(snapshot.designValue(delay).value().asDuration().value().milliseconds() == 200);
    CHECK(!snapshot.designValue(ACCENT) && !snapshot.designValue(X76C_TOKEN_ID("absent")));
    CHECK(snapshot.nativeValue<QString>(ACCENT) == QStringLiteral("#0000ff"));
    CHECK(snapshot.contains(panel) && !snapshot.storageType(panel));
    CHECK(!snapshot.nativeValue<AcrylicInput>(panel) && !snapshot.nativeValue<AcrylicMaterial>(panel));
    const DesignValue value = snapshot.designValue(panel).value();
    CHECK(value.type().sameIdentity(type.value()));
    const Result<DesignType> other = partialAcrylicType();
    CHECK(!value.asCustom<AcrylicMaterial>(other.value()));
    CHECK(equalAcrylic(value.asCustom<AcrylicMaterial>(type.value()).value(), {radius.value(), tint.value(), 9}));
}

void incompleteMergedMaterialRetainsEffectiveFields()
{
    using namespace x76c::style::tests;
    const auto merge = [](const AcrylicInput &lower, const AcrylicInput &upper)
    { return Result<AcrylicInput>::success({lower.m_radius, upper.m_tint, upper.m_noise}); };
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parseAcrylic, equalAcrylic, merge, validateAcrylicInput);
    const TokenId panel = X76C_TOKEN_ID("panel");
    const Result<Dimension> radius = Dimension::fromPixels(4);
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{panel, TokenDefinition::literal(AcrylicInput{radius.value(), {}, {}}, acrylicId())},
                                 {ACCENT, TokenDefinition::literal(7)}});
    const Result<ThemeLayer> upper =
        ThemeLayer::create({{panel, TokenDefinition::literal(AcrylicInput{{}, {}, 12}, acrylicId())}});
    const ThemePreparationResult result = ThemePreparation::prepare(base.value(), {upper.value()}, registryWith(type));
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    const TokenDefinition effective = result.definition()->find(panel).value();
    CHECK(effective.declaredType() == acrylicId());
    const AcrylicInput fields = effective.literalValue<AcrylicInput>().value();
    CHECK(fields.m_radius == radius.value() && fields.m_noise == 12 && !fields.m_tint);
    CHECK(!base.value().find(panel)->literalValue<AcrylicInput>()->m_noise);
    CHECK(!upper.value().find(panel)->literalValue<AcrylicInput>()->m_radius);
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    bool original = false;
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        original |= report.id() == missing.id();
        if (report.id().domain() == QStringLiteral("x76c.style.theme") &&
            report.id().code() == QStringLiteral("InvalidDesignValue"))
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const auto matches = [&report](const QString &key, const QString &expected)
            {
                const DiagnosticArgumentValue *arg = report.arguments().find(key);
                return arg && arg->getIf<QString>() && *arg->getIf<QString>() == expected;
            };
            located |= matches(QStringLiteral("tokenId"), panel.toString()) &&
                       matches(QStringLiteral("namespace"), acrylicId().nameSpace()) &&
                       matches(QStringLiteral("localName"), acrylicId().localName()) &&
                       matches(QStringLiteral("causeDomain"), missing.id().domain()) &&
                       matches(QStringLiteral("causeCode"), missing.id().code());
        }
    }
    CHECK(original && located);
}

void completeFailureLocatesPrimaryAndAdditionalErrors()
{
    using namespace x76c::style::tests;
    const DiagnosticId cause = DiagnosticId::create(QStringLiteral("example"), QStringLiteral("Missing")).value();
    const auto report = [&cause](const QString &field, DiagnosticSeverity severity)
    {
        const DiagnosticArgumentsCreationResult args = DiagnosticArguments::create({{QStringLiteral("field"), field}});
        return Diagnostic::create(cause, severity, QStringLiteral("Missing field."), *args.valueOrNull()).value();
    };
    const Diagnostic primary = report(QStringLiteral("radius"), DiagnosticSeverity::Warning);
    const Diagnostic additional = report(QStringLiteral("tint"), DiagnosticSeverity::Error);
    const auto parse = [primary, additional](const AcrylicInput &)
    { return Result<AcrylicMaterial>::failure(primary, {additional}); };
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parse, equalAcrylic, {}, validateAcrylicInput);
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(AcrylicInput{}, acrylicId())}}, {}, registryWith(type));
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    bool mainLocated = false;
    bool otherLocated = false;
    bool original = false;
    for (const Diagnostic &item : result.diagnostics())
    {
        if (item.id() == cause && item.severity() == DiagnosticSeverity::Error)
        {
            const DiagnosticArgumentValue *field = item.arguments().find(QStringLiteral("field"));
            original |= field && field->getIf<QString>() && *field->getIf<QString>() == QStringLiteral("tint");
        }
        if (item.id() != ThemeDiagnostics::invalidDesignValue())
        {
            continue;
        }
        const auto details = ThemeDiagnostics::invalidDesignValueDetails(item);
        CHECK(details && details->m_tokenId == ACCENT && details->m_type == acrylicId() && details->m_cause == cause);
        const DiagnosticArgumentValue *causeField = details->m_causeArguments.find(QStringLiteral("field"));
        CHECK(causeField && causeField->getIf<QString>());
        const DiagnosticArgumentValue *field = item.arguments().find(QStringLiteral("cause.field"));
        const DiagnosticArgumentValue *main = item.arguments().find(QStringLiteral("primary"));
        CHECK(field && field->getIf<QString>() && main && main->getIf<bool>());
        CHECK(*causeField->getIf<QString>() == *field->getIf<QString>() && details->m_primary == *main->getIf<bool>());
        mainLocated |= *main->getIf<bool>() && *field->getIf<QString>() == QStringLiteral("radius");
        otherLocated |= !*main->getIf<bool>() && *field->getIf<QString>() == QStringLiteral("tint");
    }
    CHECK(mainLocated && otherLocated && original);
    CHECK(!ThemeDiagnostics::invalidDesignValueDetails(primary));
    const Diagnostic incomplete = Diagnostic::create(ThemeDiagnostics::invalidDesignValue(),
                                                     DiagnosticSeverity::Error,
                                                     QStringLiteral("Missing cause."))
                                      .value();
    CHECK(!ThemeDiagnostics::invalidDesignValueDetails(incomplete));
}

void completeParserCanReenterOrThrow()
{
    using namespace x76c::style::tests;

    struct Interrupted
    {
    };

    TypeRegistry registry;
    const Diagnostic warning =
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example"), QStringLiteral("Checked")).value(),
                           DiagnosticSeverity::Warning,
                           QStringLiteral("Checked material."))
            .value();
    const auto parse = [&registry, warning](const AcrylicInput &input)
    {
        registry = TypeRegistry{};
        CHECK(ThemePreparation::prepareDeclarations({}).succeeded());
        if (!input.m_noise)
        {
            throw Interrupted{};
        }
        return Result<AcrylicMaterial>::success({*input.m_radius, *input.m_tint, *input.m_noise}, {warning});
    };
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parse, equalAcrylic, {}, validateAcrylicInput);
    registry = registryWith(type);
    const Result<Dimension> radius = Dimension::fromPixels(2);
    const Result<Color> tint = Color::from8Bit({0, 1, 2});
    const TokenDefinition token = TokenDefinition::literal(AcrylicInput{radius.value(), tint.value(), 1}, acrylicId());
    const TokenId other = X76C_TOKEN_ID("panel");
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{ACCENT, token}, {other, token}}, {}, registry);
    CHECK(result.succeeded());
    const ThemeSnapshot snapshot = result.snapshot().value();
    for (const TokenId &id : {ACCENT, other})
    {
        const std::optional<DesignValue> value = snapshot.designValue(id);
        CHECK(value && value->type().sameIdentity(type.value()));
    }
    bool warned = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        warned |= report.id() == warning.id() && report.severity() == DiagnosticSeverity::Warning;
    }
    CHECK(warned);
    try
    {
        (void)ThemePreparation::prepareDeclarations(
            {{ACCENT, TokenDefinition::literal(AcrylicInput{}, acrylicId())}}, {}, registryWith(type));
        CHECK(false);
    }
    catch (const Interrupted &)
    {
    }
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");

void checkUnavailableMaterial(const ThemePreparationResult &result, bool required)
{
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::unavailableType())
        {
            CHECK(report.id().domain() == QStringLiteral("x76c.style.theme"));
            CHECK(report.id().code() == QStringLiteral("UnavailableType"));
            const ThemeDiagnostics::UnavailableTypeDetails details =
                ThemeDiagnostics::unavailableTypeDetails(report).value();
            if (details.m_tokenId == MATERIAL)
            {
                CHECK(details.m_type == tests::acrylicId());
                CHECK(details.m_cause == TypeDiagnostics::unknownType());
                CHECK(details.m_required == required);
                CHECK(report.severity() == (required ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning));
                located = true;
            }
        }
    }
    CHECK(located);
}

const TokenId PANEL = X76C_TOKEN_ID("panel.material");
const TokenId SURFACE = X76C_TOKEN_ID("surface.material");

ThemeDefinition materialChain(int pixels)
{
    const Result<Dimension> radius = Dimension::fromPixels(pixels);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    const tests::AcrylicInput input{radius.value(), tint.value(), 9};
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{PANEL, TokenDefinition::reference(SURFACE)},
                                 {SURFACE, TokenDefinition::reference(MATERIAL)},
                                 {MATERIAL, TokenDefinition::literal(input, tests::acrylicId())},
                                 {ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), colorType())}});
    return base.value();
}

void checkOpaqueChain(const ThemePreparationResult &result, int pixels, bool required)
{
    checkUnavailableMaterial(result, required);
    const EffectiveThemeDefinition definition = result.definition().value();
    CHECK(definition.find(PANEL).value().referenceTarget() == SURFACE);
    CHECK(definition.find(SURFACE).value().referenceTarget() == MATERIAL);
    const TokenDefinition literal = definition.find(MATERIAL).value();
    CHECK(literal.declaredType() == tests::acrylicId());
    const tests::AcrylicInput raw = literal.literalValue<tests::AcrylicInput>().value();
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    CHECK(raw.m_radius.value().pixels() == pixels && raw.m_tint == tint.value() && raw.m_noise == 9);
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::unsupportedExpression());
        CHECK(report.id() != ThemeDiagnostics::missingReferenceTarget());
        CHECK(report.id() != ThemeDiagnostics::missingRequiredToken());
        CHECK(report.id() != ThemeDiagnostics::referenceTypeMismatch());
        CHECK(report.id() != ThemeDiagnostics::invalidDesignValue());
    }
    if (required)
    {
        CHECK(!result.succeeded() && !result.snapshot());
        return;
    }
    CHECK(result.succeeded());
    const ThemeSnapshot snapshot = result.snapshot().value();
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    CHECK(snapshot.designValue(ACCENT).value().asColor() == blue.value());
    CHECK(!snapshot.contains(MATERIAL) && !snapshot.contains(SURFACE) && !snapshot.contains(PANEL));
}

void retryRestoresOnlyValidMaterialChains()
{
    using namespace tests;
    // 输入阶段允许任意半径，由完整解析检查负值。
    const Result<DesignType> type = DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parseAcrylic, equalAcrylic, {}, [](const AcrylicInput &) { return InputValidation::success({}); });
    const Diagnostic negative = acrylicError(QStringLiteral("NegativeRadius"));
    const ThemePreparationOptions options{{ACCENT}};
    for (const int pixels : {6, -1})
    {
        const ThemeDefinition base = materialChain(pixels);
        const ThemePreparationResult opaque = ThemePreparation::prepare(base, {}, {}, options);
        checkOpaqueChain(opaque, pixels, false);
        const ThemePreparationResult retry = ThemePreparation::prepare(base, {}, registryWith(type), options);
        bool invalid = false;
        for (const Diagnostic &report : retry.diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::unavailableType() && report.id() != TypeDiagnostics::unknownType());
            CHECK(report.id() != ThemeDiagnostics::unsupportedExpression());
            CHECK(report.id() != ThemeDiagnostics::referenceTypeMismatch());
            const std::optional<ThemeDiagnostics::InvalidDesignValueDetails> details =
                ThemeDiagnostics::invalidDesignValueDetails(report);
            invalid |= details && details->m_tokenId == MATERIAL && details->m_type == acrylicId() &&
                       details->m_cause == negative.id();
        }
        if (pixels < 0)
        {
            CHECK(invalid && !retry.succeeded() && !retry.snapshot() && retry.definition());
        }
        else
        {
            CHECK(!invalid && retry.succeeded());
            const Result<Dimension> radius = Dimension::fromPixels(6);
            const Result<Color> tint = Color::from8Bit({1, 2, 3});
            for (const TokenId &id : {MATERIAL, SURFACE, PANEL})
            {
                const DesignValue value = retry.snapshot().value().designValue(id).value();
                CHECK(equalAcrylic(value.asCustom<AcrylicMaterial>(type.value()).value(),
                                   {radius.value(), tint.value(), 9}));
            }
        }
        checkOpaqueChain(opaque, pixels, false);
    }
}

TokenContract materialChainContract()
{
    TokenContract contract;
    contract.m_extraTokenPolicy = ExtraTokenPolicy::Reject;
    contract.m_items.emplace(ACCENT, TokenContract::Item{colorType(), true});
    contract.m_items.emplace(MATERIAL, TokenContract::Item{tests::acrylicId()});
    contract.m_items.emplace(SURFACE, TokenContract::Item{});
    contract.m_items.emplace(PANEL, TokenContract::Item{});
    return contract;
}

void materialRequirementsFollowBothReferenceEdges()
{
    const ThemeDefinition base = materialChain(6);
    TokenContract contract = materialChainContract();
    for (const TokenId &id : {MATERIAL, SURFACE, PANEL})
    {
        const ThemePreparationResult caller = ThemePreparation::prepare(base, {}, {}, {{id}, contract});
        checkOpaqueChain(caller, 6, true);
        CHECK(caller.compatibility() == ContractCompatibility::Compatible);
        contract.m_items.at(id).m_required = true;
        const ThemePreparationResult required = ThemePreparation::prepare(base, {}, {}, {{}, contract});
        checkOpaqueChain(required, 6, true);
        CHECK(required.compatibility() == ContractCompatibility::Undetermined);
        contract.m_items.at(id).m_required = false;
    }
}

void editedMaterialChainRespectsExtraTokenPolicy()
{
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const TokenId background = X76C_TOKEN_ID("button.background");
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    ThemeDefinition base = materialChain(6);
    const Result<Dimension> blur = Dimension::fromPixels(12);
    const Result<Color> tint = Color::from8Bit({1, 2, 3});
    const tests::AcrylicInput edited{blur.value(), tint.value(), 9};
    const ThemePatch patch = ThemePatch::set(MATERIAL, TokenDefinition::literal(edited, tests::acrylicId()));
    const Result<PatchChange> change = patch.apply(&base);
    CHECK(change.value() == PatchChange::Changed);
    const Result<ThemeLayer> layer = ThemeLayer::create(
        {{radius, TokenDefinition::literal(8, dimension.value())}, {background, TokenDefinition::reference(ACCENT)}});
    const ThemePreparationResult colors = ThemePreparation::prepare(base, {layer.value()}, {}, {{ACCENT}});
    checkOpaqueChain(colors, 12, false);
    const ThemeSnapshot snapshot = colors.snapshot().value();
    CHECK(snapshot.designValue(radius).value().asDimension().value().pixels() == 8);
    CHECK(snapshot.designValue(background).value().asColor() == snapshot.designValue(ACCENT).value().asColor());
    checkOpaqueChain(ThemePreparation::prepare(base, {layer.value()}, {}, {{ACCENT, MATERIAL}}), 12, true);

    TokenContract contract = materialChainContract();
    const ThemePreparationResult declared = ThemePreparation::prepare(base, {}, {}, {{}, contract});
    checkOpaqueChain(declared, 12, false);
    CHECK(declared.compatibility() == ContractCompatibility::Compatible);
    for (const Diagnostic &report : declared.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::extraToken());
    }
    contract.m_items.erase(MATERIAL);
    for (const ExtraTokenPolicy policy : {ExtraTokenPolicy::Allow, ExtraTokenPolicy::Warn, ExtraTokenPolicy::Reject})
    {
        contract.m_extraTokenPolicy = policy;
        const ThemePreparationResult result = ThemePreparation::prepare(base, {}, {}, {{}, contract});
        bool extra = false;
        for (const Diagnostic &report : result.diagnostics())
        {
            if (report.id() == ThemeDiagnostics::extraToken())
            {
                CHECK(ThemeDiagnostics::extraTokenDetails(report) == MATERIAL);
                CHECK(report.severity() ==
                      (policy == ExtraTokenPolicy::Warn ? DiagnosticSeverity::Warning : DiagnosticSeverity::Error));
                extra = true;
            }
        }
        CHECK(extra == (policy != ExtraTokenPolicy::Allow));
        if (policy == ExtraTokenPolicy::Reject)
        {
            CHECK(!result.succeeded() && !result.snapshot() &&
                  result.compatibility() == ContractCompatibility::Incompatible);
            checkUnavailableMaterial(result, false);
        }
        else
        {
            CHECK(result.compatibility() == ContractCompatibility::Compatible);
            checkOpaqueChain(result, 12, false);
        }
    }
}

void unknownMaterialKeepsOpaqueFields()
{
    const QJsonObject fields{{QStringLiteral("radius"), -1}};
    const TypeId acrylic = tests::acrylicId();
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{MATERIAL, TokenDefinition::literal(fields, acrylic)}});
    CHECK(result.succeeded());
    checkUnavailableMaterial(result, false);
    const TokenDefinition material = result.definition().value().find(MATERIAL).value();
    CHECK(material.declaredType() == acrylic);
    CHECK(material.literalValue<QJsonObject>() == fields);
    CHECK(result.snapshot().value().isEmpty());
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::invalidDesignValue());
    }
}

void requirementsVaryWithoutFilteringTheSnapshot()
{
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    const QJsonObject fields{{QStringLiteral("radius"), -1}};
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), colorType())},
                                 {radius, TokenDefinition::literal(8, dimension.value())},
                                 {MATERIAL, TokenDefinition::literal(fields, tests::acrylicId())}});
    ThemePreparationOptions options;
    options.m_requiredTokens = {ACCENT};
    const ThemePreparationResult colors = ThemePreparation::prepare(base.value(), {}, {}, options);
    CHECK(colors.succeeded());
    checkUnavailableMaterial(colors, false);
    const ThemeSnapshot snapshot = colors.snapshot().value();
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    CHECK(snapshot.designValue(ACCENT).value().asColor() == blue.value());
    CHECK(snapshot.designValue(radius).value().asDimension().value().pixels() == 8);
    CHECK(!snapshot.contains(MATERIAL) && !snapshot.nativeValue<QJsonObject>(MATERIAL) &&
          !snapshot.designValue(MATERIAL));

    options.m_requiredTokens.insert(MATERIAL);
    const ThemePreparationResult rejected = ThemePreparation::prepare(base.value(), {}, {}, options);
    CHECK(!rejected.succeeded() && !rejected.snapshot());
    checkUnavailableMaterial(rejected, true);
    const TokenDefinition material = rejected.definition().value().find(MATERIAL).value();
    CHECK(material.declaredType() == tests::acrylicId() && material.literalValue<QJsonObject>() == fields);
    CHECK(ThemePreparation::prepare(base.value()).succeeded());
}

void missingRequirementsRetainCompletedDefinition()
{
    const TokenId width = X76C_TOKEN_ID("border.width");
    const ThemePreparationOptions options{{width, ACCENT}};
    const ThemePreparationResult empty = ThemePreparation::prepareDeclarations({}, {}, {}, options);
    CHECK(!empty.succeeded() && !empty.snapshot());
    CHECK(empty.definition() && !empty.definition()->find(width));
    bool missingWidth = false;
    bool missingAccent = false;
    for (const Diagnostic &report : empty.diagnostics())
    {
        if (report.id() == ThemeDiagnostics::missingRequiredToken())
        {
            CHECK(report.id().domain() == QStringLiteral("x76c.style.theme"));
            CHECK(report.id().code() == QStringLiteral("MissingRequiredToken"));
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const TokenId token = ThemeDiagnostics::missingRequiredTokenDetails(report).value();
            missingWidth |= token == width;
            missingAccent |= token == ACCENT;
        }
    }
    CHECK(missingWidth && missingAccent);

    const ThemePreparationResult mixed = ThemePreparation::prepareDeclarations(
        {{MATERIAL, TokenDefinition::literal(7, tests::acrylicId())}}, {}, {}, {{MATERIAL, width}});
    CHECK(!mixed.succeeded() && mixed.definition() && !mixed.snapshot());
    checkUnavailableMaterial(mixed, true);
    bool missing = false;
    for (const Diagnostic &report : mixed.diagnostics())
    {
        const std::optional<TokenId> token = ThemeDiagnostics::missingRequiredTokenDetails(report);
        CHECK(token != MATERIAL);
        missing |= token == width;
    }
    CHECK(missing);
}

void optionalMaterialMustParseOnceRegistered()
{
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{MATERIAL, TokenDefinition::literal(tests::AcrylicInput{}, tests::acrylicId())},
                                 {ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), colorType())}});
    const ThemePreparationOptions options{{ACCENT}};
    const ThemePreparationResult opaque = ThemePreparation::prepare(base.value(), {}, {}, options);
    CHECK(opaque.succeeded());
    checkUnavailableMaterial(opaque, false);
    const ThemePreparationResult known =
        ThemePreparation::prepare(base.value(), {}, registryWith(tests::partialAcrylicType()), options);
    CHECK(!known.succeeded() && known.definition() && !known.snapshot());
    bool invalid = false;
    for (const Diagnostic &report : known.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::unavailableType());
        const std::optional<ThemeDiagnostics::InvalidDesignValueDetails> details =
            ThemeDiagnostics::invalidDesignValueDetails(report);
        invalid |= details && details->m_tokenId == MATERIAL && details->m_type == tests::acrylicId();
    }
    CHECK(invalid);
}

Diagnostic diagnosticWith(const DiagnosticId &id, const QVector<DiagnosticArgumentEntry> &fields)
{
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(fields);
    CHECK(arguments.valueOrNull());
    return Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Test."), *arguments.valueOrNull()).value();
}

void requirementDetailsRejectDamagedReports()
{
    using namespace ThemeDiagnostics;
    const DiagnosticId cause = TypeDiagnostics::unknownType();
    const TypeId type = tests::acrylicId();
    const DiagnosticArgumentEntry token(QStringLiteral("tokenId"), MATERIAL.toString());
    const QVector<DiagnosticArgumentEntry> fields{token,
                                                  {QStringLiteral("namespace"), type.nameSpace()},
                                                  {QStringLiteral("localName"), type.localName()},
                                                  {QStringLiteral("causeDomain"), cause.domain()},
                                                  {QStringLiteral("causeCode"), cause.code()},
                                                  {QStringLiteral("required"), true}};
    CHECK(unavailableTypeDetails(diagnosticWith(unavailableType(), fields)).value().m_required);
    CHECK(missingRequiredTokenDetails(diagnosticWith(missingRequiredToken(), {token})) == MATERIAL);
    const DiagnosticId foreignType = DiagnosticId::create(QStringLiteral("other"), unavailableType().code()).value();
    const DiagnosticId foreignToken =
        DiagnosticId::create(QStringLiteral("other"), missingRequiredToken().code()).value();
    CHECK(!unavailableTypeDetails(diagnosticWith(foreignType, fields)));
    CHECK(!unavailableTypeDetails(diagnosticWith(missingRequiredToken(), fields)));
    CHECK(!missingRequiredTokenDetails(diagnosticWith(foreignToken, {token})));
    CHECK(!missingRequiredTokenDetails(diagnosticWith(unavailableType(), fields)));
    CHECK(!missingRequiredTokenDetails(diagnosticWith(missingRequiredToken(), {})));
    for (int index = 0; index < fields.size(); ++index)
    {
        QVector<DiagnosticArgumentEntry> damaged = fields;
        damaged.removeAt(index);
        CHECK(!unavailableTypeDetails(diagnosticWith(unavailableType(), damaged)));
        damaged.append({fields.at(index).name(), quint64{1}});
        CHECK(!unavailableTypeDetails(diagnosticWith(unavailableType(), damaged)));
        if (fields.at(index).name() != QStringLiteral("required"))
        {
            damaged.last() = {fields.at(index).name(), QString{}};
            CHECK(!unavailableTypeDetails(diagnosticWith(unavailableType(), damaged)));
        }
    }
    CHECK(!missingRequiredTokenDetails(diagnosticWith(missingRequiredToken(), {{token.name(), true}})));
    CHECK(!missingRequiredTokenDetails(
        diagnosticWith(missingRequiredToken(), {{token.name(), QStringLiteral("bad id")}})));
}

void unregisteredTypePreservesLookupReason()
{
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(7, x76c::style::tests::acrylicId())}});
    bool found = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        found |= report.id() == TypeDiagnostics::unknownType();
        CHECK(report.id() != ThemeDiagnostics::unsupportedExpression());
    }
    CHECK(found);
}

using Breakpoints = std::set<std::pair<QString, QString>>;

Breakpoints missingReferences(const ThemePreparationResult &result)
{
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    const DiagnosticId missing =
        DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("MissingReferenceTarget")).value();
    Breakpoints found;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == missing)
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const DiagnosticArgumentValue *source = report.arguments().find(QStringLiteral("tokenId"));
            const DiagnosticArgumentValue *target = report.arguments().find(QStringLiteral("referenceTarget"));
            CHECK(source && source->getIf<QString>() && target && target->getIf<QString>());
            found.emplace(*source->getIf<QString>(), *target->getIf<QString>());
        }
    }
    return found;
}

void missingTargetsAreIdentifiedByDirectEdge()
{
    const TokenId action = X76C_TOKEN_ID("action.primary");
    const TokenId brand = X76C_TOKEN_ID("color.brand");
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId border = X76C_TOKEN_ID("input.border");
    const ThemeDefinition::Entry broken{action, TokenDefinition::reference(brand)};
    const Breakpoints shared{{action.toString(), brand.toString()}};
    CHECK(missingReferences(ThemePreparation::prepareDeclarations({broken})) == shared);
    const ThemeDefinition::Entry button{background, TokenDefinition::reference(action)};
    const ThemeDefinition::Entry input{border, TokenDefinition::reference(action)};
    const ThemePreparationResult indirect = ThemePreparation::prepareDeclarations({broken, button});
    CHECK(missingReferences(indirect) == shared);
    CHECK(indirect.definition().value().find(background).value().referenceTarget() == action);
    CHECK(indirect.definition().value().find(action).value().referenceTarget() == brand);
    const ThemePreparationResult both = ThemePreparation::prepareDeclarations({input, broken, button});
    CHECK(missingReferences(both) == shared);
    const EffectiveThemeDefinition definition = both.definition().value();
    CHECK(definition.find(background).value().referenceTarget() == action);
    CHECK(definition.find(border).value().referenceTarget() == action);
    CHECK(definition.find(action).value().referenceTarget() == brand);
    CHECK(!definition.find(brand));

    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const TokenId outline = X76C_TOKEN_ID("color.outline");
    const ThemeDefinition::Entry first{background, TokenDefinition::reference(primary)};
    const ThemeDefinition::Entry second{border, TokenDefinition::reference(outline)};
    const Breakpoints independent{{background.toString(), primary.toString()}, {border.toString(), outline.toString()}};
    CHECK(missingReferences(ThemePreparation::prepareDeclarations({first, second})) == independent);
    CHECK(missingReferences(ThemePreparation::prepareDeclarations({second, first})) == independent);
}

void userLayerBreaksTheSelectedReference()
{
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId secondary = X76C_TOKEN_ID("color.secondary");
    const Result<ThemeDefinition> base =
        ThemeDefinition::create({{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), colorType())},
                                 {background, TokenDefinition::reference(ACCENT)}});
    const Result<ThemeLayer> brand =
        ThemeLayer::create({{ACCENT, TokenDefinition::literal(QStringLiteral("#800080"), colorType())}});
    const Result<ThemeLayer> user = ThemeLayer::create({{background, TokenDefinition::reference(secondary)}});
    const ThemePreparationResult result = ThemePreparation::prepare(base.value(), {brand.value(), user.value()});
    const Breakpoints expected{{background.toString(), secondary.toString()}};
    CHECK(missingReferences(result) == expected);
    const EffectiveThemeDefinition definition = result.definition().value();
    CHECK(definition.find(ACCENT).value().literalValue<QString>() == QStringLiteral("#800080"));
    CHECK(definition.find(background).value().referenceTarget() == secondary);
    CHECK(base.value().find(background).value().referenceTarget() == ACCENT);
    bool located = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<ThemeDiagnostics::MissingReferenceTargetDetails> details =
            ThemeDiagnostics::missingReferenceTargetDetails(report);
        if (report.id() == ThemeDiagnostics::missingReferenceTarget())
        {
            CHECK(details && details->m_tokenId == background && details->m_referenceTarget == secondary);
            located = true;
        }
    }
    CHECK(located);
}

void missingTargetDetailsRejectDamagedReports()
{
    using namespace ThemeDiagnostics;
    const DiagnosticId id = missingReferenceTarget();
    const DiagnosticId foreign = DiagnosticId::create(QStringLiteral("other"), id.code()).value();
    const QVector<DiagnosticArgumentEntry> fields{{QStringLiteral("tokenId"), QStringLiteral("action.primary")},
                                                  {QStringLiteral("referenceTarget"), QStringLiteral("color.brand")}};
    CHECK(!missingReferenceTargetDetails(diagnosticWith(foreign, fields)));
    CHECK(!missingReferenceTargetDetails(diagnosticWith(missingRequiredToken(), fields)));
    for (int index = 0; index < 2; ++index)
    {
        QVector<DiagnosticArgumentEntry> damaged = fields;
        damaged.removeAt(index);
        CHECK(!missingReferenceTargetDetails(diagnosticWith(id, damaged)));
        damaged.append({fields.at(index).name(), true});
        CHECK(!missingReferenceTargetDetails(diagnosticWith(id, damaged)));
        damaged.last() = {fields.at(index).name(), QStringLiteral("bad id")};
        CHECK(!missingReferenceTargetDetails(diagnosticWith(id, damaged)));
    }
    CHECK(!missingReferenceTargetDetails(diagnosticWith(
        id, {{QStringLiteral("tokenId"), ACCENT.toString()}, {QStringLiteral("referenceTarget"), ACCENT.toString()}})));
}

void onlyUndefinedTargetsBreakReferences()
{
    const TokenId missing = X76C_TOKEN_ID("missing");
    const TokenId middle = X76C_TOKEN_ID("middle");
    const TokenId cycle = X76C_TOKEN_ID("cycle");
    const TokenId unknown = X76C_TOKEN_ID("unknown");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{middle, TokenDefinition::reference(missing)},
         {X76C_TOKEN_ID("first"), TokenDefinition::reference(middle)},
         {X76C_TOKEN_ID("second"), TokenDefinition::reference(middle)},
         {cycle, TokenDefinition::reference(cycle)},
         {unknown, TokenDefinition::literal(8, tests::acrylicId())},
         {X76C_TOKEN_ID("alias"), TokenDefinition::reference(unknown)},
         {ACCENT, TokenDefinition::literal(8)},
         {X76C_TOKEN_ID("typed"), TokenDefinition::reference(ACCENT, colorType())}});
    const Breakpoints expected{{middle.toString(), missing.toString()}};
    CHECK(missingReferences(result) == expected);
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<TokenId> unsupported = ThemeDiagnostics::unsupportedExpressionDetails(report);
        CHECK(unsupported != middle && unsupported != X76C_TOKEN_ID("first") && unsupported != X76C_TOKEN_ID("second"));
    }
}

Breakpoints cycleEdges(const ThemePreparationResult &result)
{
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    const DiagnosticId cycle =
        DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceCycle")).value();
    CHECK(ThemeDiagnostics::referenceCycle() == cycle);
    Breakpoints edges;
    for (const Diagnostic &report : result.diagnostics())
    {
        const std::optional<ThemeDiagnostics::ReferenceCycleDetails> edge =
            ThemeDiagnostics::referenceCycleDetails(report);
        CHECK(edge.has_value() == (report.id() == cycle));
        if (edge)
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const DiagnosticArgumentValue *source = report.arguments().find(QStringLiteral("tokenId"));
            const DiagnosticArgumentValue *target = report.arguments().find(QStringLiteral("referenceTarget"));
            CHECK(source && source->getIf<QString>() && target && target->getIf<QString>());
            CHECK(edge->m_tokenId.toString() == *source->getIf<QString>());
            CHECK(edge->m_referenceTarget.toString() == *target->getIf<QString>());
            edges.emplace(edge->m_tokenId.toString(), edge->m_referenceTarget.toString());
        }
    }
    return edges;
}

void incompleteMergeCannotEstablishFinalReferences()
{
    using namespace x76c::style::tests;
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const Result<Dimension> radius = Dimension::fromPixels(4);
    const TokenDefinition lower = TokenDefinition::literal(AcrylicInput{radius.value(), {}, {}}, acrylicId());
    const TokenDefinition upper = TokenDefinition::literal(AcrylicInput{{}, {}, 12}, acrylicId());
    const TokenDefinition blue = TokenDefinition::literal(QStringLiteral("#0000ff"), colorType());
    TokenContract contract;
    contract.m_items.emplace(background, TokenContract::Item{colorType(), true});
    // 后层会补足目标并解除自引用，但材质合并缺少色调，不能采用任何部分结果。
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{MATERIAL, lower},
                                               {background, TokenDefinition::reference(primary)},
                                               {ACCENT, TokenDefinition::reference(ACCENT)}},
                                              {{{MATERIAL, upper}}, {{primary, blue}, {ACCENT, blue}}},
                                              registryWith(partialAcrylicType()),
                                              {{}, contract});
    const Diagnostic cause = acrylicError(QStringLiteral("MissingField"));
    checkRejected(result, 1, MATERIAL, cause.id(), acrylicId());
    CHECK(result.compatibility() == ContractCompatibility::Undetermined);
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::missingReferenceTarget());
        CHECK(report.id() != ThemeDiagnostics::referenceCycle());
        CHECK(report.id() != ThemeDiagnostics::referenceTypeMismatch());
    }
}

void requiringOnlyAccentDoesNotLimitReferenceChecks()
{
    const ThemeDefinition::Entry accent{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), colorType())};
    const ThemePreparationOptions options{{ACCENT}, {}};
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const ThemePreparationResult missing = ThemePreparation::prepareDeclarations(
        {accent, {background, TokenDefinition::reference(primary, colorType())}}, {}, {}, options);
    const Breakpoints broken{{background.toString(), primary.toString()}};
    CHECK(missingReferences(missing) == broken);
    for (const Diagnostic &report : missing.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::referenceTypeMismatch());
    }

    const ThemePreparationResult cycle = ThemePreparation::prepareDeclarations(
        {accent, {background, TokenDefinition::reference(primary)}, {primary, TokenDefinition::reference(background)}},
        {},
        {},
        options);
    const Breakpoints edges{{background.toString(), primary.toString()}, {primary.toString(), background.toString()}};
    CHECK(cycleEdges(cycle) == edges);
}

void independentReferenceErrorsKeepContractWarnings()
{
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const TokenId border = X76C_TOKEN_ID("input.border");
    const TokenId secondary = X76C_TOKEN_ID("color.secondary");
    const TokenId a = X76C_TOKEN_ID("color.a");
    const TokenId b = X76C_TOKEN_ID("color.b");
    const TokenId note = X76C_TOKEN_ID("preview.note");
    std::vector<ThemeDefinition::Entry> entries{{background, TokenDefinition::reference(primary, colorType())},
                                                {a, TokenDefinition::reference(b)},
                                                {b, TokenDefinition::reference(a)}};
    const Breakpoints cycle{{a.toString(), b.toString()}, {b.toString(), a.toString()}};
    Breakpoints missing{{background.toString(), primary.toString()}};
    const ThemePreparationResult initial = ThemePreparation::prepareDeclarations(entries);
    CHECK(missingReferences(initial) == missing);
    CHECK(cycleEdges(initial) == cycle);

    TokenContract contract;
    contract.m_extraTokenPolicy = ExtraTokenPolicy::Warn;
    for (const TokenId &id : {background, primary, border, secondary, a, b})
    {
        contract.m_items.emplace(id, TokenContract::Item{colorType()});
    }
    entries.push_back({note, TokenDefinition::literal(1)});
    const TokenId width = X76C_TOKEN_ID("border.width");
    const auto check = [&](ContractCompatibility expected)
    {
        const ThemePreparationResult result = ThemePreparation::prepareDeclarations(entries, {}, {}, {{}, contract});
        CHECK(missingReferences(result) == missing);
        CHECK(cycleEdges(result) == cycle);
        CHECK(result.compatibility() == expected);
        bool violated = false;
        bool warned = false;
        for (const Diagnostic &report : result.diagnostics())
        {
            CHECK(report.id() != ThemeDiagnostics::referenceTypeMismatch());
            CHECK(report.id() != ThemeDiagnostics::invalidDesignValue());
            CHECK(report.id() != TypeDiagnostics::invalidInput());
            if (report.id() == ThemeDiagnostics::missingContractToken())
            {
                CHECK(ThemeDiagnostics::missingContractTokenDetails(report) == width);
                CHECK(report.severity() == DiagnosticSeverity::Error);
                violated = true;
            }
            if (report.id() == ThemeDiagnostics::extraToken())
            {
                CHECK(report.severity() == DiagnosticSeverity::Warning);
                CHECK(ThemeDiagnostics::extraTokenDetails(report) == note);
                warned = true;
            }
        }
        CHECK(warned);
        CHECK(violated == (expected == ContractCompatibility::Incompatible));
        return result;
    };
    check(ContractCompatibility::Undetermined);
    entries.push_back({border, TokenDefinition::reference(secondary)});
    missing.emplace(border.toString(), secondary.toString());
    check(ContractCompatibility::Undetermined);
    std::reverse(entries.begin(), entries.end());
    check(ContractCompatibility::Undetermined);

    // 缺少实现时，既不能判定负半径非法，也不能推断引用的类型不匹配。
    const Result<Dimension> radius = Dimension::fromPixels(-1);
    const tests::AcrylicInput opaque{radius.value(), {}, {}};
    entries.push_back({MATERIAL, TokenDefinition::literal(opaque, tests::acrylicId())});
    entries.push_back({PANEL, TokenDefinition::reference(MATERIAL, colorType())});
    contract.m_items.emplace(MATERIAL, TokenContract::Item{tests::acrylicId()});
    contract.m_items.emplace(PANEL, TokenContract::Item{});
    checkUnavailableMaterial(check(ContractCompatibility::Undetermined), false);
    contract.m_items.emplace(width, TokenContract::Item{{}, true});
    checkUnavailableMaterial(check(ContractCompatibility::Incompatible), false);
}

void selfReferenceIsASingleMemberCycle()
{
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::reference(ACCENT)}, {X76C_TOKEN_ID("usable"), TokenDefinition::literal(8)}});
    const Breakpoints expected{{ACCENT.toString(), ACCENT.toString()}};
    CHECK(cycleEdges(result) == expected);
    CHECK(missingReferences(result).empty());
    CHECK(result.definition().value().find(ACCENT).value().referenceTarget() == ACCENT);
}

void mutualReferencesSurviveDeclarationReordering()
{
    const TokenId action = X76C_TOKEN_ID("action.primary");
    const TokenId brand = X76C_TOKEN_ID("color.brand");
    const ThemeDefinition::Entry first{action, TokenDefinition::reference(brand)};
    const ThemeDefinition::Entry second{brand, TokenDefinition::reference(action)};
    const Breakpoints expected{{action.toString(), brand.toString()}, {brand.toString(), action.toString()}};
    CHECK(cycleEdges(ThemePreparation::prepareDeclarations({first, second})) == expected);
    CHECK(cycleEdges(ThemePreparation::prepareDeclarations({second, first})) == expected);
}

void externalReferencesLeadToButDoNotJoinTheCycle()
{
    const TokenId action = X76C_TOKEN_ID("action.primary");
    const TokenId brand = X76C_TOKEN_ID("color.brand");
    const TokenId button = X76C_TOKEN_ID("button.background");
    const TokenId alias = X76C_TOKEN_ID("alias");
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{button, TokenDefinition::reference(action)},
                                               {action, TokenDefinition::reference(brand)},
                                               {brand, TokenDefinition::reference(action)},
                                               {alias, TokenDefinition::reference(button)}});
    const Breakpoints expected{{action.toString(), brand.toString()}, {brand.toString(), action.toString()}};
    CHECK(cycleEdges(result) == expected);
    CHECK(missingReferences(result).empty());
    const EffectiveThemeDefinition definition = result.definition().value();
    CHECK(definition.find(alias).value().referenceTarget() == button);
    CHECK(definition.find(button).value().referenceTarget() == action);
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(report));
    }
}

void cycleDetailsRequireTheCompleteIdentityAndBothTokens()
{
    using namespace ThemeDiagnostics;
    const DiagnosticId id = referenceCycle();
    const DiagnosticId foreign = DiagnosticId::create(QStringLiteral("other"), id.code()).value();
    const QVector<DiagnosticArgumentEntry> fields{{QStringLiteral("tokenId"), ACCENT.toString()},
                                                  {QStringLiteral("referenceTarget"), ACCENT.toString()}};
    const std::optional<ReferenceCycleDetails> self = referenceCycleDetails(diagnosticWith(id, fields));
    CHECK(self && self->m_tokenId == ACCENT && self->m_referenceTarget == ACCENT);
    CHECK(!referenceCycleDetails(diagnosticWith(foreign, fields)));
    CHECK(!referenceCycleDetails(diagnosticWith(missingReferenceTarget(), fields)));
    for (int index = 0; index < 2; ++index)
    {
        QVector<DiagnosticArgumentEntry> damaged = fields;
        damaged.removeAt(index);
        CHECK(!referenceCycleDetails(diagnosticWith(id, damaged)));
        damaged.append({fields.at(index).name(), true});
        CHECK(!referenceCycleDetails(diagnosticWith(id, damaged)));
        damaged.last() = {fields.at(index).name(), QStringLiteral("bad id")};
        CHECK(!referenceCycleDetails(diagnosticWith(id, damaged)));
    }
}

void selectedLayerClosesTheCycle()
{
    const TokenId a = X76C_TOKEN_ID("a");
    const TokenId b = X76C_TOKEN_ID("b");
    const Result<ThemeDefinition> base = ThemeDefinition::create(
        {{a, TokenDefinition::reference(b)}, {b, TokenDefinition::literal(QStringLiteral("#0000ff"), colorType())}});
    const Result<ThemeLayer> layer = ThemeLayer::create({{b, TokenDefinition::reference(a)}});
    const ThemePreparationResult result = ThemePreparation::prepare(base.value(), {layer.value()});
    const Breakpoints expected{{a.toString(), b.toString()}, {b.toString(), a.toString()}};
    CHECK(cycleEdges(result) == expected);
    const EffectiveThemeDefinition definition = result.definition().value();
    CHECK(definition.find(a).value().referenceTarget() == b);
    CHECK(definition.find(b).value().referenceTarget() == a);
    CHECK(base.value().find(b).value().literalValue<QString>() == QStringLiteral("#0000ff"));
    CHECK(ThemePreparation::prepare(base.value(), {}).succeeded());
}

void independentCyclesExcludeTheIncomingPath()
{
    const TokenId first = X76C_TOKEN_ID("ring.first");
    const TokenId second = X76C_TOKEN_ID("ring.second");
    const TokenId third = X76C_TOKEN_ID("ring.third");
    const TokenId broken = X76C_TOKEN_ID("broken");
    const TokenId missing = X76C_TOKEN_ID("missing");
    const ThemePreparationResult result =
        ThemePreparation::prepareDeclarations({{X76C_TOKEN_ID("alias"), TokenDefinition::reference(second)},
                                               {first, TokenDefinition::reference(second)},
                                               {second, TokenDefinition::reference(third)},
                                               {third, TokenDefinition::reference(first)},
                                               {ACCENT, TokenDefinition::reference(ACCENT)},
                                               {broken, TokenDefinition::reference(missing)}});
    const Breakpoints cycles{{first.toString(), second.toString()},
                             {second.toString(), third.toString()},
                             {third.toString(), first.toString()},
                             {ACCENT.toString(), ACCENT.toString()}};
    const Breakpoints absent{{broken.toString(), missing.toString()}};
    CHECK(cycleEdges(result) == cycles);
    CHECK(missingReferences(result) == absent);
}

void unresolvedChainsDoNotPublishPartialValues()
{
    const TokenId first = X76C_TOKEN_ID("button.radius");
    const TokenId second = X76C_TOKEN_ID("shape.small");
    for (const TokenId &target : {first, second, X76C_TOKEN_ID("missing")})
    {
        const ThemePreparationResult result =
            ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(8)},
                                                   {first, TokenDefinition::reference(second)},
                                                   {second, TokenDefinition::reference(target)}});
        CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    }
    const ThemePreparationResult unknown = ThemePreparation::prepareDeclarations(
        {{first, TokenDefinition::reference(second)}, {second, TokenDefinition::literal(8, tests::acrylicId())}},
        {},
        {},
        {{first}});
    CHECK(!unknown.succeeded() && unknown.definition() && !unknown.snapshot());
    bool found = false;
    for (const Diagnostic &report : unknown.diagnostics())
    {
        found |= report.id() == TypeDiagnostics::unknownType();
    }
    CHECK(found);
}

void incompatibleReferencesNeverBecomeNativeValues()
{
    const TokenId link = X76C_TOKEN_ID("button.background");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(1)}, {link, TokenDefinition::reference(ACCENT, colorType())}});
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    CHECK(result.definition()->find(link)->referenceTarget() == ACCENT);
    bool foundLink = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        CHECK(report.id() != ThemeDiagnostics::unsupportedExpression());
        if (const auto details = ThemeDiagnostics::referenceTypeMismatchDetails(report))
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            foundLink |= details->m_tokenId == link && details->m_referenceTarget == ACCENT &&
                         details->m_expected == colorType();
        }
    }
    CHECK(foundLink);
}

void unsupportedExpressionChecksItsOwnArguments()
{
    const TokenId link = X76C_TOKEN_ID("button.background");
    const DiagnosticId unsupported =
        DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("UnsupportedExpression")).value();
    CHECK(unsupported == ThemeDiagnostics::unsupportedExpression());
    CHECK(ThemeDiagnostics::unsupportedExpressionDetails(
              diagnosticWith(unsupported, {{QStringLiteral("tokenId"), link.toString()}})) == link);
    const Diagnostic incomplete = Diagnostic::create(ThemeDiagnostics::unsupportedExpression(),
                                                     DiagnosticSeverity::Error,
                                                     QStringLiteral("Missing token."))
                                      .value();
    CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(incomplete));
    const DiagnosticId foreign = DiagnosticId::create(QStringLiteral("other"), incomplete.id().code()).value();
    const QString key = QStringLiteral("tokenId");
    CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(diagnosticWith(foreign, {{key, link.toString()}})));
    CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(diagnosticWith(incomplete.id(), {{key, quint64{1}}})));
    CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(
        diagnosticWith(incomplete.id(), {{key, QStringLiteral("bad id")}})));
}
} // namespace

int main()
{
    emptyThemeProducesBothArtifacts();
    selectedLayersPreserveNativeValues();
    failedCompositionNeverPublishesPartialResults();
    mergeRejectionOrExceptionDoesNotFallBack();
    longChainResolvesDuration();
    referenceChainKeepsDefinitionsAndValues();
    selectedBrandChangesOnlyTheNewSnapshot();
    directReferenceFollowsActualType();
    flatLiteralsPreserveActualTypes();
    sharedReferencesReuseCompleteParsing();
    mixedSnapshotKeepsRegisteredIdentity();
    incompleteMergedMaterialRetainsEffectiveFields();
    completeFailureLocatesPrimaryAndAdditionalErrors();
    completeParserCanReenterOrThrow();
    editedMaterialChainRespectsExtraTokenPolicy();
    materialRequirementsFollowBothReferenceEdges();
    retryRestoresOnlyValidMaterialChains();
    unknownMaterialKeepsOpaqueFields();
    requirementsVaryWithoutFilteringTheSnapshot();
    missingRequirementsRetainCompletedDefinition();
    optionalMaterialMustParseOnceRegistered();
    requirementDetailsRejectDamagedReports();
    unregisteredTypePreservesLookupReason();
    missingTargetsAreIdentifiedByDirectEdge();
    userLayerBreaksTheSelectedReference();
    missingTargetDetailsRejectDamagedReports();
    onlyUndefinedTargetsBreakReferences();
    independentCyclesExcludeTheIncomingPath();
    selectedLayerClosesTheCycle();
    incompleteMergeCannotEstablishFinalReferences();
    requiringOnlyAccentDoesNotLimitReferenceChecks();
    independentReferenceErrorsKeepContractWarnings();
    selfReferenceIsASingleMemberCycle();
    mutualReferencesSurviveDeclarationReordering();
    externalReferencesLeadToButDoNotJoinTheCycle();
    cycleDetailsRequireTheCompleteIdentityAndBothTokens();
    unresolvedChainsDoNotPublishPartialValues();
    incompatibleReferencesNeverBecomeNativeValues();
    unsupportedExpressionChecksItsOwnArguments();
}
