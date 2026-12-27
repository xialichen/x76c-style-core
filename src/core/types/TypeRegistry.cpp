#include <x76c/style/TypeRegistry.h>

#include <array>

namespace x76c::style
{
namespace
{
DiagnosticId diagnosticId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.type"), code).value();
}

Diagnostic error(const DiagnosticId &id, const QString &message)
{
    return Diagnostic::create(id, DiagnosticSeverity::Error, message).value();
}
} // namespace

DiagnosticId TypeDiagnostics::invalidId()
{
    return diagnosticId(QStringLiteral("InvalidId"));
}

Result<TypeId> TypeId::create(const QString &nameSpace, const QString &localName)
{
    if (nameSpace.isEmpty() || localName.isEmpty())
    {
        return Result<TypeId>::failure(
            error(TypeDiagnostics::invalidId(), QStringLiteral("Type namespace and local name must be nonempty.")));
    }
    return Result<TypeId>::success(TypeId(nameSpace, localName));
}

DiagnosticId TypeDiagnostics::unknownType()
{
    return diagnosticId(QStringLiteral("UnknownType"));
}

DesignType::DesignType(Kind kind, const QString &name) : m_kind(kind), m_id(QStringLiteral("x76c.style"), name) {}

struct TypeRegistry::Data
{
    using Kind = DesignType::Kind;
    std::array<DesignType, 3> m_types{{{Kind::Color, QStringLiteral("Color")},
                                       {Kind::Dimension, QStringLiteral("Dimension")},
                                       {Kind::Duration, QStringLiteral("Duration")}}};
};

TypeRegistry::TypeRegistry() : m_data(std::make_shared<const Data>()) {}

Result<DesignType> TypeRegistry::find(const TypeId &id) const
{
    for (const DesignType &type : m_data->m_types)
    {
        if (type.m_id == id)
        {
            return Result<DesignType>::success(type);
        }
    }
    return Result<DesignType>::failure(
        error(TypeDiagnostics::unknownType(), QStringLiteral("No definition for this design type.")));
}

DiagnosticId TypeDiagnostics::invalidInput()
{
    return diagnosticId(QStringLiteral("InvalidInput"));
}

template <typename T> Result<DesignValue> DesignType::checked(const Result<T> &result) const
{
    if (!result.hasValue())
    {
        return Result<DesignValue>::failure(*result.failureReason());
    }
    return Result<DesignValue>::success(DesignValue(*this, result.value()));
}

template <typename T> Result<DesignValue> DesignType::quantity(T input) const
{
    if (m_kind == Kind::Dimension)
    {
        return checked(Dimension::fromPixels(input));
    }
    if (m_kind == Kind::Duration)
    {
        return checked(Duration::fromMilliseconds(input));
    }
    return Result<DesignValue>::failure(
        error(TypeDiagnostics::invalidInput(), QStringLiteral("This type does not accept numeric input.")));
}

Result<DesignValue> DesignType::parseDouble(double input) const
{
    return quantity(input);
}

Result<DesignValue> DesignType::parseNumber(BinaryInput input) const
{
    return quantity(input);
}

template <typename T>
Result<DesignValue> DesignType::parseColor(const ColorInput<T> &input,
                                           Result<Color> (*parse)(const ColorInput<T> &)) const
{
    if (m_kind != Kind::Color)
    {
        return Result<DesignValue>::failure(
            error(TypeDiagnostics::invalidInput(), QStringLiteral("This type does not accept color input.")));
    }
    return checked(parse(input));
}

Result<DesignValue> DesignType::parse8Bit(const ColorInput<ColorInteger> &input) const
{
    return parseColor(input, Color::from8Bit);
}

Result<DesignValue> DesignType::parse16Bit(const ColorInput<ColorInteger> &input) const
{
    return parseColor(input, Color::from16Bit);
}

Result<DesignValue> DesignType::parseNormalized(const ColorInput<long double> &input) const
{
    return parseColor(input, Color::fromNormalized);
}

Result<DesignValue> DesignType::parseRatios(const ColorInput<ColorRatio> &input) const
{
    return parseColor(input, Color::fromRatios);
}
} // namespace x76c::style
