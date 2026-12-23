# 单值结果的五个只读接口承诺 noexcept

`Result<T>` 的 `hasValue()`、`value()`、`valueOrNull()`、`failureReason()` 和 `diagnostics()` 只检查或借用已有数据，均声明为 `noexcept`，不要求复制 `T` 或现场生成诊断。无值时误用 `value()` 仍快速失败；不向调用者传播异常不等于一定正常返回。该保证不自动扩展到工厂、解析、复制或分配资源的操作。
