// Multiset permutation ranking stub (contract in mperm.h). Owned by the mperm contributor; the implementation is not written yet.
#include "mperm.h"
namespace lumora::mperm {
MpResult mperm_count(const std::uint32_t*, std::uint32_t, std::uint64_t*) { return MpResult::BadArgument; }
MpResult mperm_rank(std::uint64_t, const std::uint32_t*, std::uint32_t, std::uint64_t*) { return MpResult::BadArgument; }
MpResult mperm_unrank(const std::uint32_t*, std::uint32_t, std::uint64_t, std::uint64_t*) { return MpResult::BadArgument; }
MpResult mperm_next(std::uint64_t, const std::uint32_t*, std::uint32_t, std::uint64_t*) { return MpResult::BadArgument; }
}  // namespace lumora::mperm
