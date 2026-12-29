#include "NativeEquality.h"

#include "../types/RawColorComponents.h"

#include <x76c/style/BinaryInput.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/TokenId.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <cmath>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace x76c::style
{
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

bool detail::sameNativeValue(const std::any &left, const std::any &right)
{
    if (left.type() != right.type())
    {
        return false;
    }
    return sameLiteral<bool, char, signed char, unsigned char, wchar_t, char16_t, char32_t>(left, right) ||
           sameLiteral<short, unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long>(
               left, right) ||
           sameLiteral<float, double, long double, BinaryInput>(left, right) ||
           sameLiteral<QJsonObject, QJsonArray, QJsonValue>(left, right) ||
           sameLiteral<QString, QByteArray, TokenId, Color, Dimension, Duration>(left, right) ||
           sameLiteral<ColorInput<ColorInteger>, ColorInput<long double>, ColorInput<ColorRatio>>(left, right);
}
} // namespace x76c::style
