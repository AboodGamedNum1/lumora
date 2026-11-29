// Bounded composition ranking stub (contract in bcomp.h). Owned by the bcomp contributor; the implementation is not written yet.
#include "bcomp.h"
namespace lumora::bcomp {
BcResult bcomp_count(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return BcResult::BadArgument; }
BcResult bcomp_rank(const std::uint8_t*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return BcResult::BadArgument; }
BcResult bcomp_unrank(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t, std::uint8_t*) { return BcResult::BadArgument; }
BcResult bcomp_next(std::uint8_t*, std::uint32_t, std::uint32_t, std::uint32_t) { return BcResult::BadArgument; }
}  // namespace lumora::bcomp
