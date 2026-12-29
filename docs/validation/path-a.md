# 路径 A · 独立处理主题数据的联合验收

[首期路径 A](../roadmap/first-milestone.md#a--独立处理主题数据)的六步主流程通过。测试从内存定义和有序主题层开始，经过编辑、组合、准备，最后只交付就绪快照给检查方。无需 Widgets、应用对象、主题上下文、主题管理器或主题文件。

## 如何复跑

在仓库根目录执行，`QT_PREFIX` 指向仅提供 Core、Gui 的 Qt 开发前缀。为每组平台和 Qt 版本选择独立的 `BUILD` 目录。Windows 请在 MSVC 开发环境运行，并将 Qt 的 `bin` 加入 `PATH`。

```sh
cmake -S . -B "$BUILD" -G 'Ninja Multi-Config' -DCMAKE_CONFIGURATION_TYPES='Debug;Release' \
    -DCMAKE_CXX_STANDARD=17 -DCMAKE_CXX_EXTENSIONS=OFF -DX76C_STYLECORE_BUILD_TESTS=ON \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX"
for config in Debug Release; do
    cmake --build "$BUILD" --config "$config"
    ctest --test-dir "$BUILD" -C "$config" --output-on-failure --no-tests=error
done
```

已构建时可给 CTest 追加 `-R '^(ThemeDefinition[.](Composition|Merge|Draft)|ThemePreparation[.]Builtins)$'`，仅复跑这次补充的四组用例。它们已纳入常规测试，不需要另取临时工程。三个外部程序按以下入口另行构建：

- [主题补丁宿主](build.md#主题补丁宿主的源码与迁移安装包验收)：将同一补丁用于预览层和用户层，核对编辑结果、目标隔离与恢复的原始引用。
- [独立主题编辑器](build.md#独立主题编辑器宿主)：错误草稿、仅修正引用、再改色并移除额外项；释放输入后仍能分别读取三次结果。
- [独立主题检查工具](build.md#独立主题检查工具)：步骤 1～4 检查覆盖、等值固定与恢复、必需项不裁剪快照；步骤 5～6 检查引用错误、契约与额外项策略。检查方不接收准备环境或 Token 名单。

## SPEC-02 的关闭依据

[主题定义与组合 #2](https://github.com/xialichen/x76c-style-core/issues/2) 的 12 张[施工子工单](spec-02-runs.md)已经完成。以下 85 个编号与[发布时场景](https://github.com/xialichen/x76c-style-core/blob/462d14a6ae9d1607fe978e86add7f3bd8c7d4558/docs/validation/scenarios.md#同一份输入中的重复定义)逐行一致。先核对编辑结果或有效主题定义，再按场景检查准备产物及快照差异，不能用空变更集推断补丁无修改。

| 要求及场景 | 可复核的证据 |
| --- | --- |
| R1 · [DEF-01～11](scenarios.md#同一份输入中的重复定义) | [定义](../../tests/core/ThemeDefinitionTest.cpp)、[输入检查](../../tests/core/ThemeValidationTest.cpp)及补丁测试区分同一输入重复、跨层覆盖和显式编辑，按完整标识定位。 |
| R2 · [LAYER-01～14](scenarios.md#层的选择与顺序) | [组合](../../tests/core/ThemeCompositionTest.cpp)与输入检查核对空层、重排、取消、未选层隔离与旧快照。只有可选项时空主题成功；显式要求缺项时保留空定义但没有快照。 |
| R3 · [DECL-01～10](scenarios.md#字面值覆盖与类型声明) | 同一未声明整数和颜色文本，有契约时解析为设计值，去掉契约后仍为原生值；显式改型按上层检查，不能掩盖下层非法值。 |
| R3、R4 · [DECL-11～21](scenarios.md#引用与专用合并) | 已被替换的失效引用不再求值。[材质合并](../../tests/core/ThemeMergeTest.cpp)核对同一注册表下的调用次数、完整字段与失败诊断。契约不能触发合并，引用不能补字段。已选策略拒绝时没有有效定义；替换成功但值不完整时有定义、无快照。 |
| R5 · [PATCH-01～15](scenarios.md#补丁的目标与冲突) | [补丁](../../tests/core/ThemePatchTest.cpp)、补丁宿主及[引用变更集](../../tests/core/ReferenceChangeSetTest.cpp)核对目标隔离、冲突、移除幂等和等值覆盖。移除背景覆盖后恢复对当前强调色的引用，不恢复历史值。 |
| R6 · [PATCH-16～26](scenarios.md#补丁应用与草稿校验) | 结构错误整批拒绝；[草稿](../../tests/core/ThemeDraftTest.cpp)保留可修正的非法值、循环、缺项与改型。迁移引用前两次准备定位旧目标，第三次得到新颜色。[准备](../../tests/core/ThemePreparationTest.cpp)按实际依赖判定未知材质。 |
| R7 · [PATCH-27～39](scenarios.md#原始定义相等性与补丁结果) | 补丁和引用变更集分别检查原生存储类型、显式声明、原始表达、不可比较输入、混合操作及重放。同色固定后快照差异为空，再改强调色时背景不再跟随。 |

## 跨规格交接

- [SPEC-01](https://github.com/xialichen/x76c-style-core/issues/1)：[内置类型准备](../../tests/core/BuiltinPreparationTest.cpp)覆盖 C-06～08、DIM-07～08、11、DUR-07～09。透明红不是缺值，零值和负值不触发回退，消费端取整不改变快照。TYPE-15 用四线程对独立和共享只读输入重复准备、比较；材质及最后释放见[快照生命周期](build.md#快照与取值的独立性验收)。设备像素比和消费者动画策略仍需单独验证。
- [SPEC-03](spec-03-runs.md)：路径 A 验证独立准备、兼容性、失败产物和重试。PREP-21 的运行时与应用外观副作用留路径 B，REQ-13 的独立采用与拒绝留路径 C。
- [SPEC-04](spec-04-runs.md)：独立查询、比较与变更集交接已验。DIFF-41 在已生效状态下的版本、通知、外观和业务副作用留路径 B；通知释放后保留变更集另与 SUB-29 联验。

## 本次复跑记录

C++17、Ninja Multi-Config。四套开发目录均缺少 Widgets 头文件、库与包配置。Linux 在 WSL2 下不使用显示服务。每格为该配置通过的核心 CTest 执行数，不是功能场景数。

| 平台与编译器 | Qt | Debug | Release |
| --- | --- | ---: | ---: |
| Windows x64 · MSVC 19.44 | 5.15.2 | 53/53 | 53/53 |
| Windows x64 · MSVC 19.44 | 6.5.3 | 52/52 | 52/52 |
| Linux x64 · GCC 13.3 | 5.15.16 | 53/53 | 53/53 |
| Linux x64 · GCC 13.3 | 6.5.3 | 52/52 | 52/52 |

- 核心合计 420/420，另跑 `TokenIdHost` 源码接入 8/8。
- 三个主题宿主在八种配置中分别以源码、迁移动态包、迁移静态包运行，共 72/72。复用 [SPEC-04 验收版本](https://github.com/xialichen/x76c-style-core/tree/ded64d5a5fdfb9bd577bf82d85c225e2fb82f093) 的迁移包；本次未改库及宿主源码，不重复计入上次安装矩阵。
- Linux 两套 Qt 分别重新安装并迁移 Release 动态包。每套独立编译 14 个公开头文件，并在源码树外构建运行上述四组回归和头文件检查，合计 10/10。
