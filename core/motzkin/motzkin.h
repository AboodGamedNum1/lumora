// Ranking of Motzkin words of length n, n at most 32, stored as u64 bitmasks. A Motzkin word is a string over three characters U (step up), F (flat step)
// and D (step down) whose running height (U adds 1, D subtracts 1, F adds 0) never goes below 0 and ends at 0. A word of n characters is the mask in which
// each character takes two bits: U is 0b00, F is 0b01, D is 0b10 (0b11 is not a character). The first character sits in the most significant used pair
// (bits 2n - 1 and 2n - 2) and the last character in bits 1 and 0. So for n = 4 the mask 0b00001010 is "UUDD" (value 10) and 0b01010101 is "FFFF" (value 85).
// The words are ranked in lexicographic order with U before F before D, which is the numeric order of the masks: the words of length n get the ranks 0 to
// M_n - 1 with no gaps, M_n the n-th Motzkin number (M_32 = 13933569346707 fits a u64 with room to spare).
// A mask is valid for n when it has no bit at position 2n or above, no pair equals 0b11, every prefix height is at least 0 and the final height is 0.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no
// global state, no static tables (compute the counts). Cost: a few thousand elementary steps at most per call (counts of walks from a height, which you
// may compute with an O(n^2) array on the stack or any other bounded method); a loop over all words or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::motzkin {
constexpr std::uint32_t kMaxN = 32u;
enum class MoResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null output pointer gives NullArgument; then n above 32 gives BadArgument; then (functions with a mask) an invalid mask
// gives BadMask; then (motzkin_unrank) a rank of M_n or more gives RankTooLarge; motzkin_next gives NoNext when the mask is the last word. Nothing is written
// to *out on a failure. n = 0 is valid: the only word is the empty word, mask 0, M_0 = 1.
//
// motzkin_count: *out = M_n. Examples: M_0 = 1, M_1 = 1, M_2 = 2, M_3 = 4, M_4 = 9, M_5 = 21, M_8 = 323, M_10 = 2188, M_20 = 50852019, M_31 = 4859761676391,
// M_32 = 13933569346707.
MoResult motzkin_count(std::uint32_t n, std::uint64_t* out);
// motzkin_rank: *out = the rank of the word. Examples: for n = 2 the words in rank order are 0b0010 ("UD", value 2) and 0b0101 ("FF", value 5); for n = 3
// they are 6, 9, 18, 21; for n = 4 the masks in rank order are 10, 22, 25, 34, 37, 70, 73, 82, 85 (ranks 0 to 8); mask 0xAAAAAAAA (n = 32, sixteen U then
// sixteen D) has rank 0; mask 0x5555555555555555 (n = 32, all F) has rank M_32 - 1; mask 0 (n = 0) has rank 0. Invalid (BadMask): 0b1000, 0b0110, 0b0100,
// 0b0000 and 0b0011 for n = 2 (a dip below 0, a dip below 0, a final height of 1, a final height of 2, the pair 0b11), and 0b10010 for n = 2 (a bit at position 4).
MoResult motzkin_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// motzkin_unrank: *out = the word with the given rank (the inverse of motzkin_rank). Examples: (n = 5, rank 10) gives 0x92; (n = 8, rank 100) gives 0x1499;
// (n = 10, rank 1000) gives 0x1920A; (n = 16, rank 12345) gives 0x898696; (n = 20, rank 10^7) gives 0x68141A22A; (n = 32, rank 10^13) gives
// 0x41650044AA856686; (n = 32, rank 0) gives 0xAAAAAAAA; (n = 32, rank M_32 - 1) gives 0x5555555555555555; (n = 0, rank 0) gives 0; (n = 3, rank 4) is
// RankTooLarge; (n = 0, rank 1) is RankTooLarge.
MoResult motzkin_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out);
// motzkin_next: *out = the word with the next rank. Examples: (10, 4) gives 22; (22, 4) gives 25; (82, 4) gives 85; (85, 4) is NoNext; (0xAAAAAAAA, 32) gives
// 0x16AAAAAAA; (0x5555555555555552, 32) gives 0x5555555555555555; (0x5555555555555555, 32) is NoNext; (0, 0) is NoNext.
MoResult motzkin_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an
// interpretation.
}  // namespace lumora::motzkin
