# 诊断参数用 QVector 批量提交，用独立的只读前向迭代器遍历

样式库需要按条件收集输入，但通用工具只需要逐项读取校验后的名称和值。`DiagnosticArguments::create()` 接受初始化列表或 `QVector<DiagnosticArgumentEntry>` 的常量引用，成品隔离外部写入，按 `quint64` 报告数量。只读前向迭代器借用 `DiagnosticArgumentEntry`，既不引入另一种元素类型，也不把输入容器的顺序、下标和随机访问能力变成读取契约。
