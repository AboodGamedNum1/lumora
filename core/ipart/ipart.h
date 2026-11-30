// Ranking of the integer partitions of n into exactly k parts, each part between 1 and m, written as a byte array parts[0], ..., parts[k - 1] with parts[0] >= parts[1] >= ... >= parts[k - 1]
// (one byte per part, largest part first). Limits: n, k and m are at most 32, and m is at least 1. The partitions are ranked in lexicographic order of the part sequence (parts[0] first, smaller
// first), ranks 0 to P(n, k, m) - 1 with no gaps. So the partitions of 4 into 2 parts, each at most 3, are [2 2] and [3 1] with the ranks 0 and 1 ([4 0] and [1 3] are not partitions in this
// representation: a part 0, and parts that increase); the partitions of 10 into 4 parts, each at most 5, are [3 3 2 2], [3 3 3 1], [4 2 2 2], [4 3 2 1], [4 4 1 1], [5 2 2 1], [5 3 1 1] with the
// ranks 0 to 6. k = 0 has exactly one partition, the empty one, when n = 0, and none when n is above 0. The count P(n, k, m) is the number of such sequences; for n, k and m up to 32 it is at most
// 919 (reached at n = 32, k = 8, m = 32), so it fits a u32, and every count is returned as a u64.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr tables
// (a per-call local array is allowed, at most 300000 bytes in total). Cost: a few tens of thousands of elementary steps at most per call; a loop over all partitions or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::ipart {
constexpr std::uint32_t kMaxN = 32u;  // n, k and m
enum class IpResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadParts = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null pointer (any pointer argument, even when k = 0) gives NullArgument; then n above 32, k above 32, m = 0 or m above 32 gives BadArgument; then (functions with
// a parts array) an invalid parts array gives BadParts (valid: every part from 1 to m, the parts not increasing, and the sum of the k parts equal to n; k = 0 is valid only for n = 0); then
// (ipart_unrank) a rank of P(n, k, m) or more gives RankTooLarge (so any rank is RankTooLarge when the count is 0); ipart_next gives NoNext when the parts are the last partition. Nothing is
// written on a failure (for ipart_next the array is left unchanged).
//
// ipart_count: *out = P(n, k, m). Examples: (n 0, k 0, m 1) = 1; (5, 0, 3) = 0; (4, 2, 3) = 2; (4, 2, 2) = 1; (6, 3, 3) = 2; (6, 3, 4) = 3; (7, 3, 7) = 4; (8, 4, 4) = 4; (10, 4, 5) = 7; (12, 5, 6) = 11;
// (16, 6, 8) = 31; (20, 7, 9) = 70; (24, 8, 12) = 174; (30, 9, 10) = 411; (32, 8, 32) = 919; (32, 10, 32) = 807; (32, 16, 32) = 231; (32, 1, 32) = 1; (32, 1, 31) = 0; (32, 2, 31) = 16; (32, 32, 32) = 1;
// (32, 32, 1) = 1; (5, 5, 1) = 1; (5, 2, 1) = 0; n = 33, k = 33 or m = 33 are BadArgument, and so are m = 0 and n = 4294967295.
IpResult ipart_count(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t* out);
// ipart_rank: *out = the rank of the parts. Examples: ([2 2]; n 4, k 2, m 3) has rank 0 and [3 1] rank 1 (the last); ([3 3 2 2]; n 10, k 4, m 5) has rank 0, [4 3 2 1] rank 3, [5 2 2 1] rank 5 and
// [5 3 1 1] rank 6 (the last); ([5 2 2 2 1]; n 12, k 5, m 6) has rank 6; ([5 5 3 1 1 1]; n 16, k 6, m 8) has rank 15; ([6 5 5 1 1 1 1]; n 20, k 7, m 9) has rank 35; ([8 4 3 3 3 1 1 1]; n 24, k 8, m 12)
// has rank 100; ([11 4 4 4 3 3 2 1]; n 32, k 8, m 32) has rank 500, [4 4 4 4 4 4 4 4] rank 0 and [25 1 1 1 1 1 1 1] rank 918 (the last); ([31 1]; n 32, k 2, m 31) has rank 15 (the last); ([32]; n 32,
// k 1, m 32) has rank 0; (empty; n 0, k 0, m 1) has rank 0. BadParts: ([1 3]; n 4, k 2, m 3: increasing parts), ([4 1]; n 5, k 2, m 3: a part above m), ([4 0]; n 4, k 2, m 4: a part 0),
// ([3 2 1]; n 6, k 3, m 2: a part above m), ([2 3 2]; n 7, k 3, m 3: increasing), ([2 2 1]; n 6, k 3, m 4: wrong sum), (empty; n 1, k 0, m 3: wrong sum).
IpResult ipart_rank(const std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m, std::uint64_t* out);
// ipart_unrank: parts[0..k-1] = the partition with the given rank (the inverse of ipart_rank); the array has k bytes. Examples: (n 4, k 2, m 3, rank 1) gives [3 1]; (n 10, k 4, m 5, rank 5) gives
// [5 2 2 1]; (n 12, k 5, m 6, rank 6) gives [5 2 2 2 1]; (n 16, k 6, m 8, rank 15) gives [5 5 3 1 1 1]; (n 20, k 7, m 9, rank 35) gives [6 5 5 1 1 1 1]; (n 24, k 8, m 12, rank 100) gives
// [8 4 3 3 3 1 1 1]; (n 32, k 8, m 32, rank 500) gives [11 4 4 4 3 3 2 1]; (n 32, k 8, m 32, rank 0) gives [4 4 4 4 4 4 4 4]; (n 32, k 8, m 32, rank 918) gives [25 1 1 1 1 1 1 1]; (n 30, k 9, m 10, rank 200)
// gives [8 5 4 4 2 2 2 2 1]; (n 32, k 10, m 32, rank 806) gives [23 1 1 1 1 1 1 1 1 1]; (n 32, k 1, m 32, rank 0) gives [32]; (n 0, k 0, m 1, rank 0) gives nothing (no byte written); (n 4, k 2, m 3,
// rank 2) is RankTooLarge; (n 5, k 0, m 3, rank 0) is RankTooLarge; (n 32, k 1, m 31, rank 0) is RankTooLarge.
IpResult ipart_unrank(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t rank, std::uint8_t* parts);
// ipart_next: replaces parts by the partition with the next rank (in place; the array is unchanged on a failure). Examples: (n 4, k 2, m 3): [2 2] gives [3 1], [3 1] is NoNext; (n 10, k 4, m 5): [3 3 2 2]
// gives [3 3 3 1], [3 3 3 1] gives [4 2 2 2], [4 4 1 1] gives [5 2 2 1], [5 3 1 1] is NoNext; (n 32, k 8, m 32): [4 4 4 4 4 4 4 4] gives [5 4 4 4 4 4 4 3]; (n 32, k 1, m 32): [32] is NoNext; (n 0, k 0,
// m 1) is NoNext.
IpResult ipart_next(std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::ipart
