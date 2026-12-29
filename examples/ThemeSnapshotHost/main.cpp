#include "Inspector.h"
#include <x76c/style/ThemePreparation.h>

#include <QString>
#include <QtGlobal>

#include <atomic>
#include <cstdio>
#include <typeindex>
#include <utility>
#include <variant>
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

const TokenId ACCENT = X76C_TOKEN_ID("accent");
const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
const QString BLUE = QStringLiteral("#0000ff");
const QString PURPLE = QStringLiteral("#800080");

template <typename T> T checked(const Result<T> &result)
{
    CHECK(result.hasValue());
    return result.value();
}

const Color BLUE_VALUE = checked(Color::from8Bit({0, 0, 255}));
const Color PURPLE_VALUE = checked(Color::from8Bit({128, 0, 128}));
using Kind = ThemeChangeSet::Kind;
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TokenId ANIMATION = X76C_TOKEN_ID("animation.duration");
const TokenId BORDER = X76C_TOKEN_ID("border.width");
const TypeId COLOR = checked(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color")));
const TypeId DIMENSION = checked(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
const TypeId DURATION = checked(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration")));

ThemeSnapshot ready(const ThemePreparationResult &result)
{
    CHECK(result.succeeded() && result.snapshot());
    return result.snapshot().value();
}

// DIFF-33
ThemeChangeSet checkEndpoints()
{
    const ThemeSnapshot a =
        ready(ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(BLUE, COLOR)},
                                                     {BACKGROUND, TokenDefinition::reference(ACCENT)},
                                                     {RADIUS, TokenDefinition::literal(6, DIMENSION)},
                                                     {ANIMATION, TokenDefinition::literal(150, DURATION)}}));
    const ThemeSnapshot b =
        ready(ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(PURPLE, COLOR)},
                                                     {BACKGROUND, TokenDefinition::reference(ACCENT)},
                                                     {RADIUS, TokenDefinition::literal(6.0, DIMENSION)},
                                                     {BORDER, TokenDefinition::literal(2, DIMENSION)}}));
    const inspector::Report report = inspector::inspect(a, b);
    CHECK(a.tokenIds().size() == 4 && b.tokenIds().size() == 4);
    CHECK(report.m_rows.size() == 5 && report.m_changes.entries().size() == 4);
    for (const TokenId &id : {ACCENT, BACKGROUND})
    {
        CHECK(a.designValue(id).value().asColor() == BLUE_VALUE);
        CHECK(b.designValue(id).value().asColor() == PURPLE_VALUE);
        CHECK(report.m_rows.at(id).m_before == BLUE && report.m_rows.at(id).m_after == PURPLE);
    }
    CHECK(a.designValue(RADIUS).value().asDimension().value().pixels() == 6);
    CHECK(b.designValue(RADIUS).value().asDimension().value().pixels() == 6);
    CHECK(a.designValue(ANIMATION).value().asDuration().value().milliseconds() == 150);
    CHECK(b.designValue(BORDER).value().asDimension().value().pixels() == 2);
    CHECK(report.m_rows.at(RADIUS).m_before == QStringLiteral("6 px") &&
          report.m_rows.at(RADIUS).m_after == QStringLiteral("6 px"));
    CHECK(report.m_rows.at(ANIMATION).m_before == QStringLiteral("150 ms") &&
          report.m_rows.at(ANIMATION).m_after == QStringLiteral("-"));
    CHECK(report.m_rows.at(BORDER).m_before == QStringLiteral("-") &&
          report.m_rows.at(BORDER).m_after == QStringLiteral("2 px"));
    return report.m_changes;
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");
const TokenId COUNT = X76C_TOKEN_ID("item.count");
const TypeId ACRYLIC = checked(TypeId::create(QStringLiteral("editor.fx"), QStringLiteral("AcrylicMaterial")));
std::atomic<int> parseCalls{0};

struct AcrylicMaterial
{
    int m_blurRadius;
};

Result<AcrylicMaterial> parseMaterial(int radius)
{
    ++parseCalls;
    if (radius < 0)
    {
        const DiagnosticId id =
            DiagnosticId::create(QStringLiteral("editor.fx"), QStringLiteral("NegativeRadius")).value();
        return Result<AcrylicMaterial>::failure(
            Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Negative blur radius.")).value());
    }
    return Result<AcrylicMaterial>::success({radius});
}

DesignType materialType()
{
    return checked(DesignType::custom<int, AcrylicMaterial>(ACRYLIC,
                                                            parseMaterial,
                                                            [](const AcrylicMaterial &a, const AcrylicMaterial &b)
                                                            { return a.m_blurRadius == b.m_blurRadius; }));
}

TypeRegistry withMaterial(const DesignType &type)
{
    TypeRegistryBuilder builder;
    checked(builder.registerType(type));
    return builder.build();
}

// SNAP-24、DIFF-41
void checkMixed()
{
    const DesignType type = materialType();
    const TypeRegistry registry = withMaterial(type);
    const ThemeDefinition base = checked(ThemeDefinition::create({{COUNT, TokenDefinition::literal(7)},
                                                                  {ACCENT, TokenDefinition::literal(BLUE, COLOR)},
                                                                  {MATERIAL, TokenDefinition::literal(20, ACRYLIC)}}));
    // 低位和 Alpha 变化不能在检查工具里显示成同一个不透明蓝色。
    const Color tinted = checked(Color::from16Bit({1, 0, 65535, 65534}));
    const ThemeLayer layer = checked(ThemeLayer::create(
        {{MATERIAL, TokenDefinition::literal(30, ACRYLIC)}, {ACCENT, TokenDefinition::literal(tinted, COLOR)}}));
    ThemePreparationOptions options;
    TokenContract contract;
    contract.m_items = {{MATERIAL, {ACRYLIC, true}}, {ACCENT, {COLOR, true}}};
    options.m_contract = contract;
    const ThemeSnapshot a = ready(ThemePreparation::prepare(base, {}, registry, options));
    const ThemeSnapshot b = ready(ThemePreparation::prepare(base, {layer}, registry, options));
    const int prepared = parseCalls.load();
    CHECK(prepared > 0);
    const inspector::Report report = inspector::inspect(a, b);
    CHECK(report.m_rows.size() == 3 && report.m_changes.kind(MATERIAL) == Kind::Modified);
    CHECK(report.m_rows.at(COUNT).m_beforeType == ThemeSnapshot::ActualType{std::type_index(typeid(int))});
    CHECK(report.m_rows.at(COUNT).m_before == QStringLiteral("7"));
    CHECK(report.m_rows.at(ACCENT).m_beforeType == ThemeSnapshot::ActualType{COLOR});
    CHECK(report.m_changes.kind(ACCENT) == Kind::Modified && report.m_changes.entries().size() == 2);
    CHECK(a.designValue(ACCENT).value().asColor() == BLUE_VALUE && b.designValue(ACCENT).value().asColor() == tinted);
    CHECK(report.m_rows.at(ACCENT).m_before == BLUE);
    CHECK(report.m_rows.at(ACCENT).m_after == QStringLiteral("rgba16(1,0,65535,65534)"));
    CHECK(layer.find(ACCENT).value().literalValue<Color>() == tinted);
    CHECK(report.m_rows.at(MATERIAL).m_beforeType == ThemeSnapshot::ActualType{ACRYLIC});
    CHECK(report.m_rows.at(MATERIAL).m_afterType == ThemeSnapshot::ActualType{ACRYLIC});
    CHECK(report.m_rows.at(MATERIAL).m_after == QStringLiteral("editor.fx::AcrylicMaterial"));
    CHECK(parseCalls.load() == prepared);
    CHECK(base.find(COUNT).value().literalValue<int>() == 7 &&
          base.find(ACCENT).value().literalValue<QString>() == BLUE);
    CHECK(base.find(MATERIAL).value().literalValue<int>() == 20 &&
          layer.find(MATERIAL).value().literalValue<int>() == 30);
    CHECK(base.find(MATERIAL).value().declaredType() == ACRYLIC &&
          layer.find(MATERIAL).value().declaredType() == ACRYLIC);
    CHECK(options.m_contract && options.m_contract->m_items.size() == 2);
    CHECK(options.m_contract->m_extraTokenPolicy == ExtraTokenPolicy::Allow && options.m_requiredTokens.empty());
    for (const TokenId &id : {ACCENT, MATERIAL})
    {
        const TokenContract::Item &item = options.m_contract->m_items.at(id);
        CHECK(item.m_required && item.m_type == (id == ACCENT ? COLOR : ACRYLIC));
    }
    CHECK(checked(registry.find(ACRYLIC)).sameIdentity(type));
    CHECK(checked(registry.find(COLOR)).sameIdentity(checked(TypeRegistry().find(COLOR))));
}

ThemeSnapshot prepareLookupSnapshot()
{
    const TokenId optionalColor = X76C_TOKEN_ID("optional.color");
    TokenContract contract;
    contract.m_items = {{optionalColor, {COLOR, false}}, {ANIMATION, {DURATION, true}}};
    ThemePreparationOptions options;
    options.m_contract = contract;
    const TypeRegistry registry;
    return ready(ThemePreparation::prepareDeclarations(
        {{ANIMATION, TokenDefinition::literal(12, DURATION)}}, {}, registry, options));
}

void checkColors(const ThemeSnapshot &snapshot, const Color &expected)
{
    CHECK(snapshot.tokenIds().size() == 2);
    for (const TokenId &id : {ACCENT, BACKGROUND})
    {
        CHECK(snapshot.designValue(id).value().asColor() == expected);
    }
}

// 路径 A 1～4：固定背景后，仅将修改强调色前后的快照交给检查方。
std::pair<ThemeSnapshot, ThemeSnapshot> checkOverrides()
{
    const ThemeDefinition base = checked(ThemeDefinition::create(
        {{ACCENT, TokenDefinition::literal(BLUE, COLOR)}, {BACKGROUND, TokenDefinition::reference(ACCENT)}}));
    const ThemeLayer brand = checked(ThemeLayer::create({{ACCENT, TokenDefinition::literal(PURPLE, COLOR)}}));
    ThemeLayer user = checked(ThemeLayer::create({{BACKGROUND, TokenDefinition::literal(PURPLE, COLOR)}}));
    const TypeRegistry registry;
    ThemePreparationOptions options;
    options.m_requiredTokens = {ACCENT, BACKGROUND};
    const ThemeSnapshot original = ready(ThemePreparation::prepare(base, {}, registry, options));
    const ThemeSnapshot branded = ready(ThemePreparation::prepare(base, {brand}, registry, options));
    checkColors(original, BLUE_VALUE);
    checkColors(branded, PURPLE_VALUE);
    const ThemeChangeSet followed = ThemeChangeSet::compare(original, branded);
    CHECK(followed.kind(ACCENT) == Kind::Modified && followed.kind(BACKGROUND) == Kind::Modified);
    const auto prepare = [&base, &brand, &user, &registry, &options]()
    { return ThemePreparation::prepare(base, {brand, user}, registry, options); };
    TokenContract contract;
    contract.m_items = {{ACCENT, {COLOR, true}}, {BACKGROUND, {COLOR, true}}};
    options.m_contract = contract;
    const ThemePreparationResult pinned = prepare();
    const ThemeSnapshot fixed = ready(pinned);
    CHECK(pinned.definition().value().find(BACKGROUND).value().literalValue<QString>() == PURPLE);
    CHECK(ThemeChangeSet::compare(branded, fixed).isEmpty());
    CHECK(checked(ThemePatch::set(ACCENT, TokenDefinition::literal(BLUE, COLOR)).apply(&user)) == PatchChange::Changed);
    const ThemeSnapshot changed = ready(prepare());
    CHECK(checked(ThemePatch::remove(BACKGROUND).apply(&user)) == PatchChange::Changed);
    options.m_contract.reset();
    const ThemeSnapshot restored = ready(prepare());
    checkColors(restored, BLUE_VALUE);
    const ThemeChangeSet resumed = ThemeChangeSet::compare(changed, restored);
    CHECK(resumed.entries().size() == 1 && resumed.kind(BACKGROUND) == Kind::Modified);
    options.m_requiredTokens = {ACCENT};
    const ThemeSnapshot relaxed = ready(prepare());
    checkColors(relaxed, BLUE_VALUE);
    CHECK(ThemeChangeSet::compare(restored, relaxed).isEmpty());
    return {fixed, changed};
}

// SNAP-45
void checkDetached()
{
    const std::pair<ThemeSnapshot, ThemeSnapshot> snapshots = checkOverrides();
    const inspector::Report report = inspector::inspect(snapshots.first, snapshots.second);
    CHECK(report.m_rows.size() == 2 && report.m_changes.entries().size() == 1);
    CHECK(report.m_changes.kind(ACCENT) == Kind::Modified);
    const inspector::Row &accent = report.m_rows.at(ACCENT);
    CHECK(accent.m_beforeType == ThemeSnapshot::ActualType{COLOR} && accent.m_beforeType == accent.m_afterType);
    CHECK(accent.m_before == PURPLE && accent.m_after == BLUE);
    checkColors(snapshots.first, PURPLE_VALUE);
    CHECK(snapshots.second.designValue(ACCENT).value().asColor() == BLUE_VALUE);
    CHECK(snapshots.second.designValue(BACKGROUND).value().asColor() == PURPLE_VALUE);
    CHECK(report.m_rows.at(BACKGROUND).m_before == PURPLE && report.m_rows.at(BACKGROUND).m_after == PURPLE);
}

bool reported(const ThemePreparationResult &result, const DiagnosticId &id)
{
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == id)
        {
            return true;
        }
    }
    return false;
}

void rejected(const ThemePreparationResult &result, const DiagnosticId &reason)
{
    CHECK(!result.succeeded() && !result.snapshot());
    const bool found = reported(result, reason);
    if (!found)
    {
        for (const Diagnostic &report : result.diagnostics())
        {
            std::fprintf(stderr,
                         "Expected %s; got %s\n",
                         reason.code().toUtf8().constData(),
                         report.id().code().toUtf8().constData());
        }
    }
    CHECK(found);
}

// 路径 A 5～6
void checkContract()
{
    const TokenId text = X76C_TOKEN_ID("text.primary");
    TokenContract contract;
    contract.m_items = {{ACCENT, {COLOR, true}},
                        {text, {COLOR, true}},
                        {RADIUS, {DIMENSION, false}},
                        {ANIMATION, {DURATION, false}},
                        {MATERIAL, {ACRYLIC, false}}};
    contract.m_extraTokenPolicy = ExtraTokenPolicy::Reject;
    ThemePreparationOptions options;
    options.m_contract = contract;
    const TypeRegistry registry;
    const TokenDefinition blue = TokenDefinition::literal(BLUE, COLOR);
    const std::vector<ThemeDefinition::Entry> base = {{ACCENT, blue}, {text, blue}};
    const auto prepare = [&base, &registry, &options](const std::vector<ThemeLayer::Entry> &overrides)
    { return ThemePreparation::prepareDeclarations(base, {overrides}, registry, options); };
    const ThemePreparationResult minimal = prepare({});
    CHECK(minimal.compatibility() == ContractCompatibility::Compatible && ready(minimal).tokenIds().size() == 2);
    rejected(ThemePreparation::prepareDeclarations({{text, blue}}, {}, registry, options),
             ThemeDiagnostics::missingContractToken());
    rejected(prepare({{text, TokenDefinition::reference(X76C_TOKEN_ID("missing.color"))}}),
             ThemeDiagnostics::missingReferenceTarget());
    rejected(prepare({{text, TokenDefinition::reference(ACCENT)}, {ACCENT, TokenDefinition::reference(text)}}),
             ThemeDiagnostics::referenceCycle());
    const ThemePreparationResult conflict = prepare({{RADIUS, TokenDefinition::literal(12, DURATION)}});
    rejected(conflict, ThemeDiagnostics::contractTypeConflict());
    CHECK(conflict.compatibility() == ContractCompatibility::Incompatible &&
          !reported(conflict, ThemeDiagnostics::invalidDesignValue()));

    const std::vector<ThemeLayer::Entry> material = {{MATERIAL, TokenDefinition::literal(20, ACRYLIC)}};
    const ThemePreparationResult unavailable = prepare(material);
    const ThemeSnapshot snapshot = ready(unavailable);
    CHECK(snapshot.tokenIds().size() == 2 && !snapshot.contains(MATERIAL));
    const TokenDefinition retained = unavailable.definition().value().find(MATERIAL).value();
    CHECK(retained.declaredType() == ACRYLIC && retained.literalValue<int>() == 20);
    CHECK(reported(unavailable, ThemeDiagnostics::unavailableType()) &&
          !reported(unavailable, ThemeDiagnostics::extraToken()));
    const ThemeSnapshot complete = ready(prepare(
        {{RADIUS, TokenDefinition::literal(6, DIMENSION)}, {ANIMATION, TokenDefinition::literal(150, DURATION)}}));
    CHECK(complete.tokenIds().size() == 4 && complete.designValue(RADIUS).value().asDimension().value().pixels() == 6);
    CHECK(complete.designValue(ANIMATION).value().asDuration().value().milliseconds() == 150);
    options.m_requiredTokens = {MATERIAL};
    rejected(prepare(material), ThemeDiagnostics::unavailableType());
    options.m_requiredTokens.clear();
    rejected(prepare({material.front(), {text, TokenDefinition::reference(MATERIAL)}}),
             ThemeDiagnostics::unavailableType());
    options.m_contract.value().m_items.erase(MATERIAL);
    const ThemePreparationResult extra = prepare(material);
    rejected(extra, ThemeDiagnostics::extraToken());
    CHECK(extra.compatibility() == ContractCompatibility::Incompatible);

    options.m_contract = contract;
    const TypeRegistry registered = withMaterial(materialType());
    const ThemeSnapshot resolved = ready(ThemePreparation::prepareDeclarations(base, {material}, registered, options));
    CHECK(resolved.actualType(MATERIAL) == ThemeSnapshot::ActualType{ACRYLIC});
    // 显式类型在局部输入检查时拒绝；由契约补充类型时在完整解析时拒绝。
    const ThemePreparationResult invalidInput = ThemePreparation::prepareDeclarations(
        base, {{{MATERIAL, TokenDefinition::literal(-1, ACRYLIC)}}}, registered, options);
    rejected(invalidInput, ThemeDiagnostics::invalidInput());
    const ThemePreparationResult invalid =
        ThemePreparation::prepareDeclarations(base, {{{MATERIAL, TokenDefinition::literal(-1)}}}, registered, options);
    rejected(invalid, ThemeDiagnostics::invalidDesignValue());
    CHECK(!reported(invalid, ThemeDiagnostics::unavailableType()));
    CHECK(!snapshot.contains(MATERIAL) && resolved.contains(MATERIAL));
}
} // namespace

int main()
{
    const ThemeChangeSet changes = checkEndpoints();
    CHECK(changes.kind(ACCENT) == Kind::Modified && changes.kind(BACKGROUND) == Kind::Modified);
    CHECK(changes.kind(ANIMATION) == Kind::Removed && changes.kind(BORDER) == Kind::Added && !changes.kind(RADIUS));
    checkMixed();
    CHECK(inspector::verifyLookups(prepareLookupSnapshot()));
    checkDetached();
    checkContract();
    return 0;
}
