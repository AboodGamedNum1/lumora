// Motzkin word ranking stub (contract in motzkin.h). Owned by the motzkin contributor; the implementation is not written yet.
#include "motzkin.h"
namespace lumora::motzkin {
MoResult motzkin_count(std::uint32_t, std::uint64_t*) { return MoResult::BadArgument; }
MoResult motzkin_rank(std::uint64_t, std::uint32_t, std::uint64_t*) { return MoResult::BadArgument; }
MoResult motzkin_unrank(std::uint32_t, std::uint64_t, std::uint64_t*) { return MoResult::BadArgument; }
MoResult motzkin_next(std::uint64_t, std::uint32_t, std::uint64_t*) { return MoResult::BadArgument; }
}  // namespace lumora::motzkin
