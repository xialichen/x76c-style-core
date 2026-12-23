# 诊断参数集合用专用创建结果报告输入错误

参数集合是构造诊断的基础，为一次输入错误再构造一套诊断和参数集合会反转依赖方向。`DiagnosticArgumentsCreationResult` 成功时交付完整集合，失败时只提供 `DiagnosticArgumentsCreationError`，包含错误种类与从零开始的输入项索引。不复用 `Result<DiagnosticArguments>`，也不为此引入新的诊断域。
