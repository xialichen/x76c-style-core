# SPEC-05 独立施工验证

以下各项均使用 C++17、Debug 和 Release；每个配置另跑 1 项源码宿主测试。表内核心测试数是各平台每个配置的 CTest 执行数，不是功能场景数量。只列实际通过的结果，各行反映该工单交付时的测试集。

- Windows x64：MSVC 19.44、Qt 5.15.2 和 6.5.3。
- Linux x64（Ubuntu WSL2）：GCC 13.3、Qt 5.15.16 和 6.5.3。
- 逐个编译公开头文件使用 Linux 两套独立迁移的 Release 安装包，不依赖源码树或 Widgets。

见[环境与构建验收](build.md)和[分阶段行为场景](scenarios.md)。这里验证独立运行时。实际应用调色板、样式采用及迟到业务任务的处理另由 SPEC-06、SPEC-07 联验。

| 工单 | Qt 5 核心 | Qt 6 核心 | 四组环境 × 两配置 | 独立公开头文件 |
| --- | ---: | ---: | --- | ---: |
| [#66](https://github.com/xialichen/x76c-style-core/issues/66) 从显式就绪快照创建并读取独立主题上下文 | 54 | 53 | 通过 | 16 |
| [#67](https://github.com/xialichen/x76c-style-core/issues/67) 提交配色并从结果和 Qt 信号核对真实变化 | 55 | 54 | 通过 | 18 |
| [#68](https://github.com/xialichen/x76c-style-core/issues/68) 仅变更外观时采用完整候选，等值且同外观时保留原状态 | 55 | 54 | 通过 | 18 |
| [#69](https://github.com/xialichen/x76c-style-core/issues/69) 跨契约和注册环境提交，区分合法清空与没有快照 | 55 | 54 | 通过 | 18 |
| [#70](https://github.com/xialichen/x76c-style-core/issues/70) 分清准备失败、内部提交失败和成功无变化 | 56 | 55 | 通过 | 18 |
| [#71](https://github.com/xialichen/x76c-style-core/issues/71) 从比较开始拒绝同一上下文的重入，允许其他上下文提交 | 56 | 55 | 通过 | 18 |
