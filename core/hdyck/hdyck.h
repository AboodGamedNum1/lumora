// Ranking of the height-bounded Dyck words of semilength n (n at most 32) and maximum height h (h at most 32, h = 0 allowed), as u64 masks. A word of 2n characters is the mask whose most
// significant used bit (bit 2n - 1) is the first character and whose bit 0 is the last; the character '(' is the bit 0 and ')' is the bit 1 (the same layout as core/dyck). The height of a
// prefix is the number of '(' minus the number of ')'. A mask is valid for (n, h) when it has no bit at position 2n or above (tested only for 2n below 64: for n = 32 there is no such bit and
// nothing is shifted by 64), every prefix has a height of at least 0, no prefix has a height above h, and the final height is 0. n = 0 has exactly one valid mask, 0 (for every h). The valid masks
// are ranked in numeric order, which is the lexicographic order with '(' before ')': ranks 0 to D(n, h) - 1 with no gaps, D(n, h) the number of valid masks. For h at least n this is the Catalan
// number C_n (the largest, C_32 = 55534064877048198, fits a u64); for h = 1 it is 1 (only "()()...()") when n is at least 1; for h = 0 it is 0 when n is at least 1. So for n = 3 and h = 2 the four
// valid masks in rank order are 0xB, 0xD, 0x13, 0x15 (the words (()()), (())(), ()(()), ()()()), the fifth Dyck word ((())) = 0x7 has height 3.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr
// tables (a per-call local array is allowed). A shift by 64 or more is not allowed anywhere. Cost: a few thousand elementary steps at most per call; a loop over all words or all ranks is not
// acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::hdyck {
constexpr std::uint32_t kMaxN = 32u;  // n and h
enum class HdResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 32 or h above 32 gives BadArgument; then (functions with a mask) an invalid mask gives BadMask; then
// (hdyck_unrank) a rank of D(n, h) or more gives RankTooLarge (so every rank is RankTooLarge when the count is 0); hdyck_next gives NoNext when the mask is the last valid word. Nothing is
// written to *out on a failure.
//
// hdyck_count: *out = D(n, h). Examples: (n 0, h 0) = 1; (0, 32) = 1; (1, 0) = 0; (5, 0) = 0; (1, 1) = 1; (2, 1) = 1; (3, 2) = 4; (4, 2) = 8; (5, 3) = 34; (6, 3) = 89; (8, 4) = 1094; (10, 4) = 9842;
// (12, 5) = 147798; (16, 6) = 24979584; (20, 8) = 5674201118; (24, 10) = 1213717766550; (32, 0) = 0; (32, 1) = 1; (32, 2) = 2147483648; (32, 3) = 6557470319842; (32, 8) = 28392225268363046;
// (32, 16) = 55457120418290886; (31, 32) = 14544636039226909 (h above n: the Catalan number C_31); (32, 31) = 55534064877048197; (32, 32) = 55534064877048198 = C_32. For n = 4 the counts for h = 0 to 5 are 0, 1, 8, 13, 14, 14, and for n = 5 they are 0, 1, 16, 34, 41, 42. n = 33 and h = 33 give BadArgument, and so do n and h equal to 4294967295.
HdResult hdyck_count(std::uint32_t n, std::uint32_t h, std::uint64_t* out);
// hdyck_rank: *out = the rank of the mask. Examples: (mask 0xB, n 3, h 2) has rank 0, 0xD rank 1, 0x13 rank 2, 0x15 rank 3 (the last); (0x7, 3, 3) has rank 0; (0x2B, 4, 2) has rank 0 and (0x55, 4, 2)
// rank 7 (the last); (0x1D5, 6, 3) has rank 20; (0x57, 5, 3) has rank 0; (0x155, 5, 3) has rank 33 (the last); (0xFFFFFFFF, 32, 32) has rank 0; (0x5555555555555555, 32, 32) has rank
// 55534064877048197 = C_32 - 1 (the last); (0x5555555555555555, 32, 1) has rank 0 (the only word); (0x2AAAAAAAAAAAAAAB, 32, 2) has rank 0; (0x155555559A556957, 32, 3) has rank 1000000; (0, 0, 0)
// has rank 0. BadMask: (0x7, 3, 2) (height 3 above h), (0x1B, 3, 3) (a prefix below 0), (0x3F, 3, 3) (ends at height -3), (0x38, 3, 3) (ends at height 3), (0xB, 3, 1) (height 2 above h = 1),
// (0xF, 2, 2) (a prefix below 0), (0x1, 0, 1) (a bit at position 0 for n = 0), (0x2, 1, 1), (0x2, 1, 0), (0x0, 1, 0) (every mask is BadMask when the count is 0), (0xFFFFFFFFFFFFFFFF, 32, 32).
HdResult hdyck_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t h, std::uint64_t* out);
// hdyck_unrank: *out = the mask with the given rank (the inverse of hdyck_rank). Examples: (n 3, h 2, rank 2) gives 0x13; (6, 3, 20) gives 0x1D5; (8, 4, 100) gives 0xEB3; (10, 4, 200) gives 0xB5D5;
// (12, 5, 5000) gives 0x7265F; (16, 6, 100000) gives 0x2DD5D4B; (20, 8, 100000000) gives 0x1DAD48EDD; (24, 10, 100000000000) gives 0x4B67224DE77; (32, 3, 1000000) gives 0x155555559A556957;
// (32, 8, 1000000000000) gives 0xAB2DB4FA1BCCCB; (32, 16, 1000000000000000) gives 0xDB794834DF9A3D; (32, 32, 10000000000000000) gives 0x8F6C4AB1D384BB7; (32, 32, 0) gives 0xFFFFFFFF;
// (32, 32, 55534064877048197) gives 0x5555555555555555; (32, 16, 0) gives 0xAAAAAAAAFFFF; (32, 2, 0) gives 0x2AAAAAAAAAAAAAAB; (32, 2, 1) gives 0x2AAAAAAAAAAAAAAD; (32, 1, 0) gives
// 0x5555555555555555; (0, 0, 0) gives 0; (3, 2, 4) is RankTooLarge; (1, 0, 0) is RankTooLarge (count 0); (5, 0, 0) is RankTooLarge; (32, 1, 1) is RankTooLarge.
HdResult hdyck_unrank(std::uint32_t n, std::uint32_t h, std::uint64_t rank, std::uint64_t* out);
// hdyck_next: *out = the valid mask with the next rank. Examples: for n 4 and h 2 the eight masks in order are 0x2B, 0x2D, 0x33, 0x35, 0x4B, 0x4D, 0x53, 0x55 and each one gives the next
// (0x2B gives 0x2D, 0x35 gives 0x4B, 0x53 gives 0x55) and 0x55 is NoNext; (0xFFFFFFFF, 32, 32) gives 0x17FFFFFFF; (0x5555555555555555, 32, 32) is NoNext; (0x5555555555555555, 32, 1) is NoNext;
// (0x2AAAAAAAAAAAAAAB, 32, 2) gives 0x2AAAAAAAAAAAAAAD; (0x155555559A556957, 32, 3) gives 0x155555559A55695B; (0, 0, 0) is NoNext.
HdResult hdyck_next(std::uint64_t mask, std::uint32_t n, std::uint32_t h, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::hdyck
