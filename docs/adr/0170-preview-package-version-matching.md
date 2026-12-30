# 预览版安装包按次版本匹配兼容系列

`SameMajorVersion` 会让请求 `0.1.0` 的工程接受 `0.2.0`，越过[预览兼容系列](0168-preview-version-lines.md)的边界；只允许精确版本又会阻止下游直接接收兼容修订。因此预览期的 [CMake 安装包](../engineering/versioning.md#安装包版本查找)采用 `SameMinorVersion` 语义，保留无版本查找，并允许消费方用 `EXACT` 锁定完整版本。该规则用于选包和重新构建，不表示支持跨版本二进制替换。
