// Gap-limited subset ranking stub (contract in sparsek.h). Owned by the sparsek contributor; the implementation is not written yet.
#include "sparsek.h"
namespace lumora::sparsek {
SkResult sparsek_count(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return SkResult::BadArgument; }
SkResult sparsek_rank(std::uint64_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return SkResult::BadArgument; }
SkResult sparsek_unrank(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t, std::uint64_t*) { return SkResult::BadArgument; }
SkResult sparsek_next(std::uint64_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return SkResult::BadArgument; }
}  // namespace lumora::sparsek
