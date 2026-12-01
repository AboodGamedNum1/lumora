// KTX 2.0 container reader for untrusted bytes. Pure CPU: no file system, no GPU, no decompression, no transcoding.
// It validates the container (identifier, header, index, level index, KHR data format descriptor, key/value data and
// supercompression global data) and exposes the metadata plus the raw bytes of every mip level as views into the
// caller's buffer. Supercompressed payloads stay opaque: inflating them (Zstandard, ZLIB) and transcoding Basis
// Universal data belong to later modules that consume these views.
// Supported subset, and anything outside it returns Unsupported rather than a guess: supercompression schemes 0 (none),
// 1 (BasisLZ), 2 (Zstandard) and 3 (ZLIB), all read as opaque payloads; the first descriptor block of the data format
// descriptor, which must be the KHR basic descriptor (vendor id 0, descriptor type 0); no Vulkan format table, so
// vkFormat is recorded as it stands and never cross-checked against the descriptor, and typeSize is recorded as it
// stands. Every offset and length is checked in 64-bit arithmetic against the buffer before use. Evidence label:
// software (CPU) only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace lumora::ktx2 {

constexpr std::size_t kIdentifierSize = 12;
constexpr std::size_t kHeaderSize = 80;  // identifier, then 9 uint32 fields, the index and the global data pair
constexpr std::size_t kLevelIndexEntrySize = 24;
constexpr std::uint32_t kMaxScheme = 3;  // ZLIB; reserved and vendor schemes are outside the subset

struct Limits {
  std::uint64_t max_file_bytes = 64ull << 20;
  std::uint32_t max_levels = 32;
  std::uint32_t max_layers = 4096;
  std::uint64_t max_dfd_bytes = 64ull << 10;
  std::uint64_t max_kvd_bytes = 1ull << 20;
  std::uint32_t max_kvd_entries = 64;
  std::uint32_t max_key_bytes = 128;
};

enum class Status : std::uint8_t {
  Ok,
  TooSmall,       // fewer bytes than the identifier, the header and the level index need
  BadMagic,       // the 12 identifier bytes are not the KTX 2.0 identifier
  BadHeader,      // a header field is outside the specification: zero width, face count other than 1 or 6, a cubemap
                  // with unequal sides or with a depth, or a level count above the mip pyramid. A face count of 6 with
                  // any layer count is a cubemap array and is accepted; a level count of 0 is read as 1
  BadIndex,       // a section offset or length is misaligned, outside the buffer, or overlaps another section
  BadLevelIndex,  // a level range is misaligned, outside the buffer, out of order, empty, or inconsistent with the scheme
  BadDfd,         // the descriptor is truncated, is not the KHR basic descriptor, or gives no bytes per block
  BadKvd,         // key/value data is truncated or a key is not terminated inside its entry
  LimitExceeded,  // a Limits value is exceeded
  Unsupported     // a valid container outside the subset: a reserved or vendor scheme, or global data for a scheme
                  // that has none
};
// Short fixed text, lower-case words: "ok", "too small", "bad magic", "bad header", "bad index", "bad level index",
// "bad dfd", "bad kvd", "limit exceeded", "unsupported". Never contains input bytes.
const char* status_text(Status s);

// Supercompression scheme ids from the specification. Payloads stay opaque whatever the scheme is.
enum class Scheme : std::uint32_t { None = 0, BasisLz = 1, Zstandard = 2, Zlib = 3 };

// The level index array is ordered with the base level at index 0 and each smaller level after it, which is the order
// of Container::levels. The mip level data in the file runs the other way: the smallest level comes first, so the byte
// offsets descend as the index rises, and the base level is the last one in the file.
struct Level {
  std::uint32_t width = 0;                // texels, at least 1
  std::uint32_t height = 1;
  std::uint32_t depth = 1;
  std::uint64_t offset = 0;               // from the start of the file
  std::uint64_t length = 0;               // bytes in the file, at least 1
  std::uint64_t uncompressed_length = 0;  // after inflation; 0 for BasisLZ, equal to length without supercompression
};

// The KHR basic data format descriptor block, enough to place texels. No format table is kept.
struct Descriptor {
  std::uint32_t version = 0;
  std::uint32_t color_model = 0;
  std::uint32_t color_primaries = 0;
  std::uint32_t transfer_function = 0;
  std::uint32_t flags = 0;
  std::uint32_t block_width = 1;      // texels per block side, 1 for uncompressed formats
  std::uint32_t block_height = 1;
  std::uint32_t block_depth = 1;
  std::uint32_t bytes_per_block = 0;  // sum of bytesPlane[0..7], at least 1
  std::uint32_t sample_count = 0;     // sample entries in the block
};

struct KeyValue {
  std::string key;  // without the terminating NUL, at most max_key_bytes bytes
  std::vector<std::uint8_t> value;
};

struct Container {
  const std::uint8_t* bytes = nullptr;  // the caller's buffer, which must outlive this container
  std::size_t size = 0;
  std::uint32_t vk_format = 0;
  std::uint32_t type_size = 0;
  std::uint32_t pixel_width = 0;
  std::uint32_t pixel_height = 1;  // 0 in the file means 1
  std::uint32_t pixel_depth = 1;   // 0 in the file means 1
  std::uint32_t layer_count = 1;   // 0 in the file means 1
  std::uint32_t face_count = 1;
  Scheme scheme = Scheme::None;
  Descriptor descriptor;
  std::vector<Level> levels;         // level index order: base level first, then each smaller level
  std::vector<KeyValue> key_values;  // file order
  std::uint64_t sgd_offset = 0;
  std::uint64_t sgd_length = 0;

  // The bytes of one level exactly as they are in the file, supercompressed or not. An out of range level gives an
  // empty view, never a null dereference. The view is valid while the buffer is.
  std::span<const std::uint8_t> level_bytes(std::uint32_t level) const;

  // One image of one level: one layer and one face, rows tightly packed. Images run layer-major and face-minor, so
  // image i of a level starts at i * image size with i = layer * faceCount + face, and faces within a layer are in the
  // specification's +X, -X, +Y, -Y, +Z, -Z order.
  // Size: blocks_x = ceil(max(1, width >> level) / block_width), the same for y and z from height and depth, and the
  // image is blocks_x * blocks_y * blocks_z * bytes_per_block bytes.
  // The index range is checked first, then the scheme, then the extent: an out of range level, layer or face gives
  // BadLevelIndex with an empty view, even on a supercompressed container; a supercompressed level then gives
  // Unsupported with an empty view, because its images exist only after inflation; and an image whose bytes would run
  // past the level's length gives BadLevelIndex with an empty view.
  Status image_bytes(std::uint32_t level, std::uint32_t layer, std::uint32_t face,
                     std::span<const std::uint8_t>& out) const;
};

struct ParseResult {
  Status status = Status::TooSmall;
  Container container;
  bool ok() const { return status == Status::Ok; }
};

// Parse untrusted bytes. The buffer is not copied and not modified: the container holds views into it.
// Checks run in this order and the first failure decides the status:
//  1. size below kHeaderSize plus the level index of max(1, levelCount) entries -> TooSmall.
//  2. the identifier -> BadMagic.
//  3. the limits that the header alone settles -> LimitExceeded: file size, descriptor size, key/value size, level
//     count and layer count. The key/value entry count and key length limits are checked in step 7, where the entries
//     are read, and give the same status.
//  4. header fields -> BadHeader (a level count of 0 is read as 1 here, and the level index then has one entry); a
//     scheme above kMaxScheme, or a non-zero global data length for a scheme without global data (none, Zstandard,
//     ZLIB) -> Unsupported.
//  5. section placement: descriptor and key/value offsets 4-byte aligned, global data 8-byte aligned, a zero offset
//     wherever the length is zero, every section inside the buffer, no two sections overlapping the header, the level
//     index or each other -> BadIndex.
//  6. descriptor: a zero length (the descriptor is required, so there is no absent form), a total size outside the
//     section or unequal to dfdByteLength, a block size outside the section, a first block that is not vendor 0 type 0
//     (otherwise Unsupported), a block dimension below 1, bytes per block below 1 -> BadDfd.
//  7. key/value entries: each entry is a 4-byte length, then that many bytes of key and value, then 0 to 3 padding bytes
//     that bring the next entry to a 4-byte boundary. The length covers the key, its NUL and the value, excludes the
//     padding, and must be at least 2; the key ends at the first NUL and must not be empty; an entry that runs past the
//     section, or a section that does not end exactly on an entry boundary -> BadKvd. The entry count and key length
//     limits are checked here and give LimitExceeded. Padding byte values are not checked, and keys are not required to
//     be sorted: they are exposed in file order.
//  8. level index: level offsets aligned to lcm(bytes_per_block, 4) without supercompression and to 1 otherwise, every
//     range inside the buffer, offsets descending as the index rises (the smallest level is first in the file) and the
//     ranges not overlapping, a non-zero length, byteLength equal to uncompressedByteLength without supercompression, a
//     zero uncompressedByteLength for BasisLZ, uncompressedByteLength a multiple of faceCount * layerCount, and,
//     without supercompression, a length equal to the total image bytes of that level computed from the descriptor,
//     the level dimensions, layerCount and faceCount -> BadLevelIndex.
// A failure returns an empty container: no partial metadata and no views.
ParseResult parse(const std::uint8_t* data, std::size_t size, const Limits& limits = {});

// FNV-1a 64 (offset basis 0xcbf29ce484222325, prime 0x100000001b3) over this canonical stream, every integer little
// endian, in exactly this order and no other bytes:
//   u32 vk_format, type_size, pixel_width, pixel_height, pixel_depth, layer_count, face_count, scheme;
//   u32 descriptor.version, color_model, color_primaries, transfer_function, flags, block_width, block_height,
//       block_depth, bytes_per_block, sample_count;
//   u32 level count, then for each level in Container::levels order u32 width, u32 height, u32 depth, u64 offset,
//       u64 length, u64 uncompressed_length;
//   u32 key/value count, then for each pair u32 key length, the key bytes, u32 value length, the value bytes.
// Payload bytes and pointers are not included, so two files that differ only in payload digest the same. For goldens.
std::uint64_t digest_container(const Container& c);

}  // namespace lumora::ktx2
