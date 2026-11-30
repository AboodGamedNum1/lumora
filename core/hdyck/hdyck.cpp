// Height-bounded Dyck word ranking stub (contract in hdyck.h). Owned by the hdyck contributor; the implementation is not written yet.
#include "hdyck.h"
namespace lumora::hdyck {
HdResult hdyck_count(std::uint32_t, std::uint32_t, std::uint64_t*) { return HdResult::BadArgument; }
HdResult hdyck_rank(std::uint64_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return HdResult::BadArgument; }
HdResult hdyck_unrank(std::uint32_t, std::uint32_t, std::uint64_t, std::uint64_t*) { return HdResult::BadArgument; }
HdResult hdyck_next(std::uint64_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return HdResult::BadArgument; }
}  // namespace lumora::hdyck
