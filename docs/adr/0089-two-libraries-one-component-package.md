# 核心与 Widgets 分成两个物理库，共用一个组件化 CMake 包

把 Widgets 条件编译进同一个库，会让使用完整安装包的核心消费者也承担 Widgets 的部署依赖。首期在同一仓库和一个 CMake 项目中构建核心库与可选的 Widgets 库，统一版本管理；Widgets 库向消费方传递核心依赖，核心不反向依赖 Widgets。同一个 CMake 包默认只提供核心入口，显式请求 Widgets 组件时再加载其依赖和目标。
