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
| [#65](https://github.com/xialichen/x76c-style-core/issues/65) 用独立主题检查工具仅凭快照列出并对照实际变化 | 52 | 51 | 通过 | 14 |

## 主题检查工具与迁移安装包复验

在上述四组环境中，分别以源码和迁移后的安装包构建 [ThemeSnapshotHost](../../tests/integration/ThemeSnapshotHost/)。检查方只接收两份就绪快照。基准 A、B 各有四项，合计五个不同标识，比较得到四条记录。两端的颜色、尺寸和时长直接从相应快照取得。快照释放后，变更集仍可查询。没有创建应用对象，也不依赖显示服务。

| 接入方式 | 每组环境 | 合计 |
| --- | --- | ---: |
| 核心 CTest | Debug、Release，Qt 5 各 52 项，Qt 6 各 51 项 | 412 |
| 独立源码接入 | TokenIdHost、ThemePatchHost、ThemePreparationHost、ThemeSnapshotHost 各两个配置 | 32 |
| Ninja Multi-Config 迁移包 | 动态、静态 × Debug、Release，各包运行五个程序 | 80 |
| CMake 3.16.8 迁移包 | Windows NMake、Linux Unix Makefiles，动态、静态各一份 Release 包，各包运行五个程序 | 40 |

共 24 份迁移包。各包分别运行标识宿主、自定义材质扩展程序、补丁宿主、准备宿主和主题检查工具。检查安装导出与消费编译命令不引用原仓库，核实程序对 StyleCore 的实际链接方式。四套 SDK 均无 Widgets 头文件、库及包配置；核对 124 份构建缓存使用相应 SDK 的 Core 和 Gui。上述合计为成功执行次数，不是独立功能场景数。
