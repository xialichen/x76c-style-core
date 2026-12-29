# SPEC-05 独立施工验证

以下各项均使用 C++17、Debug 和 Release；每个配置另跑 1 项源码宿主测试。表内核心测试数是各平台每个配置的 CTest 执行数，不是功能场景数量。只列实际通过的结果，各行反映该工单交付时的测试集。

- Windows x64：MSVC 19.44、Qt 5.15.2 和 6.5.3。
- Linux x64（Ubuntu WSL2）：GCC 13.3、Qt 5.15.16 和 6.5.3。
- 逐个编译公开头文件使用 Linux 两套独立迁移的 Release 安装包，不依赖源码树或 Widgets。

见[环境与构建验收](build.md)和[分阶段行为场景](scenarios.md)。这里验证独立运行时。实际应用调色板、样式采用及迟到业务任务的处理另由 SPEC-06、SPEC-07 联验。

[独立运行时宿主](../../tests/integration/ThemeRuntimeHost/)从 #72 开始另验。四组无 Widgets SDK 各运行源码接入 Debug、Release；每组还从迁移后的动态、静态安装包分别运行 Ninja Multi-Config 的 Debug 和 Release，以及 CMake 3.16.8 的 Release。合计 8 次源码接入、24 次迁移包接入。

| 工单 | Qt 5 核心 | Qt 6 核心 | 四组环境 × 两配置 | 独立公开头文件 |
| --- | ---: | ---: | --- | ---: |
| [#66](https://github.com/xialichen/x76c-style-core/issues/66) 从显式就绪快照创建并读取独立主题上下文 | 54 | 53 | 通过 | 16 |
| [#67](https://github.com/xialichen/x76c-style-core/issues/67) 提交配色并从结果和 Qt 信号核对真实变化 | 55 | 54 | 通过 | 18 |
| [#68](https://github.com/xialichen/x76c-style-core/issues/68) 仅变更外观时采用完整候选，等值且同外观时保留原状态 | 55 | 54 | 通过 | 18 |
| [#69](https://github.com/xialichen/x76c-style-core/issues/69) 跨契约和注册环境提交，区分合法清空与没有快照 | 55 | 54 | 通过 | 18 |
| [#70](https://github.com/xialichen/x76c-style-core/issues/70) 分清准备失败、内部提交失败和成功无变化 | 56 | 55 | 通过 | 18 |
| [#71](https://github.com/xialichen/x76c-style-core/issues/71) 从比较开始拒绝同一上下文的重入，允许其他上下文提交 | 56 | 55 | 通过 | 18 |
| [#72](https://github.com/xialichen/x76c-style-core/issues/72) 在非 GUI 所属线程独立运行主界面与预览上下文 | 56 | 55 | 通过 | 18 |
| [#73](https://github.com/xialichen/x76c-style-core/issues/73) 为每份辅助订阅单独同步起点，并与直接 Qt 连接对照 | 57 | 56 | 通过 | 18 |
| [#74](https://github.com/xialichen/x76c-style-core/issues/74) 在内部提交后、发布前或同步发布中途接入新订阅 | 58 | 57 | 通过 | 18 |
| [#75](https://github.com/xialichen/x76c-style-core/issues/75) 让两个持续订阅者独立核对提交、失败与拒绝采用 | 59 | 58 | 通过 | 18 |
| [#76](https://github.com/xialichen/x76c-style-core/issues/76) 跨线程延迟交付时仍从正式建立版本逐次接收 | 60 | 59 | 通过 | 18 |
| [#77](https://github.com/xialichen/x76c-style-core/issues/77) 单独、重复或在回调内取消一份订阅 | 60 | 59 | 通过 | 18 |
| [#78](https://github.com/xialichen/x76c-style-core/issues/78) 取消或销毁句柄后立即拦截已排队的交付 | 60 | 59 | 通过 | 18 |
| [#79](https://github.com/xialichen/x76c-style-core/issues/79) 切换上下文或重新订阅时隔离旧队列 | 60 | 59 | 通过 | 18 |
| [#80](https://github.com/xialichen/x76c-style-core/issues/80) 任一订阅端先销毁时安全失效，不发布终止事件 | 60 | 59 | 通过 | 18 |
| [#81](https://github.com/xialichen/x76c-style-core/issues/81) 订阅结束后独立保留状态、结果、通知或仅保留变更集 | 60 | 59 | 通过 | 18 |
| [#82](https://github.com/xialichen/x76c-style-core/issues/82) 在主界面与预览宿主中取消正在交付的慢速订阅 | 60 | 59 | 通过 | 18 |
