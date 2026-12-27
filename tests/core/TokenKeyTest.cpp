#include <x76c/style/TokenId.h>

#include "DiagnosticReplacement.h"

#include <QHash>
#include <QMap>

#include <map>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace
{
using namespace x76c::style;

TokenId parsed(const QByteArray &name)
{
    const Result<TokenId> result = TokenId::parse(name);
    CHECK(result.hasValue());
    return result.value();
}

struct ConstantHash
{
    std::size_t operator()(const TokenId &) const noexcept
    {
        return 0;
    }
};

void independentDespiteCollisions()
{
    const TokenId lower = X76C_TOKEN_ID("color.primary");
    const TokenId upper = X76C_TOKEN_ID("Color.Primary");
    CHECK(lower == parsed("color.primary") && !(lower != parsed("color.primary")));
    CHECK(lower != upper && !(lower == upper));
    std::unordered_map<TokenId, int, ConstantHash> values{{lower, 1}, {upper, 2}};
    values.at(parsed("color.primary")) = 3;
    CHECK(values.at(lower) == 3 && values.at(parsed("Color.Primary")) == 2);
    values.at(parsed("Color.Primary")) = 4;
    CHECK(values.at(lower) == 3 && values.at(upper) == 4);

    const QByteArray prefix(512, 'x');
    const TokenId first = parsed(prefix + "a");
    const TokenId last = parsed(prefix + "b");
    CHECK(first != last && first < last && !(last < first));
    values[first] = 5;
    values[last] = 6;
    CHECK(values.at(parsed(prefix + "a")) == 5 && values.at(parsed(prefix + "b")) == 6);
}

template <typename Map> void update(const TokenId &original, const TokenId &equivalent)
{
    Map values;
    values[original] = 1;
    CHECK(values.count(equivalent) == 1 && values[equivalent] == 1);
    values[equivalent] = 2;
    CHECK(values.size() == 1 && values[original] == 2);
}

template <typename Map> void interchange(const TokenId &literal, const TokenId &dynamic)
{
    update<Map>(literal, dynamic);
    update<Map>(dynamic, literal);
}

void orderedKeys()
{
    const std::vector<TokenId> expected{X76C_TOKEN_ID("Color.primary"),
                                        X76C_TOKEN_ID("a-b"),
                                        X76C_TOKEN_ID("a.b"),
                                        X76C_TOKEN_ID("button.border"),
                                        X76C_TOKEN_ID("button.border.radius"),
                                        X76C_TOKEN_ID("color.blue.100"),
                                        X76C_TOKEN_ID("color.blue.50"),
                                        X76C_TOKEN_ID("color.primary")};
    QMap<TokenId, int> qt;
    std::map<TokenId, int> standard;
    for (auto it = expected.crbegin(); it != expected.crend(); ++it)
    {
        qt[*it] = 1;
        standard[*it] = 1;
    }
    auto qtKey = qt.cbegin();
    auto standardKey = standard.cbegin();
    for (const TokenId &id : expected)
    {
        CHECK(qtKey != qt.cend() && qtKey.key() == id);
        CHECK(standardKey != standard.cend() && standardKey->first == id);
        ++qtKey;
        ++standardKey;
    }
    CHECK(qtKey == qt.cend() && standardKey == standard.cend());
}

void independentPrefixes()
{
    const TokenId border = X76C_TOKEN_ID("button.border");
    const TokenId radius = X76C_TOKEN_ID("button.border.radius");
    QMap<TokenId, int> values;
    values[radius] = 1;
    CHECK(!values.contains(border));
    values[border] = 2;
    values[parsed("button.border")] = 3;
    CHECK(values.value(border) == 3 && values.value(radius) == 1);
    CHECK(values.remove(border) == 1 && !values.contains(border) && values.value(radius) == 1);
    values[border] = 4;
    CHECK(values.remove(radius) == 1 && !values.contains(radius) && values.value(border) == 4);
}

void equivalentKeys(const TokenId &literal)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    using Seed = uint;
#else
    using Seed = std::size_t;
#endif
    static_assert(std::is_same_v<decltype(qHash(literal, Seed{})), Seed>);
    const std::hash<TokenId> hash;
    for (const Result<TokenId> &result : {TokenId::parse(literal.toString()), TokenId::parse(literal.toByteArray())})
    {
        const TokenId &id = result.value();
        CHECK(id == literal && !(id != literal));
        CHECK(!(literal < id) && !(id < literal));
        CHECK(hash(id) == hash(literal));
        CHECK(qHash(id) == qHash(literal));
        CHECK(qHash(id, Seed{37}) == qHash(literal, Seed{37}));
        interchange<QMap<TokenId, int>>(literal, id);
        interchange<std::map<TokenId, int>>(literal, id);
        interchange<QHash<TokenId, int>>(literal, id);
        interchange<std::unordered_map<TokenId, int>>(literal, id);
    }
}

void nameMatching()
{
    const TokenId literal = X76C_TOKEN_ID("color.primary");
    QHash<TokenId, int> values{{literal, 1}, {X76C_TOKEN_ID("Color.Primary"), 2}};
    const QHash<TokenId, int> styles{{X76C_TOKEN_ID("button.backgroundColor"), 1},
                                     {X76C_TOKEN_ID("button.background-color"), 2},
                                     {X76C_TOKEN_ID("button.background_color"), 3}};
    CHECK(styles.value(parsed("button.backgroundColor")) == 1);
    CHECK(styles.value(parsed("button.background-color")) == 2);
    CHECK(styles.value(parsed("button.background_color")) == 3);

    const std::optional<TokenId> absent;
    CHECK(!absent);
    const Result<TokenId> missing = TokenId::parse(QStringLiteral("color.missing"));
    CHECK(missing.hasValue() && !values.contains(missing.value()));
    for (const QByteArray &name : {QByteArray(),
                                   QByteArray(".color"),
                                   QByteArray("color."),
                                   QByteArray("color..primary"),
                                   QByteArray(" color.primary "),
                                   QByteArray("color. primary"),
                                   QByteArray("color.primary\n"),
                                   QStringLiteral("\u989c\u8272.\u4e3b\u8272").toUtf8(),
                                   QStringLiteral("color\uff0eprimary").toUtf8(),
                                   QByteArray("color/primary"),
                                   QByteArray(" color.primary"),
                                   QByteArray("color.primary "),
                                   QByteArray("color.primary\0x", 15)})
    {
        for (const Result<TokenId> &result :
             {TokenId::parse(name), TokenId::parse(QString::fromUtf8(name.constData(), name.size()))})
        {
            if (const TokenId *key = result.valueOrNull())
            {
                values[*key] = 3;
            }
            CHECK(result.failureReason() && !result.hasValue());
            CHECK(values.size() == 2 && values.value(literal) == 1 &&
                  values.value(X76C_TOKEN_ID("Color.Primary")) == 2);
        }
    }
}

void nameSizes()
{
    const QByteArray longName = (QByteArray(52, 'a') + '.').repeated(4) + QByteArray(52, 'b');
    const QByteArray longSegment(65, 'c');
    const QByteArray manySegments = QByteArray("d.").repeated(16) + 'e';
    const QByteArray prefix(512, 'x');
    std::unordered_map<TokenId, int> values;
    for (const QByteArray &name : {longName, longSegment, manySegments, prefix + 'a', prefix + 'b'})
    {
        const TokenId id = parsed(name);
        CHECK(id.toByteArray() == name);
        CHECK(values.emplace(id, 1).second);
        const Result<TokenId> text = TokenId::parse(QString::fromLatin1(name));
        CHECK(values.at(text.value()) == 1);
        values.at(text.value()) = 2;
        CHECK(values.at(id) == 2);
    }
}
} // namespace

int main()
{
    independentDespiteCollisions();
    orderedKeys();
    independentPrefixes();
    equivalentKeys(X76C_TOKEN_ID("accent"));
    equivalentKeys(X76C_TOKEN_ID("color.primary"));
    equivalentKeys(X76C_TOKEN_ID("2xl.a-b_C.500"));
    equivalentKeys(X76C_TOKEN_ID("color.blue.500"));
    equivalentKeys(X76C_TOKEN_ID("2xl.spacing"));
    nameMatching();
    nameSizes();
}
