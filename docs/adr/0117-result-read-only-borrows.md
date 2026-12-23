# 单值结果提供只读借用，禁止借用临时结果的内部数据

从临时结果取得的指针或引用可能在当前完整表达式结束时失效。`Result<T>` 以 `hasValue()` 按值报告成败，允许从左值通过 `value()`、`valueOrNull()`、`failureReason()` 和 `diagnostics()` 只读借用，禁止从右值取得这些借用。`value()` 要求已有值；未确认成功时可用 `valueOrNull()`，失败时得到空指针而不必构造占位值。
