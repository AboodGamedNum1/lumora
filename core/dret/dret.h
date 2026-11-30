// Ranking of the Dyck words of semilength n (n at most 24) with exactly d returns to the axis (d at most 24), as u64 masks: the words made of exactly d primitive components (ballot words). A word
// of 2n characters is the mask whose most significant used bit (bit 2n - 1) is the first character and whose bit 0 is the last; the character '(' is the bit 0 and ')' is the bit 1 (the same layout
// as core/dyck, core/hdyck and core/dpeak). A return is a position (1 to 2n) after which the prefix height is 0, so the last position is always a return and the word "()()()" has 3 returns. A mask is
// valid for (n, d) when it has no bit at position 2n or above (tested only for 2n below 64), every prefix has at least as many '(' as ')', the final height is 0 and the word has exactly d returns.
// n = 0 has exactly one valid mask, 0, and only for d = 0 (the empty word has no return). The valid masks are ranked in numeric order, which is the lexicographic order with '(' before ')': ranks 0
// to R(n, d) - 1 with no gaps, R(n, d) the number of valid masks. R(n, d) is the ballot number d C(2n - d, n) / (2n - d) for n and d at least 1 and d at most n; it is 0 for d = 0 with n at least 1,
// for d above n with n at least 1, and for n = 0 with d at least 1. The largest count for n at most 24 is R(24, 1) = R(24, 2) = 343059613650 (both equal to the Catalan number C_23). For n = 3 the counts for d = 0 to 3 are 0, 2, 2, 1, and the five words of n = 3 in rank order are 0x7, 0xB (d = 1), 0xD, 0x13 (d = 2) and 0x15 (d = 3).
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr tables
// (a per-call local array is allowed, at most 300000 bytes in total). A shift by 64 or more is not allowed anywhere. Cost: a few tens of thousands of elementary steps at most per call; a loop over
// all words or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::dret {
constexpr std::uint32_t kMaxN = 24u;  // n and d
enum class DrResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 24 or d above 24 gives BadArgument; then (functions with a mask) an invalid mask gives BadMask; then
// (dret_unrank) a rank of R(n, d) or more gives RankTooLarge (so every rank is RankTooLarge when the count is 0); dret_next gives NoNext when the mask is the last valid word. Nothing is
// written to *out on a failure.
//
// dret_count: *out = R(n, d). Examples: (n 0, d 0) = 1; (0, 1) = 0; (1, 0) = 0; (1, 1) = 1; (2, 1) = 1; (2, 2) = 1; (3, 1) = 2; (3, 2) = 2; (3, 3) = 1; (4, 2) = 5; (5, 3) = 9; (6, 3) = 28; (8, 4) = 165;
// (10, 5) = 1001; (12, 6) = 6188; (16, 8) = 245157; (20, 10) = 10015005; (24, 12) = 417225900; (24, 0) = 0; (24, 1) = 343059613650; (24, 2) = 343059613650; (24, 3) = 251577050010; (24, 23) = 23;
// (24, 24) = 1. For n = 4 the counts for d = 0 to 5 are 0, 5, 5, 3, 1, 0, for n = 5 they are 0, 14, 14, 9, 4, 1, 0 (d = 6 is 0), and for n = 6 for d = 0 to 7 they are 0, 42, 42, 28, 14, 5, 1, 0. n = 25 and
// d = 25 give BadArgument, and so do n and d equal to 4294967295.
DrResult dret_count(std::uint32_t n, std::uint32_t d, std::uint64_t* out);
// dret_rank: *out = the rank of the mask. Examples: (mask 0x7, n 3, d 1) has rank 0 and 0xB rank 1 (the last); (0xD, 3, 2) has rank 0 and 0x13 rank 1 (the last); (0x15, 3, 3) has rank 0 (the only
// word); (0x1, 1, 1) has rank 0; (0x5, 2, 2) has rank 0; (0, 0, 0) has rank 0; for n 4 and d 2 the five masks in order are 0x1D, 0x2D, 0x33, 0x47, 0x4B with ranks 0 to 4; (0xFFFFFF, 24, 1) has rank 0;
// (0x2AAAAAAAAAAB, 24, 1) has rank 343059613649 (the last); (0x555555555555, 24, 24) has rank 0; (0x554D55555555, 24, 23) has rank 5; (0x7FFD55555, 24, 12) has rank 0; (0x555554AAAAAB, 24, 12)
// has rank 417225899 (the last); (0x5555411FAB, 20, 10) has rank 10000000; (0x1735, 8, 4) has rank 10. BadMask: (0xB, 3, 2) (one return), (0xD, 3, 1), (0x15, 3, 2) (three returns), (0x7, 3, 2),
// (0x1B, 3, 2) (a prefix below 0), (0x38, 3, 1) (ends at height 3), (0x3, 1, 1) (a prefix below 0), (0x2, 1, 1), (0x0, 1, 1), (0x0, 0, 1) (n = 0 has no word with a return), (0x1, 0, 0) (a bit at
// position 0 for n = 0), (0xFFFFFF, 24, 2), (0x1000000000000, 24, 24) (a bit at position 2n), (0xFFFFFFFFFFFFFFFF, 24, 24).
DrResult dret_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t d, std::uint64_t* out);
// dret_unrank: *out = the mask with the given rank (the inverse of dret_rank). Examples: (n 3, d 2, rank 1) gives 0x13; (8, 4, 10) gives 0x1735; (10, 5, 100) gives 0x1B4D3; (12, 6, 1000) gives
// 0x25D4B5; (16, 8, 100000) gives 0x432F4D35; (20, 10, 10000000) gives 0x5555411FAB; (24, 12, 0) gives 0x7FFD55555; (24, 12, 417225899) gives 0x555554AAAAAB; (24, 2, 1000000) gives 0xEFE6FE3D;
// (24, 3, 1000000000) gives 0x7C7D709D6D; (24, 1, 0) gives 0xFFFFFF; (24, 1, 343059613649) gives 0x2AAAAAAAAAAB; (24, 24, 0) gives 0x555555555555; (24, 23, 5) gives 0x554D55555555; (0, 0, 0) gives 0;
// (3, 2, 2) is RankTooLarge; (1, 0, 0) is RankTooLarge (count 0); (24, 12, 1000000000) is RankTooLarge (count 417225900); (24, 0, 0) is RankTooLarge.
DrResult dret_unrank(std::uint32_t n, std::uint32_t d, std::uint64_t rank, std::uint64_t* out);
// dret_next: *out = the valid mask with the next rank. Examples: for n 4 and d 2 the five masks in order are 0x1D, 0x2D, 0x33, 0x47, 0x4B and each one gives the next (0x1D gives 0x2D, 0x2D gives
// 0x33, 0x47 gives 0x4B) and 0x4B is NoNext; (0x7, 3, 1) gives 0xB; (0xB, 3, 1) is NoNext; (0xD, 3, 2) gives 0x13; (0x7FFD55555, 24, 12) gives 0xBFFD55555;
// (0x555555555555, 24, 24) is NoNext; (0xFFFFFF, 24, 1) gives 0x17FFFFF; (0x2AAAAAAAAAAB, 24, 1) is NoNext; (0, 0, 0) is NoNext.
DrResult dret_next(std::uint64_t mask, std::uint32_t n, std::uint32_t d, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::dret
