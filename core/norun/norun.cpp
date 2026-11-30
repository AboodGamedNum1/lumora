// Run-limited binary word ranking stub (contract in norun.h). Owned by the norun contributor; the implementation is not written yet.
#include "norun.h"
namespace lumora::norun {
NrResult norun_count(std::uint32_t, std::uint32_t, std::uint64_t*) { return NrResult::BadArgument; }
NrResult norun_rank(std::uint64_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return NrResult::BadArgument; }
NrResult norun_unrank(std::uint32_t, std::uint32_t, std::uint64_t, std::uint64_t*) { return NrResult::BadArgument; }
NrResult norun_next(std::uint64_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return NrResult::BadArgument; }
}  // namespace lumora::norun
