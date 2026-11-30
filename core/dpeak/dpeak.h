// Ranking of the Dyck words of semilength n (n at most 20) with exactly k peaks (k at most 20), as u64 masks: the Narayana words. A word of 2n characters is the mask whose most significant used bit
// (bit 2n - 1) is the first character and whose bit 0 is the last; the character '(' is the bit 0 and ')' is the bit 1 (the same layout as core/dyck and core/hdyck). A peak is an occurrence of "()"
// (a '(' directly followed by a ')'). A mask is valid for (n, k) when it has no bit at position 2n or above (tested only for 2n below 64), every prefix has at least as many '(' as ')', the
// final height is 0 and the word has exactly k peaks. n = 0 has exactly one valid mask, 0, and only for k = 0 (the empty word has no peak). The valid masks are ranked in numeric order, which is the
// lexicographic order with '(' before ')': ranks 0 to P(n, k) - 1 with no gaps, P(n, k) the number of valid masks. P(n, k) is the Narayana number C(n, k) C(n, k - 1) / n for n and k at least 1 and k
// at most n; it is 0 for k = 0 with n at least 1, for k above n with n at least 1, and for n = 0 with k at least 1. The largest count for n at most 20 is P(20, 10) = 1551580888. For n = 3 and k = 2 the
// three valid masks in rank order are 0xB, 0xD, 0x13 (the words (()()), (())(), ()(())); n = 3 has the counts 0, 1, 3, 1 for k = 0 to 3.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr tables
// (a per-call local array is allowed, at most 300000 bytes in total). A shift by 64 or more is not allowed anywhere. Cost: a few tens of thousands of elementary steps at most per call; a loop over
// all words or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::dpeak {
constexpr std::uint32_t kMaxN = 20u;  // n and k
enum class DpResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 20 or k above 20 gives BadArgument; then (functions with a mask) an invalid mask gives BadMask; then
// (dpeak_unrank) a rank of P(n, k) or more gives RankTooLarge (so every rank is RankTooLarge when the count is 0); dpeak_next gives NoNext when the mask is the last valid word. Nothing is
// written to *out on a failure.
//
// dpeak_count: *out = P(n, k). Examples: (n 0, k 0) = 1; (0, 1) = 0; (1, 0) = 0; (1, 1) = 1; (2, 1) = 1; (2, 2) = 1; (3, 1) = 1; (3, 2) = 3; (3, 3) = 1; (4, 2) = 6; (5, 3) = 20; (6, 3) = 50;
// (8, 4) = 490; (10, 5) = 5292; (12, 6) = 60984; (16, 8) = 9202050; (20, 10) = 1551580888; (20, 0) = 0; (20, 1) = 1; (20, 2) = 190; (20, 19) = 190; (20, 20) = 1. For n = 4 the counts for k = 0 to 5
// are 0, 1, 6, 6, 1, 0, for n = 5 they are 0, 1, 10, 20, 10, 1, 0 (k = 6 is 0), and for n = 6 for k = 0 to 7 they are 0, 1, 15, 50, 50, 15, 1, 0. n = 21 and k = 21 give BadArgument, and so do n
// and k equal to 4294967295.
DpResult dpeak_count(std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// dpeak_rank: *out = the rank of the mask. Examples: (mask 0xB, n 3, k 2) has rank 0, 0xD rank 1, 0x13 rank 2 (the last); (0x7, 3, 1) has rank 0 (the only word); (0x15, 3, 3) has rank 0 (the only
// word); (0x1, 1, 1) has rank 0; (0x5, 2, 2) has rank 0; (0, 0, 0) has rank 0; for n 4 and k 2 the six masks in order are 0x17, 0x1B, 0x1D, 0x27, 0x33, 0x47 with ranks 0 to 5; (0xFFFFF, 20, 1)
// has rank 0; (0x5555555555, 20, 20) has rank 0; (0x5555555553, 20, 19) has rank 189 (the last); (0x400007FFFF, 20, 2) has rank 189 (the last); (0x155557FF, 20, 10) has rank 0; (0x55554007FF, 20, 10)
// has rank 1551580887 (the last); (0x28C89B0DF7, 20, 10) has rank 1000000000; (0x100F803FFF, 20, 3) has rank 10000. BadMask: (0xB, 3, 1) (two peaks), (0xB, 3, 3), (0x15, 3, 2) (three peaks),
// (0x7, 3, 2), (0x1B, 3, 2) (a prefix below 0), (0x38, 3, 1) (ends at height 3), (0x3, 1, 1) (a prefix below 0), (0x2, 1, 1), (0x0, 1, 1), (0x0, 0, 1) (n = 0 has no word with a peak),
// (0x1, 0, 0) (a bit at position 0 for n = 0), (0xFFFFF, 20, 2), (0x15555555555, 20, 20) (a bit at position 2n), (0xFFFFFFFFFFFFFFFF, 20, 20).
DpResult dpeak_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// dpeak_unrank: *out = the mask with the given rank (the inverse of dpeak_rank). Examples: (n 3, k 2, rank 2) gives 0x13; (8, 4, 100) gives 0xE5B; (10, 5, 2000) gives 0x1663D; (12, 6, 10000) gives
// 0xA33EB; (16, 8, 1000000) gives 0x65B12FD; (20, 10, 1000000000) gives 0x28C89B0DF7; (20, 10, 0) gives 0x155557FF; (20, 10, 1551580887) gives 0x55554007FF; (20, 3, 10000) gives 0x100F803FFF;
// (20, 15, 1000) gives 0x2AAB5ED55; (20, 1, 0) gives 0xFFFFF; (20, 20, 0) gives 0x5555555555; (20, 2, 100) gives 0x603FFFF; (20, 19, 189) gives 0x5555555553; (0, 0, 0) gives 0; (3, 2, 3) is
// RankTooLarge; (1, 0, 0) is RankTooLarge (count 0); (20, 5, 100000000) is RankTooLarge (count 3755844); (20, 0, 0) is RankTooLarge.
DpResult dpeak_unrank(std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint64_t* out);
// dpeak_next: *out = the valid mask with the next rank. Examples: for n 4 and k 2 the six masks in order are 0x17, 0x1B, 0x1D, 0x27, 0x33, 0x47 and each one gives the next (0x17 gives 0x1B,
// 0x1D gives 0x27, 0x33 gives 0x47) and 0x47 is NoNext; (0x155557FF, 20, 10) gives 0x15555BFF; (0x15555BFF, 20, 10) gives 0x15555DFF; (0x28C89B0DF7, 20, 10) gives 0x28C89B0DFB;
// (0x5555555555, 20, 20) is NoNext; (0xFFFFF, 20, 1) is NoNext; (0, 0, 0) is NoNext.
DpResult dpeak_next(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::dpeak
