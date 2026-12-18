# C++ 与 Qt 编码规范

适用于新增和修改的代码，不为统一风格改动无关代码。项目工具配置优先，其次遵循本文，未规定的细节沿用当前模块的风格。

## 命名

| 对象 | 约定 | 示例 |
| --- | --- | --- |
| 类型及对应文件 | `PascalCase` | `SettingsDialog.h` |
| 函数、参数、局部变量 | `camelCase`，不加类型缩写前缀 | `loadConfig`、`maxLineCount` |
| 数据成员 | `m_` + `camelCase` | `m_maxLineCount` |
| 控件成员 | `m_` + 完整控件类型名（去掉 `Q`，首字母小写）+ 用途 | `m_pushButtonSave` |
| 宏、文件级常量 | 全大写或项目统一前缀 | `MAX_LINE_COUNT` |
| Qt 信号 | `sig_` + 事件 | `sig_configLoaded` |
| 普通私有信号回调 | `on<Object><Signal>` | `onPushButtonSaveClicked` |
| Qt 元对象槽 | `slot_` + 语义 | `slot_searchEdit_textChanged` |

## C++ 组织与实现

- 按文件名生成项目内唯一的 include guard 宏，如 `SETTINGS_H`。
- 头文件应能独立编译。不需要完整类型时优先前置声明，否则直接包含依赖。
- 类中先放 `Q_SIGNALS:` 和 `Q_SLOTS:` 区块，再按 `public:`、`protected:`、`private:` 排列。区块内按职责组织，数据成员放最后。
- 普通类型显式写出。类型难以书写或明显冗长时用 `auto`，显式保留所需的 `const`、指针和引用限定。
- 裸指针不表示所有权。指针成员在声明或构造时初始化，延迟绑定时初始化为 `nullptr`。不由 Qt 父对象管理的独占堆资源优先使用智能指针。

## Qt

### 对象与信号连接

- 用 `Q_SIGNALS:` 声明信号，`Q_EMIT` 发射信号。接收信号优先用普通成员函数，仅在需要元对象调用时声明为 `Q_SLOTS`。
- 在 `initConnections()` 中用函数指针或 lambda 显式连接，不用 `SIGNAL()`、`SLOT()` 或 `connectSlotsByName()`。lambda 仅用于简短的一次性适配，须传入 context 对象并显式捕获。

### 界面初始化

构造函数按需直接调用以下函数，保持相对顺序，不设空阶段或统一包装函数：

1. `buildUi()`：创建控件、设置固定属性并组织布局。按界面区域组织代码，仅在构建时使用的对象保留为局部变量。
2. `initConnections()`：只建立连接，不主动同步状态。
3. `syncUiState()`：根据当前数据、配置或选择更新动态属性。与运行期间的状态更新共用逻辑，可重复调用，不无条件重置用户输入或业务状态。

## 注释与文本

- 注释和 Doxygen 默认用简体中文，保留英文技术术语。注释解释原因和约束；公开 API 的 Doxygen 说明调用契约，重点写清签名未表达的语义。
- 用户可见文本用 `tr()`；无需翻译的 `QString` 字面量用 `QStringLiteral()`。
- 开发和运行日志默认用英文，记录便于检索和排障的事实，不复用界面译文。
