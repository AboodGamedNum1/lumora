// Involution ranking stub (contract in invol.h). Owned by the invol contributor; the implementation is not written yet.
#include "invol.h"
namespace lumora::invol {
InvResult invol_count(std::uint32_t, std::uint64_t*) { return InvResult::BadArgument; }
InvResult invol_rank(std::uint64_t, std::uint32_t, std::uint64_t*) { return InvResult::BadArgument; }
InvResult invol_unrank(std::uint32_t, std::uint64_t, std::uint64_t*) { return InvResult::BadArgument; }
InvResult invol_next(std::uint64_t, std::uint32_t, std::uint64_t*) { return InvResult::BadArgument; }
}  // namespace lumora::invol
