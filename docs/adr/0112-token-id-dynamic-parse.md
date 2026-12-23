# TokenId 用带 [[nodiscard]] 的 parse 重载解析动态输入

裸字符指针没有长度信息，隐式转换为 Qt 文本可能引起重载歧义，或在校验前悄悄截断输入。首期动态入口统一为 `TokenId::parse(const QString &)` 和 `TokenId::parse(const QByteArray &)`，两个静态函数均标注 `[[nodiscard]]`，提醒调用者检查解析结果。显式删除 `parse(const char *)` 重载；静态标识使用 `X76C_TOKEN_ID`，动态缓冲区按已知长度构造 Qt 文本后再解析。
