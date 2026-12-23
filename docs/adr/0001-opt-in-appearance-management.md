# 由应用决定是否将全局外观交给 StyleCore 管理

EyTheme 将主题管理与基于 Fusion 的代理样式绑定，切换主题时可能覆盖应用自行选择的样式。为让已有样式库和应用复用基础能力，StyleCore 允许直接解析和查询 Token、计算颜色，无需使用 ThemeManager、注册样式或继承指定基类。只有在应用明确授权的范围内，StyleCore 才能修改全局样式、调色板或字体。
