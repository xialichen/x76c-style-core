# 发行维护工具

只用于本地准备和核对，普通 CMake 构建、安装及消费不需要这些工具。以下从仓库根目录运行，需要 Git、Python 3.10+ 标准库。用 `python3 tools/release/test_release.py -v` 在一次性仓库复跑对照。

## 核对交付范围

明确提供已经审阅的完整小写提交标识 `COMMIT`，`OUT` 是仓库外尚不存在的目录。不要用当前分支、标签或短号代替。此处的试制不代表选定或批准[发行候选](../../docs/validation/release-candidate.md)。

```sh
python3 tools/release/source.py export "$COMMIT" "$OUT"
python3 tools/release/source.py check "$COMMIT" "$OUT"
```

`source/` 是可独立使用的源码树，`manifest.json` 是留在树外的提交与逐文件 SHA-256 记录。复查会重读指定提交，核对清单、路径、类型、内容，而非仅比较两个目录的文件数。可从 `source/` 按[示例说明](../../README.md#运行示例)运行路径 A，构建目录另放，避免改动交付树。

首发范围是**所选提交的全部跟踪普通文件**，包括：

- 配置与工程文件（含隐藏文件、编辑器示例、提交内的 `AGENTS.md`），核心和可选后端；
- [项目许可](../../LICENSE)、[第三方声明](../../THIRD_PARTY_NOTICES.md)和两份原始调试可视化文件；
- 文档、示例、测试与维护工具。新出现的可执行文件、链接或子模块须先另行评审，当前工具拒绝导出。

不复制工作树、索引、Git 历史或外部依赖。**已提交的文件不会因为后来加入忽略规则就自动排除**。人工逐项检查清单和实际内容，尤其是配置示例、本机路径、调试文件来源和声明；遇到本机配置、构建结果、预编译 SDK、Qt 套件、私有记录或不应交付的资料时停止，修正后另选提交，不要手改导出树。敏感核对记录只留本地。导出不会判断权属或完成[公开前核对](../../docs/roadmap/first-release.md#v6--开源许可与公开审查)。

## 制作两种源码包

`TRIAL` 是另一个尚不存在的外部目录。按指定提交的根工程版本校验目标版本；在临时目录完成检查后才交付结果。不同尝试使用不同目录，不能将上一次的包当作本轮结果。

```sh
python3 tools/release/archives.py build "$COMMIT" 0.1.0 "$TRIAL"
python3 tools/release/archives.py check "$COMMIT" 0.1.0 "$TRIAL"
```

`assets/` 中的 ZIP 和 tar.gz 解压后均为 `x76c-style-core-0.1.0/`。检查针对各自独立的解压内容：先与指定提交的路径、种类、文件字节比对，再互相比较。外层 `manifest.json` 不入包，不要求两种压缩器或重复运行的压缩字节相同。另从实际解压目录构建，核对 `CMakeCache.txt` 的 `CMAKE_PROJECT_VERSION`；这一步不由制包程序执行。

## 校验附件与原件

制包时在 `assets/` 内写出 `SHA256SUMS`：ZIP、tar.gz 各一行，按此顺序使用小写摘要、两个空格、文件名和 LF。外部 `manifest.json` 同时记录三件附件的摘要，与提交一起留存。保留这份独立原件，回读时不要重新制包。

下载者可单独携带来自可信位置的 `verify.py`，无需 Git 或源码树。`DOWNLOAD` 为下载三件套的目录。第一条只核实清单与两份压缩包；维护者还应对照独立留存的原件执行第二条：

```sh
python3 tools/release/verify.py 0.1.0 "$DOWNLOAD"
python3 tools/release/verify.py 0.1.0 "$DOWNLOAD" --originals "$TRIAL/assets"
```

检查按约定的版本、文件名和两条记录进行。不能只执行下载清单列出的项目，否则漏掉一条记录也可能成功。压缩字节变化后旧清单不再适用；两个包和清单一起被换掉，内部仍可能一致。来源核对另见[正式源码包与校验](../../docs/engineering/versioning.md#正式源码包与校验)，不能用 SHA-256 代替发行证明。
