#ifndef X76C_TESTS_ACRYLICMATERIAL_H
#define X76C_TESTS_ACRYLICMATERIAL_H

#include <x76c/style/TypeRegistry.h>

#include <optional>

namespace x76c::style::tests
{
struct AcrylicInput
{
    std::optional<Dimension> m_radius;
    std::optional<Color> m_tint;
    std::optional<int> m_noise;
};

struct AcrylicMaterial
{
    Dimension m_radius;
    Color m_tint;
    int m_noise;
};

inline TypeId acrylicId()
{
    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("AcrylicMaterial"));
    return id.value();
}

inline Diagnostic acrylicError(const QString &code)
{
    const DiagnosticId id = DiagnosticId::create(QStringLiteral("example.acrylic"), code).value();
    return Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Invalid acrylic material.")).value();
}

inline Result<AcrylicMaterial> parseAcrylic(const AcrylicInput &input)
{
    if (!input.m_radius || !input.m_tint || !input.m_noise)
    {
        return Result<AcrylicMaterial>::failure(acrylicError(QStringLiteral("MissingField")));
    }
    if (input.m_radius->pixels() < 0)
    {
        return Result<AcrylicMaterial>::failure(acrylicError(QStringLiteral("NegativeRadius")));
    }
    return Result<AcrylicMaterial>::success({*input.m_radius, *input.m_tint, *input.m_noise});
}

inline Result<AcrylicInput> mergeAcrylic(const AcrylicInput &lower, const AcrylicInput &upper)
{
    const AcrylicInput merged{upper.m_radius ? upper.m_radius : lower.m_radius,
                              upper.m_tint ? upper.m_tint : lower.m_tint,
                              upper.m_noise ? upper.m_noise : lower.m_noise};
    if (!merged.m_radius || !merged.m_tint || !merged.m_noise)
    {
        return Result<AcrylicInput>::failure(acrylicError(QStringLiteral("MissingField")));
    }
    if (merged.m_radius->pixels() < 0)
    {
        return Result<AcrylicInput>::failure(acrylicError(QStringLiteral("NegativeRadius")));
    }
    return Result<AcrylicInput>::success(merged);
}

inline bool equalAcrylic(const AcrylicMaterial &left, const AcrylicMaterial &right)
{
    return left.m_radius == right.m_radius && left.m_tint == right.m_tint && left.m_noise == right.m_noise;
}

inline Result<DesignType> acrylicType()
{
    return DesignType::custom<AcrylicInput, AcrylicMaterial>(acrylicId(), parseAcrylic, equalAcrylic);
}
} // namespace x76c::style::tests
#endif // X76C_TESTS_ACRYLICMATERIAL_H
