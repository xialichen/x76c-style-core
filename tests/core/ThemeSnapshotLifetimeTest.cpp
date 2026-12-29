#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QtGlobal>

#include <algorithm>
#include <optional>
#include <variant>
#include <vector>

#include "ChangeSetSamples.h"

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

ThemeSnapshot prepare(const std::vector<ThemeDefinition::Entry> &draft, const TypeRegistry &registry = {})
{
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(draft, {}, registry);
    CHECK(result.succeeded());
    return result.snapshot().value();
}

DesignValue read(const ThemeSnapshot &snapshot, const TokenId &id, const DesignType &type)
{
    const ThemeSnapshot::LookupResult<DesignValue> lookup = snapshot.lookupDesign(id, type);
    CHECK(std::holds_alternative<DesignValue>(lookup));
    return std::get<DesignValue>(lookup);
}

void checkButton(const ThemeSnapshot &snapshot, const Color &color, int pixels)
{
    const std::vector<TokenId> expected{ACCENT, BACKGROUND, RADIUS};
    const std::vector<TokenId> ids = snapshot.tokenIds();
    CHECK(std::is_permutation(ids.begin(), ids.end(), expected.begin(), expected.end()));
    const TypeRegistry registry;
    const Result<DesignType> colors = registry.find(builtIn(QStringLiteral("Color")));
    const Result<DesignType> dimensions = registry.find(builtIn(QStringLiteral("Dimension")));
    CHECK(read(snapshot, ACCENT, colors.value()).asColor() == color);
    CHECK(read(snapshot, BACKGROUND, colors.value()).asColor() == color);
    const Result<Dimension> radius = Dimension::fromPixels(pixels);
    CHECK(read(snapshot, RADIUS, dimensions.value()).asDimension() == radius.value());
}

void editingDeclarationsKeepsResolvedValues()
{
    const TypeId color = builtIn(QStringLiteral("Color"));
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    std::vector<ThemeDefinition::Entry> draft{{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), color)},
                                              {BACKGROUND, TokenDefinition::reference(ACCENT)},
                                              {RADIUS, TokenDefinition::literal(6, dimension)}};
    const ThemeSnapshot original = prepare(draft);
    draft.front().second = TokenDefinition::literal(QStringLiteral("#800080"), color);
    draft.back().second = TokenDefinition::literal(12, dimension);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const Result<Color> purple = Color::from8Bit({128, 0, 128});
    checkButton(original, blue.value(), 6);
    checkButton(prepare(draft), purple.value(), 12);
    checkButton(original, blue.value(), 6);
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");

struct LayeredMaterial
{
    Dimension m_radius;
    Color m_tint;
    double m_noise;
    std::vector<std::vector<int>> m_layers;
};

bool equalMaterial(const LayeredMaterial &left, const LayeredMaterial &right)
{
    return left.m_radius == right.m_radius && left.m_tint == right.m_tint && left.m_noise == right.m_noise &&
           left.m_layers == right.m_layers;
}

DesignType materialType()
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("LayeredMaterial"));
    const Result<DesignType> type = DesignType::custom<LayeredMaterial, LayeredMaterial>(
        id.value(),
        [](const LayeredMaterial &input) { return Result<LayeredMaterial>::success(input); },
        equalMaterial);
    return type.value();
}

LayeredMaterial blueMaterial()
{
    const Result<Dimension> radius = Dimension::fromPixels(20);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    return {radius.value(), blue.value(), 0.1, {{1, 2}, {3}}};
}

ThemeSnapshot prepareMaterial(const LayeredMaterial &input, const DesignType &type)
{
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(type).hasValue());
    return prepare({{MATERIAL, TokenDefinition::literal(input, type.id())}}, builder.build());
}

void checkOriginalMaterial(const ThemeSnapshot &snapshot, const DesignType &type)
{
    CHECK(snapshot.tokenIds() == std::vector<TokenId>{MATERIAL});
    CHECK(snapshot.actualType(MATERIAL) == ThemeSnapshot::ActualType{type.id()});
    const DesignValue value = read(snapshot, MATERIAL, type);
    CHECK(value.type().sameIdentity(type));
    const std::optional<LayeredMaterial> material = value.asCustom<LayeredMaterial>(type);
    CHECK(material && equalMaterial(*material, blueMaterial()));
    LayeredMaterial expected = blueMaterial();
    const Result<DesignValue> same = type.parseCustom(expected);
    CHECK(value == same.value());
    expected.m_layers.front().back() = 9;
    const Result<DesignValue> different = type.parseCustom(expected);
    CHECK(!(value == different.value()));
}

void editingMaterialKeepsNestedValues()
{
    const DesignType type = materialType();
    LayeredMaterial input = blueMaterial();
    const ThemeSnapshot original = prepareMaterial(input, type);
    const Result<Dimension> radius = Dimension::fromPixels(40);
    const Result<Color> purple = Color::from8Bit({128, 0, 128});
    input.m_radius = radius.value();
    input.m_tint = purple.value();
    input.m_noise = 0.2;
    input.m_layers.front().back() = 9;
    input.m_layers.push_back({4});
    checkOriginalMaterial(original, type);
    const ThemeSnapshot edited = prepareMaterial(input, type);
    const std::optional<LayeredMaterial> updated = read(edited, MATERIAL, type).asCustom<LayeredMaterial>(type);
    CHECK(updated && equalMaterial(*updated, input));
    checkOriginalMaterial(original, type);
}

void independentDesignValueKeepsItsMaterial()
{
    const DesignType type = materialType();
    const DesignValue retained = [&type]()
    {
        const ThemeSnapshot snapshot = prepareMaterial(blueMaterial(), type);
        const DesignValue value = read(snapshot, MATERIAL, type);
        std::optional<LayeredMaterial> copy = value.asCustom<LayeredMaterial>(type);
        CHECK(copy.has_value());
        copy->m_noise = 0.2;
        copy->m_layers.front().back() = 9;
        CHECK(copy->m_noise == 0.2 && copy->m_layers.front().back() == 9);
        checkOriginalMaterial(snapshot, type);
        return value;
    }();
    CHECK(retained.type().sameIdentity(type));
    const std::optional<LayeredMaterial> material = retained.asCustom<LayeredMaterial>(type);
    CHECK(material && equalMaterial(*material, blueMaterial()));
}

void independentNativeCopyKeepsItsEdits()
{
    const TokenId stops = X76C_TOKEN_ID("gradient.stops");
    const std::vector<int> expected{0, 50, 100};
    std::vector<int> copy;
    {
        const ThemeSnapshot snapshot = prepare({{stops, TokenDefinition::literal(expected)}});
        copy = std::get<std::vector<int>>(snapshot.lookupNative<std::vector<int>>(stops));
        CHECK(copy == expected);
        copy[1] = 75;
        CHECK(std::get<std::vector<int>>(snapshot.lookupNative<std::vector<int>>(stops)) == expected);
    }
    const std::vector<int> edited{0, 75, 100};
    CHECK(copy == edited);
}
} // namespace

int main()
{
    editingDeclarationsKeepsResolvedValues();
    editingMaterialKeepsNestedValues();
    independentDesignValueKeepsItsMaterial();
    independentNativeCopyKeepsItsEdits();
}
