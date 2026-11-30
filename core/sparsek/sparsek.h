// Ranking of the k-element subsets of {0, ..., n - 1} whose chosen elements are at least g apart (n, k and g at most 64, g at least 1), as u64 masks: bit i of the mask is set when the element i is
// chosen. A mask is valid for (n, k, g) when it has no bit at position n or above (tested only for n below 64: for n = 64 there is no such bit and nothing is shifted by 64), exactly k bits set,
// and any two set bits at least g positions apart (g = 1 allows adjacent bits; for k below 2 the distance rule is empty). The valid masks are ranked in numeric order: ranks 0 to M(n, k, g) - 1 with no
// gaps. For n = 5, k = 2, g = 2 the six valid masks in rank order are 0x5, 0x9, 0xA, 0x11, 0x12, 0x14; for n = 6, k = 3, g = 2 the four are 0x15, 0x25, 0x29, 0x2A; for n = 8, k = 3, g = 3 the four are
// 0x49, 0x89, 0x91, 0x92. The count is M(n, k, g) = 1 for k = 0 (the empty set, mask 0, for every n and g); otherwise, with t = n - (k - 1)(g - 1), it is the binomial C(t, k) when t >= k and 0 when t < k
// (t can be negative: the computation must not wrap). Every count fits a u64: the largest is M(64, 32, 1) = C(64, 32) = 1832624140942590534.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr
// tables (a per-call local array is allowed). A shift by 64 or more is not allowed anywhere. Cost: a few thousand elementary steps at most per call; a loop over all subsets or all ranks is not
// acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::sparsek {
constexpr std::uint32_t kMaxN = 64u;  // n, k and g
enum class SkResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 64, k above 64, g = 0 or g above 64 gives BadArgument (k above n is allowed: the count is 0); then (functions with a
// mask) an invalid mask gives BadMask; then (sparsek_unrank) a rank of M(n, k, g) or more gives RankTooLarge (so every rank is RankTooLarge when the count is 0); sparsek_next gives NoNext when the mask is
// the last valid subset. Nothing is written to *out on a failure.
//
// sparsek_count: *out = M(n, k, g). Examples: (n 0, k 0, g 1) = 1; (5, 0, 3) = 1; (4, 2, 1) = 6; (5, 2, 2) = 6; (6, 3, 2) = 4; (10, 3, 3) = 20; (7, 3, 3) = 1; (8, 3, 3) = 4; (12, 3, 4) = 20;
// (12, 3, 5) = 4; (12, 4, 4) = 0; (20, 5, 3) = 792; (30, 6, 4) = 5005; (40, 7, 5) = 11440; (64, 1, 64) = 64; (64, 2, 63) = 1; (64, 2, 64) = 0; (64, 16, 4) = 969; (64, 8, 8) = 6435;
// (64, 21, 3) = 2024; (64, 22, 3) = 1; (64, 32, 1) = 1832624140942590534; (63, 32, 1) = 916312070471295267; (64, 33, 2) = 0; (64, 64, 1) = 1; (64, 0, 64) = 1; (5, 6, 1) = 0; (3, 2, 5) = 0.
// n = 65, k = 65, g = 0 and g = 65 give BadArgument, and so do n, k and g equal to 4294967295.
SkResult sparsek_count(std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t* out);
// sparsek_rank: *out = the rank of the mask. Examples: (mask 0x5, n 5, k 2, g 2) has rank 0; (0x12, 5, 2, 2) has rank 4; (0x14, 5, 2, 2) has rank 5 (the last); (0x15, 6, 3, 2) has rank 0 and (0x2A, 6, 3, 2)
// rank 3; (0x49, 8, 3, 3) has rank 0 and (0x92, 8, 3, 3) rank 3; (0x9, 4, 2, 3) has rank 0; (0x0, 5, 0, 3) has rank 0; (0x8000000000000001, 64, 2, 63) has rank 0; (0xFFFFFFFFFFFFFFFF, 64, 64, 1)
// has rank 0; (0xFFFFFFFF, 64, 32, 1) has rank 0; (0xFFFFFFFF00000000, 64, 32, 1) has rank 1832624140942590533 (the last); (0x9249249249249249, 64, 22, 3) has rank 0; (0x9249249249249248, 64, 21, 3) has rank 2023
// (the last). BadMask: (0x3, 2, 2, 2) (adjacent bits, g = 2), (0x6, 4, 2, 2) (adjacent), (0x9, 4, 2, 4) (distance 3, g = 4), (0x1, 0, 0, 1) (a bit at position n for n = 0), (0x0, 4, 1, 1) (wrong bit count),
// (0x100, 8, 1, 1) (a bit at position 8 for n = 8), (0xFFFFFFFFFFFFFFFF, 64, 64, 2), (0x8000000000000001, 64, 2, 64). A (n, k, g) with count 0 has no valid mask, so every mask is BadMask.
SkResult sparsek_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t* out);
// sparsek_unrank: *out = the mask with the given rank (the inverse of sparsek_rank). Examples: (n 10, k 3, g 3, rank 5) gives 0x111; (12, 3, 4, 2) gives 0x221; (40, 7, 5, 5000) gives 0x4108210021;
// (64, 21, 3, 1000) gives 0x9244924921249249; (64, 21, 3, 5) gives 0x2492249249249249; (64, 21, 3, 2023) gives 0x9249249249249248; (64, 32, 1, 100000000000000000) gives 0xF83E3B2BEA04D87;
// (64, 32, 1, 0) gives 0xFFFFFFFF; (64, 32, 1, 1832624140942590533) gives 0xFFFFFFFF00000000; (63, 32, 1, 916312070471295266) gives 0x7FFFFFFF80000000; (64, 22, 3, 0) gives 0x9249249249249249;
// (64, 2, 63, 0) gives 0x8000000000000001; (64, 1, 64, 0) gives 0x1; (64, 1, 64, 63) gives 0x8000000000000000; (64, 64, 1, 0) gives 0xFFFFFFFFFFFFFFFF; (64, 0, 64, 0) gives 0; (4, 2, 1, 6) is
// RankTooLarge; (64, 2, 64, 0) is RankTooLarge (count 0); (5, 6, 1, 0) is RankTooLarge; (7, 3, 3, 1) is RankTooLarge.
SkResult sparsek_unrank(std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t rank, std::uint64_t* out);
// sparsek_next: *out = the valid mask with the next rank. Examples: (0x5, 5, 2, 2) gives 0x9; (0x9, 5, 2, 2) gives 0xA; (0xA, 5, 2, 2) gives 0x11; (0x12, 5, 2, 2) gives 0x14; (0x14, 5, 2, 2) is NoNext;
// (0x49, 8, 3, 3) gives 0x89; (0x91, 8, 3, 3) gives 0x92; (0x92, 8, 3, 3) is NoNext; (0xFFFFFFFF, 64, 32, 1) gives 0x17FFFFFFF; (0xFFFFFFFF00000000, 64, 32, 1) is NoNext;
// (0x8000000000000001, 64, 2, 63) is NoNext; (0x0, 5, 0, 3) is NoNext; (0xFFFFFFFFFFFFFFFF, 64, 64, 1) is NoNext; (0x2492249249249249, 64, 21, 3) gives 0x2492449249249249.
SkResult sparsek_next(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::sparsek
