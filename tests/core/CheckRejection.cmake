# 只编译反例，不链接；构建失败还必须能定位到预期的校验或实参。
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build . --config "${config}" --target "${target}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output
)
if(result EQUAL 0)
    message(FATAL_ERROR "${target} unexpectedly compiled")
endif()
if(NOT output MATCHES "${expected}")
    message(FATAL_ERROR "${target} failed without '${expected}':\n${output}")
endif()
