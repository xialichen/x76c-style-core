# TokenId 显式接受 Qt 文本和字节输入，按值导出完整名称

普通文本可能非法，不能与已校验的 `TokenId` 隐式互换。动态创建显式接受 `QString` 或 `QByteArray`，对完整输入执行相同的 ASCII 语法校验；`toString()` 和 `toByteArray()` 分别按值返回 `QString` 和 ASCII 字节序列。首期不提供指向内部存储的引用、裸指针或借用视图，调用者不需要跟踪标识的存储寿命。
