function(core_test target testName)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE X76C::StyleCore)
    if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
        # 测试程序与 DLL 位于同一目录，无需在宿主上调整 StyleCore 的搜索路径。
        set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
    endif()
    add_test(NAME ${testName} COMMAND ${target})
endfunction()

set(input [["accent"]])
configure_file(TokenIdArgument.cpp.in TokenIdControl.cpp @ONLY)
core_test(X76CTokenIdTest TokenId.Valid TokenIdTest.cpp "${CMAKE_CURRENT_BINARY_DIR}/TokenIdControl.cpp")
set_tests_properties(TokenId.Valid PROPERTIES FIXTURES_SETUP ValidTokenId)

function(reject_token_id caseName input)
    set(target "X76CReject${caseName}")
    if(ARGV2 STREQUAL "NON_LITERAL")
        set(expected "TokenIdMacroArgument")
    else()
        set(expected "X76C_TOKEN_ID: invalid literal")
    endif()
    configure_file(TokenIdArgument.cpp.in "${target}.cpp" @ONLY)
    add_library(${target} OBJECT EXCLUDE_FROM_ALL "${CMAKE_CURRENT_BINARY_DIR}/${target}.cpp")
    set_target_properties(${target} PROPERTIES EXPORT_COMPILE_COMMANDS OFF)
    target_link_libraries(${target} PRIVATE X76C::StyleCore)
    add_test(NAME TokenId.Reject.${caseName}
        COMMAND "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>" "-Dtarget=${target}" "-Dexpected=${expected}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckRejection.cmake"
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    )
    set_tests_properties(TokenId.Reject.${caseName} PROPERTIES
        FIXTURES_REQUIRED ValidTokenId RESOURCE_LOCK X76CBuildTree)
endfunction()

reject_token_id(Empty [[""]])
reject_token_id(LeadingDot [[".a"]])
reject_token_id(TrailingDot [["a."]])
reject_token_id(EmptySegment [["a..b"]])
reject_token_id(Space [["a b"]])
reject_token_id(EmbeddedNull [["a\0b"]])
reject_token_id(Newline [["a\nb"]])
reject_token_id(NonAscii [["a\xc3\xa9"]])
reject_token_id(Array NAMED_ARRAY NON_LITERAL)
reject_token_id(Pointer namedPointer NON_LITERAL)
reject_token_id(String NAMED_TEXT NON_LITERAL)
reject_token_id(Bytes NAMED_BYTES NON_LITERAL)
reject_token_id(Conditional [["x" ? NAMED_ARRAY : "accent"]] NON_LITERAL)
reject_token_id(Unterminated [["x" ? UNTERMINATED : "b"]] NON_LITERAL)

if(X76CStyleCore_QtMajor EQUAL 5)
    # 测试载体的 moc 设置仅作用于本测试目标。
    find_package(Qt5 5.15 CONFIG REQUIRED COMPONENTS Core)
    core_test(X76CTokenIdQueueTest TokenId.Qt5QueuedDelivery TokenIdQueueTest.cpp)
    set_target_properties(X76CTokenIdQueueTest PROPERTIES AUTOMOC ON)
else()
    find_package(Qt6 6.5 CONFIG REQUIRED COMPONENTS Core)
endif()

core_test(X76CDiagnosticTest Diagnostic.Extension DiagnosticTest.cpp)
core_test(X76CDiagnosticArgumentsTest DiagnosticArguments.Extension DiagnosticArgumentsTest.cpp)

# 私有检查单独编译同一份实现，模拟边界不进入核心库或扩展测试。
add_executable(X76CDiagnosticStorageTest DiagnosticStorageTest.cpp
    "${PROJECT_SOURCE_DIR}/src/core/diagnostics/DiagnosticArguments.cpp")
target_compile_features(X76CDiagnosticStorageTest PRIVATE cxx_std_17)
target_compile_definitions(X76CDiagnosticStorageTest PRIVATE X76C_STYLECORE_STATIC X76C_DIAGNOSTIC_STORAGE_TEST)
target_include_directories(X76CDiagnosticStorageTest PRIVATE
    "${PROJECT_SOURCE_DIR}/src/core/include" "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(X76CDiagnosticStorageTest PRIVATE Qt${X76CStyleCore_QtMajor}::Core)
add_test(NAME DiagnosticArguments.Storage COMMAND X76CDiagnosticStorageTest)

if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_library(X76CDiagnosticDiscard OBJECT EXCLUDE_FROM_ALL DiagnosticDiscard.cpp)
    set_target_properties(X76CDiagnosticDiscard PROPERTIES EXPORT_COMPILE_COMMANDS OFF)
    target_link_libraries(X76CDiagnosticDiscard PRIVATE X76C::StyleCore)
    if(MSVC)
        target_compile_options(X76CDiagnosticDiscard PRIVATE /we4834)
    else()
        target_compile_options(X76CDiagnosticDiscard PRIVATE -Werror=unused-result)
    endif()
    add_test(NAME DiagnosticArguments.Nodiscard
        COMMAND "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>" -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckDiagnosticDiscard.cmake"
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
    set_tests_properties(DiagnosticArguments.Nodiscard PROPERTIES RESOURCE_LOCK X76CBuildTree)
endif()

find_package(Threads REQUIRED)
core_test(X76CColorTest Color.Value ColorTest.cpp)
target_link_libraries(X76CColorTest PRIVATE Threads::Threads)
core_test(X76CDimensionTest Dimension.Value DimensionTest.cpp)
target_link_libraries(X76CDimensionTest PRIVATE Threads::Threads)
core_test(X76CDurationTest Duration.Value DurationTest.cpp)
target_link_libraries(X76CDurationTest PRIVATE Threads::Threads)
core_test(X76CConsumerPolicyTest DesignValues.ConsumerPolicies ../integration/ConsumerPolicyHost/main.cpp)
core_test(X76CTypeRegistryTest TypeRegistry.Builtins TypeRegistryTest.cpp)
target_link_libraries(X76CTypeRegistryTest PRIVATE Threads::Threads)
core_test(X76CCustomTypeTest TypeRegistry.Custom CustomTypeTest.cpp)
target_link_libraries(X76CCustomTypeTest PRIVATE Threads::Threads)

core_test(X76CThemeDefinitionTest ThemeDefinition.Input ThemeDefinitionTest.cpp)
core_test(X76CThemeCompositionTest ThemeDefinition.Composition ThemeCompositionTest.cpp)
core_test(X76CThemeMergeTest ThemeDefinition.Merge ThemeMergeTest.cpp)
core_test(X76CThemePatchTest ThemeDefinition.Patch ThemePatchTest.cpp)
core_test(X76CThemeDraftTest ThemeDefinition.Draft ThemeDraftTest.cpp)
core_test(X76CThemeValidationTest ThemeDefinition.Validation ThemeValidationTest.cpp)
core_test(X76CThemePreparationTest ThemePreparation.Native ThemePreparationTest.cpp)
core_test(X76CBuiltinPreparationTest ThemePreparation.Builtins BuiltinPreparationTest.cpp)
target_link_libraries(X76CBuiltinPreparationTest PRIVATE Threads::Threads)
core_test(X76CPaletteMappingTest PaletteMapping.Preview PaletteMappingTest.cpp)
core_test(X76CThemeSnapshotTest ThemeSnapshot.TokenIds ThemeSnapshotTest.cpp)
core_test(X76CConsumerCheckTest ConsumerCheck.LocalRequirements ConsumerCheckTest.cpp)
core_test(X76CThemeStateReconciliationTest ThemeState.Reconciliation ThemeStateReconciliationTest.cpp)
core_test(X76CThemeContextTest ThemeContext.InitialState ThemeContextTest.cpp)
core_test(X76CThemeSubmissionTest ThemeContext.Submission ThemeSubmissionTest.cpp)
core_test(X76CThemeSubscriptionTest ThemeContext.Subscription ThemeSubscriptionTest.cpp)
core_test(X76CThemeDeliveryTest ThemeContext.Delivery ThemeDeliveryTest.cpp)
set_tests_properties(ThemeContext.Delivery PROPERTIES TIMEOUT 30)
core_test(X76CThemeConsumersTest ThemeContext.Consumers ThemeConsumersTest.cpp)
core_test(X76CThemePublicationTest ThemeContext.Publication ThemePublicationTest.cpp)
target_link_libraries(X76CThemePublicationTest PRIVATE X76CThemeTransaction)
core_test(X76CThemeOutcomeTest ThemeContext.Outcomes ThemeOutcomeTest.cpp)
core_test(X76CThemeSnapshotLifetimeTest ThemeSnapshot.Lifetime ThemeSnapshotLifetimeTest.cpp)
target_link_libraries(X76CThemeSnapshotLifetimeTest PRIVATE Threads::Threads)
core_test(X76CThemeChangeSetTest ThemeChangeSet.Compare ThemeChangeSetTest.cpp)
target_link_libraries(X76CThemeChangeSetTest PRIVATE Threads::Threads)
core_test(X76CReferenceChangeSetTest ThemeChangeSet.Reference ReferenceChangeSetTest.cpp)
core_test(X76CMaterialChangeSetTest ThemeChangeSet.Material MaterialChangeSetTest.cpp)
target_link_libraries(X76CMaterialChangeSetTest PRIVATE Threads::Threads)
core_test(X76CReferenceTypeTest ThemePreparation.ReferenceType ReferenceTypeTest.cpp)
core_test(X76CTokenContractTest ThemePreparation.Contract TokenContractTest.cpp)

core_test(X76CResultTest Result.Extension ResultTest.cpp)
target_link_libraries(X76CResultTest PRIVATE Threads::Threads)

add_library(X76CRejectExclusiveResult OBJECT EXCLUDE_FROM_ALL ResultExclusive.cpp)
set_target_properties(X76CRejectExclusiveResult PROPERTIES EXPORT_COMPILE_COMMANDS OFF)
target_link_libraries(X76CRejectExclusiveResult PRIVATE X76C::StyleCore)
add_test(NAME Result.RejectExclusive
    COMMAND "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>" -Dtarget=X76CRejectExclusiveResult
            "-Dexpected=Result requires a copyable value" -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckRejection.cmake"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
set_tests_properties(Result.RejectExclusive PROPERTIES RESOURCE_LOCK X76CBuildTree)

core_test(X76CResultFatalTest Result.Fatal ResultFatalTest.cpp)
core_test(X76CTokenParseTest TokenId.Parse TokenParseTest.cpp)
core_test(X76CTokenKeyTest TokenId.Keys TokenKeyTest.cpp)

function(parse_probe name expression expected)
    set(target X76CParse${name})
    configure_file(TokenParseProbe.cpp.in "${target}.cpp" @ONLY)
    add_library(${target} OBJECT EXCLUDE_FROM_ALL "${CMAKE_CURRENT_BINARY_DIR}/${target}.cpp")
    set_target_properties(${target} PROPERTIES EXPORT_COMPILE_COMMANDS OFF)
    target_link_libraries(${target} PRIVATE X76C::StyleCore)
    if(name MATCHES "^Discard")
        if(MSVC)
            target_compile_options(${target} PRIVATE /we4834)
        else()
            target_compile_options(${target} PRIVATE -Werror=unused-result)
        endif()
    endif()
    add_test(NAME TokenId.Parse.${name}
        COMMAND "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>" "-Dtarget=${target}" "-Dexpected=X76CParseCall[^\n]*(${expected})"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckRejection.cmake"
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
    set_tests_properties(TokenId.Parse.${name} PROPERTIES RESOURCE_LOCK X76CBuildTree)
endfunction()

if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(deletedParse "C2280|deleted.*parse|parse.*deleted")
    parse_probe(RejectLiteral [["ok"]] "${deletedParse}")
    parse_probe(RejectArray array "${deletedParse}")
    parse_probe(RejectPointer pointer "${deletedParse}")
    parse_probe(RejectConstPointer constant "${deletedParse}")
    parse_probe(RejectNull nullptr "${deletedParse}")
    parse_probe(DiscardText "QString{}" "C4834|unused-result")
    parse_probe(DiscardBytes "QByteArray{}" "C4834|unused-result")
endif()

# 只在独立副本上缩小存储预算，不向调用者开放配置入口。
add_executable(X76CTokenCapacityTest TokenParseTest.cpp
    "${PROJECT_SOURCE_DIR}/src/core/tokens/TokenId.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/diagnostics/Diagnostic.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/diagnostics/DiagnosticArguments.cpp")
target_compile_features(X76CTokenCapacityTest PRIVATE cxx_std_17)
target_compile_definitions(X76CTokenCapacityTest PRIVATE X76C_STYLECORE_STATIC X76C_TEST_SMALL_STORAGE)
target_include_directories(X76CTokenCapacityTest PRIVATE "${PROJECT_SOURCE_DIR}/src/core/include")
target_link_libraries(X76CTokenCapacityTest PRIVATE Qt${X76CStyleCore_QtMajor}::Core)
add_test(NAME TokenId.Parse.Capacity COMMAND X76CTokenCapacityTest)

# 手动运行，测量不作为通过条件。
add_executable(X76CTokenParseBenchmark EXCLUDE_FROM_ALL TokenParseBenchmark.cpp)
target_link_libraries(X76CTokenParseBenchmark PRIVATE X76C::StyleCore)
if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
    set_target_properties(X76CTokenParseBenchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
endif()
