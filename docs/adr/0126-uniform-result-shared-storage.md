# 单值结果首期统一用 std::shared_ptr 保存不可变数据

首期 `Result<T>` 用私有的 `std::shared_ptr<const Data>` 持有完整结果，优先通过 `std::make_shared<const Data>` 构造，既不要求数据继承共享基类，也不需要写时分离。包括 `Result<TokenId>` 在内，所有单值结果都采用同一种表示，不为小对象或无诊断的成功结果增加内联存储分支。先用实际解析和结果生命周期的基准数据衡量成本，再决定是否值得维护多套存储逻辑。
