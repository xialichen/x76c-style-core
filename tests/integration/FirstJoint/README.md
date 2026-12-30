# FirstJoint · 八份规格的安装包组合回归

在同一个窗口应用中，提交主题、样式采用和换色授权可以得到三个不同的结果。这个工程用一次连续操作复验它们的边界。它只链接已安装的 `X76C::StyleWidgets`，不加入根工程，也不替代[路径 A、B、C 的独立验收](../../../docs/validation/first-milestone.md)。

## 运行

在仓库根目录执行。示例使用 Bash、CMake 3.25+、Ninja Multi-Config 和已经配置好工具链的图形会话。`QT_PREFIX` 指向一套 Qt 5.15 或 Qt 6.5 的 CMake 搜索前缀。切换 Qt 主版本时换用新的目录。用 Windows 原生窗口或 Linux 桌面（包括 WSLg），不要用 offscreen 代替实际绘制。

```sh
root=$(mktemp -d)
cfg=Release
cmake -S . -B "$root/lib" -G 'Ninja Multi-Config' \
    -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}" -DX76C_STYLECORE_BUILD_WIDGETS=ON
cmake --build "$root/lib" --config "$cfg"
cmake --install "$root/lib" --config "$cfg" --prefix "$root/original"
mv "$root/original" "$root/relocated"
cmake -S tests/integration/FirstJoint -B "$root/app" -G 'Ninja Multi-Config' \
    -DCMAKE_PREFIX_PATH="$root/relocated;$QT_PREFIX" -DCMAKE_CXX_STANDARD=17
cmake --build "$root/app" --config "$cfg"
```

运行前把迁移前缀的 `bin` 加入 Windows `PATH` 或把 `lib` 加入 Linux `LD_LIBRARY_PATH`，同时确保能找到所选配置的 Qt 动态库和平台插件。若工具链使用其他安装目录，按实际布局调整。Linux 示例：

```sh
LD_LIBRARY_PATH="$root/relocated/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    ctest --test-dir "$root/app" -C "$cfg" -V --no-tests=error
```

另用 `cfg=Debug` 在新目录执行。已有完整安装包可直接从消费端配置开始。需要证明不依赖库源码时，只复制本目录、[路径 C 的样式源码](../../../examples/StylePreviewHost/)和[路径 B 的画刷比较头](../../../examples/BusinessStyleHost/PaletteChecks.h)，保留三者的相对目录关系。反例：给全新的消费目录指定仅核心安装包的 `X76CStyleCore_DIR`，配置必须明确报告缺少 `Widgets`，不能将缺工具或缺 Qt 的错误算作通过。

## 判定

`FirstJoint.AllEight` 在 Debug 和 Release 均执行断言。按顺序检查：

1. `brand.primary` 从蓝改绿，`color.accent` 引用跟随。一次补丁把品牌改紫并撤掉 `border.width`；已提交版本 2，填充为紫，描边缺宽度而保留版本 1 的绿色，应用选区仍为橙色。
2. 对同一快照依次不授权、授权、再不授权，结果为 `Rejected / Applied / Rejected`。只有 `Active / Highlight` 改紫。提交记录中的纹理按像素等内容比较，另查实际应用调色板、字体和两种样式的呈现。换色不提交主题。
3. 只补回宽度 4，版本 3 恢复紫色描边，留白为 10。等值改绑改变定义但不增版；非法草稿不交付快照。最初的蓝色快照仍可读。
4. 切换前后都检查菜单是否真正委托给独立实例（含高度 37 的对照）。放弃代理后，应用样式仍在，代理和基础实例各析构一次；版本和实际变更通知数都为 3。
