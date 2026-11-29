// Ranking of derangements (permutations with no fixed point) of {0, ..., n - 1}, n at most 16, as u64 masks. The derangement p is stored with the value p(0) in the
// most significant used nibble (bits 4n - 1 to 4n - 4) down to p(n - 1) in bits 3 to 0, four bits per value. So for n = 3 the two derangements 1, 2, 0 and 2, 0, 1 are the
// masks 0x120 and 0x201. The derangements are ranked in lexicographic order of the value sequence p(0), p(1), ..., which is the numeric order of the masks: the derangements of n
// elements get the ranks 0 to D_n - 1 with no gaps, D_n the n-th derangement number (D_0 = 1, D_1 = 0, D_2 = 1, D_3 = 2, D_4 = 9; D_16 = 7697064251745). The count function
// also works for n up to 20 (D_20 = 895014631192902121 is the largest derangement number below 2^64; D_21 = 18795307255050944540 does not fit).
// A mask is valid for n when it has no bit at position 4n or above (for n = 16 there is no such bit and nothing is shifted by 64), every value is below n, the values are all
// different, and no value p(i) equals its position i. n = 0 has exactly one derangement, the empty one, mask 0. n = 1 has none: every mask is invalid for n = 1.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or
// constexpr tables (a per-call local array is allowed). Cost: a few thousand elementary steps at most per call; a loop over all derangements or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::derange {
constexpr std::uint32_t kMaxN = 16u;       // rank, unrank, next
constexpr std::uint32_t kMaxCountN = 20u;  // derange_count
enum class DrResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5, TooLarge = 6 };
// Check order for every function: a null output pointer gives NullArgument; then the size limit (derange_count: n above 20 gives TooLarge, since D_21 does not fit a u64; the
// other functions: n above 16 gives BadArgument); then (functions with a mask) an invalid mask gives BadMask; then (derange_unrank) a rank of D_n or more gives RankTooLarge;
// derange_next gives NoNext when the mask is the last derangement. Nothing is written to *out on a failure.
//
// derange_count: *out = D_n. Examples: D_0 = 1, D_1 = 0, D_2 = 1, D_3 = 2, D_4 = 9, D_5 = 44, D_6 = 265, D_7 = 1854, D_8 = 14833, D_9 = 133496, D_10 = 1334961, D_11 = 14684570,
// D_12 = 176214841, D_16 = 7697064251745, D_20 = 895014631192902121; n = 21 and n = 4294967295 give TooLarge.
DrResult derange_count(std::uint32_t n, std::uint64_t* out);
// derange_rank: *out = the rank of the derangement. Examples: for n = 2 the only mask is 0x10; for n = 3 they are 0x120, 0x201; for n = 4 the nine masks in rank order are 0x1032,
// 0x1230, 0x1302, 0x2031, 0x2301, 0x2310, 0x3012, 0x3201, 0x3210; mask 0x23041 (n = 5) has rank 14; mask 0x43120 (n = 5) has rank 43 = D_5 - 1; mask 0x1032547698BADCFE (n = 16) has
// rank 0; mask 0xFEDCBA9876543210 (n = 16) has rank D_16 - 1 = 7697064251744; mask 0 (n = 0) has rank 0. Invalid (BadMask): 0x1 for n = 1 (and every mask for n = 1), 0x01 for n = 2
// (a fixed point and a repeat), 0x1000 for n = 3 (a bit at position 12),
// 0x1233 for n = 4 (a repeated value), 0x1034 for n = 4 (a value 4 not below n), 0x0123 for n = 4 (fixed points), 0x1 for n = 0 (a bit at 4n or above).
DrResult derange_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// derange_unrank: *out = the derangement with the given rank (the inverse of derange_rank). Examples: (n = 5, rank 20) gives 0x24301; (n = 6, rank 100) gives 0x253401; (n = 8, rank 5000)
// gives 0x34152706; (n = 10, rank 1000000) gives 0x7695314820; (n = 12, rank 10^8) gives 0x73680459A2B1; (n = 14, rank 12345678901) gives 0x601AB328D5794C; (n = 16, rank 10^12) gives
// 0x2F5194DC760ABE38; (n = 16, rank D_16 / 2 = 3848532125872) gives 0x8907C3EAF64D251B; (n = 16, rank 0) gives 0x1032547698BADCFE; (n = 16, rank D_16 - 1) gives 0xFEDCBA9876543210; (n = 0, rank 0)
// gives 0; (n = 4, rank 9) is RankTooLarge; (n = 1, rank 0) is RankTooLarge (there is no derangement); (n = 0, rank 1) is RankTooLarge.
DrResult derange_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out);
// derange_next: *out = the derangement with the next rank. Examples: (0x1032, 4) gives 0x1230; (0x1230, 4) gives 0x1302; (0x1302, 4) gives 0x2031; (0x2310, 4) gives 0x3012; (0x3210, 4) is
// NoNext; (0x120, 3) gives 0x201; (0x201, 3) is NoNext; (0x10, 2) is NoNext; (0x1032547698BADCFE, 16) gives 0x1032547698BADEFC; (0xFEDCBA9876543201, 16) gives 0xFEDCBA9876543210; (0xFEDCBA9876543210, 16) is NoNext; (0, 0) is NoNext.
DrResult derange_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an
// interpretation.
}  // namespace lumora::derange
