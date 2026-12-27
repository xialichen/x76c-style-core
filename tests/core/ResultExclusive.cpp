#include <x76c/style/Result.h>

#include <memory>

using ExclusiveResult = x76c::style::Result<std::unique_ptr<int>>;
static_assert(sizeof(ExclusiveResult) > 0);
