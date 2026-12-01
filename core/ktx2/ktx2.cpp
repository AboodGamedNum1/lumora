// KTX 2.0 container reader stub. Contract: ktx2.h. Implementation belongs to the contributor scope.
#include "ktx2.h"

namespace lumora::ktx2 {

const char* status_text(Status) { return "unsupported"; }

std::span<const std::uint8_t> Container::level_bytes(std::uint32_t) const { return {}; }

Status Container::image_bytes(std::uint32_t, std::uint32_t, std::uint32_t,
                              std::span<const std::uint8_t>& out) const {
  out = {};
  return Status::BadLevelIndex;
}

ParseResult parse(const std::uint8_t*, std::size_t, const Limits&) { return {Status::TooSmall, {}}; }

std::uint64_t digest_container(const Container&) { return 0; }

}  // namespace lumora::ktx2
