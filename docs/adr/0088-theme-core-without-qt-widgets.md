# 仅用 Qt Core 和 Qt Gui 即可构建和使用主题核心

只处理设计数据或发布主题状态的程序不应为此安装 Qt Widgets。主题准备、快照操作和主题运行时所需的 Qt 模块限于 Core 与 Gui；没有 Widgets 开发组件时，也必须能从源码构建，或通过安装包链接并运行这些能力。涉及 QStyle、QWidget 和 QApplication 的集成按需接入，不能通过公共头文件、传递链接依赖或包配置把 Widgets 带回核心。
