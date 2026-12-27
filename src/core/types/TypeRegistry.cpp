#include <x76c/style/TypeRegistry.h>

#include <x76c/style/DiagnosticArguments.h>

#include <vector>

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
    const DesignType *find(const TypeId &id) const
    {
        for (const DesignType &type : m_types)
        {
            if (type.m_id == id)
            {
                return &type;
            }
        }
        return nullptr;
    }

    using Kind = DesignType::Kind;
    std::vector<DesignType> m_types{{Kind::Color, QStringLiteral("Color")},
                                    {Kind::Dimension, QStringLiteral("Dimension")},
                                    {Kind::Duration, QStringLiteral("Duration")}};
};

TypeRegistry::TypeRegistry() : m_data(std::make_shared<const Data>()) {}

DiagnosticId TypeDiagnostics::invalidDefinition()
{
    return diagnosticId(QStringLiteral("InvalidDefinition"));
}

DiagnosticId TypeDiagnostics::duplicateId()
{
    return diagnosticId(QStringLiteral("DuplicateId"));
}

Result<DesignType> TypeRegistryBuilder::registerType(const DesignType &definition)
{
    const TypeId id = definition.id();
    if (m_table.m_data->find(id))
    {
        const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(
            {{QStringLiteral("namespace"), id.nameSpace()}, {QStringLiteral("localName"), id.localName()}});
        return Result<DesignType>::failure(Diagnostic::create(TypeDiagnostics::duplicateId(),
                                                              DiagnosticSeverity::Error,
                                                              QStringLiteral("Duplicate design type identifier."),
                                                              *arguments.valueOrNull())
                                               .value());
    }
    const Result<DesignType> added = Result<DesignType>::success(definition);
    const auto data = std::make_shared<TypeRegistry::Data>(*m_table.m_data);
    data->m_types.push_back(definition);
    m_table = TypeRegistry(data);
    return added;
}

Result<DesignType> TypeRegistry::find(const TypeId &id) const
{
    if (const DesignType *type = m_data->find(id))
    {
        return Result<DesignType>::success(*type);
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
