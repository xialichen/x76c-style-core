# 首期环境与构建验收

[架构基线](../X76C-StyleCore.md) · [首期三条路径](../roadmap/first-milestone.md#三条首期验收路径) · [构建与平台](../engineering/build-and-platforms.md) · [已有环境探测](experiments.md#工具链探测) · [路径 A 联合验收](path-a.md)

[首期联合验收](first-milestone.md)记录四环境结果和实际覆盖范围。下文保留复跑条件、各阶段接入步骤和专项记录。最小源码接入与后续完整开发预设对应不同阶段；历史命令不能替代当前完整回归。

## 必验环境

以下四组均为首期必验环境。用同一份源码，为每个平台和 Qt 主版本分别配置独立构建目录。显式使用 C++17 模式构建库、示例和测试，运行测试及 A、B、C 三个示例。核对实际编译命令，记录操作系统、目标架构、Qt 版本（含补丁号）、编译器和语言标准。

| 目标平台 | Qt 版本 | 必须通过的路径 | 独立消费检查（路径 B） |
| --- | --- | --- | --- |
| Windows x64 | Qt 5.15 | A、B、C | 仅使用 Qt 5.15 的 x64 套件配置、编译、链接并运行 |
| Windows x64 | Qt 6.5.x | A、B、C | 仅使用 Qt 6.5 系列的 x64 套件配置、编译、链接并运行 |
| Linux x64 | Qt 5.15 | A、B、C | 仅使用 Qt 5.15 的 x64 套件配置、编译、链接并运行 |
| Linux x64 | Qt 6.5.x | A、B、C | 仅使用 Qt 6.5 系列的 x64 套件配置、编译、链接并运行 |

Qt 6 的最低版本验证使用 6.5 系列的套件；更新的 Qt 6 次版本可用于补充验证，不能代替基线验收。另在显式选择 Qt 6 且仅提供 Qt 6.4.x 套件时，分别检查源码构建与安装包消费均在配置阶段拒绝该版本，并提示最低要求为 Qt 6.5。

独立消费工程以 C++17 编译，只使用公开头文件和匹配的链接目标，不依赖 StyleCore 的内部头文件。配置、链接及运行时都应核对实际使用的 Qt 主版本。另在支持更高标准的工具链上，用一个已选择 C++20 的宿主工程以源码方式接入，验证其全局设置不变，宿主目标仍按 C++20 编译。

### Linux x64 在 WSL2 下的验证方式

-   分别配置 Qt 5.15 与 Qt 6.5 环境，检查 CMake 定位的 Qt 包、`moc` 等工具、可执行文件实际加载的 Qt 共享库和平台插件均来自对应的 Linux 套件。切换环境后重新运行 Qt 5 示例，确认无需重新安装依赖，且没有误用 Qt 6 的缓存或插件。
-   路径 A 在不依赖显示服务的条件下运行。路径 B、C 的非交互检查可使用无头 Qt 平台插件；窗口显示、样式切换和实际绘制另在 WSLg 图形会话中验证。没有图形会话时，记录未完成的项目，不以无头测试结果代替。
-   两个 Qt 主版本分别记录发行版、编译器、Qt 实际版本和产物架构；Widgets 示例还记录实际加载的 Qt 平台插件。WSLg 的结果只说明已测环境的行为，不推定其他原生桌面会话也已验证。

## 无 Widgets 的核心接入验收

对 Qt 5.15 和 Qt 6.5.x 分别执行以下检查。该检查补充完整的 A、B、C 验收，不要求在缺少 Widgets 的环境中运行 B、C。

1.  在可用的 Qt 开发模块只有 Core 与 Gui 的干净环境中，独立构建并安装核心。分别用 `add_subdirectory()` 和 `find_package(... CONFIG REQUIRED)` 接入，构建并运行路径 A。另用完整安装包重复核心消费检查，确认可选组件没有把 Widgets 变成必需依赖。
2.  在同样的消费环境中另建最小运行时用例：用有效快照创建 ThemeContext，提交一次配色变化，检查状态版本、通知及查询结果。此用例不改变路径 A 不创建上下文的要求。
3.  在同样的消费环境中另验[单独生成调色板](scenarios.md#单独生成调色板)（PAL-03），运行[独立调色板预览宿主](#独立调色板预览宿主)。不创建应用对象、上下文或管理器，从就绪快照、明确映射和输入调色板取得完整结果，再用缺少可用颜色的映射验证失败诊断。此处不执行全局写入。
4.  检查核心公开头文件、导出目标、编译链接命令和最终产物，确认未引入 Qt Widgets。可在完整 SDK 中禁用 Widgets 包查找做快速检查，但仅使用 `offscreen` 或禁用包查找不能代替缺少 Widgets 开发组件的验收。

## CMake 接入验收

1.  在 Qt 和平台支持的环境中，用 CMake 3.16 不经预设独立构建库，并以非 Ninja 生成器验证无需 vcpkg。记录 CMake、Qt、平台和生成器的实际组合及验证结果。
2.  用独立宿主工程分别通过 `add_subdirectory()` 和 `find_package(... CONFIG REQUIRED)` 构建并运行路径 B。前者显式开启 `X76C_STYLECORE_BUILD_WIDGETS`，后者使用完整安装包并请求 `COMPONENTS Widgets`。源码接入检查宿主配置未被改写；安装包消费使用干净的构建目录，只提供安装前缀与 Qt，不引用 StyleCore 源码树或原构建目录。优先用 CMake 3.16 验证两种接入方式。两次验证使用相同的公开头文件路径、C++ 限定名和 `target_link_libraries()` 语句，不改用内部目标名。
3.  在 CMake 3.25 及以上的开发环境中，使用显式开启四项选项的 Ninja Multi-Config 完整开发预设，分别构建并测试 Debug、Release。预设通过不替代前两项兼容性验证。
4.  对同一 Qt 套件分别准备仅含核心和包含两个库的安装前缀。以下每个用例使用独立消费工程及干净的构建目录；完整安装时核对两个库来自同一项目版本，依赖方向与源码接入一致。

| 安装内容 | 消费请求 | 验收结果 |
| --- | --- | --- |
| 仅核心或完整安装 | 不指定组件，仅链接 `X76C::StyleCore` | 无 Qt Widgets 开发组件时路径 A、独立运行时和纯调色板映射用例均通过，包配置不查找 Widgets |
| 完整安装，具备 Qt Widgets | 请求 `COMPONENTS Widgets`，仅链接 `X76C::StyleWidgets` | 同时使用核心与 Widgets 接口并运行路径 B，无须手动补链核心 |
| 仅核心，或缺少匹配的 Qt Widgets | 明确要求必需的 Widgets 组件 | 在配置阶段明确报告缺失的组件或依赖，不静默退回仅核心，也不延迟到链接失败 |

## 源码与安装头文件验收

-   在 Qt 5.15 和 Qt 6.5.x 下用同一份 C++17 消费代码验证核心的类型安全查询及可选值处理。核对公开签名和文档能区分正常缺值、需要诊断的失败、借用与所有权转移。
-   在 Widgets 用例中分别验证[独立基础样式实例的所有权交付](scenarios.md#所有权交接与失败清理)和对[宿主自行安装的应用级样式实例](../architecture/style-lifecycle.md#样式实例的交付与所有权)的非拥有式观测。候选代理 P 可以接管独立实例 B，但不能接管宿主已安装的 A。首期不要求将 P 安装到 `QApplication`，也不能为了验证交接而[临时安装再恢复](scenarios.md#主题状态与应用外观隔离)。
-   在两个库均已构建的源码树中，仅链接 `X76C::StyleCore` 的独立消费目标不得获得 `src/widgets/include/`。检查编译命令，排除系统中已有的 StyleCore 安装对验证的干扰。
-   仅链接 `X76C::StyleWidgets` 的消费目标应能同时包含两个库的公共头文件，无须手动添加头文件目录。换用完整安装包后，用同一份源码重新编译；导出目标不得引用原源码树或构建树。
-   对照仅核心和完整安装清单，检查两个库的头文件归属及相对路径。每个公共头文件应能单独包含并编译，两个安装清单均不得包含私有头文件。

## 可选目标验收

以下是首期目标矩阵。示例和测试同时开启时，已启用的示例也注册为 CTest 用例。三条路径的目标清单及实际运行结果见 [#133 验收记录](spec-07-runs.md#路径-c-交付)。

分别用干净构建目录验证独立构建和子目录接入。以下三列依次对应 `X76C_STYLECORE_BUILD_WIDGETS`、`X76C_STYLECORE_BUILD_EXAMPLES`、`X76C_STYLECORE_BUILD_TESTS`。核对项目实际生成的库和可执行目标，而不只检查缓存变量。

| Widgets | 示例 | 测试 | 生成的库 | 生成的示例 | 测试范围 |
| --- | --- | --- | --- | --- | --- |
| OFF | OFF | OFF | 核心 | 无 | 无 |
| OFF | ON | OFF | 核心 | A | 无 |
| OFF | OFF | ON | 核心 | 无 | 核心 |
| OFF | ON | ON | 核心 | A | 核心 |
| ON | OFF | OFF | 核心、Widgets | 无 | 无 |
| ON | ON | OFF | 核心、Widgets | A、B、C | 无 |
| ON | OFF | ON | 核心、Widgets | 无 | 核心、Widgets |
| ON | ON | ON | 核心、Widgets | A、B、C | 核心、Widgets |

-   不传项目选项时，即使宿主启用测试且 Qt Widgets 可用，结果也应与首行一致。完整开发预设应与末行一致。两种情况下默认链接形式均为动态库。
-   禁用 Qt Widgets 包查找，前四组仍应能在具备各自必要依赖的环境中构建。显式开启 Widgets 则须在配置阶段报告缺失依赖，不得自动退回仅核心。

### 示例 ABC

普通 CMake 入口沿用[最小默认](#可选目标验收)，逐项传入表中选项。`X76CPathA` 复用[路径 A 的独立快照宿主](path-a.md)，`X76CPathB` 复用[独立业务样式宿主](#独立业务样式宿主)，`X76CPathC` 复用[独立样式预览宿主](#独立样式预览宿主)。三者均只使用公开入口，不开测试也能直接运行。示例源码在 [examples/](../../examples/)；[独立消费测试](../../tests/integration/)直接编译同一份源码。迁移包验证时只复制对应的示例目录和测试工程，保留相对位置，不复制库源码。

CMake 3.25+、Ninja Multi-Config，在根目录用完整开发预设复跑示例。为每套工具链设置独立的 `KIT`（如 `linux-x64-qt5.15.16`、`win-x64-qt6.5.3`），`QT_MAJOR` 取 `5` 或 `6`，`QT_PREFIX` 指向该套件，运行时库和插件也切换至该套件。**不能只修改 `QT_PREFIX` 后复用另一套 Qt 的构建目录**，缓存中的 `Qt5_DIR` 或 `Qt6_DIR` 仍会影响选择。

```sh
build_dir="build/development-${KIT:?}"
cmake --preset development -B "$build_dir" -DQT_DEFAULT_MAJOR_VERSION="${QT_MAJOR:?}" \
    -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}" -DCMAKE_CXX_STANDARD=17
for config in Debug Release; do
    cmake --build "$build_dir" --config "$config" --target X76CPathA X76CPathB X76CPathC
    ctest --test-dir "$build_dir" -C "$config" -V -R '^Examples\.X76CPath[ABC]$'
done
```

`development` 显式开启四项，`default` 不改变库默认选项。上例用 `-B` 覆盖预设目录，后两步也必须指定同一目录。`development-debug`、`development-release` 构建与测试预设只用于未覆盖目录、固定单一套件的 `build/development`。CMake 3.16 不使用预设；按[独立主题检查工具](#独立主题检查工具)、[独立业务样式宿主](#独立业务样式宿主)和[独立样式预览宿主](#独立样式预览宿主)的普通入口，分别在不同目录以 `-DCMAKE_BUILD_TYPE=Debug`、`-DCMAKE_BUILD_TYPE=Release` 配置单配置生成器，使用对应配置的安装包和 Qt 运行库。

B、C 需要真实图形会话。保留输出中的编译和运行 Qt 版本、平台名、B 的 `PAL-56` 窗口与两条流程结果、C 的菜单委托、逐步采用和实际按钮像素；另按[必验环境](#必验环境)记录实际加载的库和插件来源，不能仅凭平台名确认套件。

### 安装包组合回归

[FirstJoint](../../tests/integration/FirstJoint/) 在独立目录用 `find_package(X76CStyleCore CONFIG REQUIRED COMPONENTS Widgets)` 消费迁移后的完整包。运行 `FirstJoint.AllEight`，并用仅核心安装包做缺组件对照。这个消费工程不加入 `development`，也不改变路径 A 或 C 的链接依赖。

### 独立样式预览宿主

[路径 C](../../examples/StylePreviewHost/main.cpp)不需要测试工程、样式插件、主题管理器或标准设计系统。根工程按上表同时启用 Widgets 和示例才生成 `X76CPathC`。这只是构建开关：两款业务样式需要 Qt Widgets，但不依赖 `X76C::StyleWidgets`。独立宿主只链接 `X76C::StyleCore` 和匹配的 `Qt5::Widgets` 或 `Qt6::Widgets`。

**关闭测试直接运行。** 下面的命令在仓库根目录执行，使用 CMake 3.25+、Ninja Multi-Config 和已选好的 Qt 套件。每套工具链用独立目录；运行前按[必验环境](#必验环境)设置 Qt 运行库及平台插件。Windows 使用原生窗口，WSL2 使用 WSLg，不用 `offscreen` 替代窗口验收。

```sh
preview="build/preview-${KIT:?}"
cmake -S . -B "$preview" -G "Ninja Multi-Config" -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}" \
    -DCMAKE_CXX_STANDARD=17 -DX76C_STYLECORE_BUILD_WIDGETS=ON \
    -DX76C_STYLECORE_BUILD_EXAMPLES=ON -DX76C_STYLECORE_BUILD_TESTS=OFF
cmake --build "$preview" --config Release --target X76CPathA X76CPathB X76CPathC
# Linux；Windows 默认动态构建改运行 "$preview/src/core/Release/X76CPathC.exe"
"$preview/examples/Release/X76CPathC"
```

**从源码和仅核心安装包分别接入。** [独立消费工程](../../tests/integration/StylePreviewHost/CMakeLists.txt)直接编译同一份示例。以下以 Release 动态库为例；`WORK` 为本套件专用的仓库外空目录（绝对路径）。复跑静态库时将 `X76C_STYLECORE_BUILD_SHARED` 设为 `OFF`，复跑 Debug 时改用该配置，每种组合均换一个空目录。Windows 使用 CMake 可识别的前缀路径。

```sh
host=tests/integration/StylePreviewHost
example=examples/StylePreviewHost
cmake -S "$host" -B "${WORK:?}/source" -G "Ninja Multi-Config" \
    -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}" -DCMAKE_CXX_STANDARD=17 -DX76C_STYLECORE_BUILD_SHARED=ON
cmake --build "$WORK/source" --config Release
ctest --test-dir "$WORK/source" -C Release -V
cmake --install "$WORK/source" --config Release --prefix "$WORK/stage"
mv "$WORK/stage" "$WORK/moved"
mkdir -p "$WORK/copy/tests/integration" "$WORK/copy/examples"
cp -R "$host" "$WORK/copy/tests/integration/"
cp -R "$example" "$WORK/copy/examples/"
cmake -S "$WORK/copy/$host" -B "$WORK/package" -G "Ninja Multi-Config" \
    -DCMAKE_PREFIX_PATH="$WORK/moved;$QT_PREFIX" -DCMAKE_CXX_STANDARD=17 -DSTYLE_PREVIEW_HOST_USE_PACKAGE=ON
cmake --build "$WORK/package" --config Release
# 动态库：Linux 将 moved/lib 加入 LD_LIBRARY_PATH，Windows 将 moved/bin 加入 PATH。
LD_LIBRARY_PATH="$WORK/moved/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ctest --test-dir "$WORK/package" -C Release -V
```

C1 用相同菜单输入检查标准实例 A 返回 32，代理 P 委托给独立紧凑实例 B 返回 24。先看描边、填充各自工作，再看共享上下文的 `C2`～`C5`。日志中 `fill`、`outline` 均按 `收到版本/采用版本` 输出。`isolation` 的样式、字体、配色、`polish` 和卸载计数应为零；不把无外观变化的刷新当成写入。主序列结束后，各用新上下文执行选区、文字和下层宽度对照，最后输出 `PATH-C complete`。新候选、跨版本恢复及切换来源见[专项验证](spec-07-runs.md)，不混入主序列。C1 还验证关闭局部窗口后继续持有代理，明确放弃时 P、B 各销毁一次，A 仍可用。指定供应、失败、归属冲突与清理责任分别在 [SPEC-08 配套验证](spec-08-runs.md)中核对；正式示例不依赖测试工程。

## 链接形式验收

-   在独立目录分别验证默认配置和 `X76C_STYLECORE_BUILD_SHARED=OFF`。核对实际目标类型及安装产物：有 Widgets 时两个库类型一致，未构建 Widgets 时核心仍遵循同一选项。Windows 下应区分 DLL 的导入库与静态库，不能仅凭 `.lib` 后缀判断。
-   用 `BUILD_SHARED_LIBS=OFF` 的宿主按默认值接入，确认 StyleCore 仍构建动态库；用 `BUILD_SHARED_LIBS=ON` 的宿主显式选择静态 StyleCore。两次接入都检查宿主变量及其其他库的默认类型不变。
-   对两种链接形式分别执行上述源码接入和安装包消费用例。检查动态库公开符号可用、内部实现未被意外导出，静态消费不需要 StyleCore 动态库，消费工程不手工指定导入导出宏。用动态 Qt 搭配静态 StyleCore 运行示例时，Qt 仍可作为动态依赖存在。

## TokenId 首次源码接入

[施工工单 #9](https://github.com/xialichen/x76c-style-core/issues/9) 的[独立宿主](../../tests/integration/TokenIdHost/)用 `add_subdirectory()` 接入，只链接 `X76C::StyleCore`。与[核心测试](../../tests/core/)分别配置，验证默认只构建核心动态库，以及启用测试不会引入 Widgets 或示例。

以下示例使用 CMake 3.25 以上和 Ninja Multi-Config。先通过 `CMAKE_PREFIX_PATH` 指向对应 Qt 套件，Windows 上将其 `bin` 目录加入 `PATH`。每套 Qt 使用不同的构建目录。以下命令验证 Debug；将配置改为 Release 后重复构建和测试。

```sh
cmake -S tests/integration/TokenIdHost -B build/host -G "Ninja Multi-Config" -DCMAKE_CXX_STANDARD=17 -DBUILD_SHARED_LIBS=OFF
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure

cmake -S . -B build/core -G "Ninja Multi-Config" -DCMAKE_CXX_STANDARD=17 -DX76C_STYLECORE_BUILD_TESTS=ON
cmake --build build/core --config Debug
ctest --test-dir build/core -C Debug --output-on-failure
```

| 环境 | Qt | 首次源码接入结果 |
| --- | --- | --- |
| Windows x64，MSVC 19.44，CMake 3.30.0-rc4 | 5.15.2、6.5.3（分别构建） | 两套均通过 Debug、Release |
| Ubuntu 24.04 x64（WSL2），GCC 13.3，CMake 3.28.3 | 5.15.16、6.5.3（分别构建） | 两套均通过 Debug、Release |

四组均使用 C++17 和不含 Widgets 开发组件的独立 Qt 目录，保留 Core、Gui 及其必需依赖（Linux Qt 6.5.3 的 Gui 还要求套件中的 DBus）。每个配置运行一次宿主、一次合法标识与值语义对照，再分别编译八个非法字面量、四类变量和两个条件表达式反例。合法对照与反例共用同一份声明。反例只编译不链接，分别检查校验断言或宏调用处的诊断。核对 Release 定义了 `NDEBUG`，核心与宿主的编译、链接和二进制依赖均不含 Widgets。

另在 Linux Qt 5.15.16 验证：C++20 宿主保留原标准；C++14 宿主中只有链接核心的消费目标和核心提升到 C++17。宿主的 `BUILD_SHARED_LIBS` 与核心链接形式可相反。本次记录不覆盖安装包、动态解析或完整路径 A。

## TokenId 安装包消费

[施工工单 #10](https://github.com/xialichen/x76c-style-core/issues/10) 的[同一份宿主](../../tests/integration/TokenIdHost/)只切换目标的获取方式。以下以单配置 Release 为例，使用空的构建目录和安装前缀。`QT_PREFIX` 指向当前 Qt 套件。多配置生成器另传 `--config Release`，运行 CTest 时用 `-C Release`。

```sh
cmake -S . -B build/package -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Release
cmake --build build/package
cmake --install build/package --prefix "$PWD/build/prefix"
mv build/prefix build/relocated
cp -R tests/integration/TokenIdHost build/consumer
cmake -S build/consumer -B build/use -DTOKEN_ID_HOST_USE_PACKAGE=ON -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$PWD/build/relocated;$QT_PREFIX"
cmake --build build/use
(cd build/use && ctest --output-on-failure)
```

验证 [0.1.0 包版本](../engineering/versioning.md#安装包版本查找)时，在上述消费配置命令中加入 `-DHOST_EXPECT_VERSION=0.1.0`。分三次用新构建目录，分别不传版本、增加 `-DHOST_VERSION_REQUEST=0.1.0`、增加 `"-DHOST_VERSION_REQUEST=0.1.0;EXACT"`，逐次检查 `Selected` 行指向迁移后的包，构建并运行同一测试。源码接入时也可传入 `-DHOST_EXPECT_VERSION=0.1.0` 核对子工程版本。两种方式都要求宿主自己的版本仍为 `7.8.9`。

Windows 运行动态宿主时将安装前缀的 `bin` 和所用 Qt 的 `bin` 加入当前进程的 `PATH`。Linux 使用未部署到系统目录的动态库时，将迁移前缀的库目录和对应配置的 Qt 库目录加入本次测试的 `LD_LIBRARY_PATH`。例如 `LD_LIBRARY_PATH="$STYLE_PREFIX/lib:$QT_LIB_DIR" ctest -C Release`，其中 `QT_LIB_DIR` 应含匹配的 Qt Core 和 Gui，不能依赖可执行文件的 `RUNPATH` 查找间接依赖。

换用静态库时只在构建库的命令增加 `-DX76C_STYLECORE_BUILD_SHARED=OFF`，使用另一套目录。检查导出的目标、宿主编译命令和实际装载的库；仅静态目标传递 `X76C_STYLECORE_STATIC`。宿主无需配置它，也不应从旧目录加载库。

-   沿用 #9 的四组 x64 环境，Ninja Multi-Config 的 Debug、Release 分别迁移动态及静态安装前缀并运行。两个公开头文件均单独编译，未安装私有头文件，静态宿主不依赖 StyleCore 动态库。
-   将宿主包查找改为 `find_package(X76CStyleCore CONFIG REQUIRED COMPONENTS Widgets)`，仅核心前缀须在配置时报告缺少 `Widgets`。在 Linux 同时提供 Qt 5.15 和 Ubuntu Qt 6.4.2 的 CMake 版本文件，显式指定 `QT_DEFAULT_MAJOR_VERSION=6` 和 `Qt6_DIR` 时，源码与 Qt 6 安装包入口均报告 6.4.2 低于 6.5。
-   同样四组套件用 CMake 3.16.8 的 Release 单配置构建和消费动态、静态包。Windows 用 NMake Makefiles，Linux 用 Unix Makefiles，均通过，未用预设、Ninja 或 vcpkg 工具链文件。Linux Qt 5 的独立目录取自已有 vcpkg SDK；本次结论仅适用于所列工具链和套件，不代表所有 Qt 版本均支持该 CMake 版本。
-   审查后另在 Linux 将 6.5.3 放在候选搜索前缀，显式指定 `Qt6_DIR` 为 6.4.2。两个入口均拒绝，而非改用 6.5.3。Qt 5 安装包遇到显式 Qt 6 目录、宿主已有 Qt 6 目标却指定 Qt 5 时也在配置阶段拒绝。

### 安装许可

仅核心和完整安装均在 `CMAKE_INSTALL_DATADIR` 下的 `licenses/X76CStyleCore/LICENSE` 提供项目 MIT 许可。默认相对目录为 `share`。在迁移后分别运行：

```sh
cmake -DINSTALLED_LICENSE="$STYLE_PREFIX/share/licenses/X76CStyleCore/LICENSE" -P tests/integration/CheckLicenses.cmake
```

同时复核[第三方署名和条款](../../THIRD_PARTY_NOTICES.md)与源码中的两份调试文件，安装目录不应为此引入调试文件、Qt 或工具。嵌入宿主时另查前缀下已有同名许可是否完好。此检查不能代替公开前的权属审查。

### 预览兼容系列选包回归

从仓库根目录记录 `CHECK="$PWD/tests/integration/PackageSelection/Check.cmake"`，在临时工作目录执行以下命令。`PACKAGE_DIR` 指向迁移后的 `X76CStyleCoreConfig.cmake` **所在目录**，`QT_PREFIX` 提供相匹配的 Qt。检查使用本次 CMake 的默认生成器，在工作目录保留相互独立的配置记录。

```sh
cmake -DPACKAGE_DIR="$PACKAGE_DIR" -DCMAKE_PREFIX_PATH="$QT_PREFIX" -P "$CHECK"
```

`installed` 为真实 0.1.0 包，`simulated` 仅用建库时的版本规则生成 0.1.2 和 0.2.0 对照，不提供库。每案仅搜索指定位置，同时核对候选路径、版本和配置加载结果。先验成功请求，缺包、缺 Qt 或组件错误不算版本拒绝。可在临时源码副本中把生成规则改为 `SameMajorVersion`，对未改动的真实包重跑，模拟 0.2.0 接受 0.1.0 时必须报错。

## Qt 5.15 队列交付

[施工工单 #11](https://github.com/xialichen/x76c-style-core/issues/11) 使用[独立事件进程](../../tests/core/TokenIdQueueTest.cpp)。启用核心测试后，运行 `ctest -R TokenId.Qt5QueuedDelivery -C Debug --output-on-failure`（Release 替换配置名）。只有这个用例注册自己的载体并使用 `QCoreApplication`；独立源码宿主仍无需应用对象。Qt 6 不生成该测试目标。

Windows x64（MSVC 19.44，Qt 5.15.2）和 Ubuntu 24.04 x64（WSL2，GCC 13.3，Qt 5.15.16）均以 C++17 通过 Debug、Release。同步连接对照会在处理队列前被检出。实际队列连接在发送方局部副本销毁后交付一次 `color.primary`，投递前后都查不到独立的 `TokenId` 元类型。

## 诊断参数验收

[施工工单 #12](https://github.com/xialichen/x76c-style-core/issues/12) 对照[参数值](api.md#参数值的构造与读取)和[集合及创建结果](api.md#参数集合与创建结果)。按[核心测试配置](#tokenid-首次源码接入)启用 `X76C_STYLECORE_BUILD_TESTS` 后，可单独执行以下检查。各 Qt 套件使用各自的目录，Release 替换配置名。

```sh
cmake --build build/core --config Debug --target X76CDiagnosticArgumentsTest X76CDiagnosticStorageTest
ctest --test-dir build/core -C Debug -R '^DiagnosticArguments[.]' --output-on-failure
```

-   `Extension`：[独立扩展](../../tests/core/DiagnosticArgumentsTest.cpp)只链接 `X76C::StyleCore`，核对七种类型、编译期拒绝、两种批量入口、严格读取、遍历、输入隔离和移动保源。
-   `Nodiscard`：单独编译丢弃返回值的反例，仅对该目标把相关警告提升为错误，逐项核对两个创建重载、三个结果接口、计数与遍历接口的编译诊断。
-   `Storage`：[私有检查](../../tests/core/DiagnosticStorageTest.cpp)单独编译同一实现，模拟上限 3，检查读取副本不分离，并在候选准备后、替换前注入异常，核对源、目标和重试。模拟不影响核心库，不代表实际分配失败。

具体内置诊断的必需参数、域识别和强类型读取随相应诊断联合验证。

沿用 #9 的四组 x64 套件，C++17 的 Debug 和 Release 均通过上述三组检查。Linux 两套 Release 另在迁移后的安装前缀中逐个独立编译公开头文件，并仅通过导入目标构建和运行扩展用例；未将这项额外的迁移测试计入 Windows 结果。

## 独立诊断验收

[施工工单 #13](https://github.com/xialichen/x76c-style-core/issues/13) 沿用上述核心测试配置，按套件和配置分别执行：

```sh
cmake --build build/core --config Debug --target X76CDiagnosticTest
ctest --test-dir build/core -C Debug -R '^(Diagnostic[.]Extension|DiagnosticArguments[.]Nodiscard)$' --output-on-failure
```

[材质扩展](../../tests/core/DiagnosticTest.cpp)只链接核心库，验证[完整诊断](api.md#诊断及参数契约)的受检创建、标识、复制替换、外部缓冲区释放和[领域契约及双语提示](api.md#领域契约诊断标识和本地化)。四个内置标识分别核对返回类型和公开文本；`Nodiscard` 另查丢弃各返回值的编译诊断。随单值结果联验从失败主因复制诊断，随解析能力联验实际输入、参数与强类型读取。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 20 项、Qt 6 每配置 19 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 单值结果验收

[施工工单 #14](https://github.com/xialichen/x76c-style-core/issues/14) 对照[单值结果](api.md#单值结果)，沿用核心测试配置，在 Debug 和 Release 下分别执行（替换配置名）：

```sh
cmake --build build/core --config Debug --target X76CResultTest X76CResultFatalTest
ctest --test-dir build/core -C Debug -R '^Result[.]' --output-on-failure
```

-   `Extension`：[独立单值操作](../../tests/core/ResultTest.cpp)验证具名工厂、显式主因、完整诊断与输入隔离、借用限制、移动保源和线程交接。已有结果的整体赋值不复制载荷；在构造替换候选时注入复制异常，检查原结果和重试。仅此测试额外链接 `Threads::Threads`。
-   `RejectExclusive`：单独编译仅可移动的独占载荷反例，核对复制约束的编译诊断。
-   `Fatal`：[独立子进程](../../tests/core/ResultFatalTest.cpp)分别使用默认和记录后返回的 Qt 消息处理器，检查无值取用的致命消息和异常终止。正常读取失败原因不终止。

实际动态解析失败及[性能基线](api.md#单值结果的性能基线)随 #15 联验；上下文重入见[主题提交与信号验收](#主题提交与信号验收)。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 23 项、Qt 6 每配置 22 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 动态 Token 标识解析

[施工工单 #15](https://github.com/xialichen/x76c-style-core/issues/15) 用 `ctest -R 'TokenId.Parse|Result.Fatal'` 验证两种输入、受控表示上限、四类错误、编译反例和误取失败值的独立进程。实际时间样本见[接口验收](api.md)。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 32 项、Qt 6 每配置 31 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## TokenId 作为容器键

[施工工单 #16](https://github.com/xialichen/x76c-style-core/issues/16) 按[核心测试配置](#tokenid-首次源码接入)验证四种容器的双向查询和更新、ASCII 排序、碰撞及名称边界。容量测试单独编译同一实现，验证无法表示的输入不会覆盖短前缀。各 Qt 套件分别执行，Release 替换配置名。

```sh
cmake --build build/core --config Debug --target X76CTokenKeyTest X76CTokenCapacityTest
ctest --test-dir build/core -C Debug -R '^TokenId\.(Keys|Parse\.Capacity)$' --output-on-failure
```

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 33 项、Qt 6 每配置 32 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## sRGB 颜色的独立验收

[施工工单 #17](https://github.com/xialichen/x76c-style-core/issues/17) 使用[无应用对象的独立宿主](../../tests/core/ColorTest.cpp)。启用核心测试后，仅构建和运行颜色目标：

```sh
cmake --build build/core --config Debug --target X76CColorTest
ctest --test-dir build/core -C Debug -R '^Color[.]Value$' --output-on-failure
```

覆盖 [C-01～22](scenarios.md#颜色与-alpha) 的内存颜色行为、整值赋值及部分输入拒绝。四个分量分别遍历全部 16 位等级和 8 位映射，另验浮点中点邻域与精确分数。按 [TYPE-15](scenarios.md#类型注册与自定义类型) 并发检查独立输入、共享只读输入和已交接的值，读取结束后由工作线程释放最后一份持有。线程依赖仅链接到测试宿主。主题层组合和契约另验，颜色差异见[快照比较](#快照比较的独立验收)。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 34 项、Qt 6 每配置 33 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 逻辑尺寸的独立验收

[施工工单 #18](https://github.com/xialichen/x76c-style-core/issues/18) 使用[无应用对象的独立宿主](../../tests/core/DimensionTest.cpp)。启用核心测试后，仅构建和运行尺寸目标：

```sh
cmake --build build/core --config Debug --target X76CDimensionTest
ctest --test-dir build/core -C Debug -R '^Dimension[.]Value$' --output-on-failure
```

覆盖 [DIM-01～22](scenarios.md#尺寸的值语义与设备缩放) 的独立设计值行为、消费者局部缩放与取整、整值赋值及[精确二进制输入边界](../../tests/core/Binary64Cases.h)。按 [TYPE-15](scenarios.md#类型注册与自定义类型) 对独立输入、共享只读输入和已交接的值并发验证，读取结束后在非创建线程释放最后一份持有。原生值与跨类型差异见[快照比较](#快照比较的独立验收)。实际层覆盖和设备变化时的版本与通知另验。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 35 项、Qt 6 每配置 34 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 毫秒时长的独立验收

[施工工单 #19](https://github.com/xialichen/x76c-style-core/issues/19) 使用[无应用对象的独立宿主](../../tests/core/DurationTest.cpp)。启用核心测试后，仅构建和运行时长目标：

```sh
cmake --build build/core --config Debug --target X76CDurationTest
ctest --test-dir build/core -C Debug -R '^Duration[.]Value$' --output-on-failure
```

覆盖[有符号毫秒与整体赋值](scenarios.md#时长的值语义与运行策略)、[数值边界与精确比较](scenarios.md#时长的数值范围与相等性)，在首次转换前用[精确二进制输入](../../tests/core/Binary64Cases.h)验证舍入与拒绝条件。按 [TYPE-15](scenarios.md#类型注册与自定义类型) 验证独立输入和共享只读输入的并发操作、安全交接后的并发读取及非创建线程最后释放。实际层覆盖与消费者行为另验，原生值与跨类型差异见[快照比较](#快照比较的独立验收)。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 36 项、Qt 6 每配置 35 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 消费者的设备缩放与播放策略

[#1](https://github.com/xialichen/x76c-style-core/issues/1) 的[独立消费者](../../tests/integration/ConsumerPolicyHost/main.cpp)只链接 `X76C::StyleCore`。它与路径 A 分开运行，用 `QImage` 控制设备像素比，用两个消费者共享一份快照，不创建应用对象、窗口或实际动画。

- [DIM-09、10](scenarios.md#尺寸的值语义与设备缩放)：DPR 为 1 和 2 时，逻辑半径均是 6，消费者换算为 6 和 12 个物理像素。只改变第一方的 DPR，核对逻辑半径和上下文。
- [DUR-10、11](scenarios.md#时长的值语义与运行策略)：第一方选择跳过动画或两倍速（100 毫秒），设计值和第二方的播放时长仍为 200 毫秒。每次策略变化后均核对 Light、版本 0、空 Token 差异和零次状态通知。

启用核心测试后，运行 `cmake --build build/core --config Debug --target X76CConsumerPolicyTest` 和 `ctest --test-dir build/core -C Debug -R '^DesignValues[.]ConsumerPolicies$' --output-on-failure`。也可只把[宿主目录](../../tests/integration/ConsumerPolicyHost/)复制到仓库外，在[无 Widgets 的环境](#无-widgets-的核心接入验收)中接入[迁移后的核心包](#tokenid-安装包消费)。`HOST` 指向该副本；`BUILD` 为每个 Qt 套件和 `CONFIG` 单独指定；将匹配的 Qt 和动态库目录加入运行库搜索路径。

```sh
cmake -S "$HOST" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE="$CONFIG" -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX" -DCMAKE_CXX_STANDARD=17 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build "$BUILD"
ctest --test-dir "$BUILD" --output-on-failure
```

Windows x64（Qt 5.15.2、6.5.3）及 Linux x64（Qt 5.15.16、6.5.3）的 Debug、Release 已分别通过常规回归和迁移动态包消费；后者共 8 次，构建清单及实际链接均无 Widgets。

## 内置类型注册表的独立验收

[施工工单 #20](https://github.com/xialichen/x76c-style-core/issues/20) 的[独立宿主](../../tests/core/TypeRegistryTest.cpp)无需应用对象。启用核心测试后运行：

```sh
cmake --build build/core --config Debug --target X76CTypeRegistryTest
ctest --test-dir build/core -C Debug -R '^TypeRegistry[.]Builtins$' --output-on-failure
```

按 [TYPE-01、TYPE-15](scenarios.md#类型注册与自定义类型) 检查完整标识与原始缓冲区隔离、独立建表和复制共享、跨表身份和精确比较、未知类型与非法输入、按实际类型读取，以及独立和共享只读输入的并发解析、比较、交接后读取和异线程最后释放。自定义类型与专用合并见下文各节；原生值保留、契约、引用、实际依赖和快照差异随 SPEC-03、04 联验。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 37 项、Qt 6 每配置 36 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 自定义设计类型的独立验收

[施工工单 #21](https://github.com/xialichen/x76c-style-core/issues/21) 的[独立宿主](../../tests/core/CustomTypeTest.cpp)只使用公开接口及同目录的 `AcrylicMaterial.h`、`ConcurrentOperations.h`。源码构建启用核心测试后运行：

```sh
cmake --build build/core --config Debug --target X76CCustomTypeTest
ctest --test-dir build/core -C Debug -R '^TypeRegistry[.]Custom$' --output-on-failure
```

安装包消费时用同一份源文件和两个辅助头，按 C++17 构建可执行程序，链接 `X76C::StyleCore` 和 `Threads::Threads`，无需应用对象、图形上下文或插件。

按 [TYPE-02～03、08～09、15](scenarios.md#类型注册与自定义类型) 检查注册、共享与独立建表、材质三个字段、仅染色变化、负半径和缺字段的诊断、独立与共享只读输入的并发操作、旧值的使用和异线程最后清理。冲突与跨表身份见下节，专用合并见[合并验收](#自定义类型合并的独立验收)；原始数据和实际依赖随 SPEC-03、04 联验。另见[按预期类型读取快照](#快照按预期类型读取的独立验收)与[快照跨线程使用](#快照与取值的独立性验收)。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 38 项、Qt 6 每配置 37 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 注册冲突与跨表身份的独立验收

[施工工单 #22](https://github.com/xialichen/x76c-style-core/issues/22) 复用[自定义设计类型宿主](../../tests/core/CustomTypeTest.cpp)及上节的安装包接入方式。源码构建运行：

```sh
cmake --build build/core --config Debug --target X76CTypeRegistryTest X76CCustomTypeTest
ctest --test-dir build/core -C Debug -R '^TypeRegistry[.](Builtins|Custom)$' --output-on-failure
```

按 [TYPE-04～07、10、14](scenarios.md#类型注册与自定义类型) 检查完整标识、冲突诊断、拒绝前后建表及继续注册，验证同表不同命名空间与跨表同名 `Elevation` 的隔离。对照共享材质定义和独立创建的同名定义，检查双向读取限制、比较器调用、异常传播及换表后的旧值。这里仅验证设计值；实际快照的类型不符、`Modified` 和空变更集留给 SPEC-04 联验。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 38 项、Qt 6 每配置 37 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

## 自定义类型合并的独立验收

[施工工单 #23](https://github.com/xialichen/x76c-style-core/issues/23) 复用[自定义设计类型宿主](../../tests/core/CustomTypeTest.cpp)和[材质示例](../../tests/core/AcrylicMaterial.h)，安装包接入方式同[自定义设计类型](#自定义设计类型的独立验收)。源码构建运行：

```sh
cmake --build build/core --config Debug --target X76CCustomTypeTest
ctest --test-dir build/core -C Debug -R '^TypeRegistry[.]Custom$' --output-on-failure
```

按 [TYPE-11、12、15](scenarios.md#类型注册与自定义类型) 对照整体替换和显式字段合并，分别核对原始输入、策略诊断和解析结果。覆盖不相容输入、完整上层被拒绝时不回退、重入替换定义、异常传播及独立与共享只读输入的并发调用。这里由调用方确认同一类型身份；实际层组合与引用见[主题层专用合并](#主题层专用合并的独立验收)。

沿用 #9 的四组 x64 套件（Windows MSVC 19.44：Qt 5.15.2、6.5.3；Ubuntu WSL2 GCC 13.3：Qt 5.15.16、6.5.3），C++17 Debug、Release 的源码宿主及核心测试均通过（Qt 5 每配置 38 项、Qt 6 每配置 37 项）。另在 Linux 两套 Release 迁移包中逐一编译公开头文件。

在 #23 的最终实现上重新执行[安装包消费](#tokenid-安装包消费)。将源码宿主的 `main.cpp` 与自定义材质用例作为两个独立可执行目标复制到源码树外，移动安装前缀后再通过 `find_package(X76CStyleCore CONFIG REQUIRED)` 接入。材质用例另链接 `Threads::Threads`，只带上 `AcrylicMaterial.h` 和 `ConcurrentOperations.h` 两个测试辅助头。

| 工具及配置 | 四组平台和 Qt 套件 × 链接方式 | 两个程序运行结果 |
| --- | ---: | ---: |
| Ninja Multi-Config，Debug、Release | 16 组动态或静态包 | 32/32 |
| CMake 3.16.8 配 NMake 或 Unix Makefiles，Release | 8 组动态或静态包 | 16/16 |

各组合均核对导出路径、编译命令与程序依赖；静态消费者不加载 StyleCore 动态库。上述结果证明当前核心包可独立使用，不代替后续 Widgets 宿主或主题层策略选择的验收。

## 内存主题定义与主题层的独立验收

[施工工单 #24](https://github.com/xialichen/x76c-style-core/issues/24) 的[独立宿主](../../tests/core/ThemeDefinitionTest.cpp)只链接 `X76C::StyleCore`，无需 Widgets、应用对象或文件。安装包验收时可单独复制该源文件，按[安装包消费](#tokenid-安装包消费)接入。源码构建运行：

```sh
cmake --build build/core --config Debug --target X76CThemeDefinitionTest
ctest --test-dir build/core -C Debug -R '^ThemeDefinition[.]Input$' --output-on-failure
```

按 [DEF-01～05、09～11](scenarios.md#同一份输入中的重复定义) 检查完整标识、重复拒绝与结构化诊断；另核对空输入、缺项、原生存储类型、未知类型、未求值引用、数据所有权及复制异常。跨层覆盖与补丁编辑另验。

在 #24 的验收版本上，以 C++17 在 Windows x64 MSVC 19.44（Qt 5.15.2 / 6.5.3）和 Ubuntu x64 WSL2 GCC 13.3（Qt 5.15.16 / 6.5.3）分别验证 Debug、Release。每配置源码宿主 1 项，Qt 5 核心测试 39 项、Qt 6 核心测试 38 项，均通过。另在 Linux 两套迁移后的 Release 安装包逐个编译 11 个公开头文件。

## 主题层序组合的独立验收

[施工工单 #26](https://github.com/xialichen/x76c-style-core/issues/26) 的[独立宿主](../../tests/core/ThemeCompositionTest.cpp)只链接 `X76C::StyleCore`，可单独复制到源码外使用，无需 Widgets、应用对象或文件。源码构建运行：

```sh
cmake --build build/core --config Debug --target X76CThemeCompositionTest
ctest --test-dir build/core -C Debug -R '^ThemeDefinition[.]Composition$' --output-on-failure
```

对照 [DEF-06](scenarios.md#同一份输入中的重复定义) 和 [LAYER-01～11、14](scenarios.md#层的选择与顺序)，核对空输入、覆盖顺序、输入复用、未选层隔离和有效定义中的原始声明。引用求值和旧快照另见[快照比较验收](#快照比较的独立验收)。

[施工工单 #28](https://github.com/xialichen/x76c-style-core/issues/28) 复用上述宿主和命令。对照 [DECL-01～08、10](scenarios.md#字面值覆盖与类型声明) 和 [DECL-11～13、19](scenarios.md#引用与专用合并)，通过 `compose()` 和 `composeDeclarations()` 检查整体替换后的原生值、显式声明、直接引用目标及未知类型的嵌套字段。另验 MERGE-01～04、C-06 的组合结果，包括拒绝仅含 Alpha 的颜色。策略选择见[主题层专用合并](#主题层专用合并的独立验收)；声明覆盖与引用跟随的差异见[快照比较验收](#快照比较的独立验收)。

## 局部字面输入的独立验收

[施工工单 #25](https://github.com/xialichen/x76c-style-core/issues/25) 复用[自定义设计类型宿主](../../tests/core/CustomTypeTest.cpp)和[材质示例](../../tests/core/AcrylicMaterial.h)，构建和运行命令同[自定义类型合并验收](#自定义类型合并的独立验收)。

对照 [DECL-14、16、17](scenarios.md#引用与专用合并) 和 [TYPE-15](scenarios.md#类型注册与自定义类型)，分别检查完整、局部、非法和种类不符的输入，核对默认严格检查、已存字面值、回调诊断、异常、重入替换及独立和共享只读输入的并发结果。此处只验证类型规则，不选择合并策略；逐层检查见下节，引用和专用合并见[主题层专用合并](#主题层专用合并的独立验收)。

各项实测版本及增量结果见 [SPEC-02 独立施工验证](spec-02-runs.md)。

## 已选输入检查的独立验收

[施工工单 #27](https://github.com/xialichen/x76c-style-core/issues/27) 的[独立宿主](../../tests/core/ThemeValidationTest.cpp)复用[材质示例](../../tests/core/AcrylicMaterial.h)，只链接 `X76C::StyleCore`，无需 Widgets、应用对象或文件。源码构建运行：

```sh
cmake --build build/core --config Debug --target X76CThemeValidationTest
ctest --test-dir build/core -C Debug -R '^ThemeDefinition[.]Validation$' --output-on-failure
```

对照 [DEF-08](scenarios.md#同一份输入中的重复定义)、[LAYER-12～13](scenarios.md#层的选择与顺序)、[DECL-09](scenarios.md#字面值覆盖与类型声明) 和 [PREP-05、15](scenarios.md#主题准备的阶段产物) 的逐份检查部分，核对重复草稿的选择、覆盖前拒绝非法值、跨输入诊断及失败无有效定义。另验内置输入边界、未知类型保留、严格与局部检查、回调重入和异常传播。引用、契约及候选快照留待主题准备联验。

## 完整字面值解析的独立验收

[施工工单 #36](https://github.com/xialichen/x76c-style-core/issues/36) 复用[内置字面值测试](../../tests/core/ThemeValidationTest.cpp)和[自定义类型测试](../../tests/core/CustomTypeTest.cpp)，通过 `DesignType::parseLiteral()` 验证 SPEC-03 R1、R2 的完整字面值解析，无需 Widgets、应用对象或文件。

```sh
cmake --build build/core --config Debug --target X76CThemeValidationTest X76CCustomTypeTest
ctest --test-dir build/core -C Debug -R '^(ThemeDefinition[.]Validation|TypeRegistry[.]Custom)$' --output-on-failure
```

核对内置类型的输入、单位和精度，材质的局部检查与完整解析、身份、原始数据、诊断、异常和重入，以及独立和共享只读输入的并发解析。组合后的完整校验、引用链恢复与快照生命周期分别随 [PREP-09](scenarios.md#主题准备的阶段产物)、[REF-20～21](scenarios.md#引用链与不可用依赖) 和 [TYPE-15](scenarios.md#类型注册与自定义类型) 联验。

## 主题准备的独立验收

[施工工单 #37](https://github.com/xialichen/x76c-style-core/issues/37)、[#38](https://github.com/xialichen/x76c-style-core/issues/38) 和 [#39](https://github.com/xialichen/x76c-style-core/issues/39) 的[独立测试](../../tests/core/ThemePreparationTest.cpp)只使用核心公开接口，不创建应用对象，不依赖 Widgets、文件或主题运行时。

```sh
cmake --build build/core --config Debug --target X76CThemePreparationTest
ctest --test-dir build/core -C Debug -R '^ThemePreparation[.]Native$' --output-on-failure
```

对照[主题准备的阶段产物](scenarios.md#主题准备的阶段产物)：

- PREP-02：无契约时，空定义产生空快照；缺少契约必需项的分支见下方契约验收。
- PREP-05：用户层重复声明 `accent`，定位重复且不交付任何产物。
- PREP-06：完整材质的专用合并被拒绝，不回退或单独交付颜色；另验回调异常传播。
- PREP-09：半径和噪声字段专用合并成功，缺少染色颜色导致完整解析失败；可读取合并后的字段，定位原诊断、Token 与类型，无快照。
- PREP-15：基础定义重复、已选层颜色非法，两处均可定位，不从未完成的组合推测引用关系。

对照 [REQ-01](scenarios.md#契约与本次使用要求) 和 [RULE-01](scenarios.md#契约的引用约束)：不传契约或必需项，不作契约兼容性判断；只含显式颜色和尺寸的扁平主题可直接准备。混合主题另验时长、材质的注册身份及原生颜色文本。

对照[契约与本次使用要求](scenarios.md#契约与本次使用要求)、[阶段产物](scenarios.md#主题准备的阶段产物)和[独立诊断](scenarios.md#多处诊断与重试隔离)：

- REQ-02：无契约时只要求 `accent`，取得颜色并保留独立尺寸，不作兼容性判断。
- REQ-03：要求缺少的 `border.width` 时失败，保留已完成的定义，无快照；能与必需项缺少类型实现区分。
- PREP-04：非必需的未知材质保留完整类型和字段，可定位但不进入快照；改为要求该项则失败。
- PREP-18：未知材质的负半径不作非法值推断。另验注册后非必需的已知材质完整解析失败，以及诊断参数损坏。

另验层序与选择、原生类型严格匹配、缺值区分、快照独立持有、解析回调重入与异常传播、主因及附加诊断，以及早期不支持表达式诊断的读取。

[#42](https://github.com/xialichen/x76c-style-core/issues/42) 复用上述目标和命令。对照[引用与设计类型](scenarios.md#引用与设计类型)和[主题准备的阶段产物](scenarios.md#主题准备的阶段产物)：

- REF-01、REF-04：同一直接引用随目标从尺寸变为原生整数，两项均按实际类型读取，不补写声明。
- REF-08：首项分别由主题或契约要求尺寸，四项均为尺寸，三条直接引用不变。另验无要求的整数链、长时长链、共享材质目标的完整解析次数与异常传播。
- PREP-01：品牌层覆盖蓝色为紫色，核对有效定义、当前快照的两项颜色和保留的蓝色快照。

[#43](https://github.com/xialichen/x76c-style-core/issues/43) 复用 `ThemePreparation.Native`。对照[引用链](scenarios.md#引用链与不可用依赖)、[阶段产物](scenarios.md#主题准备的阶段产物)和[多处诊断](scenarios.md#多处诊断与重试隔离)，检查失败后保留有效定义且没有快照：

- REF-10：直接定位 `action.primary → color.brand`，核对完整诊断标识和参数。
- REF-11：从 `button.background` 追溯到上述断点，不把 `action.primary` 当作缺失目标。
- REF-12：增加 `input.border`，分别核对两条路径和共享断点。
- PREP-07：用户层改引缺失的 `color.secondary`，有效定义仍保留品牌层紫色和用户层引用。
- PREP-12：交换声明顺序，两次都定位 `button.background → color.primary` 和 `input.border → color.outline`。另验损坏参数、自引用、未知类型和类型不符的区分。

[#44](https://github.com/xialichen/x76c-style-core/issues/44) 复用 `ThemePreparation.Native`。对照[引用链](scenarios.md#引用链与不可用依赖)和[阶段产物](scenarios.md#主题准备的阶段产物)，按环内直接引用集合检查，不约定诊断顺序：

- REF-13：`accent` 自引用是单项循环，不是目标缺失；即使另有可用项也失败。另验详情读取及损坏参数拒绝。
- REF-14：交换 `action.primary` 和 `color.brand` 的声明顺序，仍能读出相同的两条互引关系。
- REF-15：从有效定义追溯 `button.background → action.primary`，前者不在环内。另验三项环、自引用与缺失目标共存。
- PREP-08：上层将颜色 `b` 改为引用 `a` 后失败，保留 `a → b` 和 `b → a` 两条定义，诊断指出循环，无快照。

[#45](https://github.com/xialichen/x76c-style-core/issues/45) 的[独立宿主](../../tests/core/ReferenceTypeTest.cpp)分别通过主题声明和仅由契约要求引用方类型，对照[引用与设计类型](scenarios.md#引用与设计类型)：

```sh
cmake --build build/core --config Debug --target X76CReferenceTypeTest
ctest --test-dir build/core -C Debug -R '^ThemePreparation[.]ReferenceType$' --output-on-failure
```

- REF-02：尺寸引用尺寸，两项均为尺寸 `8`，引用与声明保持原样。
- REF-03：时长引用尺寸失败，定位直接双方与要求的完整类型，区分契约违规和主题自身错误。
- REF-05：原生整数 `8` 覆盖尺寸 `6` 后，引用不能取得尺寸；对照直接字面值可解析为尺寸。
- REF-06：颜色引用原生文本 `"#FFFFFF"` 失败，目标不变；上游没有解析值时不追加类型不匹配。
- REF-07：为目标本身增加尺寸契约后两项均取得尺寸 `8`，移除后重试仍失败，旧快照不变。
- REF-09：交换声明顺序，尺寸和时长对同一整数 `150` 的两项要求均失败。另验同名不同命名空间的设计类型、异常传播、未解析目标及损坏诊断参数。

[#46](https://github.com/xialichen/x76c-style-core/issues/46) 复用 `ThemePreparation.Native`，对照[引用链与不可用依赖](scenarios.md#引用链与不可用依赖)，并与 `ThemePreparation.Contract`、`ThemePreparation.ReferenceType` 交叉检查：

- REF-17：只要求独立颜色，保留材质原始字段和两条引用，快照排除整条不可用链。
- REF-18：契约和调用者分别要求末项、直接或间接引用方，均失败且无快照；沿有效定义追溯到缺少实现的末项，区分兼容性结论。
- REF-19：另加尺寸和颜色引用，均进入快照。联验 PATCH-26 的原始数据编辑与再次要求，以及可选声明移除前后的额外项策略。
- REF-20：注册材质后复用原输入，三项恢复，旧快照和诊断不变。与 REF-17、18 联验 TYPE-13。
- REF-21：负半径在注册后由完整解析拒绝，不再报告类型不可用。目标未解析时不误报类型不匹配或不支持表达式。

[#49](https://github.com/xialichen/x76c-style-core/issues/49) 复用 `ThemePreparation.Native`，按[多处诊断](scenarios.md#多处诊断与重试隔离)核对结构化问题，不依赖文案、顺序或诊断总数：

- REF-16：只要求合法的 `accent`，分别加入缺失目标和循环，均失败且没有快照。
- PREP-13：同一次准备定位按钮背景的缺失目标和独立的两项循环。
- PREP-14：同时定位 `preview.note` 警告。再增加第二处缺失目标，反转声明顺序仍可区分两个断点。联验缺实现不推测字段非法，另缺契约必需项时由尚无法判定转为不兼容，保留其他问题。
- PREP-16：专用合并失败，不从部分定义断言目标缺失或成环，契约兼容性尚无法判定。
- PREP-17：要求颜色的引用缺少目标，定位直接关系，不报告引用类型不匹配。
- 联验 REF-09：在 `ThemePreparation.ReferenceType` 中分别通过主题和契约互换两个引用方的尺寸、时长要求，两种声明顺序下都按引用方核对未满足的类型。

### Token 契约与本次要求

[施工工单 #40](https://github.com/xialichen/x76c-style-core/issues/40) 的[独立宿主](../../tests/core/TokenContractTest.cpp)只使用核心公开接口，不需要应用对象、Widgets、运行时或文件。

```sh
cmake --build build/core --config Debug --target X76CTokenContractTest
ctest --test-dir build/core -C Debug -R '^ThemePreparation[.]Contract$' --output-on-failure
```

对照[契约与本次使用要求](scenarios.md#契约与本次使用要求)和[准备产物](scenarios.md#主题准备的阶段产物)：

- REQ-04、13：只有合法强调色时兼容且成功，不补可选宽度、不引入私有要求。消费者独立采用另由路径 C 联验。
- REQ-05、PREP-11：调用者追加宽度，兼容但失败，保留强调色定义，无快照，缺项不归因于契约。
- REQ-06、07：调用者只要求强调色，不能削弱契约对宽度的要求；重复要求同一已有项不冲突。
- REQ-11：同层重复导致无法判定；区别于无契约和显式空契约。另验已确认违规不被独立失败覆盖。
- REQ-12：同一主题、注册表与契约依次成功、失败、成功，追加要求不遗留。
- PREP-02：空主题无要求时有空快照，缺少契约必需项时仍有空定义但无快照。

对照[可选项与设计类型校验](scenarios.md#可选项与设计类型校验)：核对两色与四项解析、时长与尺寸冲突、未知材质的保留与显式要求、注册后合法和负半径输入、解析异常传播。另验诊断的完整标识和损坏参数。直接、间接引用依赖随引用解析联验。

[施工工单 #41](https://github.com/xialichen/x76c-style-core/issues/41) 复用上述宿主和命令：

- REQ-08～10：调用者要求 `outline.width`，默认和 `Allow` 保留尺寸且不警告，`Warn` 保留并警告，`Reject` 不兼容且无快照。另验无契约、可选声明、拼错的必需项以及删除未知材质声明前后的差异。
- PREP-03：契约只要求 `accent`，层中提供 `border.width`，`Warn` 下有效定义和快照均保留两项，警告指向宽度。
- [名称与约束分层](api.md#名称与约束分层)：合法五段标识在无限制时可读，在四段上限下不兼容，四段仍可用。另验名称违规与独立警告并存、两类诊断的完整标识和参数读取。

[施工工单 #47](https://github.com/xialichen/x76c-style-core/issues/47) 复用上述宿主和命令，对照[契约的引用约束](scenarios.md#契约的引用约束)：

- RULE-02：原始项允许蓝色字面值，准备成功并读回蓝色。
- RULE-03：按钮引用该颜色成功，改用同色字面值则不兼容，不误报数据非法。
- RULE-04：原始项引用另一已声明的同色项时，禁止引用的诊断指向引用方。
- RULE-09：自定义分层禁止字面值，上层用同色字面值覆盖中间项时定位该项。另验单项与分层许可取交集，以及两种诊断的完整标识和损坏参数。
- RULE-11：上层改为合法引用，下层显式声明的非法颜色仍导致组合失败，定位基础定义中的按钮项。

[施工工单 #48](https://github.com/xialichen/x76c-style-core/issues/48) 复用 `ThemePreparation.Contract`，对照[契约的引用约束](scenarios.md#契约的引用约束)和[准备产物](scenarios.md#主题准备的阶段产物)：

- RULE-05：按自定义分层允许组件引用语义项、语义项引用原始项，三项均读回蓝色。
- RULE-06、PREP-10：组件跳过语义项时不兼容，保留违规引用，无快照，诊断定位直接双方而非目标缺失。
- RULE-07：单独限制组件的直接目标，不禁止经语义项间接取得蓝色。
- RULE-08：语义项绕道另一语义项时，只定位该违规关系。
- RULE-10：下层字面值或直接指向原始项，上层改为指向语义项后均成功。
- RULE-12：固定主题只改直接目标许可，兼容性随之改变，原输入不变。

另验单项与分层取交集、空集与无限制、未声明或未分层的目标、声明不能补足缺失定义、自引用及诊断参数损坏。

## 快照标识枚举的独立验收

[#51](https://github.com/xialichen/x76c-style-core/issues/51) 的 [ThemeSnapshot.TokenIds](../../tests/core/ThemeSnapshotTest.cpp) 对照[快照中的可用项](scenarios.md#快照中的可用项)，只用公开接口，按完整标识和出现次数核对，不检查顺序。 `BUILD_DIR` 指向已启用测试的构建目录。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeSnapshotTest
ctest --test-dir "$BUILD_DIR" -C Debug -R '^ThemeSnapshot[.]TokenIds$' --output-on-failure
```

- SNAP-01、03、04：基准、仅要求强调色、契约要求三项颜色时都列出五项，不为不可用材质或缺少的可选边框占位。
- SNAP-02：合法空快照列出零项；缺少必需项时不交付快照。
- SNAP-07～09：多级引用和大小写不同的同色标识分别列出，点号前缀不生成父项。
- SNAP-11：逐项取值，查询缺失颜色与不可用材质后再次核对列表。
- [#61](https://github.com/xialichen/x76c-style-core/issues/61) · SNAP-12：反转基准声明，分别核对五个可用标识各一次，比较结果为空。

[#62](https://github.com/xialichen/x76c-style-core/issues/62) 复用上述 `ThemeSnapshot.TokenIds` 入口，联验[比较方向与差异归类](scenarios.md#比较方向与差异归类)：

- SNAP-05、06、10，DIFF-15～17：未注册时仅列基准五项，修改原始半径无差异。注册后只读取颜色也能列全八项，双向比较仅三项材质新增或移除。复查旧定义、快照和诊断。
- DIFF-20：按[必需项与快照内容](scenarios.md#必需项与快照内容)前三行分别改变必需项或契约，五项保留且差异为空。要求不可用材质则不交付快照。联跑 `ThemePreparation.Native` 的 TYPE-13、REF-17～21，核对必需引用链及注册后拒绝负半径。

## 快照中实际值类型的独立验收

[#52](https://github.com/xialichen/x76c-style-core/issues/52) 复用[快照标识枚举的独立验收](#快照标识枚举的独立验收)中的 `X76CThemeSnapshotTest` 构建命令和 `ThemeSnapshot.TokenIds` 测试入口。按完整标识调用 `actualType()`，对照[快照中值的实际类型](scenarios.md#快照中值的实际类型)：

- SNAP-13、14、21：颜色不受声明来源影响；同数值的尺寸和时长可区分，整数和浮点数解析为尺寸后类型相同。
- SNAP-15～18：半径名称不改变原生整数或字符串类型；引用保留目标的尺寸或原生整数类型。
- SNAP-19、20：不读材质字段即可取得完整标识；同名 `Elevation` 的命名空间不同，标识也不同。
- SNAP-22、23：未提供的可选颜色、未注册的材质及两级引用均无实际类型。

另验证原生载荷复制抛出异常时仍能查询实际类型。

## 快照按预期类型读取的独立验收

[#53](https://github.com/xialichen/x76c-style-core/issues/53) 沿用[快照标识枚举的独立验收](#快照标识枚举的独立验收)中的 `X76CThemeSnapshotTest` 构建命令和 `ThemeSnapshot.TokenIds` 测试入口。通过 `lookupNative<T>()` 和 `lookupDesign()` 对照[按预期类型读取](scenarios.md#按预期类型读取)：

- SNAP-25～29：原生整数匹配，整数、浮点数和字符串不互转，整数不能当作尺寸。
- SNAP-30～32：尺寸和自定义等级不能按原生数字取出，按正确身份能读取；尺寸不能当作时长，内置颜色可跨注册表读取。
- SNAP-37、38：零尺寸、透明红和空字符串匹配；未定义项和不可用材质均为缺值。
- SNAP-40：交换尺寸和时长查询的先后顺序，结果不变，查询不输出 Qt 日志。

另验仅可复制的原生值只在匹配时复制一次，复制异常原样传播。

[#55](https://github.com/xialichen/x76c-style-core/issues/55) 在同一测试入口验证跨注册表读取自定义值：

- SNAP-33：两表复用同一材质定义，用另一表查到的类型读回原半径、染色和噪点。
- SNAP-34、[SNAP-46](scenarios.md#快照不可变性与独立性)：切换到同名复合阴影后，旧快照的 `panel.elevation` 按阴影读取返回 `TypeMismatch`，按原等级类型仍读到 `3`。
- SNAP-35、36：两次独立定义的整数等级均接受 `3`，但无法据此确认身份一致。查询只返回 `TypeMismatch`，不交付值，也不据此断言身份不同。

## 快照与取值的独立性验收

[#56](https://github.com/xialichen/x76c-style-core/issues/56) 和 [#57](https://github.com/xialichen/x76c-style-core/issues/57) 的 [ThemeSnapshot.Lifetime](../../tests/core/ThemeSnapshotLifetimeTest.cpp) 通过公开准备、枚举和查询接口核对 [SNAP-42～44、47～48](scenarios.md#快照不可变性与独立性)。测试宿主链接 `Threads::Threads`，无需应用对象或事件循环。`BUILD_DIR` 指向已启用测试的构建目录。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeSnapshotLifetimeTest
ctest --test-dir "$BUILD_DIR" -C Debug -R '^ThemeSnapshot[.]Lifetime$' --output-on-failure
```

- SNAP-42：编辑强调色和圆角，在重新准备前后核对旧快照的三个标识、蓝色强调色与引用背景、尺寸 6；新快照两项均为紫色，尺寸为 12。
- SNAP-43：修改测试材质的半径、染色、噪声、集合及嵌套元素，重试后核对新值。旧快照保留 20、蓝色、0.1、原集合和类型身份；原值判等，仅改嵌套元素则不等。
- SNAP-44：修改材质及原生集合的取值副本，按原标识重读快照仍得原值。释放快照后再读取独立持有的设计值和已修改的原生副本。
- SNAP-47：先串行核对，再同步放行四个线程读取同一份快照，按同一基准核对无序标识集合、实际类型、原生整数、颜色、尺寸、时长、嵌套材质及缺值和类型不匹配结果。
- SNAP-48：等待 SNAP-47 的四个读取线程全部汇合后，由另一工作线程释放同一份快照的最后持有。按 [TYPE-15](scenarios.md#类型注册与自定义类型) 核对材质的实际清理线程，确认清理完成时类型实现仍存活，随后释放。

## 快照比较的独立验收

[#54](https://github.com/xialichen/x76c-style-core/issues/54) 的 [ThemeChangeSet.Compare](../../tests/core/ThemeChangeSetTest.cpp) 通过公开接口比较[候选快照 A、B](../../tests/core/ChangeSetSamples.h) 和合法空快照。`BUILD_DIR` 指向已启用测试的构建目录。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeChangeSetTest
ctest --test-dir "$BUILD_DIR" -C Debug -R '^ThemeChangeSet[.]Compare$' --output-on-failure
```

- [DIFF-01～04](scenarios.md#比较方向与差异归类)：正反向比较，核对增删互换、引用随目标修改、等值圆角不变；与空快照双向比较，另验两份独立空快照。
- [#58](https://github.com/xialichen/x76c-style-core/issues/58) · [DIFF-05、11～13、18～19](scenarios.md#比较方向与差异归类)：原生整数 `6` 与 `6`、`7`、`6.0` 和 `Dimension(6)` 分别比较。用 `custom.data` 保存并读回没有原生判等规则的 `std::vector<int>`，核对自比较和与快照副本比较均为空，同一输入独立准备两次则报告修改。将该项加入 A、B 后核对全部五条变化。
- [#59](https://github.com/xialichen/x76c-style-core/issues/59) · [DIFF-14](scenarios.md#比较方向与差异归类)、[DIFF-28](scenarios.md#变更集的内容)：同一标识的 `Dimension(150)` 与 `Duration(150)` 双向比较都恰有一条 `Modified`。用同一测试目标联验：
  - [DIM-17～22](scenarios.md#尺寸的数值范围与相等性)、[DUR-17～22](scenarios.md#时长的数值范围与相等性)：整数与浮点解析等值、正负零均无变化；相邻值、取整后相同的不同值、原生整数改为设计值均记为修改。
  - [C-04～05、08](scenarios.md#颜色与-alpha)、[C-12～13](scenarios.md#颜色范围与相等性)、[C-20～21](scenarios.md#归一化颜色分量的量化)：只改变 `button.background`，核对透明色的新增、改色与重复准备，比较不同 Alpha 输入、等价的 8 位与 16 位表示及 RGBA 各分量单独相差一级的结果。
- [DIFF-22～27、30、35](scenarios.md#变更集的内容)：未提交的 A → B 恰有四条记录；逐项查询并检查圆角及缺失材质均无记录，再次枚举核对标识、类别及出现次数，不约束顺序。
- [#61](https://github.com/xialichen/x76c-style-core/issues/61) · [DIFF-07～10](scenarios.md#比较方向与差异归类)：读回三份快照的颜色、圆角和中间独有的边框，只比较首尾，核对仅圆角修改；另验等值更名及仅改变大小写均为一移除、一新增。
- [DIFF-34](scenarios.md#变更集的内容)、[DIFF-37](scenarios.md#差异比较与变更集独立性)：分别重排 A、B 的声明，仍得原四条记录；在正向比较之间插入反向比较，每次都复查首次保留的变更集。

[#64](https://github.com/xialichen/x76c-style-core/issues/64) 复用两个链接 `Threads::Threads` 的测试目标：

- [DIFF-31](scenarios.md#变更集的内容)、[DIFF-39～40](scenarios.md#差异比较与变更集独立性)：用上面的 `ThemeChangeSet.Compare` 命令。释放准备结果和快照 A、B 后，对同一份变更集先串行、再由四个线程并发判空、枚举并查询四条变化、未变圆角和缺失材质。读取线程汇合后，将唯一持有移交另一线程释放。
- [DIFF-32](scenarios.md#变更集的内容)：运行 [ThemeSnapshot.Lifetime](../../tests/core/ThemeSnapshotLifetimeTest.cpp)。只在起点提供 `window.material`，用两个弱引用分别确认材质值先清理、注册表和设计类型释放后类型实现再清理。此后查询并枚举唯一的 `Removed` 记录。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeSnapshotLifetimeTest
ctest --test-dir "$BUILD_DIR" -C Debug -R '^ThemeSnapshot[.]Lifetime$' --output-on-failure
```

[#63](https://github.com/xialichen/x76c-style-core/issues/63) 的 [ThemeChangeSet.Reference](../../tests/core/ReferenceChangeSetTest.cpp) 按[路径 A](../roadmap/first-milestone.md#a--独立处理主题数据) 步骤 1～4 使用内存定义、补丁和就绪快照，不创建应用对象或主题运行时。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CReferenceChangeSetTest
ctest --test-dir "$BUILD_DIR" -C Debug -R '^ThemeChangeSet[.]Reference$' --output-on-failure
```

- [DIFF-06](scenarios.md#比较方向与差异归类)、[DIFF-21、29](scenarios.md#变更集的内容)：跨注册表的同色引用与字面值差异为空、枚举零项，与 A → B 非空对照；三级引用只改末项，三个标识各 `Modified` 一次。
- [覆盖、引用与快照差异](scenarios.md#覆盖引用与快照差异)：逐步比较 S1～S5，区分恢复背景引用与移除唯一前景色，回读全部旧快照。联验 PATCH-13、15、29～30 和[五种等值修改](scenarios.md#等值修改后的跟随关系)，检查补丁结果、有效表达、首次空差异及后续跟随。只缩小必需项集合时背景仍可用。
- [DECL-05～06](scenarios.md#字面值覆盖与类型声明)、[PATCH-31～33](scenarios.md#原始定义相等性与补丁结果)：对比有无尺寸契约时未声明类型的整数覆盖、尺寸改时长及整数改等值浮点数。

[#60](https://github.com/xialichen/x76c-style-core/issues/60) 的 [ThemeChangeSet.Material](../../tests/core/MaterialChangeSetTest.cpp) 用独立注册表准备含示例材质和内置颜色的快照，联验 [TYPE-10、14、15](scenarios.md#类型注册与自定义类型) 的比较行为。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CMaterialChangeSetTest
ctest --test-dir "$BUILD_DIR" -C Debug -R '^ThemeChangeSet[.]Material$' --output-on-failure
```

- [DIFF-36](scenarios.md#差异比较与变更集独立性)：换表前后重比旧快照，等值无变化，仅染色不同则只有材质为 `Modified`。用原子计数和同定义正对照核实：同名独立定义无论表示相同还是不同，均不调用双方比较器。
- [DIFF-38](scenarios.md#差异比较与变更集独立性)：以单侧圆角区分正反方向，并发比较结果分别对照串行基准，比较前后核对两端可用项及原值。

## 独立主题检查工具

[#65](https://github.com/xialichen/x76c-style-core/issues/65) 的 [ThemeSnapshotHost](../../tests/integration/ThemeSnapshotHost/) 是独立 C++17 工程，只链接 `X76C::StyleCore`。两种接入运行同一宿主，不用 Widgets、应用对象、主题上下文、显示服务或外部主题文件。

从仓库根目录执行。`QT_PREFIX` 指向所选 Qt，`STYLE_PREFIX` 指向按[安装包消费](#tokenid-安装包消费)迁移后的匹配安装前缀。使用干净目录，源码接入时不要加载已安装的 StyleCore。Windows 动态库运行时将 Qt 的 `bin` 加入 `PATH`，安装包接入时再加入迁移前缀的 `bin`。多配置生成器构建时加 `--config Release`，CTest 加 `-C Release`。

```sh
cmake -S tests/integration/ThemeSnapshotHost -B build/snapshot-source -DCMAKE_CXX_STANDARD=17 \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/snapshot-source --target ThemeSnapshotHost
(cd build/snapshot-source && ctest -V -R '^ThemeSnapshot\.SourceHost$')

consumer=$(mktemp -d)
mkdir -p "$consumer/tests/integration" "$consumer/examples"
cp -R tests/integration/ThemeSnapshotHost "$consumer/tests/integration/"
cp -R examples/ThemeSnapshotHost "$consumer/examples/"
cmake -S "$consumer/tests/integration/ThemeSnapshotHost" -B "$consumer/build" -DCMAKE_CXX_STANDARD=17 -DCMAKE_BUILD_TYPE=Release \
    -DTHEME_SNAPSHOT_HOST_USE_PACKAGE=ON -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build "$consumer/build" --target ThemeSnapshotHost
(cd "$consumer/build" && ctest -V -R '^ThemeSnapshot\.InstalledHost$')
```

[驱动](../../examples/ThemeSnapshotHost/main.cpp) 按[路径 A](../roadmap/first-milestone.md#a--独立处理主题数据)准备输入，检查有序覆盖、等值固定背景后修改强调色、移除覆盖恢复跟随，以及仅缩小显式必需集合时快照不变。另验契约必需项缺失、引用缺失与循环、可选项缺失、类型冲突、非法值和实现不可用；同一材质在 `Reject` 下移除可选声明才成为额外项。

对照[验收场景](scenarios.md)，查看 CTest 输出的前后值和变化类别，不要求行序：

- DIFF-33：首表两端各四项、并集五项、四条变化。两项蓝变紫，新增 `2 px`，移除 `150 ms`，圆角仍为 `6 px`。释放快照后再按标识查询变更集。
- SNAP-24：[检查方](../../examples/ThemeSnapshotHost/Inspector.cpp) 不接收名单或注册表，识别原生整数、颜色和完整自定义材质类型标识，不解释材质字段。仅对可精确缩回 8 位的不透明颜色使用 `#RRGGBB`；混合示例中，`#0000ff` 和 `rgba16(1,0,65535,65534)` 不应显示成同色。端点另按完整设计值核对，不靠显示文本判等。
- SNAP-39：准备环境释放后，`inspector::verifyLookups(snapshot)` 枚举出唯一标识，用本地默认 `TypeRegistry` 取得预期内置类型。先按尺寸读取，得到类型不匹配，再识别为时长并读到 12 毫秒。
- SNAP-41：检查方自行选择 `optional.color` 反复查询，只确认缺值，不推断原因。核对可用标识和原时长不变、Qt 消息计数为零。
- SNAP-45：释放准备环境后，仍可枚举、识别、读取并比较两份快照，仅 `accent` 修改。
- DIFF-41：路径 A 只做内存数据操作，不加载资源。确认准备时调用过材质解析器，检查时计数不增加，输入、契约与注册表不变。生效状态、版本和通知见[主题提交与信号验收](#主题提交与信号验收)，应用外观和业务副作用见[独立业务样式宿主](#独立业务样式宿主)。

**DIFF-41 的资源访问复核**：材质回调计数只说明没有重新解析，不能证明没有文件或资源访问。另在 Linux x64 上把 `SNAPSHOT_HOST` 指向带符号的 Debug 版 `ThemeSnapshotHost`，以宿主 `main` 为起点，排除启动时动态链接器加载库的工作。以下检查不要求向库加入探针：

```sh
env -u DISPLAY -u WAYLAND_DISPLAY LC_ALL=C gdb -q -nx -batch \
    -ex 'set debuginfod enabled off' -ex 'set auto-load python-scripts off' -ex start \
    -ex 'catch syscall open openat openat2 read readv pread64 preadv preadv2' \
    -ex 'rbreak ^QResource::' -ex 'rbreak ^QFile::open' -ex 'info breakpoints' \
    -ex continue --args "$SNAPSHOT_HOST"
```

确认系统调用捕获点已建立，且 `QResource::data`、`QFile::open` 等断点已绑定。检查宿主完成三组对照并正常退出；若提前停下，用 `bt` 区分数据操作、扩展回调和宿主输出，不以 GDB 退出码代替观察结果。本次 Linux Qt 5.15.16 和 6.5.3 的 Debug 实测均未命中上述捕获点或断点。该结论限于两次宿主运行和所列入口，不代表任意第三方回调无副作用，也不代替路径 B。

## 独立主题编辑器宿主

[#50](https://github.com/xialichen/x76c-style-core/issues/50) 的 [ThemePreparationHost](../../tests/integration/ThemePreparationHost/) 是独立 C++17 工程。两种接入共用 `main.cpp`，只链接 `X76C::StyleCore`，不创建应用对象，不需要 Widgets、显示服务或主题运行时。

从仓库根目录执行。`QT_PREFIX` 指向所选 Qt，`STYLE_PREFIX` 指向按[安装包消费](#tokenid-安装包消费)迁移后的匹配安装前缀。使用干净目录，源码接入时不要加载已安装的 StyleCore。Windows 动态库运行时将 Qt 的 `bin` 加入 `PATH`，安装包接入时再加入迁移前缀的 `bin`。多配置生成器构建时加 `--config Release`，CTest 加 `-C Release`。

```sh
cmake -S tests/integration/ThemePreparationHost -B build/preparation-source -DCMAKE_CXX_STANDARD=17 \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/preparation-source --target ThemePreparationHost
(cd build/preparation-source && ctest -V -R '^ThemePreparation\.SourceHost$')

consumer=$(mktemp -d)
cp -R tests/integration/ThemePreparationHost "$consumer/src"
cmake -S "$consumer/src" -B "$consumer/build" -DCMAKE_CXX_STANDARD=17 -DCMAKE_BUILD_TYPE=Release \
    -DTHEME_PREPARATION_HOST_USE_PACKAGE=ON -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build "$consumer/build" --target ThemePreparationHost
(cd "$consumer/build" && ctest -V -R '^ThemePreparation\.InstalledHost$')
```

对照[多处诊断与重试隔离](scenarios.md#多处诊断与重试隔离)，检查 A、B、C 及释放输入后的摘要：

- PREP-19：A 保留背景到 `missing.color` 的直接引用和错误，无快照，兼容性未定。仅修正引用得到兼容的 B，两项均为蓝色，无缺失错误。
- PREP-20：A、B 均报告 `preview.note` 警告。C 改紫并移除额外项后兼容且无诊断。输入释放后重读三次结果，包括 B 快照中的蓝色和原生额外项。
- PREP-21：每次准备前后核对基础定义、草稿层、契约和类型查找结果。可选的 `panel.material` 不补值，其自定义类型不自动注册。宿主不选择设计系统。运行时见[主题提交与信号验收](#主题提交与信号验收)，应用外观另在[独立业务样式宿主](#独立业务样式宿主)联验。

## 主题层专用合并的独立验收

[施工工单 #29](https://github.com/xialichen/x76c-style-core/issues/29) 的[独立宿主](../../tests/core/ThemeMergeTest.cpp)复用[材质示例](../../tests/core/AcrylicMaterial.h)，只链接 `X76C::StyleCore`，无需 Widgets、应用对象或文件。

```sh
cmake --build build/core --config Debug --target X76CThemeMergeTest
ctest --test-dir build/core -C Debug -R '^ThemeDefinition[.]Merge$' --output-on-failure
```

对照 [DECL-14～18、20～21](scenarios.md#引用与专用合并)、[TYPE-11～12](scenarios.md#类型注册与自定义类型) 和 [PREP-06、09](scenarios.md#主题准备的阶段产物) 的组合部分，核对策略调用记录、独立注册表、连续覆盖的原始字段、拒绝后无部分结果及上层定位。另验成功和失败诊断、重入、异常传播及结果持有。DECL-21 沿用同一层序与注册表对照有无契约的结果：均不调用策略，分别得到原生值与完整值校验失败。见[路径 A 联合验收](path-a.md)。

## 主题补丁的独立验收

[施工工单 #30](https://github.com/xialichen/x76c-style-core/issues/30)、[#31](https://github.com/xialichen/x76c-style-core/issues/31)、[#32](https://github.com/xialichen/x76c-style-core/issues/32) 和 [#33](https://github.com/xialichen/x76c-style-core/issues/33) 的[独立宿主](../../tests/core/ThemePatchTest.cpp)复用[材质示例](../../tests/core/AcrylicMaterial.h)，只链接 `X76C::StyleCore`，无需 Widgets、应用对象或文件。

```sh
cmake --build build/core --config Debug --target X76CThemePatchTest
ctest --test-dir build/core -C Debug -R '^ThemeDefinition[.]Patch$' --output-on-failure
```

对照 [DEF-07](scenarios.md#同一份输入中的重复定义)、[PATCH-01～08、12、14](scenarios.md#补丁的目标与冲突) 和 [PATCH-19](scenarios.md#补丁应用与草稿校验)，核对原始定义整项替换、材质合并零调用、移除幂等、目标隔离及无效目标诊断。另验扩展字面值读取异常与原生 `TokenId` 字面值。

对照 [PATCH-27～33](scenarios.md#原始定义相等性与补丁结果)，核对重复设置、未解析引用、同色目标切换、固定与跟随、类型声明和原生存储类型变化。直接检查补丁结果和目标读回值，另验文本与字节的 null、空值、内嵌零及内置输入的原始字段。

对照 [PATCH-26](scenarios.md#补丁应用与草稿校验) 的编辑部分和 [PATCH-34～36](scenarios.md#原始定义相等性与补丁结果)，核对未知材质的独立等值输入、嵌套字段修改、组合及编辑其他项后的完整保留。另验顶层对象、数组和 QJsonValue 及其存储类型切换、数值精度、嵌套 NaN 和不可比较或比较不可靠的扩展载荷。编辑后按实际依赖准备见[主题准备的独立验收](#主题准备的独立验收)。

对照 [PATCH-09～11](scenarios.md#补丁的目标与冲突)、[PATCH-16～18](scenarios.md#补丁应用与草稿校验) 和 [PATCH-37～39](scenarios.md#原始定义相等性与补丁结果)，排列操作检查冲突、结构错误、诊断定位和失败后目标不变。另验完整标识独立、混合提交与重放、未知和不可比较输入、空补丁与无效目标。

## 主题草稿的独立验收

[施工工单 #34](https://github.com/xialichen/x76c-style-core/issues/34) 的[独立宿主](../../tests/core/ThemeDraftTest.cpp)只链接 `X76C::StyleCore`，通过 [`ThemePatch::apply()` 和 `EffectiveThemeDefinition::compose()`](../../src/core/include/x76c/style/ThemeDefinition.h) 分别核对编辑与组合结果，无需 Widgets、应用对象、文件或已有快照。

```sh
cmake --build build/core --config Debug --target X76CThemeDraftTest
ctest --test-dir build/core -C Debug -R '^ThemeDefinition[.]Draft$' --output-on-failure
```

对照 [PATCH-20～25](scenarios.md#补丁应用与草稿校验)，检查非法颜色在覆盖前被定位、失败无有效定义且不回滚草稿、单项修正后重试及旧结果保留。逐步切换引用时，前两次准备报告旧目标缺失，第三次取得新目标的颜色。形成循环、移除必需项和显式改型后，核对失败诊断、无候选快照和编辑结果保留，见[路径 A 联合验收](path-a.md)。

## 主题补丁宿主的源码与迁移安装包验收

[施工工单 #35](https://github.com/xialichen/x76c-style-core/issues/35) 的 [ThemePatchHost](../../tests/integration/ThemePatchHost/) 是独立 C++17 工程，不随仓库根工程构建。两种接入共用 `main.cpp`，只链接 `X76C::StyleCore`。按[必验环境](#必验环境)分别使用干净目录，以下从仓库根目录执行，使用单配置 Release。`QT_PREFIX` 指向所选 Qt 套件，`STYLE_PREFIX` 指向按[安装包消费](#tokenid-安装包消费)迁移后的匹配前缀。Windows 动态库的 `PATH` 设置同该节；源码验证时不要引入已安装的 StyleCore。

```sh
# 源码：add_subdirectory
cmake -S tests/integration/ThemePatchHost -B build/patch-source -DCMAKE_CXX_STANDARD=17 \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/patch-source --target ThemePatchHost
(cd build/patch-source && ctest -V -R '^ThemePatch\.SourceHost$')

# 安装包：只复制宿主，用 find_package 接入
consumer=$(mktemp -d)
cp -R tests/integration/ThemePatchHost "$consumer/src"
cmake -S "$consumer/src" -B "$consumer/build" -DCMAKE_CXX_STANDARD=17 -DCMAKE_BUILD_TYPE=Release \
    -DTHEME_PATCH_HOST_USE_PACKAGE=ON -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build "$consumer/build" --target ThemePatchHost
(cd "$consumer/build" && ctest -V -R '^ThemePatch\.InstalledHost$')
```

多配置生成器构建时加 `--config Release`，CTest 加 `-C Release`。检查包消费的编译、链接和运行路径不依赖仓库、原构建目录或迁移前的前缀。宿主不创建应用对象，不提交主题、不保存配置、不改变应用外观。

对照 [PATCH-13、15](scenarios.md#补丁的目标与冲突)和[等值修改后的跟随关系](scenarios.md#等值修改后的跟随关系)，核对预览与用户层独立写入、同色新增与重复写入、固定背景与移除后恢复的引用。取消选择所有层后，基础主题仍为蓝色强调色和背景引用，两层各自保留编辑。这里只读原始定义和有效主题定义；引用求值、旧快照及空变更集由 [ThemeChangeSet.Reference](#快照比较的独立验收) 联验。

### SPEC-02 独立宿主实测

在 [SPEC-02 独立施工验证](spec-02-runs.md) 的四组环境中，新宿主 `ThemePatchHost` 从源码接入，Debug 和 Release 均通过，共 8 次。它与逐票回归中的 `TokenIdHost` 分开计数。

源码与安装包两种接入均使用对应平台、对应版本的独立精简 Qt 套件，应用开发组件只提供 Core、Gui，保留套件所需的工具和依赖。四套均实际检查 `QtCore`、`QtGui` 的包配置存在，未包含 `QtWidgets` 头文件目录、`qwidget.h`、Widgets 库或 `Qt5WidgetsConfig.cmake` / `Qt6WidgetsConfig.cmake`。逐份核对库构建、源码宿主与包消费者的 `CMakeCache.txt`，确认 Core、Gui 路径来自相应精简套件，不以禁用包查找或选择无头平台插件替代。Linux 运行时移除 `DISPLAY` 和 `WAYLAND_DISPLAY`。

将安装目录改名，再在源码树外使用同一份补丁宿主工程通过 `find_package()` 接入。每个安装包还运行标识宿主和自定义材质程序。三个程序均通过，编译及链接检查未见 Widgets 依赖；包消费者不引用项目源码路径。

| 安装包构建方式 | 每组环境组合 | 迁移包数 | 外部程序通过次数 |
| --- | --- | ---: | ---: |
| Ninja Multi-Config | Debug 和 Release，各含动态、静态 | 16 | 48 |
| CMake 3.16.8，Windows NMake、Linux Unix Makefiles | Release，动态、静态 | 8 | 24 |

验收检查 `button.background` 的字面值或引用目标及 `accent` 的当前定义。颜色字面值均显式声明 `Color`，以原始文本交付；不将原始引用当成已解析颜色，不在此处判定快照差异。

各项实测版本及增量结果见 [SPEC-03 独立施工验证](spec-03-runs.md)。

各项实测版本及增量结果见 [SPEC-04 独立施工验证](spec-04-runs.md)。

## 调色板预览验收

[PaletteMapping.Preview](../../tests/core/PaletteMappingTest.cpp) 不创建应用对象或主题上下文，对照[单独生成调色板](scenarios.md#单独生成调色板)验证 PAL-01、02、04、06～08、10、11。复用未提交的快照和同一条映射，分别核对 A、B 的完整候选和原始输入。缺值、类型不符及非具体目标均无候选，按诊断标识和参数核对来源、目标与原因。

同一入口验证 PAL-12、13 和[空映射与目标完整性](scenarios.md#空映射与目标完整性)的 PAL-26、27、29～33。交换问题项与合法项的顺序，检查整组拒绝和修正后的紫底白字；另核对异源冲突、非具体目标的诊断和两种快照配空映射的完整候选。构建时检查快照与映射不可省略，单项必须给出一个组和一个角色，不能传空组集合。

同一入口覆盖[单次换色的映射范围](scenarios.md#单次换色的映射范围)和 [PAL-16～25](scenarios.md#映射重叠与来源冲突) 的候选生成部分。[共享样例](../../tests/core/PaletteMappingSamples.h)提供三组不同的初始选区色、映射、预期颜色及冲突定位，与 [Widgets 单次应用](#widgets-换色预检)共用。交换重叠范围顺序，核对完整候选或冲突双方；另验重复来源缺值、类型不符，以及缺值不掩盖异源冲突。

[调色板颜色精度与透明度](scenarios.md#调色板颜色精度与透明度)（PAL-36～43）也由该入口验证。逐分量核对快照与候选纯色画刷的 16 位 RGBA，区分各分量的相邻等级、归一化与 8 位 Alpha。另验黑白底上半透明红替换不透明蓝，以及全透明红、蓝仍保留各自的 RGB。

[目标画刷替换与未映射项保留](scenarios.md#目标画刷替换与未映射项保留)（PAL-44～53）的候选检查复用 `highlightBrushes()` 和 `texturedPalette()`。核对五种原画刷的整项替换、透明红替换渐变，以及未映射渐变的节点、几何、扩展和坐标模式、纹理像素与画刷变换。另查跨组隔离、低对比度文字、占位文字和整组拒绝后的输入纹理。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CPaletteMappingTest
(cd "$BUILD_DIR" && ctest -C Debug -R '^PaletteMapping\.Preview$' --output-on-failure)
```

### 独立调色板预览宿主

[PalettePreviewHost](../../tests/integration/PalettePreviewHost/) 单独验证 PAL-03，不加入路径 A。这个 C++17 工程只链接 `X76C::StyleCore`，不创建应用对象或主题运行时。用同一份就绪快照先核对仅活动组选区背景变紫的完整候选，再加入缺值的非活动组映射，核对无部分候选及 `MissingValue` 的 `tokenId`、`group`、`role`。两次均核对输入未变。

按[无 Widgets 的核心接入验收](#无-widgets-的核心接入验收)分别检查动态和静态构建。`QT_PREFIX` 指向所选 Qt，`STYLE_PREFIX` 指向[迁移后的安装前缀](#tokenid-安装包消费)。源码方式从仓库根目录执行，静态时加 `-DX76C_STYLECORE_BUILD_SHARED=OFF` 并换用新构建目录。安装包方式只复制宿主，使用与安装包匹配的配置；对完整包重复同一默认消费步骤，不指定组件。

```sh
cmake -S tests/integration/PalettePreviewHost -B build/preview-source -DCMAKE_CXX_STANDARD=17 \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/preview-source --config Release --target PalettePreviewHost
(cd build/preview-source && ctest -C Release -V -R '^PalettePreview\.SourceHost$')

consumer=$(mktemp -d)
cp -R tests/integration/PalettePreviewHost "$consumer/src"
cmake -S "$consumer/src" -B "$consumer/build" -DCMAKE_CXX_STANDARD=17 -DCMAKE_BUILD_TYPE=Release \
    -DPALETTE_PREVIEW_HOST_USE_PACKAGE=ON -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build "$consumer/build" --config Release --target PalettePreviewHost
(cd "$consumer/build" && ctest -C Release -V -R '^PalettePreview\.InstalledHost$')
```

Windows 运行时将 Qt 的 `bin` 加入 `PATH`，消费动态安装包时再加入迁移前缀的 `bin`。

### Widgets 换色预检

[#90](https://github.com/xialichen/x76c-style-core/issues/90) 的[公开接口测试](../../tests/widgets/PalettePreflightTest.cpp)使用包含 Widgets 的 `QT_PREFIX` 和匹配的平台插件。从仓库根目录执行：

```sh
cmake -S . -B build/preflight -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
    -DX76C_STYLECORE_BUILD_WIDGETS=ON -DX76C_STYLECORE_BUILD_TESTS=ON
cmake --build build/preflight --config Debug --target X76CPalettePreflightTest
(cd build/preflight && ctest -C Debug -V -R '^Widgets\.PalettePreflight$')
```

- 核对 GUI 线程、应用实例、请求有效性、应用调色板授权和具体目标；PAL-58、75、76 区分预览、未授权与同色异源冲突。检查三项映射、同源去重及失败诊断，PAL-54 同时要求保留渐变时整组拒绝。另查局部范围、隔离、额外写入要求及连带影响。先用真实设置校验窗口观察点，再核对预检期间没有调色板事件或外观变化。
- [#92](https://github.com/xialichen/x76c-style-core/issues/92) 复用同一测试入口。核对 `applyPalette` 的线程和应用前提、复核缺失、抛出异常或条件变化时的拒绝，以及原请求固定、最新输入、纯色与相邻 16 位分量。`checkReadback` 在真实设置触发的调色板事件中另行改色，核对已写入但未满足、诊断参数和旧结果保留。
- [#93](https://github.com/xialichen/x76c-style-core/issues/93) 的 `checkHighlightRanges` 用相同快照、映射和配色对照候选、预检及实际应用。复跑[五组范围对照](scenarios.md#单次换色的映射范围)、同源重叠、异源冲突、顺序互换、重复来源缺值或类型不符、空映射和非具体目标。不能构造的缺组、空组集合和缺角色见 `PaletteMapping.Preview` 的编译期检查。
- `checkWholeSelection` 核对三项选区映射，再逐个加入[整组预检](scenarios.md#映射整组预检)的五个反例及保留目标渐变的约束。检查诊断标识和参数、未进入写前复核、无写入记录、无调色板事件及原画刷不变；每例之后重新授权合法映射并核对整份提交内容和回读。要排查临时写入或恢复，可在 `checkRefused` 内对 `QApplication::setPalette` 设函数断点，应无命中。
- [#102](https://github.com/xialichen/x76c-style-core/issues/102) 的 [PAL-99、100](scenarios.md#主题提交与后端联合验收)：`checkRefused` 复用上述反例，确认 Ocean 版本 5 不变且无提交结果。`checkRejectedSubmission` 在真实 4 → 5 同步通知中协调切换，核对预检成功、提交因重入失败、无后端执行和额外发布。`checkSwitchAffinity`、`checkUnchangedHandoff`、`checkSwitchCallbacks` 分别覆盖线程归属、无变化提交的交接，以及权限缩小、复核与观察者异常。
- [#103](https://github.com/xialichen/x76c-style-core/issues/103) 的 `checkIndependentResults`（PAL-35、[77～79](scenarios.md#等值换色与独立结果)）：蓝转紫时空映射和目标已满足均不写，后端结果先于唯一的 `5 → 6` 通知。等值紫色提交确认 `5` 且无通知，绿选区写回紫色，紫选区不写。用 `PaletteProbe::polish` 对照提交记录与实际画刷，每例再发未授权请求，确认预检拒绝。提交失败对照上面的 `checkRejectedSubmission`，仅提交与独立换色对照业务宿主的 `verifyFreshAuthorization`。
- [#104](https://github.com/xialichen/x76c-style-core/issues/104) 的 [PAL-101～103、105、107](scenarios.md#主题提交与后端联合验收)：`checkFailureAfterPublication` 先提交发布再独立换色。`checkPostCommitWrite` 在实际收到两组新色后同步改色，核对全部未满足、仅活动组满足及非活动组回读抛异常。首个同步通知内逐项检查后端记录、来源与诊断，核对 Forest 及 `5 → 6`；处理事件后检查无重试、补偿或额外通知，再验证旧授权失效。`checkUnchangedIsolationFailure` 对照无变化提交后违反隔离约束也不发布。
- [#105](https://github.com/xialichen/x76c-style-core/issues/105) 的 [PAL-106](scenarios.md#主题提交与后端联合验收)：`checkBackendRetry` 从 PAL-102 双项写后失败出发，另行授权并只调用 `applyPalette()`，分别核对成功、再次失败、首次逐项诊断、Forest 版本 6 和唯一一次发布。缺少新授权见 `checkPostCommitWrite`。`checkRetryRefusal` 覆盖撤销、缩小范围、同版换来源、选择不明及复核异常；`checkExpiredRetry` 在另一次真实提交到版本 7 后拒绝旧目标；`checkReselectedPalette` 验证写前改映射后，即使选回相同配色也只能执行新请求。
- [#94](https://github.com/xialichen/x76c-style-core/issues/94) 的 `checkExactHighlight` 复用 `PaletteMapping.Preview` 的 PAL-36～53 样本，对照完整候选、`m_submitted`、目标记录和应用调色板，逐层核对纯色与 16 位 RGBA，并检查未映射画刷。PAL-70～74 覆盖相邻等级、两种 Alpha 输入、透明红换透明蓝、同色非纯色及无填充换透明紫。宿主用 `PaletteProbe::polish` 观察首次设置，再次授权应返回 `AlreadySatisfied`，无提交内容且不再触发调色板处理。
- [#96](https://github.com/xialichen/x76c-style-core/issues/96) 的 `checkInvalidation` 和 `checkRecheck` 核对明确撤权、请求过期、写入目标失效及无法确认时的整组拒绝。`checkAuthorizationChanges`（PAL-60、61）将授权缩至活动组，分别在非活动组已满足和未满足时核对 `TargetNotAuthorized` 的标识、来源、组和角色及整组未写；扩大到全部组时只提交原映射，核对整份调色板和目标记录。
- [#98](https://github.com/xialichen/x76c-style-core/issues/98) 的 `checkFailedWrite`、`checkPartialWrite`、`checkLimitedReadback` 覆盖 [PAL-82～84、86、87](scenarios.md#后端执行与实际结果)。`SelectionHost` 在应用调色板事件中确认两组新色均已到达，再同步改色或排队更新非活动组。对照整份提交内容、逐项结论和诊断参数，区分同一终态的缺值拒绝与写后失败，重试及宿主改色后重读旧记录。`checkReadbackError` 另验观测回调异常或空原因不掩盖另一项失败。
- [#99](https://github.com/xialichen/x76c-style-core/issues/99) 覆盖 [PAL-66](scenarios.md#单次授权与写入前复核)、[PAL-89～94](scenarios.md#连带变化与恢复边界)。`checkImpactRefusal`、`checkFontCapability`、`checkBrushCapability` 检查两次授权与能力核对、拒绝后无写入。`checkStyleImpact`、`checkUnknownImpact` 对照业务样式处理记录和仅有差异的回读；`checkBodyIsolation`、`checkUnauthorizedBrush`、`checkFontChange` 在选区满足时核对隔离失败和主动越权。同一目标同时有越权和样式证据时两者都保留。`checkExternalPixels` 让外部缓冲区在写入期间由蓝变红、操作后变绿，分别复查写前、提交与回读记录。`checkGradientIsolation`、`checkTextureChanges` 检查渐变、纹理像素和变换；另对照等内容不同存储以及 Qt 6.5 的浮点纹理细微差异。`checkExpectedFontChange` 核对必然字体变化的事前接受、隔离冲突、独立授权和实际发生情况。`checkUnobservableBody`、`checkFontLimit`、`checkEvidenceFailure` 检查观测限制、文本独立性和异常时保留已知目标。
- [#100](https://github.com/xialichen/x76c-style-core/issues/100) 覆盖 [PAL-95～97](scenarios.md#连带变化与恢复边界)。`checkRestoreAuthorization`、`checkRestoreRecheck`、`checkRestoreTargets` 核对无授权、失效、范围和画刷不符时整组不尝试。`checkRestoredBrushes` 对照原写入和恢复记录；`checkPartialRestore` 在事件中观察到两组原画刷都已提交后才干预，复核逐项结局和诊断。`checkRestoreLimit`、`checkRestoreTexture`、`checkRestoreText`、`checkRestoreIsolation` 检查单项观测限制、借用存储、占位文字保护和写后隔离。
- `checkAuthorizationLifetime`（PAL-67、34）分别在写入成功、已满足、预检失败、写后失败、部分完成及空映射之后，确认下一请求确需写入，再核对缺少授权时整组拒绝。
- 用新目录、同一 Qt 套件分别验证默认配置与显式开启 Widgets。以 Qt 5 为例，同时指定 `-DQT_DEFAULT_MAJOR_VERSION=5 -DCMAKE_DISABLE_FIND_PACKAGE_Qt5Widgets=ON`，默认应可配置且无 Widgets 目标，显式开启应配置失败；Qt 6 对应改为 `6` 和 `Qt6Widgets`。移除禁用项，以下源码宿主默认关闭库测试，仍应使用同一主版本。静态检查另传 `-DX76C_STYLECORE_BUILD_SHARED=OFF`。

### 独立业务样式宿主

[#89](https://github.com/xialichen/x76c-style-core/issues/89) 的 [BusinessStyleHost](../../tests/integration/BusinessStyleHost/) 包含路径 B 的无换色请求对照。源码宿主显式启用适配层，仅链接 `X76C::StyleWidgets`，不使用样式注册、标准主题或管理器。`QT_PREFIX` 指向带 Widgets 的 Qt 套件，运行时使用匹配的平台插件。Windows 的 DLL 路径同上。

[#106](https://github.com/xialichen/x76c-style-core/issues/106) 在同一个宿主中分别检查：

- `verifyFreshAuthorization` 连跑 B1～B5：按契约查询、只提交、只改活动组选区；宿主换样式、字体和正文后，确认绿色仍在，再授权从绿写紫。等值提交和非法颜色准备后分别发起未授权请求，检查拒绝、版本与通知。
- `verifySwitch` 先跑正常写入，再从独立的 Ocean 版本 5 开始。Forest 预览保留纹理 A；应用改用 B，完整写入后才由宿主干预非活动组选区。检查 `PartiallyApplied`、未满足目标、整次部分成功和结果先于唯一的 5 → 6 通知。后两次只调用 `applyPalette`，重新确认目标与授权，分别检查 `Applied`、`AlreadySatisfied`、旧结果及保留的画刷。

两种宿主均包含真实窗口绘制检查，请在 Windows 桌面（`windows`）或 WSLg 图形会话（`QT_QPA_PLATFORM=xcb`）运行。缺少图形会话时将 PAL-56 记为未完成，不用无头插件替代。保留下方 `ctest -V` 输出的 `PAL-56` 行，逐环境记录 Qt 版本、平台插件、窗口暴露状态和四项颜色证据。

```sh
cmake -S tests/integration/BusinessStyleHost -B build/business -DCMAKE_CXX_STANDARD=17 \
    -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/business --config Debug --target BusinessStyleHost
(cd build/business && ctest -C Debug -V -R '^BusinessStyle\.SourceHost$')
```

[#91](https://github.com/xialichen/x76c-style-core/issues/91) 的组件消费检查：按[安装包步骤](#tokenid-安装包消费)另建完整前缀，构建库时加 `-DX76C_STYLECORE_BUILD_WIDGETS=ON`。迁移后将宿主和[示例源码](../../examples/BusinessStyleHost/)复制到独立目录，用空构建目录运行：

```sh
consumer=$(mktemp -d)
mkdir -p "$consumer/tests/integration" "$consumer/examples"
cp -R tests/integration/BusinessStyleHost "$consumer/tests/integration/"
cp -R examples/BusinessStyleHost "$consumer/examples/"
HOST="$consumer/tests/integration/BusinessStyleHost"
cmake -S "$HOST" -B build/business-installed -DBUSINESS_STYLE_HOST_USE_PACKAGE=ON \
    -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build build/business-installed --config Debug --target BusinessStyleHost
(cd build/business-installed && ctest -C Debug -V -R '^BusinessStyle\.InstalledHost$')
cmake -S "$HOST/components" -B build/components -DEXPECT_WIDGETS=ON \
    -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
```

- 按[版本回归](#tokenid-安装包消费)分别无版本、最低及精确请求，给业务宿主传 `-DHOST_EXPECT_VERSION=0.1.0`，逐次核对 `Selected`、两库实际来源及换色结果。在完整包和完整 Qt 下另请求 `-DHOST_VERSION_REQUEST=0.2.0`，应在加载组件前报告不匹配的 0.1.0 包。
- `components` 接受相同的 `HOST_VERSION_REQUEST`，依次检查默认、可选、必需组件与再次请求核心。仅核心前缀时，换新目录以 `-DEXPECT_WIDGETS=OFF` 复跑；完整包缺少匹配 Qt Widgets 时另加 `-DEXPECT_MISSING_QT=5` 或 `6`，区分缺少后端与缺少 Qt 依赖。两种情况下业务宿主配置均须明确失败，而 TokenId 安装包宿主加 `-DHOST_CHECK_OPTIONAL_WIDGETS=ON` 仍应运行。另指定相反的 `QT_DEFAULT_MAJOR_VERSION` 检查主版本冲突。对两个前缀均按[无 Widgets 验收](#无-widgets-的核心接入验收)复跑路径 A、运行时和纯映射。
- 按[接入验收](#cmake-接入验收)分别检查动态和静态安装及真实依赖。源码宿主另用 `-DBUILD_SHARED_LIBS=OFF` 配默认动态库、`-DBUILD_SHARED_LIBS=ON -DX76C_STYLECORE_BUILD_SHARED=OFF` 配静态库，加 `-DCMAKE_CXX_STANDARD=20` 复核宿主默认值。两种入口均独立编译 Widgets 公开头；源码宿主另编译只链接核心的目标，检查包含根隔离。公开头使用 UTF-8 编码，在默认代码页不同的 MSVC 环境中，独立编译目标也应像业务宿主一样自行启用 `/utf-8`。库不会向使用方传递此选项。

两种入口均只链接 `X76C::StyleWidgets`，在 `verifyPreflight` 中检查预检通过和缺少授权的拒绝诊断，核对版本、订阅、业务样式、字体和配色不变。可将下方断点换为 `verifyPreflight` 复核没有临时设置调用；不代替实际写入和控件绘制验收。

- PAL-98、PREP-21、DIFF-41：先核对宿主主动设置样式、字体和调色板的记录，另记业务窗口事件和完整外观。蓝色生效期间，缺失引用的草稿准备失败，紫色用户层准备成功。查询、枚举和比较只得到 `accent` 修改；输入、类型身份、状态、版本、通知及外观不变。检查自定义解析计数和缓存项，宿主另行投递更新、布局请求并确认已接收。这类窗口事件只记录，不用来归因；主题是否主动请求刷新按下方调用栈复核。
- [PAL-104](scenarios.md#主题提交与后端联合验收)：`verifySwitch` 从 Ocean 版本 5 切至 Forest。写前复核和同步原生事件均检查版本 6；事件中另建订阅只初始同步到 6，不重放。`SwitchObserver::completed` 在主题通知前保存实际提交内容和两组画刷回读，`published` 核对这份结果、上下文、新配色及唯一一次 5 → 6 发布。
- PAL-28、34、80、88：`verifyApplication` 依次检查显式空映射、未重新授权、单独更改活动组选区背景和重新授权后目标已满足。对照业务样式润色、整份提交参数、实际回读、字体、样式、版本和订阅。Qt 可能润色基础配色或多次润色，不能用润色参数或次数代替提交内容和设置次数。将下方断点换为 `verifyApplication`，仅对 `QApplication::setPalette`、`setStyle`、`setFont` 设函数断点，每次命中检查调用栈后继续；适配层仅在需写分支直接调用一次 `setPalette`。
- [#101](https://github.com/xialichen/x76c-style-core/issues/101) PAL-56：`verifyApplication` 确认 `Applied` 和提交内容后，`verifySelectionPainting` 显示有选中项的列表，等待窗口暴露和绘制事件。核对候选、应用回读及样式收到的 `Active / Highlight` 均为紫色纯色（`#800080`）。先检查 `BusinessStyle::drawControl` 的选区填充记录，再用视口 `grab` 独立重绘选区，按返回图像的物理尺寸取中心像素；两者均为绿色（`#00ff00`）。不读取桌面截图，不要求窗口获得焦点。绘制后复核样式实例、字体及整份应用调色板。
- PAL-81、85、68、69：`verifySelectionPair` 在业务样式下先更新活动组和非活动组选区，再以相同终态验证无须写入。业务自行修改禁用组选区文字后仍不写；再改变非活动组选区背景则按完整映射写入。逐项对照来源、组、角色和画刷，检查整份候选、提交内容与应用配色，包括按钮纹理。用 `checkPair` 作断点范围，排除宿主自行设置配色的调用。
- PAL-05、09、15：`verifyPreview` 在浅色应用中显式预览深色配色，检查并放弃候选，再检查未授权应用被拒绝及缺值映射生成失败。对照输入、业务样式润色、窗口外观事件、字体、配色、主题状态与订阅。按下方方法在该函数内检查 `setPalette`、`setStyle`、`setFont` 调用栈，排除宿主安装基线，预览期间应无调用。
- PAL-14、55：同一函数再从浅色预览。`applyAfterHostChange` 先由宿主改用白字深灰底，第二次仅换按钮纹理；每次重新授权换选区，分别对照 `m_submitted`、目标回读、实际配色、纹理像素与变换、窗口事件和旧结果。区分宿主设置与适配层设置，不从事件次数推断写入次数或归因。
- PAL-57：直接提交紫色快照，核对提交结果、上下文及两份订阅各一次初始同步和一次 `0 → 1` 变化。未请求后端操作，样式实例、字体和整份调色板仍符合基线。
- PAL-59、65：`verifyRequestChoice` 在复核时撤权或改选同版本的另一映射，分别核对 `AuthorizationRevoked`、`RequestReplaced` 与无写入。再在主界面请求复核期间改选预览，核对版本 0 的预览写入、版本 1 的主界面请求被拒绝，以及两个上下文各自的状态、版本与通知。
- [#97](https://github.com/xialichen/x76c-style-core/issues/97) PAL-62～64：`verifyLateAppearance` 在复核回调中更换正文色和按钮纹理，再对照换装代理样式后目标变绿或已是纯紫的分支。检查新样式实例、字体、整份提交内容、目标回读和润色；复核抛出异常时应报 `RequestNotCurrent`，不写入也不撤销宿主选择。
- [再次单次换色](scenarios.md#再次单次换色)：`verifyFreshAuthorization` 首次写入后由宿主换样式、字体和配色，处理事件后仍为白字绿选区。再次授权只改选区，不增版或重复通知。`verifyNarrowerMapping` 提交红字主题后先不换色，再只映射选区，分别保留蓝字和宿主另选的白字。按下方方法检查这两个函数内的 `ThemeContext::submit` 和 `QApplication::setPalette` 调用栈，区分宿主提交、改色和适配层写入。

**复核主动调用**：最终颜色、缓存项和解析计数不能排除临时写入、保存或资源访问。在 Linux x64 上将 `BUSINESS_HOST` 指向上述带符号的可执行文件，保留图形环境。仅在宿主安装完成后的 `verifyNoRequest` 内检查，排除启动及退出清理：

```sh
gdb -nx -batch -ex 'set debuginfod enabled off' -ex 'set auto-load python-scripts off' \
    -ex 'b verifyNoRequest' -ex run \
    -ex 'catch syscall open openat openat2 read readv pread64 preadv preadv2 creat rename renameat renameat2' \
    -ex 'condition 2 $_thread == 1' \
    -ex 'rbreak ^Q\(CoreApplication::postEvent\|Resource::\|File::open\|Settings::\(setValue\|sync\)\|PixmapCache::clear\|Widget::\(update\|repaint\)\|Layout::\(invalidate\|activate\)\|GuiApplication::set\|Application::set\)' \
    -ex finish -ex bt --args "$BUSINESS_HOST"
```

确认 GUI 线程为 1、系统调用捕获点为 2 且 Qt 入口（含 `QCoreApplication::postEvent`）已绑定。业务窗口自行投递的两类请求在函数入口之前，不影响区间内的主动投递复核。预期直接返回 `main`。若提前停下，以调用栈区分宿主、主题操作和平台事件，不能仅凭调试器退出码判断。Windows 可在同一范围对相应 Qt 入口设函数断点。

**复核再次授权与缩小映射**：在同一个 Debug 宿主中，从 `verifyFreshAuthorization` 开始记录。以下为 GDB 命令文件内容，保存为 `palette-writes.gdb` 后执行 `gdb -nx -batch -x palette-writes.gdb --args "$BUSINESS_HOST"`。若 Qt 的运行库路径影响 GDB 本身，改用 `env -u LD_LIBRARY_PATH gdb -nx -batch -ex "set environment LD_LIBRARY_PATH $LD_LIBRARY_PATH" -x palette-writes.gdb --args "$BUSINESS_HOST"`。

```gdb
set debuginfod enabled off
set auto-load python-scripts off
break verifyFreshAuthorization
run
break x76c::style::ThemeContext::submit
break QApplication::setPalette
commands 2 3
silent
bt 5
continue
end
continue
```

确认断点 2、3 已分别绑定提交和调色板设置函数。只统计调用栈包含下表函数的命中，排除 `@plt` 跳板。按直接调用者区分宿主和 `applyPalette`，不把样式润色或 Qt 内部调用计为适配层写入。

| 场景 | 宿主 `submit` | 宿主 `setPalette` | 适配层 `setPalette` |
| --- | ---: | ---: | ---: |
| `verifyFreshAuthorization` | 1 | 2 | 2 |
| `verifyNarrowerMapping`（保留蓝字、改用白字两轮合计） | 2 | 5 | 4 |

前者仅在首次换色前提交；后者每轮仅在两次换色之间提交红字主题。适配层在这两个场景均不提交主题。Windows 在相同函数范围设置对应断点并对照调用栈。

## 主题上下文的初始状态验收

[ThemeContext.InitialState](../../tests/core/ThemeContextTest.cpp) 对照[就绪快照的接纳边界](scenarios.md#就绪快照的接纳边界)：CTX-01 核对契约快照 A 的三项值、浅色外观及版本零；CTX-02 核对空快照 E、未指定外观及版本零；CTX-03 用编译期构造约束排除缺少快照的输入。另用同一快照同时创建明暗外观不同的上下文。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeContextTest
(cd "$BUILD_DIR" && ctest -C Debug -R '^ThemeContext\.InitialState$' --output-on-failure)
```

## 主题提交与信号验收

[ThemeContext.Submission](../../tests/core/ThemeSubmissionTest.cpp) 对照[就绪快照的接纳边界](scenarios.md#就绪快照的接纳边界)、[完整状态与等值快照](scenarios.md#完整状态与等值快照)及[提交结果与版本](scenarios.md#提交结果与版本)：

-   CTX-05～07：从 A 切到另一契约的 B 或无契约的单色快照；另在无契约时撤去显式圆角要求和对应值，核对逐项差异。
-   CTX-08、09、11：从 A 切到空快照 E，核对三项移除；独立等值空快照不增版、不通知。编译期检查缺少快照不能提交。
-   CTX-13：分别注册同名类型并准备整数 `3`，确认仅 `panel.elevation` 修改，双方比较器均未调用，状态与通知均保留新类型身份。
-   CTX-14、27、29：重复提交或提交等值快照，确认版本 `0` 或 `5`，状态不变、无通知。
-   CTX-15～17、21：独立准备等值快照，核对三种外观的九种组合；用整圈等价的角度区分保留 `0°` 与采用 `360°`。
-   CTX-18、28：首次只更换强调色，确认 `1`，仅收到一次 `0 → 1`，核对 `accent` 修改、直接比较结果和外观标志。
-   CTX-19、20、30、31：分别从版本 `0` 和 `5` 只改外观或同时改色，核对一次增版、一次完整通知和实际 Token 差异。
-   CTX-22～24：切到 `Unspecified` 不继承明暗，不从深色背景推断外观；分别改变有效外观与原生字符串 `system.appearance`。
-   CTX-32：切换后切回，确认 `1`、`2`；用 `Qt::QueuedConnection` 延迟交付，分别读取两份完整状态。
-   CTX-34、35：从 `5` 切到 B，同步回调分别尝试提交 C 或刚生效的 B，均返回 `ReentrantSubmission` 且无确认版本。外层确认 `6`，两名其他观察者各收到一次 B，处理待交付事件后状态仍为 B。
-   CTX-36：外层返回后显式重试 C，确认 `7`，核对双方交付记录并重读之前的成功与失败结果。
-   CTX-37、38：从 `5` 切换，核对同步观察到的状态、版本与通知，连续提交后重读结果 `6`、`7`、`8`。
-   CTX-42（运行时侧）：确认 `6` 后交付排队的独立失败报告，重读原成功结果、当前状态和唯一的 `5 → 6` 通知。实际换色失败及同次切换时序见 `Widgets.PalettePreflight` 的 `checkPostCommitWrite`（PAL-102、105），成功路径见业务宿主 `verifySwitch`（PAL-104）。

另在公开注册的自定义比较器内依次提交当前状态和不同状态，核对重入拒绝、比较器抛异常后的恢复和正常发布。再用同线程 A → B → A 的同步回调链确认只有返回 A 的请求被拒绝，两边均完成交付。

[ThemeContext.Outcomes](../../tests/core/ThemeOutcomeTest.cpp) 分开核对提交者的结果与观察者的状态、版本及信号：

-   CTX-10、41：同一空定义先生成 E，再分别因契约和调用者要求 `accent` 而准备失败。核对缺项诊断，无候选、不提交，A 保持版本 `0`。
-   CTX-26、33：在版本 `0` 和 `5` 从蓝色 `Light` 提交紫色 `Dark`。让[自定义颜色比较器](../../tests/core/FailingAccent.h)仅抛出一次异常，核对 `InternalError`、无确认版本、完整旧状态不变且无通知，再重试同一候选确认可生效。
-   CTX-40：只凭连续三次结果区分已变更、无变化和内部失败，确认版本分别为 `1`、`1`、无。
-   PREP-21、DIFF-41：单独准备成功或失败，以及枚举、查询和比较已生效的 A 与候选 B，均不改变上下文状态和版本，也不通知。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeSubmissionTest X76CThemeOutcomeTest
(cd "$BUILD_DIR" && ctest -C Debug -R '^ThemeContext\.(Submission|Outcomes)$' --output-on-failure)
```

各项实测版本及增量结果见 [SPEC-05 独立施工验证](spec-05-runs.md)。

## 主题辅助订阅验收

[ThemeContext.Subscription](../../tests/core/ThemeSubscriptionTest.cpp) 对照[初始同步与通知交接](scenarios.md#初始同步与通知交接)，从版本零开始实际提交到所需版本，分别核对提交结果、上下文及每份交付记录：

-   SUB-01、04：新建上下文只同步一次完整状态与版本零，没有变更通知，当前状态和版本不变。
-   SUB-03：版本 `10` 新增第三份订阅只同步新订阅，三份各接收一次 `10 → 11`。
-   SUB-06：[ThemeContext.Publication](../../tests/core/ThemePublicationTest.cpp) 通过非安装的内部协调入口在 `11` 已生效、信号尚未发出时建立第三份订阅，再正常发布。
-   SUB-07：在一份原订阅的同步变更回调中接入第三份订阅，不假设另一份的交付顺序。两种接入均在外层提交结束后切到 `12`，核对原两份各收到 `10 → 11` 和 `11 → 12`，新订阅仅取得初始 `11` 和 `11 → 12`。
-   SUB-12：同一接收方分别从 `10`、`11` 开始，在 `12` 核对各自的完整序列。`10 → 11` 只修改 `accent`，`11 → 12` 仅改变外观且变更集为空。
-   SUB-13：直接连接不取得初始状态，核对两种方式的版本、完整新状态、变更集和外观变化标志。取消辅助订阅不影响直接连接。

另验缺少任一回调时在交付前拒绝建立订阅。

SUB-21：在[独立主题运行时宿主](#独立主题运行时宿主)中复跑正在交付时取消的场景。

同一目标还分别验证[单份订阅的取消](scenarios.md#取消销毁与结果独立性)：

-   SUB-17：同一接收方从 `10` 开始两份订阅，取消一份后仅另一份依次收到 `10 → 11`、`11 → 12`。
-   SUB-20：重复取消同一句柄，提交到 `11` 后销毁句柄，核对当前状态，再提交到 `12`。被取消的一方没有变更回调，另一接收方完整收到两次变更。
-   SUB-22：在 `10 → 11` 回调内取消自身并继续执行到结束，再提交到 `12`。仅另一份订阅收到第二次变更。
-   SUB-30：在深色外观的 `11` 完成初始同步，正常销毁空闲上下文。确认对象已销毁并处理队列后，仍只有一次初始同步，辅助订阅与独立 Qt 连接均未收到变化。

[ThemeContext.Delivery](../../tests/core/ThemeDeliveryTest.cpp) 在 `QCoreApplication` 中用信号量暂停、恢复接收线程，用同队列屏障确认此前的交付已处理：

-   SUB-02、05：在 `10` 建立一份订阅，另将建立请求排到上下文线程，在 `11` 执行。恢复后前者从蓝色 `Light` 的 `10` 接续一次变化，后者只取得绿色 `Light` 的 `11`。
-   SUB-08、09：分别在初始同步排队和已交付时连续切换到 `13`。直接比较首尾快照和外观，核对初始 `10` 及三次变化：仅 `accent`、仅外观、两者同时改变。
-   SUB-11：两个接收线程各从 `10` 开始，快方收到 `12` 后恢复慢方，分别核对完整序列。
-   SUB-14：到 `13` 后仅把首份通知交给另一线程，仍读到 `10 → 11` 的绿色 `Light` 和对应差异。另从蓝色 `Light` 的 `1` 切到红色 `Light` 的 `2`、红色 `Dark` 的 `3`，暂停接收线程，确认到 `3` 时两份通知都尚未进入回调；恢复后依次核对两份通知，再重读首份。
-   SUB-15：初始 `10` 已排队时取消，恢复后初始回调不启动，再提交到 `11` 也无交付。
-   SUB-16：两份订阅取得初始 `10` 后暂停接收，连续提交到 `13` 再取消一份。恢复后仅另一份收到全部三次变化，上下文仍为 `13`。
-   SUB-18：`10 → 11` 已排队时只销毁句柄，恢复后原订阅没有收到变化。同一接收方重新订阅，取得初始 `11` 和 `11 → 12`。
-   SUB-19：上下文所属线程不处理事件，等待另一线程分别完成显式取消或句柄销毁。先恢复接收并排空队列，仅对照订阅收到初始 `10` 和 `10 → 11`，再恢复所属线程的事件处理。
-   SUB-23：在工作线程提交 A 的 `10 → 11`，主线程暂不处理队列。取消后同一接收对象先取得 B 的初始 `0`，再排空队列。独立连接的 Qt 信号收到 A 的变化，旧订阅没有启动变更回调，B 仍为 `0`。
-   SUB-24：同样让 `10 → 11` 排队，取消后同一接收对象重新订阅原上下文，先取得初始 `11` 再排空队列。继续提交到 `12`，旧订阅没有收到变化，新订阅只收到一次初始 `11` 和一次 `11 → 12`。
-   SUB-25：工作线程提交到 `11` 后交还上下文，主线程先销毁接收者再处理队列。独立 Qt 连接收到该变化及随后提交的 `12`，原订阅没有新回调，最后取消并销毁句柄。
-   SUB-26：分别在初始 `10` 和变化 `10 → 11` 排队时销毁上下文。确认接收者仍存活，恢复并排空接收队列，没有新回调。接收线程退出并销毁接收者后再取消和销毁句柄。

[ThemeContext.Consumers](../../tests/core/ThemeConsumersTest.cpp) 用两份持续订阅分别记录初始同步和后续通知，独立核对提交结果与上下文：

-   CTX-12：两方均收到跨契约的 B，仍要求 `button.radius` 的一方保留 A，另一方采用 B，上下文仍为 B。实际样式接入由 SPEC-07 联验。
-   CTX-25：从蓝色 `Light` 同时切换到紫色 `Dark`，两份同步回调立即读到与通知相同的完整状态和版本 `1`。
-   [提交结果与通知验收](scenarios.md#提交结果与通知验收)：从 `0` 逐行核对强调色、重复及等值提交、仅外观、两者同时变化和内部失败。另验一方重入提交相同或不同状态均失败，两方各收到一次完整的 `5 → 6`。
-   独立重跑强调色、仅外观、无变化、内部失败、字号变化，版本依次为 `1、2、2、2、3`。
-   SUB-10：单个 `accent` 从蓝色 `Light` 的 `10` 切到绿色 `Light` 的 `11`，重复提交和比较异常均不通知，最后仅改为 `Dark`。每份订阅只收到 `10 → 11`、`11 → 12`。

[取消、销毁与结果独立性](scenarios.md#取消销毁与结果独立性)另验：

-   SUB-27：`ThemeContext.Consumers` 保留初始同步，取消并销毁句柄，提交到 `11` 并销毁上下文后仍读到 `10` 的蓝色 `accent` 和 `Light`。
-   SUB-28：同一目标保留 `10 → 11` 的通知和成功结果，再触发比较异常。取消并销毁句柄和上下文后，核对通知的两个版本、绿色 `Light`、仅 `accent` 修改、外观未变，以及成功确认 `11`、失败为 `InternalError` 且无确认版本。
-   SUB-29：[ThemeSnapshot.Lifetime](../../tests/core/ThemeSnapshotLifetimeTest.cpp) 仅从保留的完整通知读取新增材质。按 DIFF-32 顺序释放通知及类型持有者，分别观察值和类型实现释放后，查询、枚举唯一的 `window.material` `Added` 记录并释放变更集。

```sh
cmake --build "$BUILD_DIR" --config Debug --target X76CThemeSubscriptionTest X76CThemePublicationTest X76CThemeConsumersTest X76CThemeDeliveryTest X76CThemeSnapshotLifetimeTest
(cd "$BUILD_DIR" && ctest -C Debug -R '^(ThemeContext\.(Subscription|Publication|Consumers|Delivery)|ThemeSnapshot\.Lifetime)$' --output-on-failure)
```

## 独立主题运行时宿主

[#72](https://github.com/xialichen/x76c-style-core/issues/72) 和 [#82](https://github.com/xialichen/x76c-style-core/issues/82) 共用的 [ThemeRuntimeHost](../../tests/integration/ThemeRuntimeHost/) 是独立 C++17 工程，只链接 `X76C::StyleCore`。使用 `QCoreApplication`，不需要 Widgets、显示服务或主题管理器。它与路径 A 的主题检查工具分开运行。

从仓库根目录执行。`QT_PREFIX` 指向所选 Qt，`STYLE_PREFIX` 指向按[安装包消费](#tokenid-安装包消费)迁移后的匹配安装前缀。使用干净目录，源码接入时不要加载已安装的 StyleCore。Windows 动态库运行时将 Qt 的 `bin` 加入 `PATH`，安装包接入时再加入迁移前缀的 `bin`。多配置生成器构建时加 `--config Release`，CTest 加 `-C Release`。

```sh
cmake -S tests/integration/ThemeRuntimeHost -B build/runtime-source -DCMAKE_CXX_STANDARD=17 \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/runtime-source --target ThemeRuntimeHost
(cd build/runtime-source && ctest -V -R '^ThemeRuntime\.SourceHost$')

consumer=$(mktemp -d)
cp -R tests/integration/ThemeRuntimeHost "$consumer/src"
cmake -S "$consumer/src" -B "$consumer/build" -DCMAKE_CXX_STANDARD=17 -DCMAKE_BUILD_TYPE=Release \
    -DTHEME_RUNTIME_HOST_USE_PACKAGE=ON -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build "$consumer/build" --target ThemeRuntimeHost
(cd "$consumer/build" && ctest -V -R '^ThemeRuntime\.InstalledHost$')
```

-   CTX-04：[准备端](../../tests/integration/ThemeRuntimeHost/main.cpp) 在主线程准备两种强调色，局部注册表退出作用域后只交付快照与 `Light`。[运行端](../../tests/integration/ThemeRuntimeHost/Runtime.cpp) 在工作线程创建、读取、提交并同步接收信号。对照直接比较，确认只有 `color.accent` 修改，自定义类型解析次数不增加。工作线程结束后主线程再交付两份排队通知，仅凭通知核对各次完整状态和差异。
-   CTX-39：主界面和预览共用蓝色起点 `0`，预览和主界面依次切绿，各自确认 `1`，仅预览切回蓝色确认 `2`。逐次独立核对提交结果、两个上下文的状态、版本及直接通知记录。
-   SUB-21：另用单个 `accent` 的蓝、绿快照，从蓝色 `Light` 的 `0` 交替提交到 `10`，两份订阅分别完成初始同步。确认慢端已保留绿色 `Light` 的 `10 → 11`，再等值提交，仍确认 `11` 且两端均无新通知。
    -   仅切换为 `Dark`。慢端进入 `11 → 12` 并启动业务任务后，以信号量交接。上下文所属线程恢复蓝色 `Light`，确认 `13`，取消慢端，返回后才放行回调。分别在等待前后用仍有效的依赖核对通知。
    -   在接收线程执行排队屏障后，核对慢端完成 `11 → 12` 且从未进入 `12 → 13`，再由消费者放行业务任务并取得结果。复读保留的 `11`，逐份核对快端三次变化的版本、状态、差异和外观标志，确认预览为 `13`，主界面仍为 `0`，均为蓝色 `Light`。CTest 超时仅用于防止死锁挂起。

各项实测版本及增量结果见 [SPEC-06 逐票验证](spec-06-runs.md)。
