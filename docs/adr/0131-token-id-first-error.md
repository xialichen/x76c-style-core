# TokenId 动态解析只报告首个语法错误，默认不保留完整输入

创建单个标识时，首个语法错误已足以判定失败，继续收集错误或附上整段非法输入会让诊断成本随无关内容增长。`TokenId::parse()` 从左向右检查语法，只报告首个确定的错误，默认只保留解释和定位所需的信息。两个重载都在 `x76c.style.token` 域以 `Error` 报告失败，公开码为 `EmptyIdentifier`、`EmptySegment`、`InvalidCharacter` 和 `UnrepresentableIdentifier`；前三种是语法错误，最后一种说明输入超出了表示能力。
