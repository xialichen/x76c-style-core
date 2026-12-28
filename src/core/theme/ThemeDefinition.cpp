#include <x76c/style/ThemeDefinition.h>

#include <x76c/style/DiagnosticArguments.h>

#include "../types/RawColorComponents.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

#include <cmath>
#include <set>
#include <utility>
#include <vector>

namespace x76c::style
{
InputValidation DesignType::validateCustomLiteral(const TokenDefinition &definition) const
{
    const TokenDefinition::Literal *literal = definition.literalPayload();
    if (!m_custom || !literal)
    {
        return InputValidation::failure(unexpectedInput());
    }
    // 扩展回调可能重入替换原始定义，借用期间保留字面值。
    const TokenDefinition::Literal owner = *literal;
    return m_custom->m_validateLiteral(*this, *owner);
}

Result<TokenDefinition> DesignType::mergeLiterals(const TokenDefinition &lower, const TokenDefinition &upper) const
{
    const auto merged = m_custom->m_mergeLiteral(*this,
                                                 *std::get<TokenDefinition::Literal>(lower.m_expression),
                                                 *std::get<TokenDefinition::Literal>(upper.m_expression));
    if (!merged.hasValue())
    {
        return detail::propagateFailure<TokenDefinition>(merged);
    }
    return Result<TokenDefinition>::success(TokenDefinition(merged.value(), id()), merged.diagnostics());
}

namespace
{
InputValidation validation(const Result<DesignValue> &parsed)
{
    if (!parsed.hasValue())
    {
        return detail::propagateFailure<std::monostate>(parsed);
    }
    return InputValidation::success({}, parsed.diagnostics());
}

Result<DesignValue> invalidLiteral()
{
    return Result<DesignValue>::failure(Diagnostic::create(TypeDiagnostics::invalidInput(),
                                                           DiagnosticSeverity::Error,
                                                           QStringLiteral("Invalid literal for this design type."))
                                            .value());
}

bool isRgbText(const QString &text)
{
    if (text.size() != 7 || text.front() != QLatin1Char('#'))
    {
        return false;
    }
    for (int i = 1; i < 7; ++i)
    {
        const char c = text.at(i).toLatin1();
        if (!(('0' <= c && c <= '9') || ('a' <= c && c <= 'f') || ('A' <= c && c <= 'F')))
        {
            return false;
        }
    }
    return true;
}

template <typename T> bool readInteger(const std::any &literal, BinaryInput &input)
{
    if (const T *value = std::any_cast<T>(&literal))
    {
        input = detail::integerInput(*value);
        return true;
    }
    return false;
}

template <typename... T> bool readIntegers(const std::any &literal, BinaryInput &input)
{
    return (readInteger<T>(literal, input) || ...);
}
} // namespace

InputValidation DesignType::validateLiteral(const TokenDefinition &definition) const
{
    return m_custom ? validateCustomLiteral(definition) : validation(parseLiteral(definition));
}

Result<DesignValue> DesignType::parseLiteral(const TokenDefinition &definition) const
{
    const TokenDefinition::Literal *literal = definition.literalPayload();
    if (!literal)
    {
        return invalidLiteral();
    }
    if (m_custom)
    {
        // 解析器可重入替换原始定义，保留载荷直到回调返回或异常展开结束。
        const TokenDefinition::Literal owner = *literal;
        const Operations::Parsers *parsers = std::any_cast<Operations::Parsers>(&m_custom->m_parser);
        if (!parsers)
        {
            return Result<DesignValue>::failure(
                Diagnostic::create(TypeDiagnostics::invalidDefinition(),
                                   DiagnosticSeverity::Error,
                                   QStringLiteral("Rebuild the design type extension to support literal parsing."))
                    .value());
        }
        return parsers->m_literal(*this, *owner);
    }
    const std::any *raw = literal->get();
    if (m_kind == Kind::Color)
    {
        if (const Color *color = std::any_cast<Color>(raw))
        {
            return Result<DesignValue>::success(DesignValue(*this, *color));
        }
        if (const QString *text = std::any_cast<QString>(raw); text && isRgbText(*text))
        {
            const uint rgb = text->mid(1).toUInt(nullptr, 16);
            return parse8Bit({rgb >> 16, (rgb >> 8) & 255U, rgb & 255U});
        }
        if (const auto *levels = std::any_cast<ColorInput<ColorInteger>>(raw))
        {
            return parse8Bit(*levels);
        }
        if (const auto *normalized = std::any_cast<ColorInput<long double>>(raw))
        {
            return parseNormalized(*normalized);
        }
        if (const auto *ratios = std::any_cast<ColorInput<ColorRatio>>(raw))
        {
            return parseRatios(*ratios);
        }
    }
    else
    {
        if (const Dimension *length = std::any_cast<Dimension>(raw); length && m_kind == Kind::Dimension)
        {
            return Result<DesignValue>::success(DesignValue(*this, *length));
        }
        if (const Duration *duration = std::any_cast<Duration>(raw); duration && m_kind == Kind::Duration)
        {
            return Result<DesignValue>::success(DesignValue(*this, *duration));
        }
        if (const double *number = std::any_cast<double>(raw))
        {
            return parseNumber(*number);
        }
        if (const BinaryInput *binary = std::any_cast<BinaryInput>(raw))
        {
            return parseNumber(*binary);
        }
        BinaryInput integer{};
        if (readIntegers<short, unsigned short, int, unsigned int>(*raw, integer) ||
            readIntegers<long, unsigned long, long long, unsigned long long>(*raw, integer) ||
            readIntegers<char, signed char, unsigned char, wchar_t, char16_t, char32_t>(*raw, integer))
        {
            return parseNumber(integer);
        }
    }
    return invalidLiteral();
}

DiagnosticId ThemeDiagnostics::duplicateToken()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("DuplicateToken")).value();
}

namespace
{
template <typename T> const T *argument(const Diagnostic &report, const QString &key)
{
    const DiagnosticArgumentValue *value = report.arguments().find(key);
    return value ? value->getIf<T>() : nullptr;
}

std::optional<TokenId> reportedToken(const Diagnostic &report, const QString &key = QStringLiteral("tokenId"))
{
    if (const QString *text = argument<QString>(report, key))
    {
        const Result<TokenId> id = TokenId::parse(*text);
        if (id.hasValue())
        {
            return id.value();
        }
    }
    return std::nullopt;
}

struct ReportedReference
{
    TokenId m_source;
    TokenId m_target;
};

std::optional<ReportedReference> reportedReference(const Diagnostic &report, const DiagnosticId &reason)
{
    if (report.id() != reason)
    {
        return std::nullopt;
    }
    const std::optional<TokenId> source = reportedToken(report);
    const std::optional<TokenId> target = reportedToken(report, QStringLiteral("referenceTarget"));
    if (!source || !target ||
        (*source == *target && reason != ThemeDiagnostics::referenceCycle() &&
         reason != ThemeDiagnostics::referenceTargetForbidden()))
    {
        return std::nullopt;
    }
    return ReportedReference{*source, *target};
}

std::optional<TypeId> reportedType(const Diagnostic &report, const QString &namespaceKey, const QString &nameKey)
{
    const QString *space = argument<QString>(report, namespaceKey);
    const QString *name = argument<QString>(report, nameKey);
    if (space && name)
    {
        const Result<TypeId> type = TypeId::create(*space, *name);
        if (type.hasValue())
        {
            return type.value();
        }
    }
    return std::nullopt;
}
} // namespace

DiagnosticId ThemeDiagnostics::contractTypeConflict()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ContractTypeConflict")).value();
}

std::optional<ThemeDiagnostics::ContractTypeConflictDetails> ThemeDiagnostics::contractTypeConflictDetails(
    const Diagnostic &report)
{
    if (report.id() != contractTypeConflict())
    {
        return std::nullopt;
    }
    const std::optional<TokenId> id = reportedToken(report);
    const std::optional<TypeId> declared =
        reportedType(report, QStringLiteral("declaredNamespace"), QStringLiteral("declaredLocalName"));
    const std::optional<TypeId> expected =
        reportedType(report, QStringLiteral("expectedNamespace"), QStringLiteral("expectedLocalName"));
    if (!id || !declared || !expected || declared == expected)
    {
        return std::nullopt;
    }
    return ContractTypeConflictDetails{*id, *declared, *expected};
}

DiagnosticId ThemeDiagnostics::extraToken()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ExtraToken")).value();
}

std::optional<TokenId> ThemeDiagnostics::extraTokenDetails(const Diagnostic &report)
{
    return report.id() == extraToken() ? reportedToken(report) : std::nullopt;
}

DiagnosticId ThemeDiagnostics::literalForbidden()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("LiteralForbidden")).value();
}

std::optional<TokenId> ThemeDiagnostics::literalForbiddenDetails(const Diagnostic &report)
{
    return report.id() == literalForbidden() ? reportedToken(report) : std::nullopt;
}

DiagnosticId ThemeDiagnostics::referenceForbidden()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceForbidden")).value();
}

std::optional<TokenId> ThemeDiagnostics::referenceForbiddenDetails(const Diagnostic &report)
{
    return report.id() == referenceForbidden() ? reportedToken(report) : std::nullopt;
}

DiagnosticId ThemeDiagnostics::referenceTargetForbidden()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceTargetForbidden")).value();
}

std::optional<ThemeDiagnostics::ReferenceTargetForbiddenDetails> ThemeDiagnostics::referenceTargetForbiddenDetails(
    const Diagnostic &report)
{
    const std::optional<ReportedReference> edge = reportedReference(report, referenceTargetForbidden());
    if (!edge)
    {
        return std::nullopt;
    }
    return ReferenceTargetForbiddenDetails{edge->m_source, edge->m_target};
}

DiagnosticId ThemeDiagnostics::tokenSegmentLimitExceeded()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("TokenSegmentLimitExceeded"))
        .value();
}

std::optional<ThemeDiagnostics::TokenSegmentLimitDetails> ThemeDiagnostics::tokenSegmentLimitExceededDetails(
    const Diagnostic &report)
{
    if (report.id() != tokenSegmentLimitExceeded())
    {
        return std::nullopt;
    }
    const std::optional<TokenId> token = reportedToken(report);
    const quint64 *limit = argument<quint64>(report, QStringLiteral("maxSegments"));
    if (!token || !limit || static_cast<quint64>(token->toString().count(QLatin1Char('.'))) + 1 <= *limit)
    {
        return std::nullopt;
    }
    return TokenSegmentLimitDetails{*token, *limit};
}

DiagnosticId ThemeDiagnostics::missingContractToken()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("MissingContractToken")).value();
}

std::optional<TokenId> ThemeDiagnostics::missingContractTokenDetails(const Diagnostic &report)
{
    return report.id() == missingContractToken() ? reportedToken(report) : std::nullopt;
}

DiagnosticId ThemeDiagnostics::missingRequiredToken()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("MissingRequiredToken")).value();
}

std::optional<TokenId> ThemeDiagnostics::missingRequiredTokenDetails(const Diagnostic &report)
{
    return report.id() == missingRequiredToken() ? reportedToken(report) : std::nullopt;
}

DiagnosticId ThemeDiagnostics::missingReferenceTarget()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("MissingReferenceTarget")).value();
}

std::optional<ThemeDiagnostics::MissingReferenceTargetDetails> ThemeDiagnostics::missingReferenceTargetDetails(
    const Diagnostic &report)
{
    const std::optional<ReportedReference> edge = reportedReference(report, missingReferenceTarget());
    if (!edge)
    {
        return std::nullopt;
    }
    return MissingReferenceTargetDetails{edge->m_source, edge->m_target};
}

DiagnosticId ThemeDiagnostics::referenceCycle()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceCycle")).value();
}

std::optional<ThemeDiagnostics::ReferenceCycleDetails> ThemeDiagnostics::referenceCycleDetails(const Diagnostic &report)
{
    const std::optional<ReportedReference> edge = reportedReference(report, referenceCycle());
    if (!edge)
    {
        return std::nullopt;
    }
    return ReferenceCycleDetails{edge->m_source, edge->m_target};
}

DiagnosticId ThemeDiagnostics::referenceTypeMismatch()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("ReferenceTypeMismatch")).value();
}

std::optional<ThemeDiagnostics::ReferenceTypeMismatchDetails> ThemeDiagnostics::referenceTypeMismatchDetails(
    const Diagnostic &report)
{
    const std::optional<ReportedReference> edge = reportedReference(report, referenceTypeMismatch());
    if (!edge)
    {
        return std::nullopt;
    }
    const std::optional<TypeId> expected =
        reportedType(report, QStringLiteral("expectedNamespace"), QStringLiteral("expectedLocalName"));
    if (!expected)
    {
        return std::nullopt;
    }
    return ReferenceTypeMismatchDetails{edge->m_source, edge->m_target, *expected};
}

DiagnosticId ThemeDiagnostics::unsupportedExpression()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("UnsupportedExpression")).value();
}

std::optional<TokenId> ThemeDiagnostics::unsupportedExpressionDetails(const Diagnostic &report)
{
    return report.id() == unsupportedExpression() ? reportedToken(report) : std::nullopt;
}

std::optional<TokenId> ThemeDiagnostics::duplicateTokenDetails(const Diagnostic &report)
{
    return report.id() == duplicateToken() ? reportedToken(report) : std::nullopt;
}

namespace
{
struct ReportedCause
{
    DiagnosticId m_id;
    std::optional<TokenId> m_token;
    std::optional<TypeId> m_type;
    DiagnosticArguments m_arguments;
};

std::optional<ReportedCause> reportedCause(const Diagnostic &report)
{
    const QString *domain = argument<QString>(report, QStringLiteral("causeDomain"));
    const QString *code = argument<QString>(report, QStringLiteral("causeCode"));
    if (!domain || !code)
    {
        return std::nullopt;
    }
    const std::optional<DiagnosticId> cause = DiagnosticId::create(*domain, *code);
    const std::optional<TokenId> token = reportedToken(report);
    const DiagnosticArguments &args = report.arguments();
    if (!cause || (!token && args.find(QStringLiteral("tokenId"))))
    {
        return std::nullopt;
    }
    std::optional<TypeId> type;
    if (args.find(QStringLiteral("namespace")) || args.find(QStringLiteral("localName")))
    {
        const QString *space = argument<QString>(report, QStringLiteral("namespace"));
        const QString *name = argument<QString>(report, QStringLiteral("localName"));
        if (!token || !space || !name)
        {
            return std::nullopt;
        }
        const Result<TypeId> id = TypeId::create(*space, *name);
        if (!id.hasValue())
        {
            return std::nullopt;
        }
        type = id.value();
    }
    else if (token != reportedToken(report, QStringLiteral("cause.tokenId")))
    {
        return std::nullopt;
    }
    const QString prefix = QStringLiteral("cause.");
    QVector<DiagnosticArgumentEntry> fields;
    for (const DiagnosticArgumentEntry &item : args)
    {
        if (item.name().startsWith(prefix))
        {
            fields.append({item.name().mid(prefix.size()), item.value()});
        }
    }
    const DiagnosticArgumentsCreationResult original = DiagnosticArguments::create(fields);
    if (!original.valueOrNull())
    {
        return std::nullopt;
    }
    return ReportedCause{*cause, token, type, *original.valueOrNull()};
}
} // namespace

std::optional<ThemeDiagnostics::InvalidInputDetails> ThemeDiagnostics::invalidInputDetails(const Diagnostic &report)
{
    if (report.id() != invalidInput())
    {
        return std::nullopt;
    }
    const quint64 *index = argument<quint64>(report, QStringLiteral("inputIndex"));
    const std::optional<ReportedCause> cause = reportedCause(report);
    if (!index || !cause)
    {
        return std::nullopt;
    }
    return InvalidInputDetails{*index, cause->m_id, cause->m_token, cause->m_type, cause->m_arguments};
}

std::optional<ThemeDiagnostics::InvalidDesignValueDetails> ThemeDiagnostics::invalidDesignValueDetails(
    const Diagnostic &report)
{
    if (report.id() != invalidDesignValue())
    {
        return std::nullopt;
    }
    const bool *primary = argument<bool>(report, QStringLiteral("primary"));
    const std::optional<ReportedCause> cause = reportedCause(report);
    if (!primary || !cause || !cause->m_token || !cause->m_type)
    {
        return std::nullopt;
    }
    return InvalidDesignValueDetails{*cause->m_token, *cause->m_type, cause->m_id, *primary, cause->m_arguments};
}

DiagnosticId ThemeDiagnostics::unavailableType()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("UnavailableType")).value();
}

std::optional<ThemeDiagnostics::UnavailableTypeDetails> ThemeDiagnostics::unavailableTypeDetails(
    const Diagnostic &report)
{
    if (report.id() != unavailableType())
    {
        return std::nullopt;
    }
    const bool *required = argument<bool>(report, QStringLiteral("required"));
    const std::optional<ReportedCause> cause = reportedCause(report);
    if (!required || !cause || !cause->m_token || !cause->m_type || cause->m_id != TypeDiagnostics::unknownType())
    {
        return std::nullopt;
    }
    return UnavailableTypeDetails{*cause->m_token, *cause->m_type, cause->m_id, *required};
}

Result<ThemeDefinition> ThemeDefinition::create(const std::vector<Entry> &entries)
{
    ThemeDefinition definition;
    std::optional<Diagnostic> first;
    QVector<Diagnostic> additional;
    for (const Entry &entry : entries)
    {
        if (!definition.m_entries.insert(entry).second)
        {
            const DiagnosticArgumentsCreationResult arguments =
                DiagnosticArguments::create({{QStringLiteral("tokenId"), entry.first.toString()}});
            const Diagnostic conflict = Diagnostic::create(ThemeDiagnostics::duplicateToken(),
                                                           DiagnosticSeverity::Error,
                                                           QStringLiteral("Duplicate token declaration."),
                                                           *arguments.valueOrNull())
                                            .value();
            if (first)
            {
                additional.append(conflict);
            }
            else
            {
                first = conflict;
            }
        }
    }
    if (first)
    {
        return Result<ThemeDefinition>::failure(*first, additional);
    }
    return Result<ThemeDefinition>::success(definition);
}

std::optional<TokenDefinition> ThemeDefinition::find(const TokenId &id) const
{
    const auto entry = m_entries.find(id);
    if (entry == m_entries.end())
    {
        return std::nullopt;
    }
    return entry->second;
}

DiagnosticId ThemeDiagnostics::invalidPatchTarget()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("InvalidPatchTarget")).value();
}

namespace
{
template <typename T> bool sameContent(const T &left, const T &right)
{
    if constexpr (std::is_same_v<T, QString> || std::is_same_v<T, QByteArray>)
    {
        return left.isNull() == right.isNull() && left == right;
    }
    if constexpr (std::is_floating_point_v<T>)
    {
        // 原始输入保留零的符号；NaN 不能据此确认相等。
        return left == right && std::signbit(left) == std::signbit(right);
    }
    return left == right;
}

bool sameContent(const QJsonValue &left, const QJsonValue &right)
{
    // 共享的对象或数组也可能含 NaN。逐项检查，不依赖容器的共享快捷路径或递归栈深度。
    std::vector<std::pair<QJsonValue, QJsonValue>> pending{{left, right}};
    while (!pending.empty())
    {
        const auto [leftValue, rightValue] = pending.back();
        pending.pop_back();
        if (leftValue.type() != rightValue.type())
        {
            return false;
        }
        if (leftValue.isObject())
        {
            const QJsonObject first = leftValue.toObject();
            const QJsonObject second = rightValue.toObject();
            if (first.size() != second.size())
            {
                return false;
            }
            for (auto it = first.constBegin(); it != first.constEnd(); ++it)
            {
                pending.emplace_back(it.value(), second.value(it.key()));
            }
        }
        else if (leftValue.isArray())
        {
            const QJsonArray first = leftValue.toArray();
            const QJsonArray second = rightValue.toArray();
            if (first.size() != second.size())
            {
                return false;
            }
            for (decltype(first.size()) i = 0; i < first.size(); ++i)
            {
                pending.emplace_back(first.at(i), second.at(i));
            }
        }
        // 保留 Qt 对完整整数的比较，不能只比较转为 double 后的近似值。
        else if (leftValue != rightValue ||
                 (leftValue.isDouble() && !sameContent(leftValue.toDouble(), rightValue.toDouble())))
        {
            return false;
        }
    }
    return true;
}

bool sameContent(const QJsonArray &left, const QJsonArray &right)
{
    return sameContent(QJsonValue(left), QJsonValue(right));
}

bool sameContent(const QJsonObject &left, const QJsonObject &right)
{
    return sameContent(QJsonValue(left), QJsonValue(right));
}

bool sameContent(const BinaryInput &left, const BinaryInput &right)
{
    return left.m_significand == right.m_significand && left.m_exponent == right.m_exponent &&
           left.m_negative == right.m_negative;
}

template <typename T> bool sameContent(const ColorInput<T> &left, const ColorInput<T> &right)
{
    const auto sameComponent = [](const std::optional<T> &a, const std::optional<T> &b)
    {
        if (!a || !b)
        {
            return !a && !b;
        }
        if constexpr (std::is_floating_point_v<T>)
        {
            return sameContent(*a, *b);
        }
        else
        {
            return detail::RawColorComponents::equal(*a, *b);
        }
    };
    return left.m_space == right.m_space && sameComponent(left.m_red, right.m_red) &&
           sameComponent(left.m_green, right.m_green) && sameComponent(left.m_blue, right.m_blue) &&
           sameComponent(left.m_alpha, right.m_alpha);
}

template <typename... T> bool sameLiteral(const std::any &left, const std::any &right)
{
    return (
        (left.type() == typeid(T) && sameContent(std::any_cast<const T &>(left), std::any_cast<const T &>(right))) ||
        ...);
}
} // namespace

bool TokenDefinition::sameRawDefinition(const TokenDefinition &other) const
{
    if (m_type != other.m_type || storageType() != other.storageType())
    {
        return false;
    }
    if (const TokenId *target = std::get_if<TokenId>(&m_expression))
    {
        return *target == std::get<TokenId>(other.m_expression);
    }
    // 仅比较明确支持的原生类型，不按共享载荷地址或扩展的相等运算符推断。
    const std::any &left = *std::get<Literal>(m_expression);
    const std::any &right = *std::get<Literal>(other.m_expression);
    return sameLiteral<bool, char, signed char, unsigned char, wchar_t, char16_t, char32_t>(left, right) ||
           sameLiteral<short, unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long>(
               left, right) ||
           sameLiteral<float, double, long double, BinaryInput>(left, right) ||
           sameLiteral<QJsonObject, QJsonArray, QJsonValue>(left, right) ||
           sameLiteral<QString, QByteArray, TokenId, Color, Dimension, Duration>(left, right) ||
           sameLiteral<ColorInput<ColorInteger>, ColorInput<long double>, ColorInput<ColorRatio>>(left, right);
}

DiagnosticId ThemeDiagnostics::patchConflict()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("PatchConflict")).value();
}

std::optional<TokenId> ThemeDiagnostics::patchConflictDetails(const Diagnostic &report)
{
    return report.id() == patchConflict() ? reportedToken(report) : std::nullopt;
}

DiagnosticId ThemeDiagnostics::invalidPatchToken()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("InvalidPatchToken")).value();
}

DiagnosticId ThemeDiagnostics::missingPatchDefinition()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("MissingPatchDefinition")).value();
}

DiagnosticId ThemeDiagnostics::invalidPatchReference()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("InvalidPatchReference")).value();
}

std::optional<ThemeDiagnostics::PatchOperationDetails> ThemeDiagnostics::patchOperationDetails(const Diagnostic &report)
{
    const QString *id = argument<QString>(report, QStringLiteral("tokenId"));
    if (!id)
    {
        return std::nullopt;
    }
    const bool valid = TokenId::parse(*id).hasValue();
    if ((!valid && report.id() == invalidPatchToken()) || (valid && report.id() == missingPatchDefinition()))
    {
        return PatchOperationDetails{*id, std::nullopt};
    }
    if (valid && report.id() == invalidPatchReference())
    {
        const QString *target = argument<QString>(report, QStringLiteral("referenceTarget"));
        if (target && !TokenId::parse(*target).hasValue())
        {
            return PatchOperationDetails{*id, *target};
        }
    }
    return std::nullopt;
}

namespace
{
Diagnostic patchError(const DiagnosticId &id, const QString &message, const QVector<DiagnosticArgumentEntry> &fields)
{
    const DiagnosticArgumentsCreationResult args = DiagnosticArguments::create(fields);
    return Diagnostic::create(id, DiagnosticSeverity::Error, message, *args.valueOrNull()).value();
}
} // namespace

ThemePatch ThemePatch::invalidToken(const QString &id, const Result<TokenId> &parsed)
{
    const Diagnostic reason = patchError(ThemeDiagnostics::invalidPatchToken(),
                                         QStringLiteral("Invalid patch token."),
                                         {{QStringLiteral("tokenId"), id}});
    return ThemePatch(Result<Operations>::failure(reason, parsed.diagnostics()));
}

ThemePatch ThemePatch::set(const QString &id, const std::optional<TokenDefinition> &definition)
{
    const Result<TokenId> parsed = TokenId::parse(id);
    if (!parsed.hasValue())
    {
        return invalidToken(id, parsed);
    }
    if (!definition)
    {
        const Diagnostic reason = patchError(ThemeDiagnostics::missingPatchDefinition(),
                                             QStringLiteral("Set requires a token definition."),
                                             {{QStringLiteral("tokenId"), id}});
        return ThemePatch(Result<Operations>::failure(reason));
    }
    return set(parsed.value(), *definition);
}

ThemePatch ThemePatch::setReference(const TokenId &id, const QString &target, std::optional<TypeId> type)
{
    const Result<TokenId> parsed = TokenId::parse(target);
    if (!parsed.hasValue())
    {
        const Diagnostic reason =
            patchError(ThemeDiagnostics::invalidPatchReference(),
                       QStringLiteral("Invalid patch reference target."),
                       {{QStringLiteral("tokenId"), id.toString()}, {QStringLiteral("referenceTarget"), target}});
        return ThemePatch(Result<Operations>::failure(reason, parsed.diagnostics()));
    }
    return set(id, TokenDefinition::reference(parsed.value(), type));
}

ThemePatch ThemePatch::remove(const QString &id)
{
    const Result<TokenId> parsed = TokenId::parse(id);
    return parsed.hasValue() ? remove(parsed.value()) : invalidToken(id, parsed);
}

ThemePatch ThemePatch::batch(const std::vector<ThemePatch> &patches)
{
    Operations operations;
    std::optional<Diagnostic> primary;
    QVector<Diagnostic> others;
    const auto record = [&primary, &others](const Diagnostic &reason)
    {
        if (primary)
        {
            others.append(reason);
        }
        else
        {
            primary = reason;
        }
    };
    for (const ThemePatch &patch : patches)
    {
        if (!patch.m_operations.hasValue())
        {
            const Diagnostic *reason = patch.m_operations.failureReason();
            record(*reason);
            for (const Diagnostic &report : patch.m_operations.diagnostics())
            {
                if (&report != reason)
                {
                    others.append(report);
                }
            }
            continue;
        }
        for (const auto &operation : patch.m_operations.value())
        {
            if (!operations.insert(operation).second)
            {
                const Diagnostic reason = patchError(ThemeDiagnostics::patchConflict(),
                                                     QStringLiteral("Conflicting operations in a theme patch."),
                                                     {{QStringLiteral("tokenId"), operation.first.toString()}});
                record(reason);
            }
        }
    }
    if (primary)
    {
        return ThemePatch(Result<Operations>::failure(*primary, others));
    }
    return ThemePatch(Result<Operations>::success(operations));
}

Result<PatchChange> ThemePatch::apply(ThemeDefinition *target) const
{
    if (!target)
    {
        return Result<PatchChange>::failure(Diagnostic::create(ThemeDiagnostics::invalidPatchTarget(),
                                                               DiagnosticSeverity::Error,
                                                               QStringLiteral("A theme patch requires a target."))
                                                .value());
    }
    if (!m_operations.hasValue())
    {
        return detail::propagateFailure<PatchChange>(m_operations);
    }
    return target->applyPatch(m_operations.value());
}

Result<PatchChange> ThemeDefinition::applyPatch(const PatchOperations &operations)
{
    std::optional<ThemeDefinition> edited;
    for (const auto &[id, definition] : operations)
    {
        const auto entry = m_entries.find(id);
        const bool exists = entry != m_entries.end();
        if (definition ? exists && entry->second.sameRawDefinition(*definition) : !exists)
        {
            continue;
        }
        if (!edited)
        {
            edited.emplace(*this);
        }
        if (definition)
        {
            edited->m_entries.insert_or_assign(id, *definition);
        }
        else
        {
            edited->m_entries.erase(id);
        }
    }
    if (!edited)
    {
        return Result<PatchChange>::success(PatchChange::Unchanged);
    }
    // 结果本身也需要分配内存，必须在唯一一次提交前创建。
    const Result<PatchChange> changed = Result<PatchChange>::success(PatchChange::Changed);
    m_entries.swap(edited->m_entries);
    return changed;
}

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::compose(
    const ThemeDefinition &base, const std::vector<std::reference_wrapper<const ThemeLayer>> &layers)
{
    return compose(base, layers, TypeRegistry{});
}

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::compose(
    const ThemeDefinition &base,
    const std::vector<std::reference_wrapper<const ThemeLayer>> &layers,
    TypeRegistry registry)
{
    return composeSelected(base, layers, registry, MergeFailure::Stop);
}

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::composeSelected(
    const ThemeDefinition &base,
    const std::vector<std::reference_wrapper<const ThemeLayer>> &layers,
    const TypeRegistry &registry,
    MergeFailure policy)
{
    std::vector<Result<ThemeLayer>> selected;
    selected.reserve(layers.size());
    for (const ThemeLayer &layer : layers)
    {
        selected.push_back(Result<ThemeLayer>::success(layer));
    }
    return composeInputs(Result<ThemeDefinition>::success(base), selected, registry, policy);
}

DiagnosticId ThemeDiagnostics::invalidInput()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.theme"), QStringLiteral("InvalidInput")).value();
}

namespace
{
std::optional<DesignType> mergeType(const TokenDefinition &lower,
                                    const TokenDefinition &upper,
                                    const TypeRegistry &registry)
{
    const std::optional<TypeId> from = lower.declaredType();
    const std::optional<TypeId> to = upper.declaredType();
    if (!from || !to || lower.referenceTarget() || upper.referenceTarget())
    {
        return std::nullopt;
    }
    const Result<DesignType> lowerType = registry.find(*from);
    const Result<DesignType> upperType = registry.find(*to);
    if (!lowerType.hasValue() || !upperType.hasValue() || !lowerType.value().sameIdentity(upperType.value()) ||
        !upperType.value().hasMergePolicy())
    {
        return std::nullopt;
    }
    return upperType.value();
}

struct InputPosition
{
    quint64 m_index;
    const TokenId *m_token = nullptr;
    const TypeId *m_type = nullptr;
};

struct InputReports
{
    template <typename T> void collect(const Result<T> &result, InputPosition position)
    {
        const Diagnostic *reason = result.failureReason();
        for (const Diagnostic &report : result.diagnostics())
        {
            if (&report == reason && !m_failure)
            {
                m_failure = report;
            }
            else
            {
                m_others.append(report);
            }
            if (reason && (&report == reason || report.severity() == DiagnosticSeverity::Error))
            {
                addLocation(report, position);
            }
        }
    }

    template <typename Entries> void check(const Entries &entries, quint64 index, const TypeRegistry &registry)
    {
        for (const auto &[id, item] : entries)
        {
            const std::optional<TypeId> type = item.declaredType();
            if (!type || item.referenceTarget())
            {
                continue;
            }
            const Result<DesignType> known = registry.find(*type);
            if (!known.hasValue())
            {
                continue;
            }
            collect(known.value().validateLiteral(item), {index, &id, &*type});
        }
    }

    void addLocation(const Diagnostic &reason, InputPosition position)
    {
        const auto &[index, token, type] = position;
        QVector<DiagnosticArgumentEntry> entries{{QStringLiteral("inputIndex"), index},
                                                 {QStringLiteral("causeDomain"), reason.id().domain()},
                                                 {QStringLiteral("causeCode"), reason.id().code()}};
        if (token && type)
        {
            entries.append({QStringLiteral("tokenId"), token->toString()});
            entries.append({QStringLiteral("namespace"), type->nameSpace()});
            entries.append({QStringLiteral("localName"), type->localName()});
        }
        else if (const std::optional<TokenId> id = reportedToken(reason))
        {
            entries.append({QStringLiteral("tokenId"), id->toString()});
        }
        // 同一标识可能在不同层产生不同值的错误，定位记录本身必须保留这次报告的参数。
        for (const DiagnosticArgumentEntry &argument : reason.arguments())
        {
            entries.append({QStringLiteral("cause.") + argument.name(), argument.value()});
        }
        const DiagnosticArgumentsCreationResult args = DiagnosticArguments::create(entries);
        m_others.append(Diagnostic::create(ThemeDiagnostics::invalidInput(),
                                           DiagnosticSeverity::Error,
                                           QStringLiteral("Selected theme input failed."),
                                           *args.valueOrNull())
                            .value());
    }

    std::optional<Diagnostic> m_failure;
    QVector<Diagnostic> m_others;
};
} // namespace

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::composeDeclarations(
    std::vector<ThemeDefinition::Entry> base, std::vector<std::vector<ThemeLayer::Entry>> layers, TypeRegistry registry)
{
    return composeEntries(base, layers, registry, MergeFailure::Stop);
}

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::composeEntries(
    const std::vector<ThemeDefinition::Entry> &base,
    const std::vector<std::vector<ThemeLayer::Entry>> &layers,
    const TypeRegistry &registry,
    MergeFailure policy)
{
    const Result<ThemeDefinition> foundation = ThemeDefinition::create(base);
    std::vector<Result<ThemeLayer>> selected;
    selected.reserve(layers.size());
    InputReports reports;
    reports.collect(foundation, {0});
    for (const std::vector<ThemeLayer::Entry> &layer : layers)
    {
        selected.push_back(ThemeLayer::create(layer));
        reports.collect(selected.back(), {selected.size()});
    }
    if (!reports.m_failure)
    {
        return composeInputs(foundation, selected, registry, policy);
    }

    // 失败的创建结果不含原始声明；不从部分映射猜测覆盖关系。
    reports.check(base, 0, registry);
    for (std::size_t i = 0; i < layers.size(); ++i)
    {
        reports.check(layers[i], i + 1, registry);
    }
    return Result<EffectiveThemeDefinition>::failure(*reports.m_failure, reports.m_others);
}

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::compose(const Result<ThemeDefinition> &base,
                                                                   const std::vector<Result<ThemeLayer>> &layers,
                                                                   TypeRegistry registry)
{
    return composeInputs(base, layers, registry, MergeFailure::Stop);
}

Result<EffectiveThemeDefinition> EffectiveThemeDefinition::composeInputs(const Result<ThemeDefinition> &base,
                                                                         const std::vector<Result<ThemeLayer>> &layers,
                                                                         const TypeRegistry &registry,
                                                                         MergeFailure policy)
{
    // 回调可能重入并释放调用方持有的整批输入。检查和覆盖必须使用同一批只读数据。
    std::vector<Result<ThemeDefinition>> inputs{base};
    inputs.insert(inputs.end(), layers.begin(), layers.end());
    InputReports reports;
    for (std::size_t index = 0; index < inputs.size(); ++index)
    {
        const Result<ThemeDefinition> &input = inputs[index];
        reports.collect(input, {index});
        if (!input.hasValue())
        {
            continue;
        }
        reports.check(input.value().m_entries, index, registry);
    }
    if (reports.m_failure)
    {
        return Result<EffectiveThemeDefinition>::failure(*reports.m_failure, reports.m_others);
    }
    std::shared_ptr<ThemeDefinition> definition = std::make_shared<ThemeDefinition>(inputs.front().value());
    std::set<TokenId> failed;
    for (std::size_t index = 1; index < inputs.size(); ++index)
    {
        for (const auto &[id, item] : inputs[index].value().m_entries)
        {
            auto [current, inserted] = definition->m_entries.try_emplace(id, item);
            if (inserted)
            {
                continue;
            }
            TokenDefinition &lower = current->second;
            const std::optional<DesignType> type = mergeType(lower, item, registry);
            if (!type)
            {
                // 整体替换不依赖先前的合并产物，之后的覆盖可再次独立检查。
                failed.erase(id);
                lower = item;
                continue;
            }
            if (failed.count(id) != 0)
            {
                continue;
            }
            const Result<TokenDefinition> merged = type->mergeLiterals(lower, item);
            const TypeId declared = type->id();
            reports.collect(merged, {index, &id, &declared});
            if (!merged.hasValue())
            {
                if (policy == MergeFailure::Stop)
                {
                    return Result<EffectiveThemeDefinition>::failure(*reports.m_failure, reports.m_others);
                }
                failed.insert(id);
                continue;
            }
            lower = merged.value();
        }
    }
    if (reports.m_failure)
    {
        return Result<EffectiveThemeDefinition>::failure(*reports.m_failure, reports.m_others);
    }
    return Result<EffectiveThemeDefinition>::success(EffectiveThemeDefinition(std::move(definition)), reports.m_others);
}
} // namespace x76c::style
