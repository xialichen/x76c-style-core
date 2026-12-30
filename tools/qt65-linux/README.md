# Linux x64 · 独立的 Qt 6.5 维护环境

用于复现 [ADR 0087](../../docs/adr/0087-linux-gcc-isolated-dynamic-qt.md) 的最低次版本验证，不是消费方依赖。根工程不读取此清单。Qt 5 继续使用原有的 `qt5-base:x64-linux-dynamic`；这里的 `qtbase 6.5.3#1` 另装，目标和主机均为 `x64-linux-dynamic`。不要在两个环境之间共用 CMake 缓存或混用插件。

## 准备

在仓库根目录使用 Linux Bash。需要可访问历史 Git 对象的 vcpkg、GCC、CMake 3.25+、Ninja、pkg-config、可用的 X11 图形会话（WSLg 使用 `xcb`）和本机开发依赖。历史 [qtbase 端口](https://github.com/microsoft/vcpkg/blob/830f86fb309ad7167468a433a890b7415fbb90a5/ports/qtbase/portfile.cmake) 还会查找系统的 XCB、X11、GL、XRender、Xi、xkbcommon 及 xkbcommon-x11 等开发包。清单不是完整的操作系统镜像。此次用 vcpkg 检出 `984f9232b2`，版本解析以 [vcpkg.json](vcpkg.json) 的 `builtin-baseline` 为准。

```sh
set -eu
: "${VCPKG_ROOT:?请指向已引导的 vcpkg 检出目录}"
export VCPKG_ROOT
work=$(mktemp -d)
# 选用专属的持久目录，不指向已有 Qt 5 前缀。临时路径不要含空格。
store="$HOME/.local/share/x76c-style-core/adr0087-qt653"
mkdir -p "$work/qt" "$store"
cp tools/qt65-linux/vcpkg.json "$work/qt/"
overlay=()
```

### 仅在缺少按键常量时

Ubuntu 24.04 的 `libxkbcommon-dev 1.6.0` 缺少 Qt 6.5.3 的 `qxkbcommon.cpp` 使用的 `XKB_KEY_dead_lowline`、`dead_aboveverticalline`、`dead_belowverticalline` 和 `dead_longsolidusoverlay` 四个常量。若本机开发头已提供它们，跳过以下步骤。

使用同一基线的 [libxkbcommon 端口](https://github.com/microsoft/vcpkg/blob/830f86fb309ad7167468a433a890b7415fbb90a5/ports/libxkbcommon/portfile.cmake) 锁定的上游 1.4.1 归档。校验后只提取定义常量的头文件，临时 triplet 仅为 `qtbase` 增加搜索目录。不安装其他版本的 xkbcommon 库，不修改系统、Qt 源文件或 vcpkg 检出。只在这个临时目录中使用覆盖配置。

```sh
ref=57af9cb71f19f37394399b549f7cb7b0d9fe3988
hash=0f1ecdf12c3cc6ff547a9cf42aa8ce1c63acbf2f6fb766899e5e8dbda401e25dd8137c2f59a04dadd445b4873bb80b8ae8b23f88140e5a318186c308a65921f5
mkdir -p "$work/xkb/include/xkbcommon" "$work/triplets"
curl -fLsS "https://codeload.github.com/xkbcommon/libxkbcommon/tar.gz/$ref" -o "$work/xkb.tar.gz"
printf '%s  %s\n' "$hash" "$work/xkb.tar.gz" | sha512sum --check -
tar -xOzf "$work/xkb.tar.gz" "libxkbcommon-$ref/include/xkbcommon/xkbcommon-keysyms.h" \
    > "$work/xkb/include/xkbcommon/xkbcommon-keysyms.h"
cat > "$work/triplets/x64-linux-dynamic.cmake" <<'TRIPLET'
include("$ENV{VCPKG_ROOT}/triplets/community/x64-linux-dynamic.cmake")
if(PORT STREQUAL "qtbase")
    set(VCPKG_C_FLAGS "-I${CMAKE_CURRENT_LIST_DIR}/../xkb/include")
    set(VCPKG_CXX_FLAGS "${VCPKG_C_FLAGS}")
endif()
TRIPLET
overlay=("--overlay-triplets=$work/triplets")
```

## 安装维护套件

```sh
(
    cd "$work/qt"
    "$VCPKG_ROOT/vcpkg" install "${overlay[@]}" \
        --triplet=x64-linux-dynamic --host-triplet=x64-linux-dynamic \
        --x-buildtrees-root="$work/bt" --x-packages-root="$work/pk" \
        --x-install-root="$store/installed"
)
qt="$store/installed/x64-linux-dynamic"
```

## 从该前缀构建和复跑

仍在仓库根目录执行。此处直接使用已装好的 Qt，不启用 vcpkg 自动安装。该最小清单不启用 Fontconfig；把 `QT_QPA_FONTDIR` 指向有实际字体文件的目录。运行时变量只作用于子进程，不污染原 Qt 5 环境。重新验证时使用新的构建目录。

```sh
(
    unset Qt5_DIR Qt6_DIR QTDIR QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH
    export LD_LIBRARY_PATH="$qt/lib"
    cmake --preset development -B "$work/core" \
        -DCMAKE_PREFIX_PATH="$qt" -DQT_DEFAULT_MAJOR_VERSION=6 \
        -DCMAKE_CXX_STANDARD=17 -DCMAKE_CXX_EXTENSIONS=OFF
    for cfg in Debug Release; do
        cmake --build "$work/core" --config "$cfg" --parallel 4
        cmake --install "$work/core" --config "$cfg" --prefix "$work/original-$cfg"
        moved="$work/moved-$cfg"
        mv "$work/original-$cfg" "$moved"
        cmake -S tests/integration/FirstJoint -B "$work/app-$cfg" -G 'Ninja Multi-Config' \
            -DCMAKE_PREFIX_PATH="$moved;$qt" -DCMAKE_CXX_STANDARD=17
        cmake --build "$work/app-$cfg" --config "$cfg" --parallel 4
        (
            run="$qt"
            if [[ $cfg = Debug ]]; then run="$qt/debug"; fi
            export QT_PLUGIN_PATH="$run/Qt6/plugins" QT_QPA_PLATFORM=xcb
            export QT_QPA_FONTDIR=/usr/share/fonts/truetype/dejavu
            export LD_LIBRARY_PATH="$run/lib"
            ctest --test-dir "$work/core" -C "$cfg" --no-tests=error --output-on-failure
            export LD_LIBRARY_PATH="$moved/lib:$run/lib"
            ctest --test-dir "$work/app-$cfg" -C "$cfg" --no-tests=error -V
        )
    done
)
```

## 复现结果与限制

- Ubuntu 24.04 WSL2、GCC 13.3、CMake 3.28.3、Ninja Multi-Config。使用上述按键头兼容步骤；14 个包安装完成。Qt 6.5.3 的 Core、Gui、Widgets、Test 动态库、`moc` 和 `xcb` 来自该专用前缀，运行时 `libxkbcommon` 仍使用系统版本。清单供开发、回归使用，不将历史 Qt 补丁版本推荐为产品部署版本。
- [首期源码基线](../../docs/validation/first-milestone.md)的完整开发预设 Debug、Release 分别通过 **71/71**，迁移后的完整安装包各通过 **1/1** [FirstJoint](../../tests/integration/FirstJoint/)。两种配置分别按 Qt 5.15.16 → 此 Qt 6.5.3 → Qt 5.15.16 运行 A、B、C 和 FirstJoint。24 次独立运行逐次核对实际加载模块，图形程序均使用匹配的 `xcb`；路径 A 不加载 Widgets。回切时要用每个主版本自己的构建目录、动态库和插件，不仅是改 `PATH`。
- vcpkg 对历史端口的 `pcre2-config` 和 `Qt6*.pc` 提示包含绝对路径。维护前缀在原地使用，不将其整体搬迁或作为项目发布物。上面迁移的是 **StyleCore 的 CMake 安装包**，不是 Qt 或 vcpkg 安装树。
