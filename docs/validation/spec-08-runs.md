# SPEC-08 · 代理样式基础实例交付

[父规格 #8](https://github.com/xialichen/x76c-style-core/issues/8) · [BASE 场景](scenarios.md#基础样式供应与交接) · [开发预设与环境](build.md) · [路径 C](../../examples/StylePreviewHost/)

逐票在 Windows x64（Qt 5.15.2、6.5.3）及 Linux x64 WSLg（Qt 5.15.16、6.5.3）以 C++17 构建 Debug、Release，运行完整开发预设。各票执行结果与审查基线见对应工单的验收评论。专项可用 CTest 的 `Widgets.SharedPreview`、`Widgets.PreviewCalls` 和 `Examples.X76CPathC` 复跑，需真实图形会话。前者执行[交接对照](../../tests/widgets/BaseDeliveryTest.cpp)，后两者分别核对全局写入调用和独立示例。

A 为已安装的业务样式 `MenuBase`，B 为独立基础实例，P 为安装前描边代理。交付时只移动有权转交的独占句柄。报告记录操作结束时的事实，不随候选去留而改写；取得候选不表示已满足首绘条件，也不授予安装或改色权限。

### #134 · 独立实例和遗漏输入（BASE-09、14、25、30～31、39）

直接交付新建和提前持有的紧凑实例，不进行注册或名称查询。两次都由原 B 实际处理菜单并返回 24，A 仍返回 32。没有主题时 P 尚未就绪；分别观测到 P、B 各销毁一次，非拥有式观察失效。遗漏 B 时描边构造次数不增加，报告 `MissingBase`，未取得合格实例、未接管、未交付候选。每段操作都检查原外观和 A 的身份。
