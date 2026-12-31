# 主题运行时与样式接入

[开发者手册](README.md) · [快速接入](../engineering/source-quickstart.md) · [下一章：调色板预览与单次应用](palette.md) · [路径 C 的完整样式](../../examples/StylePreviewHost/)

## 创建独立主题上下文

在函数内用已就绪的 `ThemeSnapshot snapshot` 和明确的有效外观创建上下文（包含 `<x76c/style/ThemeContext.h>`，下例使用 `x76c::style` 命名空间）：

```cpp
ThemeContext context(ThemeState(snapshot, EffectiveAppearance::Light));
const ThemeState current = context.state();
const quint64 revision = context.revision(); // 本上下文从 0 开始
```

`current.snapshot()` 和 `current.appearance()` 分别返回快照和外观。合法空快照也必须显式提供；`Unspecified` 表示不声明明暗，不会自动检测或补入默认主题。可用同一快照创建多个上下文。调用方持有上下文并在其所属线程访问；状态副本可独立保留，相关设计类型实现须保持可用直至值清理完毕。见[初始状态验收](../validation/build.md#主题上下文的初始状态验收)。

## 提交配色和接收变更

在上述上下文所属线程提交另一份已就绪的 `ThemeSnapshot nextSnapshot`：

```cpp
const ThemeSubmissionResult result = context.submit(ThemeState(nextSnapshot, EffectiveAppearance::Light));
```

`result.status()` 区分 `Changed`、`Unchanged` 和 `Failed`。前两者通过 `confirmedRevision()` 给出本次确认的版本（包括 `0`）；失败时没有确认版本，`failure()` 给出原因。快照等值且外观相同时保留原快照和版本。消费者随后应用主题失败须另行报告，不会改写已确认的提交结果、回滚状态或再次发布变化。

准备失败时没有候选快照，不调用 `submit()`，也就没有提交结果。准备、枚举、查询或比较快照都不会改变已生效的状态。若提交时自定义类型的比较器抛出异常，`failure()` 返回 `ThemeSubmissionResult::Failure::InternalError`，原快照、外观和版本一起保留，不发出变更通知。

从开始比较到同步通知全部结束，再次向同一个上下文提交，即使提交的是当前状态，也会得到 `ThemeSubmissionResult::Failure::ReentrantSubmission`，没有确认版本。外层提交继续，内层请求不会自动重试；需要切换时请在外层返回后显式提交。同线程的回调仍可向空闲的其他上下文提交。

每次提交可使用按不同契约、无契约或在另一注册环境中准备的快照。上下文不沿用上次准备的必需项。同一 Token 的自定义类型即使完整类型标识相同，只要类型身份不同就记为 `Modified`，不调用双方比较器，也不转换为旧类型。

要清空所有项，请显式提交合法空快照，原有项全部记为 `Removed`。缺少快照无法构造候选状态，不能用来清空。再次提交等值空快照且外观不变时，不增版、不通知。

仅切换明暗时，可提交 `ThemeState(context.state().snapshot(), EffectiveAppearance::Dark)`。若同时传入另一份等值快照，外观变化也会让整份候选状态生效，Token 变更集为空。配色与外观同时改变也只增版、通知一次。`Unspecified` 不沿用原外观；背景色和普通 Token `system.appearance` 都不决定有效外观。

观察者可连接 `ThemeContext::sig_stateChanged`。仅真实变化在生效后发出一次 `ThemeStateChangePtr`，可直接或排队接收，无初始同步。用 `previousRevision()`、`currentRevision()` 核对版本，`state()`、`changes()` 和 `appearanceChanged()` 分别给出该次完整新状态、Token 变更集和外观变化标志。跨线程接收时只读通知，不回查上下文。见[提交与信号验收](../validation/build.md#主题提交与信号验收)。

若需要从一致的起点持续接收变化，在上下文所属线程调用 `subscribe()`。例如，`preview` 是一个 `QObject` 派生对象，`showState` 接收完整状态和版本，`applyChange` 接收不可变通知：

```cpp
ThemeSubscription subscription = context.subscribe(
    preview,
    [&preview](ThemeState state, quint64 revision) { preview.showState(state, revision); },
    [&preview](ThemeStateChangePtr change) { preview.applyChange(change); });
```

每份订阅先独立取得建立时的状态和版本，不增版、不广播，然后逐次接收真实变化。回调在 `preview` 所属线程执行，可能在 `subscribe()` 返回前进入，也可能排队；两者均须提供且不得抛出异常。接收方可按值保留数据。跨线程时由调用方保证建立期间双方存活、接收线程能处理事件。

订阅起点以已生效的版本为准。例如内部已提交到 `11`，无论在发布前还是在其他订阅处理 `10 → 11` 的同步回调中接入，新订阅都从 `11` 开始，首次变化是 `11 → 12`。不同订阅间没有固定的回调顺序。

如果在 `10` 发起请求、到 `11` 才执行 `subscribe()`，初始状态就是 `11`。若在 `10` 已建立订阅，接收线程到 `13` 才处理队列，即使首尾状态相同，也会依次进入初始 `10` 和三次变更的回调。保留的 `10 → 11` 通知仍描述 `11`，不是 `13`。顺序仅指同一份有效订阅进入回调的顺序，不约束回调启动的异步任务何时完成。

取消订阅、销毁句柄或上下文后，按值保留的初始状态及版本、完整通知和提交结果仍可按交付时的内容读取。完整通知持有新状态，须确保设计类型实现在相关值使用和清理期间可用。若只需 Token 差异，可单独保存 `change->changes()` 的返回值；它不延长快照、设计值或类型实现的生命周期。以上保证不延长只读借用的有效期。

接收通知不等于采用状态。例如，新快照移除了 `button.radius`，仍需要圆角的消费者可以保留先前的状态，另一方可以采用新状态。两者都收到这次变化，消费者的决定不影响已生效的上下文和提交结果。

句柄不拥有上下文或接收者，即使两者均已销毁，仍可安全取消或销毁句柄。上下文销毁时不会构造最终空状态、增版、发布主题变化或订阅终止事件，也不会替接收者选择回退主题。Qt 自身的 `QObject::destroyed` 通知不受影响。

保留可移动、不可复制的句柄。调用 `subscription.cancel()`、销毁句柄或任一端销毁后，这份订阅不再启动新回调。取消订阅或销毁句柄均可在任意线程执行，无须等待上下文所属线程处理清理任务。重复取消没有额外影响。即使初始同步或变更通知已入队，尚未开始的回调也会被拦截，其他订阅不受影响。同一接收者取消后改接另一个上下文或重新订阅原上下文，都从新订阅的初始状态开始，旧队列不会恢复交付。不同上下文的版本不能比较先后。回调可以取消自身；取消不打断也不等待已进入的回调，这些回调使用的资源仍须保持有效。直接连接的交接与断开仍遵循 Qt 语义。见[辅助订阅验收](../validation/build.md#主题辅助订阅验收)。

[ThemeRuntimeHost](../../tests/integration/ThemeRuntimeHost/) 演示应用如何自行调度：主线程准备蓝、绿两份快照，工作线程独立切换主界面与预览上下文。预览切回蓝色时已到版本 `2`，主界面仍为绿色、版本 `1`。主线程通过排队连接读取预览通知。

同一宿主还演示如何在预览切换期间取消慢速订阅。接收线程正在处理 `11 → 12` 时，预览已提交到 `13`。取消返回后，已进入的回调继续完成，不再启动 `12 → 13` 的回调。消费者须保持回调依赖有效，并自行管理已启动的异步任务。快端仍收到全部变化，慢端独立保留的 `10 → 11` 通知仍为绿色 `Light`。示例只用 `QCoreApplication`，不需要 Widgets 或主题管理器。见[源码与迁移包运行步骤](../validation/build.md#独立主题运行时宿主)。

已有 Widgets 应用可以自行安装业务样式、字体和配色。[BusinessStyleHost](../validation/build.md#独立业务样式宿主) 在未请求换色的分支只用核心准备、比较和提交快照。用户层把 `accent` 从蓝色改为紫色后，两份订阅各收到一次变更，应用选区仍为蓝色。提交不要求换色授权，也不产生后端结果。

## 检查消费者局部要求

[ConsumerCheck](../../src/core/include/x76c/style/ConsumerCheck.h) 只需要快照和消费者选定的要求。假定 `color`、`dimension` 是样式作者持有的 `DesignType`，两个消费者可以对同一份快照提出不同要求：

```cpp
#include <x76c/style/ConsumerCheck.h>

const ConsumerRequirement accent{X76C_TOKEN_ID("color.accent"), color};
const ConsumerRequirement text{X76C_TOKEN_ID("color.text"), color};
const ConsumerRequirement width{X76C_TOKEN_ID("border.width"), dimension};
const ConsumerCheck fill = ConsumerCheck::evaluate(snapshot, {accent, text});
const ConsumerCheck outline = ConsumerCheck::evaluate(snapshot, {accent, text, width});
```

若快照只有两项所需颜色，`fill.satisfied()` 为真，`outline.satisfied()` 为假。`outline.diagnostics()` 可同时报告多处[缺值与类型不符](../design/diagnostics.md#消费者局部要求)。检查不改变契约、不推断缺值原因，也不替样式决定采用与否。见[独立消费验收](../validation/spec-07-runs.md)。
