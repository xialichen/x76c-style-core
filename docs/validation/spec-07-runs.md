# SPEC-07 逐票验证

使用 C++17，Windows x64（MSVC 19.44，Qt 5.15.2 / 6.5.3）与 Ubuntu WSL2 x64（GCC 13.3，Qt 5.15.16 / 6.5.3）各测 Debug 和 Release。下文的 CTest 数量是各套完整开发预设在该次验收时每个配置的执行数，另列的独立运行不计入该数。套件和预设见[构建验收](build.md)，行为基线见[编号场景](scenarios.md)。

## 仅核心的独立消费

每项用公开头和相应测试的同一份源码验证。在仓库外仅复制测试源文件，并单独放一个只包含对应公开头的翻译单元。按[核心安装包消费](build.md#tokenid-安装包消费)迁移安装目录，使用没有 Widgets 头文件、库和 CMake 模块的 Qt 套件。用 `find_package(X76CStyleCore CONFIG REQUIRED)` 只链接 `X76C::StyleCore`。四套环境各按动态、静态两种方式安装并分别运行 Debug、Release；检查构建命令以及 `dumpbin /dependents` 或 `ldd` 输出。Linux 运行时移除 `DISPLAY` 与 `WAYLAND_DISPLAY`。

### #107 · 局部要求（ADOPT-22、24）

- [ConsumerCheck.LocalRequirements](../../tests/core/ConsumerCheckTest.cpp)：两个消费者共用仅有颜色的快照，只有要求宽度的一方缺值。无契约快照同时缺少文字色、宽度为时长，正反顺序均报告两类问题；修正并重新检查不改写原诊断。另验同名但不同身份的自定义类型及原生整数不能冒充预期设计类型，释放输入快照后仍可区分原生浮点和第三方类型。
- 完整预设：Qt 5 每配置 66/66，Qt 6 每配置 65/65，共 524 次通过。`ConsumerCheck.h` 独立编译，迁移核心包 16/16，通过且不依赖 Widgets。
