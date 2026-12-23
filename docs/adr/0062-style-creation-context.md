# 用独立的样式创建上下文提供本次工厂输入

准备候选样式时，ThemeContext 仍持有旧状态，仅从中读取初始化数据会让新样式按旧主题建立缓存。StyleCore 的样式工厂以 Style Creation Context 作为统一输入，按需读取本次候选主题状态进行初始化，并从目标 ThemeContext 获取后续生效的状态。创建上下文只描述本次创建所需的条件，不依赖 ThemeManager，也不提供任意应用服务的查询入口。
