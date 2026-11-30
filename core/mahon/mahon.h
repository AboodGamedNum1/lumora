// Ranking of the permutations of {0, ..., n - 1} with exactly k inversions (the Mahonian numbers), written as a byte array perm[0], ..., perm[n - 1] (one byte per value). An inversion is a pair
// i < j with perm[i] > perm[j]. Limits: n is at most 16 and k is at most 120 (= 16 * 15 / 2). The permutations are ranked in lexicographic order of the sequence (perm[0] first, smaller first),
// ranks 0 to M(n, k) - 1 with no gaps, where M(n, k) is the number of such permutations (M(n, k) = 0 for k above n (n - 1) / 2). So the permutations of 3 elements with 1 inversion are [0 2 1] and
// [1 0 2] (ranks 0 and 1), and the permutations of 4 elements with 2 inversions are [0 2 3 1], [0 3 1 2], [1 0 3 2], [1 2 0 3], [2 0 1 3] (ranks 0 to 4). n = 0 has exactly one permutation, the empty
// one, and it has 0 inversions (so k = 0 gives count 1 and every k above 0 gives count 0). The largest count is M(16, 60) = 738680521142, so every count fits a u64 (and every partial sum of a rank).
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr tables
// (a per-call local array is allowed, at most 300000 bytes in total). Cost: a few tens of thousands of elementary steps at most per call; a loop over all permutations or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::mahon {
constexpr std::uint32_t kMaxN = 16u;
constexpr std::uint32_t kMaxK = 120u;
enum class MhResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadPerm = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null pointer (any pointer argument, even when n = 0) gives NullArgument; then n above 16 or k above 120 gives BadArgument; then (functions with a perm array) an
// invalid array gives BadPerm (valid: the n bytes are a permutation of 0 to n - 1, that is every value below n and no value twice, and the number of inversions is exactly k; n = 0 is valid only for
// k = 0); then (mahon_unrank) a rank of M(n, k) or more gives RankTooLarge (so any rank is RankTooLarge when the count is 0); mahon_next gives NoNext when the array is the last permutation of its kind.
// Nothing is written on a failure (for mahon_next the array is left unchanged).
//
// mahon_count: *out = M(n, k). Examples: (n 0, k 0) = 1; (1, 1) = 0; (2, 1) = 1; (3, 1) = 2; (4, 2) = 5; (5, 4) = 20; (5, 11) = 0; (6, 7) = 101; (8, 14) = 3836; (10, 22) = 250749; (12, 33) = 25598186; (16, 0) = 1; (16, 1) = 15; (16, 60) = 738680521142; (16, 119) = 15; (16, 120) = 1; n = 17, k = 121 and n = 4294967295 are BadArgument.
MhResult mahon_count(std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// mahon_rank: *out = the rank of the permutation. Examples: ([0 2 4 3 1]; n 5, k 4) has rank 0; ([4 0 1 2 3]; n 5, k 4) has rank 19; ([2 4 0 5 1 3]; n 6, k 7) has rank 50; ([2 4 5 6 0 7 3 1]; n 8, k 14) has rank 1000; ([3 9 2 0 8 7 1 4 5 6]; n 10, k 22) has rank 100000; ([2 9 1 0 15 11 13 6 10 14 4 12 7 5 8 3]; n 16, k 60) has rank 100000000000; ([15 14 13 12 6 0 1 2 3 4 5 7 8 9 10 11]; n 16, k 60) has rank 738680521141; ([1 0 2 3 4 5 6 7 8 9 10 11 12 13 14 15]; n 16, k 1) has rank 14; ([14 15 13 12 11 10 9 8 7 6 5 4 3 2 1 0]; n 16, k 119) has rank 0; ([15 14 13 12 11 10 9 8 7 6 5 4 3 2 1 0]; n 16, k 120) has rank 0. BadPerm: ([0 0 1]; n 3, k 1: a value twice), ([0 3 1]; n 3, k 1: a value not below n), ([1 0 2]; n 3, k 2: wrong inversion count),
// ([0 1 2]; n 3, k 1: wrong inversion count), (empty; n 0, k 1: wrong inversion count).
MhResult mahon_rank(const std::uint8_t* perm, std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// mahon_unrank: perm[0..n-1] = the permutation with the given rank (the inverse of mahon_rank); the array has n bytes. Examples: (n 5, k 4, rank 0) gives [0 2 4 3 1]; (n 5, k 4, rank 19) gives [4 0 1 2 3]; (n 6, k 7, rank 50) gives [2 4 0 5 1 3]; (n 8, k 14, rank 1000) gives [2 4 5 6 0 7 3 1]; (n 10, k 22, rank 100000) gives [3 9 2 0 8 7 1 4 5 6]; (n 16, k 60, rank 100000000000) gives [2 9 1 0 15 11 13 6 10 14 4 12 7 5 8 3]; (n 16, k 60, rank 738680521141) gives [15 14 13 12 6 0 1 2 3 4 5 7 8 9 10 11]; (n 16, k 1, rank 14) gives [1 0 2 3 4 5 6 7 8 9 10 11 12 13 14 15]; (n 16, k 119, rank 0) gives [14 15 13 12 11 10 9 8 7 6 5 4 3 2 1 0]; (n 16, k 120, rank 0) gives [15 14 13 12 11 10 9 8 7 6 5 4 3 2 1 0]; (n 0, k 0, rank 0) gives nothing (no byte written);
// (n 5, k 4, rank 20) is RankTooLarge; (n 5, k 11, rank 0) is RankTooLarge; (n 1, k 1, rank 0) is RankTooLarge.
MhResult mahon_unrank(std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint8_t* perm);
// mahon_next: replaces perm by the permutation with the next rank (in place; the array is unchanged on a failure). Examples: (n 5, k 4): [0 2 4 3 1] gives [0 3 2 4 1]; (n 5, k 4): [1 2 4 0 3] gives [1 3 0 4 2]; (n 6, k 7): [2 4 0 5 1 3] gives [2 4 1 0 5 3]; (n 8, k 14): [2 4 5 6 0 7 3 1] gives [2 4 5 6 1 3 7 0]; (n 10, k 22): [3 9 2 0 8 7 1 4 5 6] gives [3 9 2 1 0 6 8 7 5 4]; (n 16, k 60): [2 9 1 0 15 11 13 6 10 14 4 12 7 5 8 3] gives [2 9 1 0 15 11 13 6 10 14 4 12 7 8 3 5]; (n 5, k 4): [4 0 1 2 3] is NoNext; (n 16, k 120): [15 14 13 12 11 10 9 8 7 6 5 4 3 2 1 0] is NoNext; (n 16, k 60): [15 14 13 12 6 0 1 2 3 4 5 7 8 9 10 11] is NoNext; (n 0, k 0) is NoNext.
MhResult mahon_next(std::uint8_t* perm, std::uint32_t n, std::uint32_t k);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::mahon
