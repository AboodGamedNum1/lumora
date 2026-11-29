// Ranking of cyclic permutations (permutations p of {0, ..., n - 1} that form one single cycle of length n: starting at 0 and following p, every element is visited before the
// walk returns to 0), n at most 16, as u64 masks. The permutation p is stored with the value p(0) in the most significant used nibble (bits 4n - 1 to 4n - 4) down to p(n - 1) in
// bits 3 to 0, four bits per value. So for n = 3 the two cyclic permutations 1, 2, 0 and 2, 0, 1 are the masks 0x120 and 0x201. The cyclic permutations are ranked in lexicographic
// order of the value sequence p(0), p(1), ..., which is the numeric order of the masks: the cyclic permutations of n elements get the ranks 0 to C_n - 1 with no gaps, C_n their
// number (C_0 = 1 (the empty permutation), C_1 = 1 (p(0) = 0 is a cycle of length 1), C_n = (n - 1)! for n at least 2; C_16 = 1307674368000). The count function also works for n up
// to 21 (C_21 = 20! = 2432902008176640000 is the largest value below 2^64; C_22 = 21! does not fit).
// A mask is valid for n when it has no bit at position 4n or above (for n = 16 there is no such bit and nothing is shifted by 64), every value is below n, the values are all
// different, and p is one cycle of length n. n = 0 has exactly one cyclic permutation, the empty one, mask 0; n = 1 has exactly one, mask 0.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or
// constexpr tables (a per-call local array is allowed). Cost: a few thousand elementary steps at most per call; a loop over all cyclic permutations or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::cycperm {
constexpr std::uint32_t kMaxN = 16u;       // rank, unrank, next
constexpr std::uint32_t kMaxCountN = 21u;  // cycperm_count
enum class CycResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5, TooLarge = 6 };
// Check order for every function: a null output pointer gives NullArgument; then the size limit (cycperm_count: n above 21 gives TooLarge, since 21! does not fit a u64; the other
// functions: n above 16 gives BadArgument); then (functions with a mask) an invalid mask gives BadMask; then (cycperm_unrank) a rank of C_n or more gives RankTooLarge;
// cycperm_next gives NoNext when the mask is the last cyclic permutation. Nothing is written to *out on a failure.
//
// cycperm_count: *out = C_n. Examples: C_0 = 1, C_1 = 1, C_2 = 1, C_3 = 2, C_4 = 6, C_5 = 24, C_10 = 362880, C_12 = 39916800, C_16 = 1307674368000, C_20 = 121645100408832000,
// C_21 = 2432902008176640000; n = 22 and n = 4294967295 give TooLarge.
CycResult cycperm_count(std::uint32_t n, std::uint64_t* out);
// cycperm_rank: *out = the rank of the cyclic permutation. Examples: for n = 2 the only mask is 0x10; for n = 3 they are 0x120, 0x201; for n = 4 the six masks in rank order are 0x1230,
// 0x1302, 0x2031, 0x2310, 0x3012, 0x3201; mask 0x24103 (n = 5) has rank 10; mask 0x12340 (n = 5) has rank 0; mask 0x43102 (n = 5) has rank 23 = C_5 - 1; mask 0x340152 (n = 6) has rank 60;
// mask 0x123456789ABCDEF0 (n = 16) has rank 0; mask 0xFEDCBA9865432107 (n = 16) has rank C_16 - 1 = 1307674367999; mask 0 (n = 0) has rank 0; mask 0 (n = 1) has rank 0.
// Invalid (BadMask): 0x1 for n = 1 (value 1 not below n), 0x01 for n = 2 (two fixed points), 0x012 for n = 3 (fixed points), 0x102 for n = 3 (a 2-cycle and a fixed point), 0x1000 for n = 3
// (a bit at position 12), 0x1032 for n = 4 (two 2-cycles), 0x1123 for n = 4 (a repeated value), 0x1034 for n = 4 (a value 4 not below n), 0x1 for n = 0 (a bit at 4n or above).
CycResult cycperm_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// cycperm_unrank: *out = the cyclic permutation with the given rank (the inverse of cycperm_rank). Examples: (n = 5, rank 10) gives 0x24103; (n = 6, rank 60) gives 0x340152; (n = 8, rank 2000)
// gives 0x36521470; (n = 10, rank 100000) gives 0x3589167042; (n = 12, rank 10^7) gives 0x39710B48A256; (n = 14, rank 10^9) gives 0x3209B8AD47C156; (n = 16, rank 10^12) gives
// 0xC79B12F54E38D60A; (n = 16, rank C_16 / 2 = 653837184000) gives 0x890123457ABCDEF6; (n = 16, rank 0) gives 0x123456789ABCDEF0; (n = 16, rank 1) gives 0x123456789ABCDF0E; (n = 16, rank
// C_16 - 1) gives 0xFEDCBA9865432107; (n = 0, rank 0) gives 0; (n = 1, rank 0) gives 0; (n = 4, rank 6) is RankTooLarge; (n = 1, rank 1) is RankTooLarge; (n = 0, rank 1) is RankTooLarge.
CycResult cycperm_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out);
// cycperm_next: *out = the cyclic permutation with the next rank. Examples: (0x1230, 4) gives 0x1302; (0x1302, 4) gives 0x2031; (0x2031, 4) gives 0x2310; (0x2310, 4) gives 0x3012; (0x3012, 4)
// gives 0x3201; (0x3201, 4) is NoNext; (0x120, 3) gives 0x201; (0x201, 3) is NoNext; (0x10, 2) is NoNext; (0x123456789ABCDEF0, 16) gives 0x123456789ABCDF0E; (0xFEDCBA9865432071, 16) gives
// 0xFEDCBA9865432107; (0xFEDCBA9865432107, 16) is NoNext; (0, 1) is NoNext; (0, 0) is NoNext.
CycResult cycperm_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::cycperm
