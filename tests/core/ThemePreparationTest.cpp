#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QJsonObject>
#include <QtGlobal>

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

void unsupportedExpressionsNeverBecomeNativeValues()
{
    const TokenId link = X76C_TOKEN_ID("button.background");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(1)}, {link, TokenDefinition::reference(ACCENT)}});
    CHECK(!result.succeeded() && result.definition() && !result.snapshot());
    CHECK(result.definition()->find(link)->referenceTarget() == ACCENT);
    bool foundLink = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id().domain() == QStringLiteral("x76c.style.theme") &&
            report.id().code() == QStringLiteral("UnsupportedExpression"))
        {
            CHECK(report.id() == ThemeDiagnostics::unsupportedExpression());
            CHECK(report.severity() == DiagnosticSeverity::Error);
            const DiagnosticArgumentValue *argument = report.arguments().find(QStringLiteral("tokenId"));
            CHECK(argument && argument->getIf<QString>());
            const QString token = *argument->getIf<QString>();
            const std::optional<TokenId> id = ThemeDiagnostics::unsupportedExpressionDetails(report);
            CHECK(id && id->toString() == token);
            foundLink |= token == link.toString();
        }
    }
    CHECK(foundLink);
    const Diagnostic incomplete = Diagnostic::create(ThemeDiagnostics::unsupportedExpression(),
                                                     DiagnosticSeverity::Error,
                                                     QStringLiteral("Missing token."))
                                      .value();
    CHECK(!ThemeDiagnostics::unsupportedExpressionDetails(incomplete));
}
} // namespace

int main()
{
    emptyThemeProducesBothArtifacts();
    selectedLayersPreserveNativeValues();
    failedCompositionNeverPublishesPartialResults();
    mergeRejectionOrExceptionDoesNotFallBack();
    flatLiteralsPreserveActualTypes();
    mixedSnapshotKeepsRegisteredIdentity();
    incompleteMergedMaterialRetainsEffectiveFields();
    completeFailureLocatesPrimaryAndAdditionalErrors();
    completeParserCanReenterOrThrow();
    unknownMaterialKeepsOpaqueFields();
    requirementsVaryWithoutFilteringTheSnapshot();
    missingRequirementsRetainCompletedDefinition();
    optionalMaterialMustParseOnceRegistered();
    requirementDetailsRejectDamagedReports();
    unregisteredTypePreservesLookupReason();
    unsupportedExpressionsNeverBecomeNativeValues();
}
