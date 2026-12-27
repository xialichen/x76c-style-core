#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>

// 每个调用标明独立来源，避免用一条警告代表整组 [[nodiscard]] 接口。
void discardDiagnosticArguments(const x76c::style::DiagnosticArgumentsCreationResult &result,
                                const x76c::style::DiagnosticArguments &arguments)
{
    using namespace x76c::style;
#line 1 "DiscardList"
    DiagnosticArguments::create({});
#line 1 "DiscardVector"
    DiagnosticArguments::create(QVector<DiagnosticArgumentEntry>{});
#line 1 "DiscardHasValue"
    result.hasValue();
#line 1 "DiscardValue"
    result.valueOrNull();
#line 1 "DiscardError"
    result.errorOrNull();
#line 1 "DiscardEmpty"
    arguments.isEmpty();
#line 1 "DiscardSize"
    arguments.size();
#line 1 "DiscardBegin"
    arguments.begin();
#line 1 "DiscardEnd"
    arguments.end();
#line 1 "DiscardConstBegin"
    arguments.cbegin();
#line 1 "DiscardConstEnd"
    arguments.cend();
}

void discardTokenDiagnostics()
{
    using namespace x76c::style::TokenDiagnostics;
#line 1 "DiscardTokenEmptyIdentifier"
    emptyIdentifier();
#line 1 "DiscardTokenEmptySegment"
    emptySegment();
#line 1 "DiscardInvalidCharacter"
    invalidCharacter();
#line 1 "DiscardUnrepresentableIdentifier"
    unrepresentableIdentifier();
}
