set(target X76CDiagnosticDiscard)
set(expected "C4834|unused-result")
include("${CMAKE_CURRENT_LIST_DIR}/CheckRejection.cmake")
foreach(call IN ITEMS List Vector HasValue Value Error Empty Size Begin End ConstBegin ConstEnd
                      TokenEmptyIdentifier TokenEmptySegment InvalidCharacter UnrepresentableIdentifier)
    if(NOT output MATCHES "Discard${call}[^\n]*(${expected})")
        message(FATAL_ERROR "Missing nodiscard diagnostic for ${call}:\n${output}")
    endif()
endforeach()
