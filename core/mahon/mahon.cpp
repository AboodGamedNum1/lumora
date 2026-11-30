// Mahonian permutation ranking stub (contract in mahon.h). Owned by the mahon contributor; the implementation is not written yet.
#include "mahon.h"
namespace lumora::mahon {
MhResult mahon_count(std::uint32_t, std::uint32_t, std::uint64_t*) { return MhResult::BadArgument; }
MhResult mahon_rank(const std::uint8_t*, std::uint32_t, std::uint32_t, std::uint64_t*) { return MhResult::BadArgument; }
MhResult mahon_unrank(std::uint32_t, std::uint32_t, std::uint64_t, std::uint8_t*) { return MhResult::BadArgument; }
MhResult mahon_next(std::uint8_t*, std::uint32_t, std::uint32_t) { return MhResult::BadArgument; }
}  // namespace lumora::mahon
