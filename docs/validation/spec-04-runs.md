# SPEC-04 独立施工验证

以下各项均使用 C++17、Debug 和 Release；每个配置另跑 1 项源码宿主测试。表内核心测试数是各平台每个配置的 CTest 执行数，不是功能场景数量。只列实际通过的结果，各行反映该工单交付时的测试集。

- Windows x64：MSVC 19.44、Qt 5.15.2 和 6.5.3。
- Linux x64（Ubuntu WSL2）：GCC 13.3、Qt 5.15.16 和 6.5.3。
- 逐个编译公开头文件使用 Linux 两套独立迁移的 Release 安装包，不依赖源码树或 Widgets。

见[环境与构建验收](build.md)和[分阶段行为场景](scenarios.md)。仅验证路径 A 的数据操作；DIFF-41 的运行时状态、通知和外观副作用留给路径 B。

| 工单 | Qt 5 核心 | Qt 6 核心 | 四组环境 × 两配置 | 独立公开头文件 |
| --- | ---: | ---: | --- | ---: |
| [#51](https://github.com/xialichen/x76c-style-core/issues/51) 无需预设名单枚举快照中的可用标识 | 48 | 47 | 通过 | 13 |
| [#52](https://github.com/xialichen/x76c-style-core/issues/52) 按完整标识识别已解析值的实际类型 | 48 | 47 | 通过 | 13 |
| [#53](https://github.com/xialichen/x76c-style-core/issues/53) 按预期类型区分匹配、缺值和类型要求未满足 | 48 | 47 | 通过 | 13 |
| [#54](https://github.com/xialichen/x76c-style-core/issues/54) 直接比较两份就绪快照并交付可查询的只读变更集 | 49 | 48 | 通过 | 14 |
| [#55](https://github.com/xialichen/x76c-style-core/issues/55) 跨注册表按设计类型身份读取自定义值 | 49 | 48 | 通过 | 14 |
| [#56](https://github.com/xialichen/x76c-style-core/issues/56) 修改输入或取值副本不改变已交付快照 | 50 | 49 | 通过 | 14 |
| [#57](https://github.com/xialichen/x76c-style-core/issues/57) 跨线程共享读取快照并释放最后一份持有 | 50 | 49 | 通过 | 14 |
| [#58](https://github.com/xialichen/x76c-style-core/issues/58) 按原生存储类型比较并保守处理无法判等的值 | 50 | 49 | 通过 | 14 |
| [#59](https://github.com/xialichen/x76c-style-core/issues/59) 按内置设计类型和实际精度识别修改 | 50 | 49 | 通过 | 14 |
| [#60](https://github.com/xialichen/x76c-style-core/issues/60) 跨注册表稳定比较自定义设计值并验证并发比较 | 51 | 50 | 通过 | 14 |
| [#61](https://github.com/xialichen/x76c-style-core/issues/61) 按指定端点比较，排除中间历史与排列影响 | 51 | 50 | 通过 | 14 |
| [#62](https://github.com/xialichen/x76c-style-core/issues/62) 按实际可用性区分材质链恢复、消失和要求变化 | 51 | 50 | 通过 | 14 |
| [#63](https://github.com/xialichen/x76c-style-core/issues/63) 验证等值覆盖后引用跟随、解除和恢复的真实差异 | 52 | 51 | 通过 | 14 |
| [#64](https://github.com/xialichen/x76c-style-core/issues/64) 脱离快照、设计值和类型实现独立持有与交接变更集 | 52 | 51 | 通过 | 14 |
