# EyTheme 兼容留在核心之外，按实际外观写入目标移交职责

让 StyleCore 复刻 EyTheme 的接口、文件格式和 Fusion 行为，会让新应用也承担旧项目的约束。StyleCore 支持[渐进接入](0077-qt-5-15-incremental-migration.md)，旧接口、配置、主题语义及视觉表现由 EyQtBaseKit、应用或独立适配组件按需兼容。两套机制可以长期共存，但同一外观写入目标必须有明确的管理和协调责任；若无法隔离旧写入，应先在旧模块侧解耦或暂缓移交，不让 StyleCore 抢写或兜底覆盖。
