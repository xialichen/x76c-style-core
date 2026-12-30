# 检查样式实现及实际联合调用点，业务宿主主动设置外观的对照单独编译。
# 使用工具链自带的符号查看器；既检查普通调用，也检查取得静态函数地址的引用。
set(sawStyleRead FALSE)
set(sawHostSubmit FALSE)
foreach(object IN LISTS OBJECTS)
    if(MSVC_MODE)
        set(command "${LINKER}" /dump /nologo /symbols)
    else()
        set(command "${NM}" -u)
    endif()
    execute_process(COMMAND ${command} "${object}"
        RESULT_VARIABLE status OUTPUT_VARIABLE symbols ERROR_VARIABLE error)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "Cannot inspect ${object}: ${status} ${error}")
    endif()
    # Itanium 与 MSVC 分别将所属类放在成员名前、后。
    if(symbols MATCHES "Q(Gui)?Application[0-9]+(setStyle|setFont|setPalette)|[?](setStyle|setFont|setPalette)@Q(Gui)?Application@")
        message(FATAL_ERROR "Global appearance setter in ${object}: ${CMAKE_MATCH_0}")
    endif()
    # 同值提交可能没有通知。仅宿主可引用提交入口，校验提交符号确实能被识别。
    if(symbols MATCHES "ThemeContext6submit|[?]submit@ThemeContext@")
        if(object MATCHES "(OutlineStyle|BaseDeliveryTest)[.]cpp")
            message(FATAL_ERROR "Candidate submits a theme in ${object}")
        endif()
        set(sawHostSubmit TRUE)
    endif()
    if(symbols MATCHES "QApplication5styleE|[?]style@QApplication@")
        set(sawStyleRead TRUE)
    endif()
endforeach()

# 代理接管前要排除应用正在使用的实例。这处已知读取也能防止空输入或错误的符号格式误报通过。
if(NOT sawStyleRead)
    message(FATAL_ERROR "Missing control reference to QApplication::style()")
endif()
if(NOT sawHostSubmit)
    message(FATAL_ERROR "Missing control reference to ThemeContext::submit()")
endif()
