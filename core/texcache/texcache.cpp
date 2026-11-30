// Texture-residency policy stub. Contract: texcache.h. Implementation belongs to the contributor scope.
#include "texcache.h"
namespace lumora::texcache {
Result Cache::admit(std::uint64_t, std::uint64_t) { return {Status::BadSize, {}}; }
Result Cache::set_budget(std::uint64_t) { return {Status::PinnedPressure, {}}; }
Status Cache::touch(std::uint64_t) { return Status::NotFound; }
Status Cache::set_pinned(std::uint64_t, bool) { return Status::NotFound; }
Status Cache::erase(std::uint64_t) { return Status::NotFound; }
void Cache::clear() {}
} // namespace lumora::texcache
