#include "AcrylicMaterial.h"
#include "ConcurrentOperations.h"

#include <x76c/style/ThemeDefinition.h>

#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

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
using namespace x76c::style::tests;

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

template <typename T> void rejected(const Result<T> &result, const DiagnosticId &id)
{
    CHECK(!result.valueOrNull() && result.failureReason() && result.failureReason()->id() == id);
}

TypeRegistry withType(const DesignType &definition)
{
    TypeRegistryBuilder builder;
    CHECK(valid(builder.registerType(definition)).sameIdentity(definition));
    return builder.build();
}

void registration()
{
    const DesignType definition = valid(acrylicType());
    TypeRegistry table = withType(definition);
    const TypeRegistry editor = table;
    table = TypeRegistry();
    rejected(table.find(acrylicId()), TypeDiagnostics::unknownType());
    const DesignType found = valid(editor.find(acrylicId()));
    CHECK(found.id() == acrylicId() && found.sameIdentity(definition));
    CHECK(!found.sameIdentity(valid(acrylicType())));
    const TypeId color = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
    CHECK(valid(editor.find(color)).sameIdentity(valid(table.find(color))));
}

void missingOperations()
{
    rejected(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), {}, equalAcrylic),
             TypeDiagnostics::invalidDefinition());
    rejected(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, {}),
             TypeDiagnostics::invalidDefinition());
}

AcrylicInput complete()
{
    return {valid(Dimension::fromPixels(8.5)), valid(Color::from8Bit({20, 30, 40, 128})), 12};
}

AcrylicInput tintedInput()
{
    AcrylicInput input = complete();
    input.m_tint = valid(Color::from8Bit({21, 30, 40, 128}));
    return input;
}

TypeRegistry materialTable()
{
    return withType(valid(acrylicType()));
}

void checkConflict(const Result<DesignType> &result, const TypeId &id)
{
    rejected(result, TypeDiagnostics::duplicateId());
    const Diagnostic &reason = *result.failureReason();
    CHECK(reason.severity() == DiagnosticSeverity::Error);
    const DiagnosticArgumentValue *scope = reason.arguments().find(QStringLiteral("namespace"));
    const DiagnosticArgumentValue *name = reason.arguments().find(QStringLiteral("localName"));
    CHECK(scope && scope->getIf<QString>() && *scope->getIf<QString>() == id.nameSpace());
    CHECK(name && name->getIf<QString>() && *name->getIf<QString>() == id.localName());
}

void duplicateRegistration()
{
    TypeRegistryBuilder builder;
    const DesignType original = valid(acrylicType());
    valid(builder.registerType(original));
    const TypeRegistry before = builder.build();
    const DesignValue value = valid(valid(before.find(acrylicId())).parseCustom(complete()));
    checkConflict(builder.registerType(original), acrylicId());
    const TypeRegistry repeated = builder.build();
    checkConflict(builder.registerType(valid(acrylicType())), acrylicId());
    const TypeRegistry after = builder.build();
    for (const TypeRegistry &table : {before, repeated, after})
    {
        const DesignType found = valid(table.find(acrylicId()));
        CHECK(found.sameIdentity(original));
        CHECK(valid(found.parseCustom(complete())) == value);
    }
}

DesignValue builtinValue(const DesignType &type)
{
    if (type.id().localName() == QStringLiteral("Color"))
    {
        return valid(type.parse8Bit({20, 30, 40, 128}));
    }
    return valid(type.parseNumber(150));
}

void reservedIdentifiers()
{
    TypeRegistryBuilder builder;
    const TypeRegistry before = builder.build();
    for (const QString &name : {QStringLiteral("Color"), QStringLiteral("Dimension"), QStringLiteral("Duration")})
    {
        const TypeId id = valid(TypeId::create(QStringLiteral("x76c.style"), name));
        const DesignType impostor =
            valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(id, parseAcrylic, equalAcrylic));
        checkConflict(builder.registerType(impostor), id);
        const DesignType retained = valid(builder.build().find(id));
        CHECK(retained.sameIdentity(valid(before.find(id))));
        CHECK(builtinValue(retained) == builtinValue(valid(TypeRegistry().find(id))));
    }
    const TypeRegistry after = builder.build();
    const DesignType added = valid(builder.registerType(valid(acrylicType())));
    CHECK(valid(builder.build().find(acrylicId())).sameIdentity(added));
    rejected(after.find(acrylicId()), TypeDiagnostics::unknownType());
}

const QString ELEVATION = QStringLiteral("Elevation");

TypeId modernElevationId()
{
    return valid(TypeId::create(QStringLiteral("modern"), ELEVATION));
}

template <typename T> Result<T> accept(const T &value)
{
    return Result<T>::success(value);
}

DesignType levelType(const TypeId &id, std::atomic<int> &calls)
{
    const auto equal = [&calls](int left, int right)
    {
        ++calls;
        return left == right;
    };
    return valid(DesignType::custom<int, int>(id, accept<int>, equal));
}

void independentNames()
{
    std::atomic<int> calls{0};
    TypeRegistryBuilder builder;
    const TypeId modern = modernElevationId();
    const DesignType first = valid(builder.registerType(levelType(modern, calls)));
    checkConflict(builder.registerType(levelType(modern, calls)), modern);
    const TypeRegistry before = builder.build();
    const TypeId fluent = valid(TypeId::create(QStringLiteral("fluent"), ELEVATION));
    const DesignType second = valid(builder.registerType(levelType(fluent, calls)));
    rejected(before.find(fluent), TypeDiagnostics::unknownType());
    const TypeRegistry table = builder.build();
    CHECK(valid(table.find(modern)).sameIdentity(first));
    CHECK(valid(table.find(fluent)).sameIdentity(second));
    rejected(table.find(valid(TypeId::create(QStringLiteral("Modern"), ELEVATION))), TypeDiagnostics::unknownType());
    rejected(table.find(valid(TypeId::create(QStringLiteral("modern"), QStringLiteral("elevation")))),
             TypeDiagnostics::unknownType());
}

struct Shadow
{
    int m_offset;
    int m_blur;
};

void isolatedElevations()
{
    std::atomic<int> levelCalls{0};
    std::atomic<int> shadowCalls{0};
    const TypeId id = modernElevationId();
    const TypeRegistry levels = withType(levelType(id, levelCalls));
    TypeRegistry current = levels;
    const DesignType level = valid(current.find(id));
    const DesignValue old = valid(level.parseCustom(3));
    const auto equal = [&shadowCalls](const Shadow &left, const Shadow &right)
    {
        ++shadowCalls;
        return left.m_offset == right.m_offset && left.m_blur == right.m_blur;
    };
    current = withType(valid(DesignType::custom<Shadow, Shadow>(id, accept<Shadow>, equal)));
    const DesignType shadow = valid(current.find(id));
    const Shadow input{3, 8};
    const DesignValue value = valid(shadow.parseCustom(input));
    CHECK(!level.sameIdentity(shadow));
    rejected(shadow.parseCustom(3), TypeDiagnostics::invalidInput());
    rejected(level.parseCustom(input), TypeDiagnostics::invalidInput());
    CHECK(!old.asCustom<Shadow>(shadow) && !value.asCustom<int>(level));
    CHECK(old != value && value != old);
    CHECK(levelCalls == 0 && shadowCalls == 0);
    CHECK(valid(levels.find(id)).sameIdentity(old.type()));
    CHECK(old.asCustom<int>(level) == 3);
    const std::optional<Shadow> read = value.asCustom<Shadow>(shadow);
    CHECK(read && read->m_offset == 3 && read->m_blur == 8);
    CHECK(old == valid(level.parseCustom(3)));
    CHECK(value == valid(shadow.parseCustom(input)));
    CHECK(levelCalls == 1 && shadowCalls == 1);
}

void matchingSignaturesAreNotIdentity()
{
    std::atomic<int> calls{0};
    const TypeId id = modernElevationId();
    const DesignType first = valid(withType(levelType(id, calls)).find(id));
    const DesignType second = valid(withType(levelType(id, calls)).find(id));
    const DesignValue left = valid(first.parseCustom(3));
    const DesignValue right = valid(second.parseCustom(3));
    CHECK(first.id() == second.id() && !first.sameIdentity(second));
    CHECK(!left.asCustom<int>(second) && !right.asCustom<int>(first));
    CHECK(!left.asCustom<double>(first));
    rejected(first.parseCustom(short{3}), TypeDiagnostics::invalidInput());
    CHECK(left != right && right != left);
    CHECK(calls == 0);
    CHECK(left == valid(first.parseCustom(3)) && right == valid(second.parseCustom(3)));
    CHECK(calls == 2);
}

void sharedMaterial()
{
    std::atomic<int> calls{0};
    const auto equal = [&calls](const AcrylicMaterial &left, const AcrylicMaterial &right)
    {
        ++calls;
        return equalAcrylic(left, right);
    };
    const DesignType definition =
        valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, equal));
    TypeRegistry current = withType(definition);
    const DesignValue original = valid(valid(current.find(acrylicId())).parseCustom(complete()));
    current = withType(definition);
    const DesignType shared = valid(current.find(acrylicId()));
    CHECK(original.type().sameIdentity(shared));
    CHECK(original.asCustom<AcrylicMaterial>(shared).has_value());
    const DesignValue same = valid(shared.parseCustom(complete()));
    const AcrylicInput changed = tintedInput();
    const DesignValue tinted = valid(shared.parseCustom(changed));
    CHECK(original == same && original != tinted);
    CHECK(calls == 2);

    struct Interrupted
    {
    };

    const auto interrupt = [](const AcrylicMaterial &, const AcrylicMaterial &) -> bool { throw Interrupted{}; };
    current = withType(valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, interrupt)));
    const DesignType replacement = valid(current.find(acrylicId()));
    const DesignValue other = valid(replacement.parseCustom(complete()));
    CHECK(other != original && original != other);
    try
    {
        (void)(other == valid(replacement.parseCustom(complete())));
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(other.type().sameIdentity(replacement));
    }
    CHECK(original == same && original != tinted);
    CHECK(calls == 4);
}

void fields()
{
    const DesignType type = valid(materialTable().find(acrylicId()));
    AcrylicInput input = complete();
    const DesignValue value = valid(type.parseCustom(input));
    input.m_noise = 0;
    const std::optional<AcrylicMaterial> material = value.asCustom<AcrylicMaterial>(type);
    CHECK(material && material->m_radius.pixels() == 8.5 && material->m_noise == 12);
    CHECK(material->m_tint == *input.m_tint);
    CHECK(!value.asColor() && !value.asCustom<Color>(type));
    CHECK(!value.asCustom<AcrylicMaterial>(valid(acrylicType())));
    rejected(type.parseCustom(12), TypeDiagnostics::invalidInput());
    rejected(type.parseNumber(12), TypeDiagnostics::invalidInput());
}

void strictInputValidation()
{
    // 已发布的四参数工厂也能经由函数指针调用，不能靠默认参数维持表面兼容。
    const auto factory = &DesignType::custom<AcrylicInput, AcrylicMaterial>;
    const DesignType legacy = valid(factory(acrylicId(), parseAcrylic, equalAcrylic, mergeAcrylic));
    const AcrylicInput partial{valid(Dimension::fromPixels(16)), {}, {}};
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    for (const DesignType &type : {valid(acrylicType()), valid(mergeableAcrylicType()), legacy})
    {
        valid(type.validateCustom(complete()));
        rejected(type.validateCustom(partial), missing.id());
        rejected(type.validateCustom(16), TypeDiagnostics::invalidInput());
    }
    const TypeId id = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
    const DesignType dimension = valid(TypeRegistry().find(id));
    rejected(dimension.validateCustom(16), TypeDiagnostics::invalidInput());
    CHECK(valid(dimension.parseNumber(16)).asDimension() == partial.m_radius);
}

template <typename T> bool containsReport(const Result<T> &result, const DiagnosticId &id)
{
    const QVector<Diagnostic> &reports = result.diagnostics();
    return std::any_of(reports.cbegin(), reports.cend(), [&id](const Diagnostic &report) { return report.id() == id; });
}

void independentInputValidation()
{
    const Diagnostic detail =
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example.acrylic"), QStringLiteral("Checked")).value(),
                           DiagnosticSeverity::Info,
                           QStringLiteral("Checked input."))
            .value();
    const Diagnostic refused = acrylicError(QStringLiteral("Refused"));
    const auto check = [detail, refused](const AcrylicInput &input)
    { return input.m_tint ? InputValidation::failure(refused, {detail}) : InputValidation::success({}, {detail}); };
    std::atomic<int> calls{0};
    const auto parse = [&calls](const AcrylicInput &input)
    {
        ++calls;
        return parseAcrylic(input);
    };
    const auto merge = [&calls](const AcrylicInput &lower, const AcrylicInput &upper)
    {
        ++calls;
        return mergeAcrylic(lower, upper);
    };
    const DesignType type = valid(DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
        acrylicId(), parse, equalAcrylic, merge, check));
    rejected(type.validateCustom(1), TypeDiagnostics::invalidInput());
    const InputValidation passed = type.validateCustom(AcrylicInput{valid(Dimension::fromPixels(0)), {}, {}});
    CHECK(passed.hasValue() && passed.diagnostics().size() == 1 && passed.diagnostics().first().id() == detail.id());
    const InputValidation failed = type.validateCustom(complete());
    rejected(failed, refused.id());
    CHECK(failed.diagnostics().size() == 2 && containsReport(failed, detail.id()));
    CHECK(calls == 0);
    valid(type.parseCustom(valid(type.mergeCustom(complete(), complete()))));
    CHECK(calls == 2);
}

void validationCallbackLifetime()
{
    struct Interrupted
    {
    };

    const DesignType replacement = valid(acrylicType());
    DesignType current = replacement;
    std::weak_ptr<int> observer;
    const auto install = [&current, &replacement, &observer]()
    {
        const std::shared_ptr<int> marker = std::make_shared<int>(0);
        observer = marker;
        const auto check = [marker, &current, &replacement](const AcrylicInput &input)
        {
            const std::weak_ptr<int> lifetime = marker;
            current = replacement;
            CHECK(!lifetime.expired());
            if (!input.m_radius)
            {
                throw Interrupted{};
            }
            return InputValidation::success({});
        };
        current = valid(DesignType::customWithValidation<AcrylicInput, AcrylicMaterial>(
            acrylicId(), parseAcrylic, equalAcrylic, {}, check));
    };
    install();
    valid(current.validateCustom(complete()));
    CHECK(current.sameIdentity(replacement) && observer.expired());
    install();
    try
    {
        (void)current.validateCustom(AcrylicInput{});
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(current.sameIdentity(replacement) && observer.expired());
    }
}

void partialMaterialValidation()
{
    const DesignType type = valid(withType(valid(partialAcrylicType())).find(acrylicId()));
    const AcrylicInput base = complete();
    valid(type.validateCustom(base));
    valid(type.parseCustom(base));
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    const Diagnostic negative = acrylicError(QStringLiteral("NegativeRadius"));
    const auto verify = [&type, &missing, &negative](const AcrylicInput &update, const AcrylicInput &invalid)
    {
        valid(type.validateCustom(update));
        rejected(type.parseCustom(update), missing.id());
        rejected(type.validateCustom(invalid), negative.id());
        rejected(type.parseCustom(invalid), missing.id());
    };
    const AcrylicInput radius{valid(Dimension::fromPixels(16)), {}, {}};
    const AcrylicInput invalid{valid(Dimension::fromPixels(-1)), {}, {}};
    const AcrylicInput tint{{}, tintedInput().m_tint, {}};
    const AcrylicInput incomplete{invalid.m_radius, base.m_tint, {}};
    verify(radius, invalid);
    verify(tint, incomplete);
    runTogether(
        [&verify, &radius, &invalid, &tint, &incomplete]()
        {
            verify(radius, invalid);
            const AcrylicInput localTint = tint;
            const AcrylicInput localInvalid = incomplete;
            verify(localTint, localInvalid);
        });
    const AcrylicInput merged = valid(type.mergeCustom(base, radius));
    CHECK(merged.m_radius == radius.m_radius && merged.m_noise == base.m_noise && merged.m_tint == base.m_tint);
    valid(type.parseCustom(merged));
}

void storedLiteralValidation()
{
    const DesignType type = valid(partialAcrylicType());
    const TokenDefinition update = TokenDefinition::literal(AcrylicInput{{}, tintedInput().m_tint, {}}, acrylicId());
    const TokenDefinition invalid = TokenDefinition::literal(AcrylicInput{valid(Dimension::fromPixels(-2)), {}, {}});
    const Diagnostic negative = acrylicError(QStringLiteral("NegativeRadius"));
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    const auto verify = [&type, &update, &invalid, &negative]()
    {
        valid(type.validateCustomLiteral(update));
        rejected(type.validateCustomLiteral(invalid), negative.id());
    };
    verify();
    runTogether(verify);
    rejected(valid(acrylicType()).validateCustomLiteral(update), missing.id());
    rejected(type.validateCustomLiteral(TokenDefinition::literal(1, acrylicId())), TypeDiagnostics::invalidInput());
    rejected(type.validateCustomLiteral(TokenDefinition::reference(X76C_TOKEN_ID("base"), acrylicId())),
             TypeDiagnostics::invalidInput());
}

void storedMaterialParsing()
{
    const DesignType type = valid(partialAcrylicType());
    const TokenDefinition radius = TokenDefinition::literal(AcrylicInput{complete().m_radius, {}, {}}, acrylicId());
    valid(type.validateLiteral(radius));
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    rejected(type.parseLiteral(radius), missing.id());
    rejected(type.parseLiteral(TokenDefinition::literal(1, acrylicId())), TypeDiagnostics::invalidInput());
    rejected(type.parseLiteral(TokenDefinition::reference(X76C_TOKEN_ID("base"))), TypeDiagnostics::invalidInput());
    const TokenDefinition material = TokenDefinition::literal(complete(), acrylicId());
    const DesignValue parsed = valid(type.parseLiteral(material));
    CHECK(parsed.type().sameIdentity(type));
    const auto value = parsed.asCustom<AcrylicMaterial>(type);
    CHECK(value && value->m_radius.pixels() == 8.5 && value->m_noise == 12 && value->m_tint == complete().m_tint);
    CHECK(!parsed.asCustom<AcrylicMaterial>(valid(partialAcrylicType())));
    CHECK(material.declaredType() == acrylicId() && material.literalValue<AcrylicInput>().value().m_noise == 12);
    rejected(TypeRegistry().find(acrylicId()), TypeDiagnostics::unknownType());

    const TypeRegistry table = materialTable();
    const auto builtin = [&table](const QString &name)
    { return valid(table.find(valid(TypeId::create(QStringLiteral("x76c.style"), name)))); };
    const auto verify = [](const DesignType &selected, const auto &input)
    {
        const TokenDefinition shared = TokenDefinition::literal(input);
        const DesignValue expected = valid(selected.parseLiteral(shared));
        runTogether(
            [&selected, &input, &shared, &expected]()
            {
                CHECK(valid(selected.parseLiteral(shared)) == expected);
                CHECK(valid(selected.parseLiteral(TokenDefinition::literal(input))) == expected);
            });
    };
    verify(valid(table.find(acrylicId())), complete());
    verify(builtin(QStringLiteral("Color")), QStringLiteral("#FFFFFF"));
    verify(builtin(QStringLiteral("Dimension")), 8);
    verify(builtin(QStringLiteral("Duration")), 150);
}

void reentrantLiteralParsing()
{
    struct Interrupted
    {
    };

    using Input = std::shared_ptr<const AcrylicInput>;
    const Diagnostic detail =
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example.acrylic"), QStringLiteral("Checked")).value(),
                           DiagnosticSeverity::Info,
                           QStringLiteral("Checked material."))
            .value();
    const DesignType replacement = valid(acrylicType());
    DesignType current = replacement;
    TokenDefinition source = TokenDefinition::literal(0);
    const auto parse = [&current, &source, replacement, detail](const Input &input)
    {
        const std::weak_ptr<const AcrylicInput> borrowed = input;
        current = replacement;
        source = TokenDefinition::literal(0);
        CHECK(!borrowed.expired());
        if (!input->m_radius)
        {
            throw Interrupted{};
        }
        const Result<AcrylicMaterial> result = parseAcrylic(*input);
        return result.hasValue() ? Result<AcrylicMaterial>::success(result.value(), {detail})
                                 : Result<AcrylicMaterial>::failure(*result.failureReason(), {detail});
    };
    const DesignType original = valid(DesignType::custom<Input, AcrylicMaterial>(acrylicId(), parse, equalAcrylic));
    const auto run = [&current, &original, &source](const AcrylicInput &fields)
    {
        current = original;
        source = TokenDefinition::literal(std::make_shared<const AcrylicInput>(fields));
        return current.parseLiteral(source);
    };
    const Result<DesignValue> result = run(complete());
    CHECK(result.hasValue() && result.value().type().sameIdentity(original) && containsReport(result, detail.id()));
    AcrylicInput invalid = complete();
    invalid.m_radius = valid(Dimension::fromPixels(-1));
    const Result<DesignValue> failed = run(invalid);
    const Diagnostic negative = acrylicError(QStringLiteral("NegativeRadius"));
    rejected(failed, negative.id());
    CHECK(containsReport(failed, detail.id()));
    try
    {
        (void)run({});
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(current.sameIdentity(replacement));
    }
}

void wholeReplacement()
{
    const TypeRegistry table = materialTable();
    for (const QString &name : {QStringLiteral("Color"), QStringLiteral("Dimension"), QStringLiteral("Duration")})
    {
        const DesignType builtin = valid(table.find(valid(TypeId::create(QStringLiteral("x76c.style"), name))));
        CHECK(!builtin.hasMergePolicy());
        rejected(builtin.mergeCustom(complete(), complete()), TypeDiagnostics::invalidInput());
    }
    const DesignType type = valid(table.find(acrylicId()));
    CHECK(!type.hasMergePolicy());
    rejected(type.mergeCustom(1, 2), TypeDiagnostics::invalidInput());
    const AcrylicInput lower = complete();
    const AcrylicInput upper{valid(Dimension::fromPixels(16)), tintedInput().m_tint, 0};
    const DesignValue expected = valid(type.parseCustom(upper));
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    const auto verify = [&type, &expected, &missing](const AcrylicInput &base, const AcrylicInput &update)
    {
        const AcrylicInput replaced = valid(type.mergeCustom(base, update));
        CHECK(valid(type.parseCustom(replaced)) == expected);
        const AcrylicInput partial = valid(type.mergeCustom(base, AcrylicInput{update.m_radius, {}, {}}));
        CHECK(partial.m_radius == update.m_radius && !partial.m_tint && !partial.m_noise);
        rejected(type.parseCustom(partial), missing.id());
        CHECK(valid(type.parseCustom(valid(type.mergeCustom(partial, update)))) == expected);
    };
    verify(lower, upper);
    runTogether(
        [&verify, &lower, &upper]()
        {
            verify(lower, upper);
            const AcrylicInput local = upper;
            verify(complete(), local);
        });
}

void fieldMerge()
{
    const DesignType definition = valid(mergeableAcrylicType());
    const TypeRegistry table = withType(definition);
    const DesignType lowerType = valid(table.find(acrylicId()));
    const DesignType upperType = valid(table.find(acrylicId()));
    CHECK(lowerType.sameIdentity(upperType) && lowerType.hasMergePolicy());
    CHECK(!lowerType.sameIdentity(valid(acrylicType())));
    const AcrylicInput lower = complete();
    const AcrylicInput upper{valid(Dimension::fromPixels(16)), {}, {}};
    const AcrylicInput expected{upper.m_radius, lower.m_tint, lower.m_noise};
    const DesignValue value = valid(lowerType.parseCustom(expected));
    const auto verify = [&lowerType, &value](const AcrylicInput &base, const AcrylicInput &update)
    {
        const AcrylicInput merged = valid(lowerType.mergeCustom(base, update));
        CHECK(valid(lowerType.parseCustom(merged)) == value);
    };
    verify(lower, upper);
    runTogether(
        [&verify, &lower, &upper]()
        {
            verify(lower, upper);
            verify(complete(), AcrylicInput{upper.m_radius, {}, {}});
        });
    CHECK(lower.m_radius->pixels() == 8.5 && !upper.m_tint && !upper.m_noise);
}

void invalidFieldMerge()
{
    const DesignType type = valid(mergeableAcrylicType());
    const AcrylicInput lower = complete();
    const AcrylicInput negative{valid(Dimension::fromPixels(-1)), {}, {}};
    const Diagnostic badRadius = acrylicError(QStringLiteral("NegativeRadius"));
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    rejected(type.mergeCustom(lower, negative), badRadius.id());
    const AcrylicInput update{valid(Dimension::fromPixels(0)), {}, {}};
    rejected(type.mergeCustom(AcrylicInput{{}, lower.m_tint, {}}, update), missing.id());
    CHECK(negative.m_radius->pixels() == -1 && !negative.m_noise && !negative.m_tint);
    CHECK(valid(type.parseCustom(lower)) == valid(type.parseCustom(complete())));
    CHECK(valid(type.mergeCustom(lower, update)).m_radius == update.m_radius);
}

void mergeCallbackLifetime()
{
    struct Interrupted
    {
    };

    const DesignType replacement = valid(acrylicType());
    DesignType current = replacement;
    const Diagnostic refused = acrylicError(QStringLiteral("OverrideRefused"));
    const Diagnostic detail = acrylicError(QStringLiteral("Locked"));
    std::weak_ptr<int> observer;
    const auto install = [&current, &replacement, &observer, &refused, &detail]()
    {
        const std::shared_ptr<int> implementation = std::make_shared<int>(0);
        observer = implementation;
        const auto merge =
            [implementation, &current, &replacement, &refused, &detail](const AcrylicInput &, const AcrylicInput &upper)
        {
            const std::weak_ptr<int> lifetime = implementation;
            current = replacement;
            CHECK(!lifetime.expired());
            if (!upper.m_radius)
            {
                throw Interrupted{};
            }
            if (upper.m_tint)
            {
                return Result<AcrylicInput>::failure(refused, {detail});
            }
            return Result<AcrylicInput>::success(upper);
        };
        current =
            valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, equalAcrylic, merge));
    };
    install();
    rejected(current.mergeCustom(1, 2), TypeDiagnostics::invalidInput());
    rejected(current.mergeCustom<const AcrylicInput>(complete(), complete()), TypeDiagnostics::invalidInput());
    CHECK(current.hasMergePolicy() && !observer.expired());
    const AcrylicInput upper = tintedInput();
    valid(current.parseCustom(upper));
    const Result<AcrylicInput> failure = current.mergeCustom(complete(), upper);
    CHECK(current.sameIdentity(replacement) && observer.expired());
    rejected(failure, refused.id());
    CHECK(failure.diagnostics().size() == 2 && containsReport(failure, detail.id()));
    valid(current.parseCustom(upper));

    install();
    const AcrylicInput partial = valid(current.mergeCustom(complete(), AcrylicInput{upper.m_radius, {}, {}}));
    CHECK(observer.expired() && partial.m_radius == upper.m_radius);
    const Diagnostic missing = acrylicError(QStringLiteral("MissingField"));
    rejected(current.parseCustom(partial), missing.id());

    install();
    try
    {
        (void)current.mergeCustom(complete(), AcrylicInput{});
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(current.sameIdentity(replacement) && observer.expired());
    }
}

void concurrentOperations()
{
    const TypeRegistry table = materialTable();
    const DesignType type = valid(table.find(acrylicId()));
    const AcrylicInput shared = complete();
    const AcrylicInput changed = tintedInput();
    const DesignValue expected = valid(type.parseCustom(shared));
    const DesignValue tinted = valid(type.parseCustom(changed));
    CHECK(expected != tinted);
    const auto verify = [&type, &expected, &tinted](const AcrylicInput &input, const AcrylicInput &other)
    {
        const DesignValue value = valid(type.parseCustom(input));
        CHECK(value == expected && value != tinted);
        CHECK(valid(type.parseCustom(other)) == tinted);
        const std::optional<AcrylicMaterial> material = expected.asCustom<AcrylicMaterial>(type);
        CHECK(material && material->m_radius.pixels() == 8.5);
    };
    verify(shared, changed);
    runTogether(
        [&shared, &changed, &verify, &table, &type]()
        {
            CHECK(valid(table.find(acrylicId())).sameIdentity(type));
            verify(shared, changed);
            const AcrylicInput local = changed;
            verify(complete(), local);
        });
}

void validation()
{
    const Diagnostic detail =
        Diagnostic::create(DiagnosticId::create(QStringLiteral("example.acrylic"), QStringLiteral("Checked")).value(),
                           DiagnosticSeverity::Info,
                           QStringLiteral("Checked material."))
            .value();
    const auto parse = [detail](const AcrylicInput &input)
    {
        const Result<AcrylicMaterial> result = parseAcrylic(input);
        return result.hasValue() ? Result<AcrylicMaterial>::success(result.value(), {detail})
                                 : Result<AcrylicMaterial>::failure(*result.failureReason(), {detail});
    };
    const TypeRegistry table =
        withType(valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parse, equalAcrylic)));
    const DesignType type = valid(table.find(acrylicId()));
    AcrylicInput negative = complete();
    negative.m_radius = valid(Dimension::fromPixels(-1));
    const auto check = [&type, &detail](const AcrylicInput &input, const std::optional<DiagnosticId> &error)
    {
        const Result<DesignValue> result = type.parseCustom(input);
        if (!error)
        {
            CHECK(result.hasValue() && result.diagnostics().size() == 1);
        }
        else
        {
            rejected(result, *error);
            CHECK(result.diagnostics().size() == 2);
        }
        CHECK(containsReport(result, detail.id()));
    };
    const Diagnostic invalidRadius = acrylicError(QStringLiteral("NegativeRadius"));
    const Diagnostic missingField = acrylicError(QStringLiteral("MissingField"));
    const InputValidation invalid = type.validateCustom(negative);
    rejected(invalid, invalidRadius.id());
    CHECK(invalid.diagnostics().size() == 2 && containsReport(invalid, detail.id()));
    check(negative, invalidRadius.id());
    const AcrylicInput input = complete();
    check({{}, input.m_tint, input.m_noise}, missingField.id());
    check({input.m_radius, {}, input.m_noise}, missingField.id());
    check({input.m_radius, input.m_tint, {}}, missingField.id());
    check({valid(Dimension::fromPixels(0)), input.m_tint, 0}, std::nullopt);
    runTogether(
        [&check, &negative, &invalidRadius, &missingField]()
        {
            check(negative, invalidRadius.id());
            check({}, missingField.id());
        });
}

struct TrackedMaterial
{
    AcrylicMaterial m_value;
    std::shared_ptr<const int> m_cleanup;
};

DesignValue trackedValue(std::weak_ptr<int> &observer, std::thread::id &released)
{
    // 只有解析回调强持有实现；返回表后，构建者和最初的定义都已销毁。
    const TypeRegistry table = [&observer, &released]()
    {
        const std::shared_ptr<int> implementation = std::make_shared<int>(12);
        observer = implementation;
        const auto parse = [implementation, &released](const AcrylicInput &input)
        {
            const Result<AcrylicMaterial> result = parseAcrylic(input);
            if (!result.hasValue())
            {
                return Result<TrackedMaterial>::failure(*result.failureReason());
            }
            const auto cleanup = [weak = std::weak_ptr<int>(implementation), &released](const int *data)
            {
                CHECK(!weak.expired());
                released = std::this_thread::get_id();
                delete data;
            };
            return Result<TrackedMaterial>::success(
                {result.value(), std::shared_ptr<const int>(new int(*implementation), cleanup)});
        };
        const auto equal = [](const TrackedMaterial &left, const TrackedMaterial &right)
        { return equalAcrylic(left.m_value, right.m_value); };
        return withType(valid(DesignType::custom<AcrylicInput, TrackedMaterial>(acrylicId(), parse, equal)));
    }();
    CHECK(!observer.expired());
    return valid(valid(table.find(acrylicId())).parseCustom(complete()));
}

void lifetime()
{
    std::thread::id released;
    std::weak_ptr<int> observer;
    DesignValue value = trackedValue(observer, released);
    CHECK(!observer.expired());
    CHECK(value == valid(value.type().parseCustom(complete())));
    released = {};
    value = valid(valid(materialTable().find(acrylicId())).parseCustom(complete()));
    CHECK(observer.expired() && released == std::this_thread::get_id());

    released = {};
    auto last = std::make_unique<DesignValue>(trackedValue(observer, released));
    std::thread worker(
        [owner = std::move(last), &released]() mutable
        {
            CHECK(owner->asCustom<TrackedMaterial>(owner->type()).value().m_value.m_noise == 12);
            owner.reset();
            CHECK(released == std::this_thread::get_id());
        });
    worker.join();
    CHECK(observer.expired());
}

void callbackLifetime()
{
    struct Interrupted
    {
    };

    const DesignType replacement = valid(acrylicType());
    DesignType current = replacement;
    const auto parse = [&current, replacement](const AcrylicInput &input)
    {
        current = replacement;
        if (!input.m_radius)
        {
            throw Interrupted{};
        }
        return parseAcrylic(input);
    };
    current = valid(DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parse, equalAcrylic));
    const DesignType original = static_cast<DesignType &&>(current);
    CHECK(current.sameIdentity(original));
    DesignValue first = valid(current.parseCustom(complete()));
    CHECK(current.sameIdentity(replacement) && first.type().sameIdentity(original));
    const DesignValue second = static_cast<DesignValue &&>(first);
    current = original;
    try
    {
        (void)current.parseCustom(AcrylicInput{});
        CHECK(false);
    }
    catch (const Interrupted &)
    {
        CHECK(current.sameIdentity(replacement));
        CHECK(first == second && first == valid(original.parseCustom(complete())));
    }
}

void comparisonLifetime()
{
    using Material = std::shared_ptr<const AcrylicMaterial>;
    std::optional<DesignValue> current;
    const auto parse = [](const AcrylicInput &input)
    {
        const Result<AcrylicMaterial> result = parseAcrylic(input);
        if (!result.hasValue())
        {
            return Result<Material>::failure(*result.failureReason());
        }
        return Result<Material>::success(std::make_shared<const AcrylicMaterial>(result.value()));
    };
    const auto equal = [&current](const Material &left, const Material &right)
    {
        const std::weak_ptr<const AcrylicMaterial> observer = left;
        current.reset();
        CHECK(!observer.expired());
        return equalAcrylic(*left, *right);
    };
    const DesignType type = valid(DesignType::custom<AcrylicInput, Material>(acrylicId(), parse, equal));
    current = valid(type.parseCustom(complete()));
    const DesignValue other = valid(type.parseCustom(complete()));
    CHECK(*current == other);
    CHECK(!current);
}

struct ReadProbe
{
    explicit ReadProbe(std::optional<DesignValue> &owner) : m_owner(owner) {}

    ReadProbe(const ReadProbe &other) : m_owner(other.m_owner)
    {
        if (m_owner)
        {
            // 释放后只检查源对象的独立寿命标记，不再访问 other。
            const std::weak_ptr<int> source = other.m_lifetime;
            m_owner.reset();
            CHECK(!source.expired());
        }
    }

    std::optional<DesignValue> &m_owner;
    std::shared_ptr<int> m_lifetime = std::make_shared<int>(0);
};

void readLifetime()
{
    std::optional<DesignValue> owner;
    const auto parse = [&owner](int) { return Result<ReadProbe>::success(ReadProbe(owner)); };
    const auto equal = [](const ReadProbe &, const ReadProbe &) { return true; };
    const DesignType type = valid(DesignType::custom<int, ReadProbe>(acrylicId(), parse, equal));
    owner = valid(type.parseCustom(1));
    CHECK(owner->asCustom<ReadProbe>(type).has_value());
    CHECK(!owner);
}

void publishedTables()
{
    TypeRegistryBuilder builder;
    const TypeRegistry before = builder.build();
    const DesignType definition = valid(builder.registerType(valid(acrylicType())));
    const TypeRegistry published = builder.build();
    const DesignValue old = valid(valid(published.find(acrylicId())).parseCustom(complete()));
    builder = TypeRegistryBuilder();
    rejected(before.find(acrylicId()), TypeDiagnostics::unknownType());
    rejected(builder.build().find(acrylicId()), TypeDiagnostics::unknownType());
    CHECK(valid(published.find(acrylicId())).sameIdentity(definition));
    CHECK(old == valid(definition.parseCustom(complete())));
}
} // namespace

int main()
{
    registration();
    duplicateRegistration();
    reservedIdentifiers();
    independentNames();
    isolatedElevations();
    matchingSignaturesAreNotIdentity();
    sharedMaterial();
    publishedTables();
    missingOperations();
    fields();
    strictInputValidation();
    independentInputValidation();
    validationCallbackLifetime();
    partialMaterialValidation();
    storedLiteralValidation();
    storedMaterialParsing();
    reentrantLiteralParsing();
    wholeReplacement();
    fieldMerge();
    invalidFieldMerge();
    mergeCallbackLifetime();
    concurrentOperations();
    validation();
    lifetime();
    callbackLifetime();
    comparisonLifetime();
    readLifetime();
}
