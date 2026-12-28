# SPEC-03 独立施工验证

以下各项均使用 C++17、Debug 和 Release；每个配置另跑 1 项源码宿主测试。表内核心测试数是各平台每个配置的 CTest 执行数，不是功能场景数量。只列实际通过的结果，各行反映该工单交付时的测试集。

- Windows x64：MSVC 19.44、Qt 5.15.2 和 6.5.3。
- Linux x64（Ubuntu WSL2）：GCC 13.3、Qt 5.15.16 和 6.5.3。
- 逐个编译公开头文件使用 Linux 两套独立迁移的 Release 安装包，不依赖源码树或 Widgets。

见[环境与构建验收](build.md)和[分阶段行为场景](scenarios.md)。运行时、消费者及快照差异的联合验收不计在这里。

| 工单 | Qt 5 核心 | Qt 6 核心 | 四组环境 × 两配置 | 独立公开头文件 |
| --- | ---: | ---: | --- | ---: |
| [#36](https://github.com/xialichen/x76c-style-core/issues/36) 从已保存的字面输入取得完整设计值 | 44 | 43 | 通过 | 11 |
| [#37](https://github.com/xialichen/x76c-style-core/issues/37) 独立准备空主题及原生字面值主题 | 45 | 44 | 通过 | 13 |
| [#38](https://github.com/xialichen/x76c-style-core/issues/38) 将内置及自定义设计值交付到候选快照 | 45 | 44 | 通过 | 13 |
| [#39](https://github.com/xialichen/x76c-style-core/issues/39) 无契约时按显式必需项准备主题并保留未知类型 | 45 | 44 | 通过 | 13 |
| [#40](https://github.com/xialichen/x76c-style-core/issues/40) 分别判断 Token 契约兼容性与本次使用要求 | 46 | 45 | 通过 | 13 |
| [#41](https://github.com/xialichen/x76c-style-core/issues/41) 按契约处理额外 Token 与名称约束 | 46 | 45 | 通过 | 13 |
| [#42](https://github.com/xialichen/x76c-style-core/issues/42) 解析直接及多级引用并保留目标的实际值类型 | 46 | 45 | 通过 | 13 |
| [#43](https://github.com/xialichen/x76c-style-core/issues/43) 定位缺失引用目标及受影响的引用路径 | 46 | 45 | 通过 | 13 |
| [#44](https://github.com/xialichen/x76c-style-core/issues/44) 识别自引用、间接循环及循环之外的依赖项 | 46 | 45 | 通过 | 13 |
| [#45](https://github.com/xialichen/x76c-style-core/issues/45) 校验引用方的类型要求，不重新解释目标原始数据 | 47 | 46 | 通过 | 13 |
| [#46](https://github.com/xialichen/x76c-style-core/issues/46) 按实际必需依赖判断未知类型是否阻止准备，并支持恢复 | 47 | 46 | 通过 | 13 |
| [#47](https://github.com/xialichen/x76c-style-core/issues/47) 按 Token 或自定义分层限制字面值与引用许可 | 47 | 46 | 通过 | 13 |
| [#48](https://github.com/xialichen/x76c-style-core/issues/48) 按契约校验直接引用关系，不扩大到间接依赖 | 47 | 46 | 通过 | 13 |
| [#49](https://github.com/xialichen/x76c-style-core/issues/49) 在一次准备中保留所有能够独立确认的问题 | 47 | 46 | 通过 | 13 |
| [#50](https://github.com/xialichen/x76c-style-core/issues/50) 独立主题编辑器完成失败定位、修正重试和旧结果保留 | 47 | 46 | 通过 | 13 |

## 编辑器宿主与迁移安装包复验

在上述四组环境中，使用同一份 [ThemePreparationHost](../../tests/integration/ThemePreparationHost/main.cpp) 分别从源码构建和从迁移后的安装包构建。实际执行 A（缺失引用、额外项警告）、B（修复后两项为蓝色、仍有警告）、C（两项变紫、无旧诊断），释放原输入后重新核对三次结果。未创建应用对象，未使用显示服务。

| 接入方式 | 每组环境 | 合计 |
| --- | --- | ---: |
| 核心 CTest | Debug、Release，Qt 5 各 47 项，Qt 6 各 46 项 | 372 |
| 独立源码接入 | TokenIdHost、ThemePatchHost、ThemePreparationHost 各两个配置 | 24 |
| Ninja Multi-Config 迁移包 | 动态、静态 × Debug、Release，各包运行四个程序 | 64 |
| CMake 3.16.8 迁移包 | Windows NMake、Linux Unix Makefiles，动态、静态各一份 Release 包，各包运行四个程序 | 32 |

共 24 份迁移包。每包分别运行标识宿主、自定义材质扩展程序、补丁宿主和准备宿主。检查安装导出与消费编译命令不引用原仓库，核实程序对 StyleCore 的实际链接方式。四套 SDK 均无 Widgets 头文件、库及包配置；另逐项检查 96 份构建缓存使用相应 SDK 的 Core 和 Gui。以上测试执行全部通过，不等同于独立功能场景数量。
