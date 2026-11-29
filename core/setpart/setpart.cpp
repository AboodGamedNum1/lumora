// Set partition ranking stub (contract in setpart.h). Owned by the setpart contributor; the implementation is not written yet.
#include "setpart.h"
namespace lumora::setpart {
SpResult setpart_count(std::uint32_t, std::uint64_t*) { return SpResult::BadArgument; }
SpResult setpart_rank(std::uint64_t, std::uint32_t, std::uint64_t*) { return SpResult::BadArgument; }
SpResult setpart_unrank(std::uint32_t, std::uint64_t, std::uint64_t*) { return SpResult::BadArgument; }
SpResult setpart_next(std::uint64_t, std::uint32_t, std::uint64_t*) { return SpResult::BadArgument; }
}  // namespace lumora::setpart
