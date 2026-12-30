# SPEC-07 逐票验证

使用 C++17，Windows x64（MSVC 19.44，Qt 5.15.2 / 6.5.3）与 Ubuntu WSL2 x64（GCC 13.3，Qt 5.15.16 / 6.5.3）各测 Debug 和 Release。下文的 CTest 数量是各套完整开发预设在该次验收时每个配置的执行数，另列的独立运行不计入该数。套件和预设见[构建验收](build.md)，行为基线见[编号场景](scenarios.md)。

## 仅核心的独立消费

每项用公开头和相应测试的同一份源码验证。在仓库外仅复制测试源文件，并单独放一个只包含对应公开头的翻译单元。按[核心安装包消费](build.md#tokenid-安装包消费)迁移安装目录，使用没有 Widgets 头文件、库和 CMake 模块的 Qt 套件。用 `find_package(X76CStyleCore CONFIG REQUIRED)` 只链接 `X76C::StyleCore`。四套环境各按动态、静态两种方式安装并分别运行 Debug、Release；检查构建命令以及 `dumpbin /dependents` 或 `ldd` 输出。Linux 运行时移除 `DISPLAY` 与 `WAYLAND_DISPLAY`。

### #107 · 局部要求（ADOPT-22、24）

- [ConsumerCheck.LocalRequirements](../../tests/core/ConsumerCheckTest.cpp)：两个消费者共用仅有颜色的快照，只有要求宽度的一方缺值。无契约快照同时缺少文字色、宽度为时长，正反顺序均报告两类问题；修正并重新检查不改写原诊断。另验同名但不同身份的自定义类型及原生整数不能冒充预期设计类型，释放输入快照后仍可区分原生浮点和第三方类型。
- 完整预设：Qt 5 每配置 66/66，Qt 6 每配置 65/65，共 524 次通过。`ConsumerCheck.h` 独立编译，迁移核心包 16/16，通过且不依赖 Widgets。

### #108 · 状态衔接（ADOPT-49～52）

- [ThemeState.Reconciliation](../../tests/core/ThemeStateReconciliationTest.cpp)：在同一上下文取得 `7 → 8`、`8 → 9` 和 `9 → 10` 三份真实通知。以实际采用的 `7` 判断，第一份可复用，最后一份不能。后者只新增宽度、外观不变；从 `7` 到 `10` 的完整比较则是强调色和宽度各一次修改、`Dark → Light`，不改写通知或推进采用版本。另测迟到、重复、失效关系、不同来源、无已采用状态和无法确认起点，单独核对只变外观和只变 Token。
- 完整预设：Qt 5 每配置 67/67，Qt 6 每配置 66/66，共 532 次通过。`ThemeStateReconciliation.h` 独立编译，迁移核心包 16/16 通过，不依赖 Widgets。

## 独立样式与实际呈现

使用完整开发预设的 Widgets 测试，另在仓库外把对应的测试源、[普通按钮夹具](../../tests/widgets/ButtonPreview.h)、[像素检查](../../tests/widgets/ButtonPixels.h) 和所需的[示例源码](../../examples/StylePreviewHost) 复制到同一目录。迁移完整安装包，`find_package(X76CStyleCore CONFIG REQUIRED)` 只取核心，宿主另找匹配的 Qt Widgets。用 `X76C::StyleCore` 和 `Qt5::Widgets` 或 `Qt6::Widgets` 链接，不使用 `X76C::StyleWidgets`。四套环境各测动态、静态安装及 Debug、Release。Windows 使用 `windows` 平台，若需从重定向的标准错误读取 Qt 日志，在子进程设置 `QT_FORCE_STDERR_LOGGING=1`、`QT_LOGGING_TO_CONSOLE=1`；Linux 在 WSLg 使用 `xcb`。等待窗口曝光和真实绘制，再抓取按钮图像，不比较整幅截图。

### #109 · 仅填充样式（ADOPT-78）

- [Widgets.FillStyle](../../tests/widgets/FillStyleTest.cpp)：只带 `FillStyle.cpp`、`FillStyle.h` 和 `Adoption.h`。宿主先设橙色选区、灰色按钮和黑色按钮文字。只向普通按钮提供填充样式，不提供宽度或描边实现。主题的白字不变，版本 `0` 和 `1` 的按钮左侧主体实测分别为 `#0000ff` 和 `#00ff00`，中央字形均有不透明白色像素，不要求抗锯齿边缘为纯白。
- 独立反例：提交空快照与 `Dark` 到版本 `2`。同一实例报告已尝试 `2`、缺值、保留 `1`，实际仍为绿色、白字和 `Light`。应用样式实例及调色板保持原样。这不是两个样式共享主题时的紫色缺宽序列。
- 完整预设：Qt 5 每配置 68/68，Qt 6 每配置 67/67，共 540 次通过。独立迁移包 16/16 通过。

### #110 · 仅代理描边（ADOPT-01、79）

- [Widgets.OutlineStyle](../../tests/widgets/OutlineStyleTest.cpp)：只带 `OutlineStyle.cpp`、`OutlineStyle.h`、`Adoption.h` 和三个夹具 `ButtonPreview.h`、`PreviewTheme.h`、`ButtonPixels.h`，不编译填充样式。宿主显式移交独占的 `QCommonStyle`；空输入被拒绝，预览结束后基础实例随代理销毁，应用原样式未被接管。此处只验可交付实例，供应和失败专项归 SPEC-08。
- 宽度 2、白字和蓝色的 `Light` 初态确实采用版本 `0`。另一个实例在缺宽度时接入，不具备首绘依据，不能借用前者的状态。按公开的 `PM_ButtonMargin` 读取示例的单侧度量，宽度 `2 → 4` 对应 `8 → 10`。抓取四边、内沿及白色字形；在 WSLg Qt 5、Qt 6 另设 `QT_SCALE_FACTOR` 为 `1.25`、`1.5`、`1.75`，分别按四条内沿的坐标检查。宽度 2 时左/右实测 `3/2`、`3/3`、`4/3` 个物理像素，上/下同样；宽度 4 时四边分别为 `5`、`6`、`7`。单独用半透明按钮画刷在透明背景上绘制，内部仍是原画刷而非叠在蓝色上。
- 完整预设：Qt 5 每配置 69/69，Qt 6 每配置 68/68，共 548 次通过。独立迁移包 16/16 通过。

### #111 · 未定制的菜单度量（ADOPT-94，联验 BASE-12 的委托）

- 复跑 `Widgets.OutlineStyle` 的 `menuDelegation()`，独立宿主另带 [MenuBase.h](../../examples/StylePreviewHost/MenuBase.h)。应用只安装标准密度的 A；同一实现的紧凑 B 显式交给未全局安装的代理 P。用 `QPointer` 区分 A、B，先核对 P 的基础实例确为 B，再通过 P 调用 `sizeFromContents(CT_MenuItem)`。普通菜单项 `Open`、无控件、内容尺寸 `96 × 16`：A 前后均为 `96 × 32`，P 给出 `96 × 24`；本次 A 计数不变，B 增加一次，记录的标签、输入和输出与本次调用相符。另传 `96 × 37`，B 和 P 都返回 `96 × 37`，第一次记录不变。
- 同一 P 的按钮从蓝边 2 到绿边 4，白字不变，实际留白度量 `8 → 10`，菜单仍为 24，应用仍用 A。此记录不代替 BASE-77 的独立重试序列或 BASE-78 的供应、拒绝和释放验收。
- 完整预设：Qt 5 每配置 69/69，Qt 6 每配置 68/68，共 548 次通过。独立迁移包 16/16 通过。

### #112 · 两种实现共享上下文（ADOPT-80～82，C2～C3）

- 复跑 `Widgets.SharedPreview`。独立迁移包同时编入 `FillStyle.cpp`、`OutlineStyle.cpp` 和 [SharedPreviewTest.cpp](../../tests/widgets/SharedPreviewTest.cpp)，复用 `ButtonPreview.h`、`ButtonPixels.h`、`PreviewTheme.h`。保留单独只编入一种样式的两个回归目标。应用 `Active / Highlight` 橙、`Active / Button` 灰；共享契约要求两个颜色，允许省略宽度。
- 同一来源、不同实例，各从实际回调记录初始同步 1 次、变更 0 次、已采用 0。只改强调色提交 `0 → 1` 后，各自累计初始同步 1 次、真实变更 1 次，已采用 1。两次都核对同尺寸、字体、文字的启用按钮；真实窗口中主体和边框分别由蓝变绿，描边内部不是强调色，白字、四边宽 2、留白度量 8、`Light` 和应用调色板均不变。
- 完整预设：Qt 5 每配置 70/70，Qt 6 每配置 69/69，共 556 次通过。独立迁移包 16/16 通过。

### #113 · 选区色与文字色的两个独立对照（ADOPT-83～85）

- `Widgets.SharedPreview` 中两次各自从蓝色提交到绿色版本 1。第一组仅由宿主把 `Active / Highlight` 从橙改红，两个实例和上下文仍为 1，两个真实变更回调的累计次数各为 1。重绘仍为绿色填充、绿色边框和白字。宿主随后恢复原调色板。
- 第二组的默认按钮文字为黑色。仅提交 `color.text` 从白色到青色 `#00ffff`，两个实例均采用 2，中心字形内部均出现完全覆盖的青色像素。两组都核对主体、四边及内沿、逻辑宽度 2 和度量 8。另在 WSLg 的 Qt 6 以 `QT_SCALE_FACTOR=1.25` 运行该用例，左右占 3、2 个物理像素，填充、描边的青色字形均检出。两个对照不复用主序列的上下文。
- 字色对照在同一真实按钮上另取一张无文字画面，只统计中央由非目标色变成目标色的完全覆盖像素。负对照：临时令描边内部使用 `color.text` 而文字始终为黑色，原检查会通过；新检查在首个白字样本即得到 0 并拒绝。还原样式后复跑通过。
- 完整预设：Qt 5 每配置 70/70，Qt 6 每配置 69/69，共 556 次通过。独立迁移包 16/16 通过。

### #114 · 宽度缺失时分别采用（ADOPT-15～17、86～87，C4）

- `Widgets.SharedPreview` 在原两个按钮上继续 `1 → 2`：对上层同时改强调色为紫色、移除宽度。有效定义、快照均不含 `border.width`，共享契约兼容且提交成功。两个实例直接记录初始同步无起点、首条通知 `0 → 1`、本次通知 `1 → 2`，不从采用版本推算。填充采用 2 并绘出紫色；描边报告缺少 `Dimension` 宽度，保留 1，仍画绿色、宽 2、白字，度量为 8。
- 对照按 #2 只编辑同一上层，下层有宽度 4 时组合后可查到 4，描边采用 2，实测紫边宽 4、度量 10。对真正缺值输入追加本次要求则契约仍兼容，但准备失败，诊断定位调用者要求。显式声明 `Duration(4)` 则与契约要求的 `Dimension` 冲突。两个失败均无快照，原版本、交付、采用不变。
- 独立复跑 #3 的 REQ-05、13，只提供 `accent` 蓝色。单次追加宽度时失败，撤回后成功。一个消费者按单颜色要求采用，另一个要求宽度而拒绝，前者仍可读出原蓝色。此分支不要求 `color.text`，不把消费者要求带回准备。
- 完整预设：Qt 5 每配置 70/70，Qt 6 每配置 69/69，共 556 次通过。独立迁移包 16/16 通过。
