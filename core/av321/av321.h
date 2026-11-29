// Ranking of the 321-avoiding permutations of {0, ..., n - 1}, n at most 16, as u64 masks. A permutation p contains the pattern 321 when there are positions i < j < k with
// p(i) > p(j) > p(k); it is 321-avoiding when it has no such triple (a union of two increasing subsequences). The permutation is stored with the value p(0) in the most significant used
// nibble (bits 4n - 1 to 4n - 4) down to p(n - 1) in bits 3 to 0, four bits per value. So for n = 3 the five 321-avoiding permutations are the masks 0x012, 0x021, 0x102, 0x120, 0x201 (the
// sixth permutation, 2, 1, 0 = 0x210, is the pattern 321 itself). They are ranked in lexicographic order of the value sequence p(0), p(1), ..., which is the numeric order of the masks: the
// 321-avoiding permutations of n elements get the ranks 0 to K_n - 1 with no gaps, K_n the n-th Catalan number (K_0 = 1, K_1 = 1, K_2 = 2, K_3 = 5, K_4 = 14; K_16 = 35357670). The count
// function also works for n up to 36 (K_36 = 11959798385860453492 is the largest Catalan number below 2^64; K_37 = 45950804324621742364 does not fit).
// A mask is valid for n when it has no bit at position 4n or above (for n = 16 there is no such bit and nothing is shifted by 64), every value is below n, the values are all different,
// and the permutation has no pattern 321. n = 0 has exactly one such permutation, the empty one, mask 0; n = 1 has exactly one, mask 0.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or
// constexpr tables (a per-call local array is allowed). Cost: a few thousand elementary steps at most per call; a loop over all permutations or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::av321 {
constexpr std::uint32_t kMaxN = 16u;       // rank, unrank, next
constexpr std::uint32_t kMaxCountN = 36u;  // av321_count
enum class A3Result : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5, TooLarge = 6 };
// Check order for every function: a null output pointer gives NullArgument; then the size limit (av321_count: n above 36 gives TooLarge, since K_37 does not fit a u64; the other
// functions: n above 16 gives BadArgument); then (functions with a mask) an invalid mask gives BadMask; then (av321_unrank) a rank of K_n or more gives RankTooLarge; av321_next
// gives NoNext when the mask is the last permutation. Nothing is written to *out on a failure.
//
// av321_count: *out = K_n. Examples: K_0 = 1, K_1 = 1, K_2 = 2, K_3 = 5, K_4 = 14, K_5 = 42, K_10 = 16796, K_12 = 208012, K_16 = 35357670, K_20 = 6564120420, K_35 = 3116285494907301262,
// K_36 = 11959798385860453492; n = 37 and n = 4294967295 give TooLarge.
A3Result av321_count(std::uint32_t n, std::uint64_t* out);
// av321_rank: *out = the rank of the permutation. Examples: for n = 2 the masks are 0x01 (rank 0) and 0x10 (rank 1); for n = 3 they are 0x012, 0x021, 0x102, 0x120, 0x201; for n = 4 the
// fourteen masks in rank order are 0x0123, 0x0132, 0x0213, 0x0231, 0x0312, 0x1023, 0x1032, 0x1203, 0x1230, 0x1302, 0x2013, 0x2031, 0x2301, 0x3012; mask 0x12043 (n = 5) has rank 20; mask
// 0x01234 (n = 5) has rank 0; mask 0x40123 (n = 5) has rank 41 = K_5 - 1; mask 0x14560728B3D9EACF (n = 16) has rank K_16 / 2 = 17678835; mask 0x0123456789ABCDEF (n = 16) has rank 0; mask
// 0xF0123456789ABCDE (n = 16) has rank K_16 - 1 = 35357669; mask 0 (n = 0) has rank 0; mask 0 (n = 1) has rank 0. Invalid (BadMask): 0x1 for n = 1 (value 1 not below n), 0x210 for n = 3
// (the pattern 321), 0x3102 for n = 4 (the pattern 321), 0x2103 for n = 4 (the pattern 321), 0x1000 for n = 3 (a bit at position 12), 0x1123 for n = 4 (a repeated value), 0x1034 for n = 4
// (a value 4 not below n), 0x1 for n = 0 (a bit at 4n or above).
A3Result av321_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// av321_unrank: *out = the permutation with the given rank (the inverse of av321_rank). Examples: (n = 5, rank 20) gives 0x12043; (n = 6, rank 100) gives 0x230415; (n = 8, rank 1000)
// gives 0x23016457; (n = 10, rank 10000) gives 0x2015348967; (n = 12, rank 100000) gives 0x134670295B8A; (n = 14, rank 1000000) gives 0x12067345CD89AB; (n = 16, rank 1000000) gives
// 0x0134289567EFABCD; (n = 16, rank K_16 / 2 = 17678835) gives 0x14560728B3D9EACF; (n = 16, rank 0) gives 0x0123456789ABCDEF; (n = 16, rank 1) gives 0x0123456789ABCDFE; (n = 16, rank
// K_16 - 1) gives 0xF0123456789ABCDE; (n = 0, rank 0) gives 0; (n = 1, rank 0) gives 0; (n = 4, rank 14) is RankTooLarge; (n = 1, rank 1) is RankTooLarge; (n = 0, rank 1) is RankTooLarge.
A3Result av321_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out);
// av321_next: *out = the permutation with the next rank. Examples: (0x012, 3) gives 0x021; (0x021, 3) gives 0x102; (0x102, 3) gives 0x120; (0x120, 3) gives 0x201; (0x201, 3) is NoNext;
// (0x0123, 4) gives 0x0132; (0x0132, 4) gives 0x0213; (0x2301, 4) gives 0x3012; (0x3012, 4) is NoNext; (0x01, 2) gives 0x10; (0x10, 2) is NoNext; (0x0123456789ABCDEF, 16) gives
// 0x0123456789ABCDFE; (0xEF0123456789ABCD, 16) gives 0xF0123456789ABCDE; (0xF0123456789ABCDE, 16) is NoNext; (0, 1) is NoNext; (0, 0) is NoNext.
A3Result av321_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::av321
