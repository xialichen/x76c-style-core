# 统一工程命名，用子命名空间和头文件路径区分后端

同一项目的两个库应让消费方从链接目标、类型名和包含路径看出依赖边界，且切换源码接入与安装包时无须修改公开名称。CMake 项目与包均为 `X76CStyleCore`，内部目标 `X76CStyleCore` 和 `X76CStyleWidgets` 分别公开为 `X76C::StyleCore` 和 `X76C::StyleWidgets`，后者由 `Widgets` 组件提供。核心使用 `x76c::style` 和 `x76c/style/`，Widgets 专用接口使用 `x76c::style::widgets` 和 `x76c/style/widgets/`，日志类别以 `x76c.style` 为根。
