# 0.1.0 发行说明与附件回读演练

**本页是首发前演练模板，不是当前发行状态。** 实际交付见 [0.1.0 — Developer Preview](https://github.com/xialichen/x76c-style-core/releases/tag/v0.1.0)。 在[发行候选清单](release-candidate.md)之外，按[维护工具说明](../../tools/release/README.md)从一个明确提交试制。保留输出目录中的 `manifest.json` 和 `assets/`，把三件附件复制到另一个空目录模拟下载。以下步骤不需要向平台写入任何数据。

## 发行说明模板

只将下面的文本复制到交付树外。用留存记录填写四个占位符，不把本地绝对路径、私有工单或内部记录写入公开文案。演练中标明试制，不虚构发行日期、获取链接或补验结果。最终标题、版本和每项承诺都须对照[变更记录](../../CHANGELOG.md)人工核对。

```markdown
# X76C StyleCore 0.1.0 — Developer Preview

待审草案，尚未发行。兼容系列 0.1，预定附注标签 v0.1.0，完整提交：{提交}。

面向 Qt 应用与独立样式库开发者。可查询和比较主题快照、提交独立主题状态；可选 Widgets 后端按单次授权换色。样式决定是否采用状态，库不指定视觉风格。尚不提供完整主题管理器、文件仓库或插件发现。

首发只提供源码，不提供预编译 SDK，不捆绑 Qt。项目采用 MIT；保留 LICENSE，调试可视化文件另见 THIRD_PARTY_NOTICES.md。

发行后可固定 v0.1.0，或取得维护者上传的 x76c-style-core-0.1.0-source.zip、x76c-style-core-0.1.0-source.tar.gz 及 SHA256SUMS。校验实际压缩文件，任选一种解压进入 x76c-style-core-0.1.0/。平台自动源码下载项不使用这份清单。

准备 C++17 和匹配的 Qt 5.15 或 Qt 6.5 起的 Qt 6。按 docs/engineering/source-quickstart.md 嵌入源码或自行安装；仅核心使用 X76C::StyleCore，需要单次换色才请求 Widgets。用 EXACT 固定 0.1.0，不带 EXACT 可接受同系列兼容修订。升级时配套更换头文件和库，重建受影响的应用、样式库和插件，不保证跨版本 ABI。

实际验证：{实际验证}
待验与已知限制：{待验与限制}
可复查依据：{证据}
```

## 下载者核对

在三件附件所在目录运行。两种命令都按**预期文件名**重新生成两个摘要，不仅检查清单中已经列出的项。与 `SHA256SUMS` 完全一致才继续。

Linux（Bash、GNU coreutils、cmp）：

```sh
set -o pipefail
sha256sum x76c-style-core-0.1.0-source.zip x76c-style-core-0.1.0-source.tar.gz | cmp - SHA256SUMS
```

Windows（PowerShell）：

```powershell
$ErrorActionPreference = 'Stop'
$lines = foreach ($ext in 'zip', 'tar.gz') {
    $name = "x76c-style-core-0.1.0-source.$ext"
    $hash = (Get-FileHash -LiteralPath $name -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $name`n"
}
if (($lines -join '') -cne (Get-Content -LiteralPath SHA256SUMS -Raw -Encoding ASCII)) {
    throw 'SHA256SUMS mismatch'
}
```

Linux 可用 `tar -xzf x76c-style-core-0.1.0-source.tar.gz`；Windows 可用 `Expand-Archive x76c-style-core-0.1.0-source.zip -DestinationPath .`，使用空的解压目标。没有源码包时，正式发行后也可在已有仓库中使用 `git switch --detach v0.1.0`，对照完整提交，不把分支最新位置当作固定版本。按[两种接入](../engineering/source-quickstart.md)构建，维护者另核对[安装许可](build.md#安装许可)。

## 维护者逐项复核

1. 对照指定提交和三件原件。把模拟下载目录作为 `DOWNLOAD`，执行[独立原件比较](../../tools/release/README.md#校验附件与原件)。替换一个包并重写下载清单时，内部一致也必须被原件比较拒绝。不能拿下载目录本身当原件。
2. 分别核对源码的 `LICENSE`、第三方声明与调试文件，以及仅核心和完整安装的项目许可。将说明与候选当时的 `Unreleased`（发布后为 `0.1.0` 条目）的版本、系列、许可、交付范围和限制逐项对照。临时改错一项，应指出具体差异并停止；不要修改已经固定的候选。
3. 核对[实际环境要求](../engineering/platform-support.md#已有证据和首发门槛)。填写每套系统、编译器、Qt 补丁、配置、实际结果和依据。故意拿掉一套必需环境的证据，保留“待验”，不得据支持政策或历史记录标为通过。
4. 即使上述检查通过也不自动批准。仓库公开由所有者决定；保护设置和最终发行须另获授权。首发计划为普通 GitHub Release、Latest、非 Pre-release。**本地演练到此结束。** 获批后的线上草稿仍须重新下载三件附件与原件核对；发行后才按[正式源码包与校验](../engineering/versioning.md#正式源码包与校验)核验平台保护及发行证明。SHA-256 一致不证明来源。
