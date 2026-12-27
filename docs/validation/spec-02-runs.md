# SPEC-02 独立施工验证

以下各项均使用 C++17、Debug 和 Release；每个配置另跑 1 项源码宿主测试。表内核心测试数是各平台每个配置的 CTest 执行数，不是功能场景数量。只列实际通过的结果，各行反映该工单交付时的测试集。

- Windows x64：MSVC 19.44、Qt 5.15.2 和 6.5.3。
- Linux x64（Ubuntu WSL2）：GCC 13.3、Qt 5.15.16 和 6.5.3。
- 逐个编译公开头文件使用 Linux 两套独立迁移的 Release 安装包，不依赖源码树或 Widgets。

见[环境与构建验收](build.md)和[分阶段行为场景](scenarios.md)。引用解析、完整契约及快照差异的联合验收不计在这里。

| 工单 | Qt 5 核心 | Qt 6 核心 | 四组环境 × 两配置 | 独立公开头文件 |
| --- | ---: | ---: | --- | ---: |
| [#24](https://github.com/xialichen/x76c-style-core/issues/24) 内存主题定义与主题层 | 39 | 38 | 通过 | 11 |
| [#25](https://github.com/xialichen/x76c-style-core/issues/25) 自定义设计类型可以独立校验局部字面输入 | 39 | 38 | 通过 | 11 |
| [#26](https://github.com/xialichen/x76c-style-core/issues/26) 按使用者选择的层序组合主题 | 40 | 39 | 通过 | 11 |
| [#27](https://github.com/xialichen/x76c-style-core/issues/27) 拒绝已选输入中的错误，不允许后层覆盖掩盖问题 | 41 | 40 | 通过 | 11 |
| [#28](https://github.com/xialichen/x76c-style-core/issues/28) 整体替换时保留上层真实表达与类型声明 | 41 | 40 | 通过 | 11 |
| [#29](https://github.com/xialichen/x76c-style-core/issues/29) 仅对符合条件的覆盖执行类型专用合并 | 42 | 41 | 通过 | 11 |
| [#30](https://github.com/xialichen/x76c-style-core/issues/30) 对显式指定的目标设置或移除单项定义 | 43 | 42 | 通过 | 11 |
| [#31](https://github.com/xialichen/x76c-style-core/issues/31) 根据原始定义准确判断编辑是否产生修改 | 43 | 42 | 通过 | 11 |
| [#32](https://github.com/xialichen/x76c-style-core/issues/32) 在缺少类型实现时安全编辑未知和不可比较的原始数据 | 43 | 42 | 通过 | 11 |
| [#33](https://github.com/xialichen/x76c-style-core/issues/33) 原子地应用多项主题补丁 | 43 | 42 | 通过 | 11 |
| [#34](https://github.com/xialichen/x76c-style-core/issues/34) 保留尚未通过校验的草稿，并允许独立修正和重试 | 44 | 43 | 通过 | 11 |
| [#35](https://github.com/xialichen/x76c-style-core/issues/35) 使用同一补丁完成预览、正式覆盖和移除恢复 | 44 | 43 | 通过 | 11 |
