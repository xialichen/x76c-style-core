# 工程命名与源码布局

[架构基线](../X76C-StyleCore.md) · [构建与平台](build-and-platforms.md) · [代码风格](../coding-style.md) · [构建验收](../validation/build.md)

首期已经提供核心库和可选的 Widgets 库。下列目录只列出与公共边界有关的部分，完整构建和安装包消费见[联合验收](../validation/first-milestone.md)。

## 工程与公开接口命名

仓库 `x76c-style-core` 的展示名为 **X76C StyleCore**，CMake 项目与包统一命名为 `X76CStyleCore`。使用者通过 `X76C::` 前缀引用公开目标（[ADR 0090](../adr/0090-project-and-backend-naming.md)）。

| 物理库 | 内部目标 | `EXPORT_NAME` | 公开目标 | 包入口 |
| --- | --- | --- | --- | --- |
| 核心 | `X76CStyleCore` | `StyleCore` | `X76C::StyleCore` | 默认提供 |
| Widgets | `X76CStyleWidgets` | `StyleWidgets` | `X76C::StyleWidgets` | `COMPONENTS Widgets` |

源码树通过 `ALIAS` 提供公开目标。安装时导出实际目标，用 `EXPORT_NAME` 和 `NAMESPACE X76C::` 得到相同的公开名称，不导出别名本身。内部目标名不作为消费接口。

| 接口归属 | C++ 命名空间 | 公共头文件前缀 | 包含示例 |
| --- | --- | --- | --- |
| 核心 | `x76c::style` | `x76c/style/` | `#include <x76c/style/ThemeContext.h>` |
| Widgets 专用 | `x76c::style::widgets` | `x76c/style/widgets/` | `#include <x76c/style/widgets/PaletteApplication.h>` |

核心的 C++ 命名空间和公共包含路径不增加 `core` 层。后端专用接口使用对应的子命名空间和子目录。示例头文件在源码和安装包中使用相同的相对路径。类型名及对应文件采用[代码风格规范](../coding-style.md)中的 PascalCase。

日志类别以 `x76c.style` 为根，按运行记录需要细分为 `x76c.style.core`、`x76c.style.tokens`、`x76c.style.theme`、`x76c.style.widgets` 或 `x76c.style.widgets.registry` 等，不要求每个内部模块单设类别。

## 按物理库组织源码

按物理库划分源码根目录，在各库内部再按职责组织实现（[ADR 0093](../adr/0093-per-library-source-roots.md)）。根 `CMakeLists.txt` 负责项目配置、公共构建选项和子目录组织。每个库的 `CMakeLists.txt` 负责自己的目标、依赖、源码列表、头文件可见性及安装导出规则。关闭 Widgets 时不进入 `src/widgets/`。

```text
x76c-style-core/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
├── src/
│   ├── core/
│   │   ├── CMakeLists.txt
│   │   ├── include/x76c/style/
│   │   ├── diagnostics/
│   │   ├── palette/
│   │   ├── theme/
│   │   ├── tokens/
│   │   └── types/
│   └── widgets/
│       ├── CMakeLists.txt
│       ├── include/x76c/style/widgets/
│       └── PalettePreflight.cpp
├── examples/
├── tests/
│   ├── core/
│   ├── widgets/
│   └── integration/
├── tools/qt65-linux/
└── docs/
```

| 公开目标 | 源码树中的公共头文件根目录 | 相对于该根目录和安装头文件目录的路径示例 |
| --- | --- | --- |
| `X76C::StyleCore` | `src/core/include/` | `x76c/style/ThemeContext.h` |
| `X76C::StyleWidgets` | `src/widgets/include/` | `x76c/style/widgets/PaletteApplication.h` |

构建时各库仅公开自己的头文件根目录。Widgets 通过对核心目标的公开链接依赖取得核心头文件，不手工添加核心源码路径；核心不引入 Widgets 的头文件目录。私有头文件放在各库的公共 `include/` 之外，不向消费方传递，也不安装。

安装时保留表中的相对路径。仅安装核心时不安装 Widgets 头文件；完整安装时两套公共头文件共用安装前缀下的 `include/`，使用者无须在包含路径中写出 `src/` 或物理库名。

示例和测试分别集中在根目录的 `examples/` 与 `tests/`，按实际依赖选择构建。`tests/integration/` 下的宿主由外部单独配置。[历史 Qt 清单](../../tools/qt65-linux/)只供维护者在独立前缀中复现环境，不参与根工程的依赖解析。不为[逻辑职责](../architecture/overview.md#职责分工)预建空目录、占位类或独立目标。

具体样式引擎可作为独立库或 Qt 插件。需要同步主题状态的插件应显式共享同一份 ThemeContext，避免静态链接后各自创建了本应共享的上下文。独立预览等场景则可以有意隔离上下文，无须全局管理器。
