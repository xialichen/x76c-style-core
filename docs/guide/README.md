# StyleCore 开发者手册

[项目首页](../../README.md) · [源码与安装包接入](../engineering/source-quickstart.md) · [公共契约](../engineering/public-contract.md) · [兼容与升级](../engineering/preview-compatibility.md)

只想试跑已有工程？从[路径 A](../../README.md#运行示例)开始。要把它用于自己的应用，可以先运行[完整程序](#用一个引用读取主题值)。各章中的局部片段按所在章节的前置条件使用，不必按目录顺序全部接入。

## 按需接入

| 目标 | 使用入口 |
| --- | --- |
| 定义 Token 和诊断 | [创建标识](tokens.md#创建第一个-token-标识) · [解析](../design/token-id.md#tokenid-的动态解析入口) · [比较与哈希](../design/token-id.md#tokenid-的比较与哈希) · [创建和读取诊断](../design/diagnostics.md#创建与只读访问) · [诊断参数](tokens.md#提交一条诊断的参数) · [`Result<T>`](../design/operation-results.md#单值结果与适用边界) |
| 读取与扩展设计值 | [sRGB 颜色](tokens.md#读取和比较-srgb-颜色) · [逻辑尺寸](tokens.md#读取和比较逻辑尺寸) · [毫秒时长](tokens.md#读取和比较毫秒时长) · [查找内置类型](tokens.md#查找内置设计类型) · [注册自定义类型](tokens.md#注册自定义设计类型) |
| 实现自定义类型策略 | [局部检查](tokens.md#检查自定义类型的局部字面输入) · [完整解析](tokens.md#解析完整字面值) · [专用合并](tokens.md#组合自定义类型的原始输入) |
| 编辑与检查主题 | [定义与主题层](definitions.md#在内存中创建和读取主题定义与主题层) · [补丁](definitions.md#用补丁编辑原始定义或层) · [组合](definitions.md#按指定层序组合主题) · [准备](snapshots.md#独立准备主题) · [快照差异](snapshots.md#直接比较就绪快照) |
| 运行主题和接入样式 | [独立上下文](runtime.md#创建独立主题上下文) · [提交与通知](runtime.md#提交配色和接收变更) · [消费者局部要求](runtime.md#检查消费者局部要求) · [调色板候选](palette.md#预览调色板换色) |
| 可选的 Widgets 后端 | [预检](palette.md#预检应用换色请求) · [单次应用](palette.md#单次应用调色板) · [协调主题提交与换色](palette.md#协调主题提交与换色) |

## 用一个引用读取主题值

把解压得到的 StyleCore 根目录放到 `third_party/x76c-style-core/`（目录内直接包含根 `CMakeLists.txt`）。在自己的空工程中创建以下两个文件。只需要动态 Qt 的 Core、Gui，不需要应用对象、显示服务或主题上下文。

`CMakeLists.txt`：

```cmake
cmake_minimum_required(VERSION 3.16)
project(ReadTheme LANGUAGES CXX)
add_subdirectory(third_party/x76c-style-core)
add_executable(ReadTheme main.cpp)
target_link_libraries(ReadTheme PRIVATE X76C::StyleCore)
```

`main.cpp`：

```cpp
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>

#include <cstdio>
#include <optional>

int main()
{
    using namespace x76c::style;
    const TokenId spacing = X76C_TOKEN_ID("spacing.small");
    const TokenId radius = X76C_TOKEN_ID("button.radius");
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{spacing, TokenDefinition::literal(6)}, {radius, TokenDefinition::reference(spacing)}});
    if (!result.succeeded())
    {
        return 1;
    }
    const std::optional<int> value = result.snapshot()->nativeValue<int>(radius);
    if (!value)
    {
        return 2;
    }
    std::printf("button.radius = %d\n", *value);
    return 0;
}
```

在已配置好 Qt 和编译器的终端中运行（以下使用单配置 Ninja）。如果 Qt 不在默认搜索路径，配置时增加 `-DCMAKE_PREFIX_PATH=<Qt 的安装前缀>`。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/ReadTheme
```

Windows 下把 `build/third_party/x76c-style-core/src/core` 和所选 Qt 的 `bin` 加到 `PATH`，运行 `build\ReadTheme.exe`。如果已[安装到独立前缀](../engineering/source-quickstart.md#自行安装移动前缀再给已有应用换色)，将 `add_subdirectory(...)` 换成 `find_package(X76CStyleCore 0.1.0 EXACT CONFIG REQUIRED)`，给 CMake 补充安装前缀，运行时改用该前缀的动态库。

应输出 `button.radius = 6`。把字面值改成 `8`，重新构建后引用也会读到 `8`。只删除 `{spacing, TokenDefinition::literal(8)}` 这一项、保留引用，准备会失败，退出码为 `1`，可用 `result.diagnostics()` 查看[缺失目标](../design/diagnostics.md#缺失引用目标)。这里的 `6` 是原生 `int`，不会被自动解释成[逻辑尺寸](tokens.md#读取和比较逻辑尺寸)。
