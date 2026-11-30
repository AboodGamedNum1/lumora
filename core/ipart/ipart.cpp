// Integer partition ranking stub (contract in ipart.h). Owned by the ipart contributor; the implementation is not written yet.
#include "ipart.h"
namespace lumora::ipart {
IpResult ipart_count(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return IpResult::BadArgument; }
IpResult ipart_rank(const std::uint8_t*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t*) { return IpResult::BadArgument; }
IpResult ipart_unrank(std::uint32_t, std::uint32_t, std::uint32_t, std::uint64_t, std::uint8_t*) { return IpResult::BadArgument; }
IpResult ipart_next(std::uint8_t*, std::uint32_t, std::uint32_t, std::uint32_t) { return IpResult::BadArgument; }
}  // namespace lumora::ipart
