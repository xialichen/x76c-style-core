# 从解压源码接入 0.1.0

[获取正式源码包](https://github.com/xialichen/x76c-style-core/releases/tag/v0.1.0) · [开发者手册](../guide/README.md)

取得源码与工具链后，无需 Git 历史、工单权限或网络。将 ZIP **或** tar.gz 解压到空目录，进入 `x76c-style-core-0.1.0/`。如果两种都试，每次换新的源码和构建目录。使用前请先[核验附件](versioning.md#正式源码包与校验)。首发提供源码，不含 Qt、编译器或预编译 SDK。

- 准备支持 C++17 的编译器、CMake 和匹配的动态 Qt。Qt 5.15 和 Qt 6.5 起的 Qt 6 分开构建。普通接入以 CMake 3.16 为兼容目标，若 Qt 或平台要求更高版本则从其要求。无需启用开发预设、vcpkg、特定生成器或 IDE。
- 以下 Bash 命令在解压根目录运行。将 `QT_PREFIX` 设为一套 Qt 的绝对安装前缀，`WORK` 设为源码树外未使用的绝对目录。使用匹配的编译器、运行库和平台插件。Linux 非系统 Qt 的库目录须能通过 `LD_LIBRARY_PATH` 找到；Windows 在配置好编译器的终端中，把 Qt 的 `bin` 加入 `PATH`，运行安装包宿主前再把迁移前缀的 `bin` 加入 `PATH`。插件不在默认位置时设置 `QT_PLUGIN_PATH`。

## 嵌入源码，查询两个主题快照

[路径 A 的独立宿主](../../tests/integration/ThemeSnapshotHost/CMakeLists.txt)调用 `add_subdirectory()`，只链接 `X76C::StyleCore`，需要 Qt Core、Gui，不需要 Widgets 或显示服务。默认只构建核心动态库，示例、测试及 Widgets 后端均关闭。以下测试来自宿主本身。

```sh
cmake -S tests/integration/ThemeSnapshotHost -B "${WORK:?}/snapshot" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}"
cmake --build "$WORK/snapshot" --config Release
(cd "$WORK/snapshot" && ctest -C Release -V)
```

确认 `ThemeSnapshot.SourceHost` 通过。`accent` 从蓝变紫时，引用它的 `button.background` 也标记为 `Modified`。后来等值改绑只改变定义，不产生设计值差异。自己的工程可以从[完整最小程序](../guide/README.md#用一个引用读取主题值)开始，或按[创建标识](../guide/tokens.md#创建第一个-token-标识)接入，查询方法见[快照差异](../guide/snapshots.md#直接比较就绪快照)。

## 自行安装，移动前缀，再给已有应用换色

此例另需 Qt Widgets 和真实图形会话。`X76C_STYLECORE_BUILD_WIDGETS=ON` 同时构建可选后端；若想把两个库都改成静态，在**建库**阶段另加 `-DX76C_STYLECORE_BUILD_SHARED=OFF`，不要混用原有构建或安装目录。Qt 本身仍为动态库。

```sh
cmake -S . -B "${WORK:?}/library" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}" -DX76C_STYLECORE_BUILD_WIDGETS=ON \
    -DCMAKE_INSTALL_PREFIX="$WORK/original"
cmake --build "$WORK/library" --config Release
cmake --install "$WORK/library" --config Release
cmake -E rename "$WORK/original" "$WORK/relocated"
cmake -S tests/integration/BusinessStyleHost -B "$WORK/business" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$WORK/relocated;$QT_PREFIX" -DBUSINESS_STYLE_HOST_USE_PACKAGE=ON \
    "-DHOST_VERSION_REQUEST=0.1.0;EXACT" -DHOST_EXPECT_VERSION=0.1.0
cmake --build "$WORK/business" --config Release
(cd "$WORK/business" && ctest -C Release -V)
```

`Selected 0.1.0` 应指向 `relocated` 下的配置文件。核对宿主实际加载的库来自同一安装和对应 Qt，不能来自另一套开发目录。`BusinessStyle.InstalledHost` 应通过；`B1-B5` 显示一次主题通知与独立的换色授权。命令中的 `HOST_*` 等是[测试宿主](../../tests/integration/BusinessStyleHost/CMakeLists.txt)参数。自己的工程只需：

```cmake
find_package(X76CStyleCore 0.1.0 EXACT CONFIG REQUIRED COMPONENTS Widgets)
target_link_libraries(MyApp PRIVATE X76C::StyleWidgets)
```

后端传递核心。版本不符时先核对实际选中的前缀；缺少 `Widgets` 组件时用完整构建重新安装；若提示缺 Qt Widgets，则安装匹配的 Qt 模块。只需要核心时去掉 `COMPONENTS Widgets`，改链 `X76C::StyleCore`。不带 `EXACT` 的 `0.1.0` 接受同系列兼容修订，不带版本则不锁定系列。[升级时重建受影响的宿主、样式库和插件](preview-compatibility.md#二进制与组件配套)。

## 继续阅读

[三条路径](../validation/first-milestone.md#三条路径分别证明什么)是业务示例，不是公共样式库。与 A、B 不同，[路径 C 独立宿主](../../tests/integration/StylePreviewHost/CMakeLists.txt)自己使用 Qt Widgets，但无需 `X76C::StyleWidgets`。[FirstJoint](../../tests/integration/FirstJoint/README.md) 使用完整安装包做组合回归。首期没有完整主题管理器、文件仓库或插件发现。详见[公共契约](public-contract.md)、[变更与限制](../../CHANGELOG.md)及[平台范围](platform-support.md)。工单链接仅供追溯。
