# 每个主题管理器只协调一个目标上下文

主界面与预览可以复用主题资源，但不应相互覆盖外观偏好、主题层或进行中的切换请求。每个 ThemeManager 只为一个目标 ThemeContext 协调主题准备和切换事务；多个管理器可以共享 ThemeRepository 和 TypeRegistry，跨上下文的联动由上层组织。依赖是单向的，ThemeContext 无须创建或依赖 ThemeManager 即可独立使用。
