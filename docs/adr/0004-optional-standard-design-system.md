# 将标准设计系统作为 StyleCore 之上的可选层

把具体的视觉规范放进基础库，容易让标准 Token 契约成为自定义样式的隐性依赖。标准设计系统基于 StyleCore 提供标准 Token 契约、配套的浅色与深色主题以及 Token 到 QPalette 颜色角色的默认映射；StyleCore 不反向依赖它，样式库也可以直接使用 StyleCore。这一划分只约束职责和依赖方向，不要求拆分仓库或动态库。
