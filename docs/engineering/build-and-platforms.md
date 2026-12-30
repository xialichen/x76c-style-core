# 构建、组件与平台基线

[架构基线](../X76C-StyleCore.md) · [源码布局与命名](project-layout.md) · [预览版平台支持](platform-support.md) · [构建验收](../validation/build.md) · [工具链探测](../validation/experiments.md#工具链探测)

这里约定工程需要满足的兼容性与接入方式。目前已支持[核心库的源码接入](../validation/build.md#tokenid-首次源码接入)和[仅核心安装包](../validation/build.md#tokenid-安装包消费)。[Widgets 单次换色](../validation/build.md#widgets-换色预检)可从源码按需启用，也可从[完整安装包](../validation/build.md#独立业务样式宿主)请求 `Widgets` 组件。完整开发预设 `development` 启用[示例 A、B、C](../validation/build.md#示例-abc)。路径 C 的两款样式直接使用 Qt Widgets，主题能力只取自 `X76C::StyleCore`，不要求全局换色后端。维护者的开发环境不构成额外的消费要求。跨发行版本升级时，另见[二进制与组件配套](preview-compatibility.md#二进制与组件配套)。

## Qt 版本支持与构建边界

从首期开始，Qt 5 和 Qt 6 使用同一份源码，按主版本分别构建和验收（[ADR 0078](../adr/0078-qt5-qt6-shared-source-separate-builds.md)）。两个主版本分别判断最低版本，不能只用“Qt ≥ 5.15”覆盖两条路径。

| 主版本 | 最低兼容版本 | 不支持的版本 |
| --- | --- | --- |
| Qt 5 | Qt 5.15 | Qt 5.14 及更早的 Qt 5 版本 |
| Qt 6 | Qt 6.5（[ADR 0085](../adr/0085-qt6-minimum-6-5.md)） | Qt 6.0 至 6.4，包括 6.4.2 |

显式选择 Qt 6 时，源码构建和安装包消费都应检查所选 Qt 6 套件是否达到 6.5。版本不足时在配置阶段报告实际版本和最低要求，不静默切换至 Qt 5。

-   **共用源码和领域模型**：公共接口不因 Qt 主版本分成两套。优先使用两者共有的 Qt 公开 API，不依赖 Qt 私有 API。必要的版本差异集中在兼容实现或平台适配层，Qt 6 后端可以使用其特有能力，但不能把它变成 Qt 5.15 的必需依赖。
-   **分别构建和消费**：每次构建只针对一个 Qt 主版本，库、示例和消费工程使用同一 Qt 主版本。按 Qt 主版本和目标架构分别存放产物，消费方选择与自身 Qt 主版本、目标架构和工具链兼容的产物，不混用，也不承诺跨主版本 ABI 兼容。

## C++ 语言基线

公开头文件（包括模板与内联实现）、库内部实现、示例和测试都必须能在 C++17 模式下编译。Qt 5.15 与 Qt 6 共用这一最低标准，不把 C++20 或更高版本的特性作为必要条件（[ADR 0079](../adr/0079-cxx17-minimum-standard.md)）。

通过 CMake 目标的 `cxx_std_17` 编译特性声明最低要求，库目标向消费方公开该要求。源码接入时不改写宿主工程的全局 `CMAKE_CXX_STANDARD`，不向消费方强加固定的标准选项。使用 C++20 或 C++23 的工程可以保留自己的标准设置。

## CMake 版本与接入方式

区分库的兼容目标与维护者使用开发预设的要求（[ADR 0080](../adr/0080-cmake-consumer-and-development-baselines.md)）。CMake 3.16 是优先验证的目标，不是对所有 Qt 版本和平台组合的兼容承诺。

| 场景 | CMake 版本 | 要求 |
| --- | --- | --- |
| 独立源码构建 | 争取兼容 3.16 | 可直接指定源码目录和构建目录，不依赖预设或特定生成器 |
| `add_subdirectory()` 源码接入 | 争取兼容 3.16 | 使用宿主工程选择的工具链和生成器，不改写宿主的编译器、构建类型或全局编译参数 |
| `find_package()` 安装包消费 | 争取兼容 3.16 | 包配置文件和导出目标也要符合消费方基线，不能只验证生成安装包的工程 |
| 项目开发预设 | 3.25 及以上 | 保留格式 6 的 `CMakePresets.json` 和 Ninja Multi-Config，默认预设不依赖 vcpkg，另提供可选的 vcpkg 预设 |

通过 CMake 目标声明编译特性、包含目录和链接依赖。库的构建脚本不硬编码 Qt 安装路径，由调用者通过本地配置或工具链指定。若 Qt 或平台的最低要求更高，单独记录受影响的组合及所需版本，不把该要求扩展到其他组合。

## Qt 模块依赖边界

Qt 5.15 和 Qt 6.5 两条路径都必须支持只使用 Qt Core 和 Qt Gui 的消费工程（[ADR 0088](../adr/0088-theme-core-without-qt-widgets.md)）。这一边界约束实际构建、链接和运行，不只约束调用者是否创建窗口。

| 能力 | Qt 模块边界 |
| --- | --- |
| 设计值、类型注册、主题准备、快照查询与比较、ThemeContext 和订阅 | 仅需 Core 与 Gui，不能依赖 Widgets |
| 颜色、逻辑尺寸、时长及[纯 QPalette 映射](../architecture/appearance-management.md#单独生成调色板) | 仅需 Core 与 Gui；单独生成调色板不依赖 Widgets 或主题运行时 |
| QStyle 的创建与安装、QWidget 刷新、QApplication 全局外观管理 | 需要 Qt Widgets；应用和具体样式可以直接使用 Qt，不表示首期后端提供整套管理能力 |

仅选择核心时，源码配置、安装包的依赖查找和导出目标都不能要求 Widgets。核心公开头文件不得间接包含 Widgets 头文件，核心二进制也不能通过私有链接依赖 Widgets。仅供 Widgets 使用的示例和测试不能阻塞核心构建。

## 工程与组件边界

同一仓库使用一个 CMake 项目、一套版本号和一个支持组件选择的 CMake 包。完整构建产生两个独立物理库，仅构建核心时不需要构建 Widgets 库。Widgets 是可选的附加库，不是编译进核心的功能开关（[ADR 0089](../adr/0089-two-libraries-one-component-package.md)）。这一组织方式适用于每套 Qt 构建，不合并 Qt 5 和 Qt 6 的二进制产物。

下图箭头表示公开目标的链接依赖。主题准备和运行时共用核心库。首期 Widgets 库提供单次调色板应用和提交协调，不创建或安装应用样式。路径 C 的 QStyle 创建与委托由业务样式示例实现。Widgets 库将核心作为公开依赖，消费者只需链接所选入口。

```mermaid
flowchart LR
    Widgets["X76C::StyleWidgets"] --> Core["X76C::StyleCore"]
    Widgets --> QtWidgets["Qt Widgets"]
    Core --> QtCore["Qt Core"]
    Core --> QtGui["Qt Gui"]
```

安装包的默认入口只加载核心目标及 Qt Core、Gui，即使安装了两个库，也不查找 Qt Widgets。按需选择 Widgets 时，包配置再查找与核心匹配的 Qt Widgets 并提供附加目标。源码接入与安装包消费使用一致的目标名和依赖方向。

```cmake
# 仅使用主题核心
find_package(X76CStyleCore CONFIG REQUIRED)
target_link_libraries(ThemeTool PRIVATE X76C::StyleCore)
```

```cmake
# 使用 Widgets 集成，核心由 Widgets 目标传递
find_package(X76CStyleCore CONFIG REQUIRED COMPONENTS Widgets)
target_link_libraries(DesktopApp PRIVATE X76C::StyleWidgets)
```

## 构建选项与开发预设

在干净构建目录中，不使用预设且不指定选项时，只生成核心动态库。独立构建和 `add_subdirectory()` 接入采用相同默认值，不依据 `PROJECT_IS_TOP_LEVEL`、宿主的通用开关或本机是否装有 Qt Widgets 自动启用额外目标（[ADR 0092](../adr/0092-minimal-build-explicit-development-presets.md)）。

| 项目选项 | 默认值 | 完整开发预设 | 作用 |
| --- | --- | --- | --- |
| `X76C_STYLECORE_BUILD_SHARED` | `ON` | `ON` | 统一选择已启用库的链接形式 |
| `X76C_STYLECORE_BUILD_WIDGETS` | `OFF` | `ON` | 构建 Widgets 库；显式开启但缺少 Qt Widgets 时配置失败 |
| `X76C_STYLECORE_BUILD_EXAMPLES` | `OFF` | `ON` | 构建示例 A；启用 Widgets 时再构建 B、C |
| `X76C_STYLECORE_BUILD_TESTS` | `OFF` | `ON` | 构建核心测试；启用 Widgets 时再构建 Widgets 测试 |

示例和测试彼此独立，不会隐式启用 Widgets；单独开启 Widgets 也不会启用示例或测试。只构建库时不查找仅供示例或测试使用的依赖。完整开发预设显式设置这四项，不由库脚本推断开发者意图。构建时启用 Widgets 只决定是否提供相应产物，不改变安装包默认只加载核心的行为。

## 静态与动态构建

首期在动态 Qt 下支持 StyleCore 的两种链接形式，静态 Qt 暂不承诺。配置 StyleCore 时用 `X76C_STYLECORE_BUILD_SHARED` 统一选择本次要生成的库类型，默认 `ON`。该选项既不决定是否构建 Widgets 组件，也不改变所选 Qt 套件的链接形式（[ADR 0091](../adr/0091-unified-static-or-shared-build.md)）。

| 项目选项 | 仅构建核心 | 同时构建 Widgets |
| --- | --- | --- |
| `ON`（默认） | 核心动态库 | 核心与 Widgets 均为动态库 |
| `OFF` | 核心静态库 | 核心与 Widgets 均为静态库 |

-   每次构建只生成一种形式。需要两套产物时使用独立构建目录和安装前缀，不混用两种形式的库。
-   独立构建和 `add_subdirectory()` 接入使用相同的项目选项及默认值。显式指定各库的 `SHARED` 或 `STATIC` 类型，不依赖也不修改宿主的 `BUILD_SHARED_LIBS`。
-   `find_package()` 消费的是选定前缀中已构建的产物，不在消费时切换库类型。两种形式均使用同一套公开头文件、`X76C::StyleCore` 和 `X76C::StyleWidgets`，组件选择及传递依赖不变。
-   动态构建时按库区分符号导出与导入，隐藏内部实现；静态构建时禁用相应的动态库导入导出标记。由目标传递消费所需的编译定义，不要求调用者手工调整宏。

## 首期平台与按需验证范围

首期基础能力只验收 **Windows x64 和 Linux x64**。预览版的[支持范围](platform-support.md#如何判断目标环境)和[首次公开发行的补验要求](platform-support.md#已有证据和首发门槛)另列。两个平台都要分别验证 Qt 5.15 和 Qt 6.5 两条基线，共四组环境（[ADR 0084](../adr/0084-first-milestone-windows-linux-x64.md)）。其他平台、架构和设备按需验证，不是首期交付条件。仓库中保留的构建预设不等于相应目标已经通过验收。

32 位 x86 Linux 是未来的兼容方向，目前没有相应设备，编译方式尚未确定。待有具体需求和验证环境时，再核对目标 CPU、用户空间 ABI、运行库、Qt 套件与平台插件，选择合适的工具链并在设备上验证。首期不要求准备 32 位 SDK、sysroot 或专用构建预设。

## Windows x64 开发与验证环境

日常开发优先使用 MSVC v143（[ADR 0086](../adr/0086-windows-msvc-v143-development.md)）。Qt 5.15.2 的 `msvc2019_64` 套件与 v143 的组合须实测编译、链接及运行，不根据二进制兼容性声明直接判定通过。现有业务需要 v142 时单独验证；不强制特定 Visual Studio IDE 或统一的工具集版本。

首期在 Windows 11 x64 上使用 MSVC 19.44，分别通过 Qt 5.15.2 `msvc2019_64`、Qt 6.5.3 `msvc2019_64` 的编译、链接与运行验证。实测平台不等于最低 Windows 版本。各套件使用独立构建目录，安装位置由本机提供。

## Linux x64 开发与验证环境

首期在 WSL2 的 Ubuntu 24.04 LTS（x86_64）中，用 **GCC、Ninja Multi-Config 和 vcpkg 动态 Qt** 构建并验证 Linux x64 产物（[ADR 0087](../adr/0087-linux-gcc-isolated-dynamic-qt.md)）。这是维护者的验证环境，不是 StyleCore 的运行依赖，也不限定消费方的发行版、编译器、生成器或 Qt 来源。源码构建和安装包均通过标准 CMake 包接口查找 Qt。

-   **Qt 5.15**：复用已有 vcpkg 安装中的 `qt5-base:x64-linux-dynamic`，不重复安装 APT 版。
-   **Qt 6.5**：使用[独立维护清单](../../tools/qt65-linux/)和专用安装目录，固定 `qtbase 6.5.3#1`。目标和主机 triplet 均指定 `x64-linux-dynamic`，不改写 Qt 5 安装，也不将历史基线放入公共构建入口。
-   **隔离构建**：两个 Qt 环境使用各自的 CMake 构建目录、缓存和运行时库、插件搜索路径。Debug、Release 可在同一套件的多配置构建目录内分别构建。

使用 Linux 侧的编译器、Qt 开发套件和构建工具，构建目录与 Windows 隔离。通过 WSL 互操作启动的 Windows 程序不计入 Linux 验收结果。

[早期工具链探测](../validation/experiments.md#工具链探测)保留当时的候选版本和预演结果。[首期联合验收](../validation/first-milestone.md)记录实际覆盖的套件。后续发布事项见[工程待办](../roadmap/open-questions.md#工程与发布)。
