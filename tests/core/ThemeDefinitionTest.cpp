#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QByteArray>
#include <QString>
#include <QStringView>
#include <QtGlobal>

#include <functional>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <type_traits>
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

template <typename T> T valid(const Result<T> &result)
{
    CHECK(result.hasValue() && result.diagnostics().isEmpty());
    return result.value();
}

template <typename T> std::optional<T> readLiteral(const ThemeDefinition &source, const TokenId &id)
{
    const std::optional<TokenDefinition> item = source.find(id);
    CHECK(item);
    return item->literalValue<T>();
}

void independentLiterals()
{
    struct Material
    {
        int m_blur;
    };

    const TypeId type = valid(TypeId::create(QStringLiteral("vendor"), QStringLiteral("Material")));
    const TokenId accent = X76C_TOKEN_ID("accent");
    const TokenId text = X76C_TOKEN_ID("text.primary");
    CHECK(!valid(ThemeDefinition::create({})).find(accent));
    CHECK(!valid(ThemeLayer::create({})).find(text));
    Material source{12};
    const ThemeDefinition base = valid(ThemeDefinition::create(
        {{accent, TokenDefinition::literal(source, type)}, {text, TokenDefinition::literal(6)}}));
    source.m_blur = 0;
    const std::optional<TokenDefinition> material = base.find(accent);
    CHECK(material && material->declaredType() == type && material->storageType() == typeid(Material));
    const std::optional<Material> copy = material->literalValue<Material>();
    CHECK(copy && copy->m_blur == 12);
    const std::optional<TokenDefinition> number = base.find(text);
    CHECK(number && !number->declaredType() && number->storageType() == typeid(int));
    CHECK(number->literalValue<int>() == 6 && !number->literalValue<double>());
    CHECK(!base.find(X76C_TOKEN_ID("primary")));

    const ThemeLayer layer =
        valid(ThemeLayer::create({{accent, TokenDefinition::literal(1)},
                                  {X76C_TOKEN_ID("Accent"), TokenDefinition::literal(2)},
                                  {X76C_TOKEN_ID("button"), TokenDefinition::literal(3)},
                                  {X76C_TOKEN_ID("button.radius"), TokenDefinition::literal(6.0)}}));
    CHECK(readLiteral<int>(layer, accent) == 1);
    CHECK(readLiteral<int>(layer, X76C_TOKEN_ID("Accent")) == 2);
    CHECK(readLiteral<int>(layer, X76C_TOKEN_ID("button")) == 3);
    CHECK(readLiteral<double>(layer, X76C_TOKEN_ID("button.radius")) == 6.0);
    CHECK(!layer.find(text));
}

void unresolvedReferences()
{
    const TokenId missing = X76C_TOKEN_ID("color.primary");
    const TokenId accent = X76C_TOKEN_ID("accent");
    const TokenId background = X76C_TOKEN_ID("button.background");
    const TypeId type = valid(TypeId::create(QStringLiteral("vendor"), QStringLiteral("Tint")));
    const ThemeLayer layer = valid(ThemeLayer::create(
        {{accent, TokenDefinition::reference(missing, type)}, {background, TokenDefinition::reference(accent)}}));
    CHECK(!layer.find(missing));
    const std::optional<TokenDefinition> direct = layer.find(accent);
    CHECK(direct && direct->referenceTarget() == missing && direct->declaredType() == type);
    CHECK(!direct->storageType() && !direct->literalValue<TokenId>());
    const std::optional<TokenDefinition> indirect = layer.find(background);
    CHECK(indirect && indirect->referenceTarget() == accent && !indirect->declaredType());
    const std::optional<TokenDefinition> literal =
        valid(ThemeDefinition::create({{accent, TokenDefinition::literal(missing)}})).find(accent);
    CHECK(literal && !literal->referenceTarget() && literal->literalValue<TokenId>() == missing);
}

void duplicateDeclarations()
{
    const TokenId accent = X76C_TOKEN_ID("accent");
    const TokenId primary = X76C_TOKEN_ID("color.primary");
    const TokenId panel = X76C_TOKEN_ID("panel.background");
    const TokenDefinition blue = TokenDefinition::literal(QStringLiteral("blue"));
    const TokenDefinition green = TokenDefinition::literal(QStringLiteral("green"));
    const DiagnosticId duplicate =
        DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("DuplicateToken")).value();
    const auto reject = [&](const TokenId &id, const TokenDefinition &first, const TokenDefinition &second)
    {
        const Result<ThemeLayer> result =
            ThemeLayer::create({{primary, blue}, {id, first}, {panel, green}, {id, second}});
        CHECK(!result.valueOrNull() && result.failureReason());
        const Diagnostic &reason = *result.failureReason();
        CHECK(reason.id() == duplicate && reason.severity() == DiagnosticSeverity::Error);
        const DiagnosticArgumentValue *argument = reason.arguments().find(QStringLiteral("tokenId"));
        CHECK(argument && argument->getIf<QString>() && *argument->getIf<QString>() == id.toString());
    };
    reject(accent, blue, green);
    reject(accent, green, blue);
    reject(accent, blue, blue);
    const TypeId dimension = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension")));
    const TypeId duration = valid(TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration")));
    reject(X76C_TOKEN_ID("sample.value"),
           TokenDefinition::literal(150, dimension),
           TokenDefinition::literal(150, duration));
    const TokenId background = X76C_TOKEN_ID("button.background");
    reject(background, TokenDefinition::reference(primary), blue);
    reject(background, blue, TokenDefinition::reference(primary));
    reject(background, TokenDefinition::reference(primary), TokenDefinition::reference(panel));
}

template <typename T, typename = void> constexpr bool CAN_STORE = false;
template <typename T>
constexpr bool CAN_STORE<T, std::void_t<decltype(TokenDefinition::literal(std::declval<const T &>()))>> = true;
static_assert(CAN_STORE<QString> && CAN_STORE<QByteArray>);
static_assert(!CAN_STORE<const char *> && !CAN_STORE<char[3]> && !CAN_STORE<int *>);
static_assert(!CAN_STORE<QStringView> && !CAN_STORE<std::string_view> && !CAN_STORE<QLatin1String>);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
static_assert(!CAN_STORE<QByteArrayView> && !CAN_STORE<QAnyStringView> && !CAN_STORE<QUtf8StringView>);
#else
static_assert(!CAN_STORE<QStringRef>);
#endif

void customCopyFailure()
{
    struct CopyFailure
    {
    };

    struct Input
    {
        Input() = default;

        Input(const Input &)
        {
            if (fail())
            {
                throw CopyFailure{};
            }
        }

        static bool &fail()
        {
            static bool enabled = false;
            return enabled;
        }
    };

    static_assert(!CAN_STORE<std::reference_wrapper<Input>> && !CAN_STORE<std::initializer_list<Input>>);
    const Input input;
    const TokenId id = X76C_TOKEN_ID("material");
    const ThemeDefinition base = valid(ThemeDefinition::create({{id, TokenDefinition::literal(input)}}));
    Input::fail() = true;
    try
    {
        (void)TokenDefinition::literal(input);
        CHECK(false);
    }
    catch (const CopyFailure &)
    {
    }
    const std::optional<TokenDefinition> item = base.find(id);
    CHECK(item && !item->literalValue<int>());
    try
    {
        (void)item->literalValue<Input>();
        CHECK(false);
    }
    catch (const CopyFailure &)
    {
    }
    Input::fail() = false;
    CHECK(readLiteral<Input>(base, id));
}

void ownedQtData()
{
    QChar text[] = {QChar('a'), QChar(0), QChar('b')};
    char bytes[] = {'a', 0, 'b'};
    const TokenId label = X76C_TOKEN_ID("label");
    const TokenId data = X76C_TOKEN_ID("data");
    const ThemeDefinition base =
        valid(ThemeDefinition::create({{label, TokenDefinition::literal(QString::fromRawData(text, 3))},
                                       {data, TokenDefinition::literal(QByteArray::fromRawData(bytes, 3))}}));
    text[0] = QChar('x');
    bytes[0] = 'x';
    CHECK(readLiteral<QString>(base, label) == QStringLiteral("a\0b"));
    CHECK(readLiteral<QByteArray>(base, data) == QByteArray("a\0b", 3));
    CHECK(TokenDefinition::literal(QString()).literalValue<QString>().value().isNull());
    CHECK(TokenDefinition::literal(QByteArray()).literalValue<QByteArray>().value().isNull());
}
} // namespace

int main()
{
    independentLiterals();
    unresolvedReferences();
    duplicateDeclarations();
    ownedQtData();
    customCopyFailure();
}
