// Ranking of k-subsets of {0, ..., n - 1} (n at most 64) stored as u64 bitmasks (bit i set when the element i is chosen) in the revolving door Gray order. The order is defined by the recursion
// R(n, 0) = (the empty set) and R(n, k) = R(n - 1, k) followed by the reverse of R(n - 1, k - 1) with the element n - 1 added to every set (R(n, k) is empty for k above n). Two neighbours differ by
// exactly one element swapped out and one swapped in. So R(5, 2) is the ten masks 0b00011, 0b00110, 0b00101, 0b01100, 0b01010, 0b01001, 0b11000, 0b10100, 0b10010, 0b10001 (ranks 0 to 9), R(4, 3) is
// 0b0111, 0b1101, 0b1110, 0b1011, and R(4, 1) is 0b0001, 0b0010, 0b0100, 0b1000. The k-subsets of n elements get the ranks 0 to C(n, k) - 1 with no gaps; every C(n, k) for n at most 64 fits a u64 (the
// largest is C(64, 32) = 1832624140942590534). The first mask of every (n, k) is the k lowest bits and the last is bit n - 1 together with the k - 1 lowest bits (for k at least 1).
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr tables (a
// per-call local array is allowed). A shift by 64 or more is not allowed anywhere. Cost: a few thousand elementary steps at most per call; a loop over all masks or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::revdoor {
constexpr std::uint32_t kMaxN = 64u;
enum class RdResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 64 or k above n gives BadArgument; then (functions with a mask) a mask with a bit at position n or above, or
// with a popcount different from k, gives BadMask; then (rdoor_unrank) a rank of C(n, k) or more gives RankTooLarge; rdoor_next gives NoNext when the mask is the last of its kind. Nothing is written
// to *out on a failure. n = 0 and k = 0 are valid: the only 0-subset is the mask 0 (C(n, 0) = 1) and C(0, 0) = 1.
//
// rdoor_count: *out = C(n, k). Examples: C(0, 0) = 1, C(5, 2) = 10, C(10, 4) = 210, C(64, 0) = 1, C(64, 1) = 64, C(64, 2) = 2016, C(64, 16) = 488526937079580, C(64, 32) = 1832624140942590534,
// C(64, 40) = 250649105469666120, C(64, 64) = 1.
RdResult rdoor_count(std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// rdoor_rank: *out = the rank of mask in R(n, k). Examples: for n = 5, k = 2 the masks 0b00011, 0b00110, 0b00101, 0b01100, 0b01010, 0b01001, 0b11000, 0b10100, 0b10010, 0b10001 have the ranks 0 to 9; for
// n = 4, k = 3 the masks 0b0111, 0b1101, 0b1110, 0b1011 have the ranks 0 to 3; (0x151, 10, 4) has rank 100; (0xF, 10, 4) has rank 0; (0x207, 10, 4) has rank 209 (the last); (0x19A18, 20, 7) has rank
// 12345; (0x3A951937, 32, 16) has rank 100000000; (0x3, 64, 2) has rank 0; (0x200400000000, 64, 2) has rank 1000; (0x8000000000000001, 64, 2) has rank 2015 (the last); (0x8000000000000000, 64, 1) has
// rank 63; (0x2080004280180421, 64, 10) has rank 100000000000; (0x45149420A00C02C, 64, 16) has rank 100000000000000; (0xFFFFFFFF, 64, 32) has rank 0; (0x800000007FFFFFFF, 64, 32) has rank
// 1832624140942590533 (the last); (0xCED47E0752C9C4B8, 64, 32) has rank 1000000000000000000; (0xCD8ED9F5FBC7B155, 64, 40) has rank 100000000000000000; (0x7FFFFFFFFFFFFFFF, 64, 63) has rank 0;
// (0xBFFFFFFFFFFFFFFF, 64, 63) has rank 63 (the last); the mask of all 64 bits (n = 64, k = 64) has rank 0; the mask 0 (k = 0) has rank 0. BadMask: (0x20, 5, 2) (a bit at position 5 for n = 5, and
// popcount 1), (0x7, 5, 2) (popcount 3), (0x0, 5, 2), (0x40, 5, 1) (a bit at position n or above), (0xFFFFFFFFFFFFFFFF, 64, 63).
RdResult rdoor_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// rdoor_unrank: *out = the mask with the given rank in R(n, k) (the inverse of rdoor_rank). Examples: (n 5, k 2, rank 3) gives 0b01100; (10, 4, 100) gives 0x151; (10, 4, 0) gives 0xF; (10, 4, 209) gives
// 0x207; (20, 7, 12345) gives 0x19A18; (32, 16, 100000000) gives 0x3A951937; (64, 2, 1000) gives 0x200400000000; (64, 3, 5000) gives 0x140000200; (64, 10, 100000000000) gives 0x2080004280180421;
// (64, 16, 100000000000000) gives 0x45149420A00C02C; (40, 20, 100000000000) gives 0xE666B0256E; (64, 32, 0) gives 0xFFFFFFFF; (64, 32, 1) gives 0x1BFFFFFFF; (64, 32, 2) gives 0x1EFFFFFFF; (64, 32,
// 1832624140942590533) gives 0x800000007FFFFFFF; (64, 32, 1000000000000000000) gives 0xCED47E0752C9C4B8; (64, 40, 100000000000000000) gives 0xCD8ED9F5FBC7B155; (64, 63, 0) gives 0x7FFFFFFFFFFFFFFF; (64, 63,
// 63) gives 0xBFFFFFFFFFFFFFFF; (64, 64, 0) gives 0xFFFFFFFFFFFFFFFF; (64, 0, 0) gives 0; (5, 2, 10) is RankTooLarge; (64, 1, 64) is RankTooLarge; (0, 0, 1) is RankTooLarge.
RdResult rdoor_unrank(std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint64_t* out);
// rdoor_next: *out = the mask with the next rank in R(n, k); the last mask gives NoNext, and so does every call with k = 0. Examples (n 5, k 2): 0b00011 gives 0b00110, 0b00110 gives 0b00101, 0b00101 gives
// 0b01100, 0b01100 gives 0b01010, 0b10010 gives 0b10001 and 0b10001 is NoNext; (0x151, 10, 4) gives 0x170; (0x8000000000000002, 64, 2) gives 0x8000000000000001; (0x8000000000000001, 64, 2) is NoNext;
// (0xCED47E0752C9C4B8, 64, 32) gives 0xCED47E0752C9C4B4; (0xFFFFFFFF, 64, 32) gives 0x1BFFFFFFF; (0x800000007FFFFFFF, 64, 32) is NoNext; (0x8000000000000000, 64, 1) is NoNext; (0x0, 64, 0) is NoNext.
RdResult rdoor_next(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::revdoor
