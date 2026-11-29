// Cyclic permutation ranking stub (contract in cycperm.h). Owned by the cycperm contributor; the implementation is not written yet.
#include "cycperm.h"
namespace lumora::cycperm {
CycResult cycperm_count(std::uint32_t, std::uint64_t*) { return CycResult::BadArgument; }
CycResult cycperm_rank(std::uint64_t, std::uint32_t, std::uint64_t*) { return CycResult::BadArgument; }
CycResult cycperm_unrank(std::uint32_t, std::uint64_t, std::uint64_t*) { return CycResult::BadArgument; }
CycResult cycperm_next(std::uint64_t, std::uint32_t, std::uint64_t*) { return CycResult::BadArgument; }
}  // namespace lumora::cycperm
