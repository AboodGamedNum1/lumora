// Ranking of involutions (permutations p of {0, ..., n - 1} with p(p(i)) = i for every i, so every cycle has length 1 or 2; fixed points are allowed), n at most 16, as u64 masks.
// The involution p is stored with the value p(0) in the most significant used nibble (bits 4n - 1 to 4n - 4) down to p(n - 1) in bits 3 to 0, four bits per value. So for n = 3 the four
// involutions 0, 1, 2 and 0, 2, 1 and 1, 0, 2 and 2, 1, 0 are the masks 0x012, 0x021, 0x102 and 0x210 (a leading value 0 is a zero nibble, so the mask is the same number). The involutions are
// ranked in lexicographic order of the value sequence p(0), p(1), ..., which is the numeric order of the masks: the involutions of n elements get the ranks 0 to I_n - 1 with no gaps, I_n the
// n-th involution number (I_0 = 1, I_1 = 1, I_2 = 2, I_3 = 4, I_4 = 10; I_n = I_(n-1) + (n - 1) I_(n-2); I_16 = 46206736). The count function also works for n up to 31 (I_31 = 3666624057550245376
// is the largest involution number below 2^64; I_32 = 22481059424730751232 does not fit).
// A mask is valid for n when it has no bit at position 4n or above (for n = 16 there is no such bit and nothing is shifted by 64), every value is below n, the values are all different, and
// p(p(i)) = i for every i. n = 0 has exactly one involution, the empty one, mask 0; n = 1 has exactly one, mask 0.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or
// constexpr tables (a per-call local array is allowed). Cost: a few thousand elementary steps at most per call; a loop over all involutions or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::invol {
constexpr std::uint32_t kMaxN = 16u;       // rank, unrank, next
constexpr std::uint32_t kMaxCountN = 31u;  // invol_count
enum class InvResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5, TooLarge = 6 };
// Check order for every function: a null output pointer gives NullArgument; then the size limit (invol_count: n above 31 gives TooLarge, since I_32 does not fit a u64; the other
// functions: n above 16 gives BadArgument); then (functions with a mask) an invalid mask gives BadMask; then (invol_unrank) a rank of I_n or more gives RankTooLarge; invol_next gives
// NoNext when the mask is the last involution. Nothing is written to *out on a failure.
//
// invol_count: *out = I_n. Examples: I_0 = 1, I_1 = 1, I_2 = 2, I_3 = 4, I_4 = 10, I_5 = 26, I_6 = 76, I_7 = 232, I_8 = 764, I_9 = 2620, I_10 = 9496, I_11 = 35696, I_12 = 140152, I_16 = 46206736,
// I_20 = 23758664096, I_30 = 606917269909048576, I_31 = 3666624057550245376; n = 32 and n = 4294967295 give TooLarge.
InvResult invol_count(std::uint32_t n, std::uint64_t* out);
// invol_rank: *out = the rank of the involution. Examples: for n = 2 the masks are 0x01 (rank 0) and 0x10 (rank 1); for n = 3 they are 0x012, 0x021, 0x102, 0x210; for n = 4 the ten masks in rank
// order are 0x0123, 0x0132, 0x0213, 0x0321, 0x1023, 0x1032, 0x2103, 0x2301, 0x3120, 0x3210; mask 0x32104 (n = 5) has rank 20; mask 0x43210 (n = 5) has rank 25 = I_5 - 1; mask 0x0123456789ABCDEF
// (n = 16) has rank 0; mask 0xFEDCBA9876543210 (n = 16) has rank I_16 - 1 = 46206735; mask 0 (n = 0) has rank 0; mask 0 (n = 1) has rank 0. Invalid (BadMask): 0x1 for n = 1 (value 1 not below n),
// 0x120 for n = 3 (a 3-cycle), 0x1000 for n = 3 (a bit at position 12), 0x1123 for n = 4 (a repeated value), 0x1034 for n = 4 (a value 4 not below n), 0x1230 for n = 4 (a 4-cycle), 0x1 for n = 0 (a bit at
// 4n or above).
InvResult invol_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// invol_unrank: *out = the involution with the given rank (the inverse of invol_rank). Examples: (n = 5, rank 20) gives 0x32104; (n = 6, rank 50) gives 0x321045; (n = 8, rank 500) gives 0x43510267;
// (n = 10, rank 1000) gives 0x321457689; (n = 12, rank 100000) gives 0x7925B36081A4; (n = 14, rank 1000000) gives 0x4132097685DBCA; (n = 16, rank 10000000) gives 0x0F53C26EA98B4D71 (that is
// 0xF53C26EA98B4D71); (n = 16, rank I_16 / 2 = 23103368) gives 0x63B14507A982CEDF; (n = 16, rank 0) gives 0x0123456789ABCDEF; (n = 16, rank 1) gives 0x0123456789ABCDFE; (n = 16, rank I_16 - 1) gives
// 0xFEDCBA9876543210; (n = 0, rank 0) gives 0; (n = 1, rank 0) gives 0; (n = 4, rank 10) is RankTooLarge; (n = 1, rank 1) is RankTooLarge; (n = 0, rank 1) is RankTooLarge.
InvResult invol_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out);
// invol_next: *out = the involution with the next rank. Examples: (0x0123, 4) gives 0x0132; (0x0132, 4) gives 0x0213; (0x0321, 4) gives 0x1023; (0x1032, 4) gives 0x2103; (0x3210, 4) is NoNext;
// (0x102, 3) gives 0x210; (0x210, 3) is NoNext; (0x01, 2) gives 0x10; (0x10, 2) is NoNext; (0x0123456789ABCDEF, 16) gives 0x0123456789ABCDFE; (0xFEDCBA9786543210, 16) gives 0xFEDCBA9876543210;
// (0xFEDCBA9876543210, 16) is NoNext; (0, 1) is NoNext; (0, 0) is NoNext.
InvResult invol_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::invol
