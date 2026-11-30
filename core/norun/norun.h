// Ranking of the binary words of length n with no run of r or more consecutive 1 bits (n and r at most 64, r at least 1), as u64 masks. A word is stored with its first symbol in bit n - 1
// and its last symbol in bit 0, so the lexicographic order of the words is the numeric order of the masks. A mask is valid for (n, r) when it has no bit at position n or above (for n = 64
// there is no such bit and nothing is shifted by 64; for n = 0 the only valid mask is 0) and no r adjacent set bits (r = 1 therefore allows only the mask 0). So for n = 4 and r = 2 the eight
// valid masks, in rank order, are 0x0, 0x1, 0x2, 0x4, 0x5, 0x8, 0x9, 0xA (ranks 0 to 7), and for n = 3 and r = 3 the seven valid masks are 0x0 to 0x6 (0x7 has a run of three). The count
// N(n, r) is the number of valid masks: it is 2^n for n below r, and N(n, r) = N(n - 1, r) + N(n - 2, r) + ... + N(n - r, r) for n of at least r (so N(r, r) = 2^r - 1). It never exceeds 2^64 - 1 (the largest, N(64, 64), is
// 2^64 - 1: every word except all ones), so every count fits a u64 and there is no TooLarge result.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no global state, no static or constexpr
// tables (a per-call local array is allowed). A shift by 64 or more is not allowed anywhere. Cost: a few thousand elementary steps at most per call; a loop over all words or all ranks is not
// acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::norun {
constexpr std::uint32_t kMaxN = 64u;  // n and r
enum class NrResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 64, r = 0 or r above 64 gives BadArgument; then (functions with a mask) an invalid mask gives
// BadMask; then (norun_unrank) a rank of N(n, r) or more gives RankTooLarge; norun_next gives NoNext when the mask is the last valid word. Nothing is written to *out on a failure.
//
// norun_count: *out = N(n, r). Examples: N(0, r) = 1 for every r; N(5, 1) = 1; N(3, 2) = 5; N(4, 2) = 8 (the Fibonacci numbers 1, 2, 3, 5, 8, 13, 21, 34, 55, 89, 144, 233 for n = 0 to 11
// and r = 2); N(5, 3) = 24 (1, 2, 4, 7, 13, 24, 44, 81, 149, 274, 504, 927 for n = 0 to 11 and r = 3); N(8, 3) = 149; N(10, 4) = 773; N(12, 5) = 3525; N(16, 3) = 19513; N(20, 4) = 547337;
// N(32, 2) = 5702887; N(32, 5) = 2621810068; N(40, 3) = 43844049029; N(63, 2) = 17167680177565; N(63, 63) = 9223372036854775807; N(64, 1) = 1; N(64, 2) = 27777890035288;
// N(64, 3) = 98513851446415969; N(64, 10) = 17946873250902489088; N(64, 32) = 18446744000695107584; N(64, 63) = 18446744073709551613; N(64, 64) = 18446744073709551615 = 2^64 - 1.
// n = 65, r = 0 and r = 65 give BadArgument, and so do n = 4294967295 and r = 4294967295.
NrResult norun_count(std::uint32_t n, std::uint32_t r, std::uint64_t* out);
// norun_rank: *out = the rank of the word. Examples: (mask 0x5, n 4, r 2) has rank 4; (0xA, 4, 2) has rank 7 (the last); (0x0, 4, 2) has rank 0; (0x1B, 5, 3) has rank 23 (the last, 11011);
// (0x6, 3, 3) has rank 6; (0xAAAAAAAAAAAAAAAA, 64, 2) has rank 27777890035287 (the last); (0x0, 64, 64) has rank 0; (0x7FFFFFFFFFFFFFFF, 64, 64) has rank 9223372036854775807;
// (0xFFFFFFFFFFFFFFFE, 64, 64) has rank 18446744073709551614 = N(64, 64) - 1 (the last); (0x0, 0, 1) has rank 0; (0x0, 5, 1) has rank 0. BadMask: (0x7, 3, 3), (0x3, 2, 2), (0xB, 4, 2),
// (0x8, 3, 2) (a bit at position 3 for n = 3), (0x1, 0, 1), (0x1, 1, 1) (a run of one with r = 1), (0xFFFFFFFFFFFFFFFF, 64, 64), (0xFFFFFFFFFFFFFFFE, 64, 63).
NrResult norun_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t r, std::uint64_t* out);
// norun_unrank: *out = the word with the given rank (the inverse of norun_rank). Examples: (n 4, r 2, rank 4) gives 0x5; (4, 2, 7) gives 0xA; (3, 3, 6) gives 0x6; (5, 3, 23) gives 0x1B;
// (10, 4, 100) gives 0x70; (16, 3, 10000) gives 0x6918; (20, 4, 300000) gives 0x85D24; (32, 5, 10000000) gives 0xD3C0EC; (40, 3, 1000000) gives 0x510DAA; (64, 3, 1000000000) gives 0x319A2C305;
// (64, 10, 1000000000000000) gives 0x39FA04AEA47B7; (64, 64, 0) gives 0; (64, 64, 1) gives 1; (64, 64, 2) gives 2;
// (64, 64, 18446744073709551614) gives 0xFFFFFFFFFFFFFFFE; (64, 2, 27777890035287) gives 0xAAAAAAAAAAAAAAAA; (64, 1, 0) gives 0; (0, 1, 0) gives 0; (4, 2, 8) is RankTooLarge;
// (64, 64, 18446744073709551615) is RankTooLarge; (0, 5, 1) is RankTooLarge; (64, 1, 1) is RankTooLarge.
NrResult norun_unrank(std::uint32_t n, std::uint32_t r, std::uint64_t rank, std::uint64_t* out);
// norun_next: *out = the valid word with the next rank. Examples: (0x5, 4, 2) gives 0x8; (0x0, 4, 2) gives 0x1; (0xA, 4, 2) is NoNext; (0xFFFFFFFFFFFFFFFD, 64, 64) gives 0xFFFFFFFFFFFFFFFE;
// (0xFFFFFFFFFFFFFFFE, 64, 64) is NoNext; (0x7FFFFFFFFFFFFFFE, 64, 64) gives 0x7FFFFFFFFFFFFFFF; (0x6, 3, 3) is NoNext; (0x3, 3, 3) gives 0x4; (0, 0, 1) is NoNext; (0, 5, 1) is NoNext;
// (0xAAAAAAAAAAAAAAAA, 64, 2) is NoNext.
NrResult norun_next(std::uint64_t mask, std::uint32_t n, std::uint32_t r, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an interpretation.
}  // namespace lumora::norun
