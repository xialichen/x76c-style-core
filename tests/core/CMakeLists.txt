add_executable(X76CTokenIdTest TokenIdTest.cpp)
target_link_libraries(X76CTokenIdTest PRIVATE X76C::StyleCore)
if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
    # 测试程序与 DLL 位于同一目录，无需在宿主上调整 StyleCore 的搜索路径。
    set_target_properties(X76CTokenIdTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
endif()
add_test(NAME TokenId.Valid COMMAND X76CTokenIdTest)
set_tests_properties(TokenId.Valid PROPERTIES FIXTURES_SETUP ValidTokenId)

function(reject_token_id caseName input)
    set(target "X76CReject${caseName}")
    set(declaration "${ARGV2}")
    if(declaration)
        set(expected "${input}")
    else()
        set(expected "X76C_TOKEN_ID: invalid literal")
    endif()
    configure_file(RejectedTokenId.cpp.in "${target}.cpp" @ONLY)
    add_library(${target} OBJECT EXCLUDE_FROM_ALL "${CMAKE_CURRENT_BINARY_DIR}/${target}.cpp")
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
reject_token_id(Array namedArray [[constexpr char namedArray[] = "accent";]])
reject_token_id(Pointer namedPointer [[const char *namedPointer = "accent";]])
reject_token_id(String namedText [[const QString namedText = QStringLiteral("accent");]])
reject_token_id(Bytes namedBytes [[const QByteArray namedBytes = QByteArrayLiteral("accent");]])
