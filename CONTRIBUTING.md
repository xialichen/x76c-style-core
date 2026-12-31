# 反馈与参与

请先[搜索已有工单](https://github.com/xialichen/x76c-style-core/issues?q=is%3Aissue)，包括已关闭的工单。同一问题可补充不同的环境或更小的复现。新问题和需求从 GitHub Issues 开始，不需要先提交 PR 或撰写规格。

- [报告缺陷](https://github.com/xialichen/x76c-style-core/issues/new?template=bug.yml)：给出版本、环境、最小复现、预期与实际结果。安装包问题请注明 CMake 选中的前缀和组件；主题问题可用自造 Token 和诊断标识复现。
- [接入反馈与能力建议](https://github.com/xialichen/x76c-style-core/issues/new?template=feedback.yml)：描述应用或样式需要完成的任务、现有做法与限制。接入成功的经验、文档疑问、升级时需要做的调整也有价值。

工单及附件公开可见。请使用能公开的最小示例，提交前检查截图和日志，去除凭据、个人信息、私有路径和业务资料。

## 如何复现

从[快速接入](docs/engineering/source-quickstart.md)开始，选最接近问题的入口：[主题快照](examples/ThemeSnapshotHost/)、[已有应用换色](examples/BusinessStyleHost/)或[独立样式](examples/StylePreviewHost/)。若只在安装后出现问题，请保留安装和迁移步骤。可用[本地 CI 命令](tools/ci/README.md)或[按规格选择测试](docs/validation/first-regression.md)缩小范围。反馈无需跑完全部测试。

## 维护者如何处理反馈

新表单使用 `needs-triage`，需要补充复现时标为 `needs-info`。先核对对应版本的[公共契约](docs/engineering/public-contract.md)和[支持范围](docs/engineering/platform-support.md)，再按[分诊约定](docs/agents/triage-labels.md)处理。

- 已承诺的行为出现偏差：先复现，补回归测试，评估同系列兼容修复。
- 资料缺失或示例误导：修正文档并复跑受影响的接入步骤。
- 新需求：区分产品视觉选择、应用授权与可共享机制。记录真实下游场景，再决定是否进入[工程待办](docs/roadmap/open-questions.md)或独立规格。

跟踪不代表排期或版本承诺。新增公共能力不放进 `0.1.x` 修订版，详见[版本治理](docs/engineering/versioning.md#怎样选择下一个版本)。涉及代码的修改请遵循[代码风格](docs/coding-style.md)。
