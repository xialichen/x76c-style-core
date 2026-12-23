# GitHub Issues

使用 gh 管理 xialichen/x76c-style-core 的工单和规格。每次会话首次创建工单前，用 `gh repo view --json nameWithOwner` 核对目标。若不符，先向用户确认。

功能规格沿用[编制范本](../roadmap/specification-template.md)，以[已审阅的 SPEC-01](../roadmap/spec-01-review.md) 为例。发布后将 Issue 链接回填至[编制清单](../roadmap/specification-plan.md)，后续规格变更以 Issue 为准。

- 发布用 `gh issue create`，查询用 `gh issue list` 和 `gh issue view <编号> --comments`。
- 用 `gh issue edit` 的 `--add-label` 和 `--remove-label` 管理标签。
- 优先使用 GitHub 子工单和原生依赖。不可用时在正文开头写 `Part of #编号` 和 `Blocked by: #编号`。所有阻塞工单关闭后才能开始。
- 先用 `gh issue comment` 说明原因，再用 `gh issue close` 关闭。
- `/wayfinder` 用 `wayfinder:map` 标记主工单，按顺序领取首个未关闭、无人负责且无阻塞的子工单。完成后将结论和链接写回主工单。

**PRs as a request surface: no.**
