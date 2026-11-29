// Ranking of the bounded compositions: the sequences of k parts, each part between 1 and m, with the sum n, written as a byte array parts[0], ..., parts[k - 1] (one byte per part).
// They are ranked in lexicographic order of the part sequence (parts[0] first). Limits: n, k and m are at most 64, and m is at least 1. So the compositions of 4 into 2 parts, each at
// most 3, are (1, 3), (2, 2), (3, 1) with the ranks 0, 1, 2; the compositions of 6 into 3 parts, each at most 3, are (1, 2, 3), (1, 3, 2), (2, 1, 3), (2, 2, 2), (2, 3, 1), (3, 1, 2), (3, 2, 1)
// with the ranks 0 to 6 (the sequences (1, 1, 4) and (4, 1, 1) are not allowed: a part above m). k = 0 has exactly one composition, the empty one, when n = 0, and none when n is above 0. The
// count C(n, k, m) is the number of such sequences; it is at most C(63, 31) = 916312070471295267 for every n, k, m up to 64, so every count fits a u64.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr
// tables (a per-call local array is allowed). Cost: a few tens of thousands of elementary steps at most per call; a loop over all compositions or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::bcomp {
constexpr std::uint32_t kMaxN = 64u;  // n, k and m
enum class BcResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadParts = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null pointer (any pointer argument, even when k = 0) gives NullArgument; then n above 64, k above 64, m = 0 or m above 64 gives BadArgument; then (functions
// with a parts array) an invalid parts array gives BadParts (valid: every part from 1 to m, and the sum of the k parts equal to n; k = 0 is valid only for n = 0); then (bcomp_unrank) a rank of
// C(n, k, m) or more gives RankTooLarge (so any rank is RankTooLarge when the count is 0); bcomp_next gives NoNext when the parts are the last composition. Nothing is written on a failure
// (for bcomp_next the array is left unchanged).
//
// bcomp_count: *out = C(n, k, m). Examples: (n 0, k 0, m 1) = 1; (5, 0, 3) = 0; (4, 2, 3) = 3; (6, 3, 3) = 7; (5, 3, 2) = 3; (7, 2, 3) = 0; (8, 8, 1) = 1; (9, 3, 9) = 28; (10, 4, 4) = 44;
// (12, 5, 3) = 30; (20, 6, 5) = 1506; (40, 20, 3) = 377379369; (64, 1, 64) = 1; (64, 1, 63) = 0; (64, 2, 63) = 63; (64, 10, 10) = 271421810; (64, 16, 64) = 122131734269895;
// (64, 32, 2) = 1; (64, 32, 64) = 916312070471295267; (64, 64, 64) = 1; n = 65, k = 65 or m = 65 are BadArgument, and so are m = 0 and n = 4294967295.
BcResult bcomp_count(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t* out);
// bcomp_rank: *out = the rank of the parts. Examples: (parts 1 3; k 2, n 4, m 3) has rank 0; (2 2) rank 1; (3 1) rank 2; for (n 6, k 3, m 3): (2 2 2) has rank 3 and (3 2 1) rank 6; for
// (n 10, k 4, m 4): (1 1 4 4) has rank 0, (2 1 3 4) rank 10, (2 2 3 3) rank 13, (4 4 1 1) rank 43 = last; for (n 20, k 6, m 5): (3 3 3 3 4 4) has rank 547 and (5 5 5 3 1 1) rank 1505 = last;
// for (n 12, k 5, m 3): (2 3 3 2 2) has rank 12 and (3 3 3 2 1) rank 29; for (n 9, k 3, m 9): (3 3 3) has rank 15 and (2 3 4) rank 9; (empty; k 0, n 0, m 1) has rank 0. BadParts: (1 4; k 2, n 5,
// m 3: a part above m), (0 4; k 2, n 4, m 4: a part 0), (1 1 3; k 3, n 6, m 3: wrong sum), (empty; k 0, n 1, m 3: wrong sum).
BcResult bcomp_rank(const std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m, std::uint64_t* out);
// bcomp_unrank: parts[0..k-1] = the composition with the given rank (the inverse of bcomp_rank); the array has k bytes. Examples: (n 6, k 3, m 3, rank 4) gives 2 3 1; (n 10, k 4, m 4, rank
// 22) gives 3 1 2 4; (n 20, k 6, m 5, rank 100) gives 1 4 5 1 5 4; (n 12, k 5, m 3, rank 10) gives 2 3 2 3 2; (n 64, k 32, m 64, rank 0) gives thirty-one parts 1 and then 33; (n 64, k 32,
// m 64, rank 916312070471295266, the last) gives 33 and then thirty-one parts 1; (n 64, k 2, m 63, rank 0) gives 1 63 and (rank 62) gives 63 1; (n 64, k 1, m 64, rank 0) gives 64;
// (n 64, k 64, m 64, rank 0) gives sixty-four parts 1; (n 64, k 10, m 10, rank 200000000) gives 9 3 6 5 8 9 3 4 8 9; (n 40, k 20, m 3, rank 100000000) gives 1 3 2 2 1 1 3 3 3 1 2 2 3 2 3 2 3 1 1 1;
// (n 0, k 0, m 1, rank 0) gives nothing (no byte written); (n 4, k 2, m 3, rank 3) is RankTooLarge; (n 5, k 0, m 3, rank 0) is RankTooLarge; (n 7, k 2, m 3, rank 0) is RankTooLarge.
BcResult bcomp_unrank(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t rank, std::uint8_t* parts);
// bcomp_next: replaces parts by the composition with the next rank (in place; the array is unchanged on a failure). Examples: (n 4, k 2, m 3): 1 3 gives 2 2, 2 2 gives 3 1, 3 1 is
// NoNext; (n 10, k 4, m 4): 1 1 4 4 gives 1 2 3 4, 1 2 3 4 gives 1 2 4 3, 4 4 1 1 is NoNext; (n 6, k 3, m 3): 2 2 2 gives 2 3 1, 3 2 1 is NoNext; (n 64, k 1, m 64): 64 is NoNext; (n 0, k 0, m 1)
// is NoNext.
BcResult bcomp_next(std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::bcomp
