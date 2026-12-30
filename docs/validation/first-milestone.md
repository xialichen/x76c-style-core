# 首期基础能力联合验收

**通过。** [交付基线 `9066a5d`](https://github.com/xialichen/x76c-style-core/commit/9066a5d673d79d5eaced4b7a0e29187a6e571f32) 的八份规格和 146 张施工票均以 `completed` 关闭。[三条路径](../roadmap/first-milestone.md#三条首期验收路径)分别运行通过。这是基础能力的验收结论，不是版本发布、长期 API / ABI 承诺或应用迁移完成声明。

## 从规格查证据

从验收评论可回到正式工单、子票和交付提交。要复跑单项行为，查[55 项要求对应的 CTest](first-regression.md)；要核对输入和判断依据，查[跨规格职责](../roadmap/specification-closeout.md#跨规格职责与结果)及[场景](scenarios.md)。

| 正式规格 | 施工票 | 验收入口 | 实施记录 | 父规格验收 |
| --- | ---: | ---: | --- | --- |
| [#1 设计 Token 与设计类型](https://github.com/xialichen/x76c-style-core/issues/1) | 15 | 103 | [接口](api.md) · [构建](build.md#tokenid-首次源码接入) | [通过](https://github.com/xialichen/x76c-style-core/issues/1#issuecomment-8190954998) |
| [#2 主题定义与组合](https://github.com/xialichen/x76c-style-core/issues/2) | 12 | 85 | [SPEC-02](spec-02-runs.md) · [路径 A](path-a.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/2#issuecomment-8172361047) |
| [#3 主题准备与契约校验](https://github.com/xialichen/x76c-style-core/issues/3) | 15 | 67 | [SPEC-03](spec-03-runs.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/3#issuecomment-8210140081) |
| [#4 主题快照与差异比较](https://github.com/xialichen/x76c-style-core/issues/4) | 15 | 89 | [SPEC-04](spec-04-runs.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/4#issuecomment-8190663495) |
| [#5 独立主题运行时](https://github.com/xialichen/x76c-style-core/issues/5) | 17 | 72 | [SPEC-05](spec-05-runs.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/5#issuecomment-8210144653) |
| [#6 Widgets 单次调色板应用](https://github.com/xialichen/x76c-style-core/issues/6) | 24 | 107 | [SPEC-06](spec-06-runs.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/6#issuecomment-8190671255) |
| [#7 独立样式接入](https://github.com/xialichen/x76c-style-core/issues/7) | 27 | 97 | [SPEC-07](spec-07-runs.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/7#issuecomment-8210149474) |
| [#8 代理样式基础实例交付](https://github.com/xialichen/x76c-style-core/issues/8) | 21 | 78 | [SPEC-08](spec-08-runs.md) | [通过](https://github.com/xialichen/x76c-style-core/issues/8#issuecomment-8214164134) |

- 验收入口为 680 个编号场景和 18 项 [TokenId 检查](api.md#tokenid-验收)，不是独立测试数量。对照各规格发布时的固定版本，只有 TYPE-12 补明“两层均以字面值显式声明同一材质类型”，预期不变。
- 施工票共有 545 项验收条件，190 条直接阻塞关系均已满足。按验收评论追溯到 `main` 的 263 次逐票提交，另有[编辑与快照联验](https://github.com/xialichen/x76c-style-core/commit/7eb961b2572d2fdd302cc871e2d7baa105ff04b2)及[设备缩放和播放策略对照](https://github.com/xialichen/x76c-style-core/commit/2f534800ec63ad5d5e79a230f94e0f52356b2d96)。

## 三条路径分别证明什么

| 入口 | 实际观察 | 不要求 |
| --- | --- | --- |
| [A · 主题数据](../../examples/ThemeSnapshotHost/) | 引用跟随覆盖；等值改绑改变定义却不改变解析值；可比较新旧快照，错误草稿不替换已有快照。 | 应用对象、上下文、Widgets |
| [B · 已有应用](../../examples/BusinessStyleHost/) | 主题提交不自动换色。单次授权只映射选定画刷，保留原样式和字体；部分完成后，重新授权只重试换色，不重提主题。 | 接管整套外观、保证控件按调色板绘制 |
| [C · 两款样式](../../examples/StylePreviewHost/) | 填充采用版本 2，描边缺宽度保留版本 1。版本 3 只新增宽度，描边仍从实际采用状态恢复颜色和度量。代理菜单实际委托给独立 B，明确放弃后代理与 B 各释放一次。 | 共同样式基类、`X76C::StyleWidgets`、应用级代理安装 |

另用 [FirstJoint](../../tests/integration/FirstJoint/) 在同一应用中消费迁移后的完整包。版本 2 已提交，主体为紫色，描边为绿色，应用选区仍是橙色。对同一快照的三次换色结果依次是拒绝、已应用、拒绝。换色既不增加主题版本，也不让描边绕过自己的局部要求。补回宽度后再放弃候选，版本和真实通知次数均为 3。这个独立回归工程不增加第四条交付路径。

## 四环境结果

同一提交分别导出到新目录，按[构建验收](build.md)执行。Windows 11 x64 使用 MSVC 19.44、CMake 3.30.0-rc4；Ubuntu 24.04 WSL2 x64 使用 GCC 13.3、CMake 3.28.3。两侧为 Ninja Multi-Config、显式 C++17，真实窗口分别使用 Windows 原生插件和 WSLg 的 `xcb`。未将更高 Qt 次版本或无头插件作为替代。

| 平台与 Qt | 完整 Debug | 完整 Release | 无 Widgets 测试 Release | 无 Widgets 测试和 A Release |
| --- | ---: | ---: | ---: | ---: |
| Windows · 5.15.2 | 72/72 | 72/72 | 64/64 | 65/65 |
| Windows · 6.5.3 | 71/71 | 71/71 | 63/63 | 64/64 |
| Linux · 5.15.16 | 72/72 | 72/72 | 64/64 | 65/65 |
| Linux · 6.5.3 | 71/71 | 71/71 | 63/63 | 64/64 |

- 完整开发预设 572 次，无 Widgets 512 次，均无失败或跳过。两组会重复运行相同测试；Qt 5 多出的进程专验队列载体。无 Widgets 的开发目录实际不含其 CMake 包、头目录和模块库。
- 四环境共核对 144 份目标模型（不是 144 次完整构建）。独立编译 21 个核心公共头和完整包的 25 个公共头。抽查 16 份动态库和 16 个静态链接消费程序，未发现核心反向依赖 Widgets。
- 当时的九个外部宿主完成 44 个源码、84 个安装包接入组合，覆盖静态和动态 StyleCore；另验 CMake 3.16.8 的非 Ninja 接入、宿主保留 C++20。缺少必需组件或显式选择 Qt 6.4.2 的 16 个配置反例均按预期拒绝。FirstJoint 单独计数：四环境 Debug、Release 均通过。将其作为独立工程入库时，又验证了四套仅核心安装包均在配置阶段明确拒绝缺少 `Widgets` 的请求。
- 此轮 Linux Qt 6.5.3 使用独立动态 SDK。收口时按 [ADR 0087](../adr/0087-linux-gcc-isolated-dynamic-qt.md) 在[隔离的 vcpkg 前缀](../../tools/qt65-linux/)另建 `qtbase 6.5.3#1`。两种配置各通过 71 项完整测试和 FirstJoint，回切 Qt 5.15.16 后仍能正常运行。此项未合入上表，不要求消费方使用 vcpkg。

## 适用边界

[接入方的迁移检查](../architecture/extension-boundaries.md#eytheme-兼容责任与写入移交)区分只读数据接入与外观写入移交。通用模型能表达已有设计值，不保证旧文件、编辑恢复、分类配色及实时编辑成本自动等价。样式实现、契约、是否采用以及授权目标仍由各方决定。主题仓库、完整管理器、插件发现与安装、正式版本及支持政策不从本次通过结论推导，见[工程与发布待办](../roadmap/open-questions.md#工程与发布)。
