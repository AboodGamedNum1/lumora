// Ranking of the distinct permutations of a multiset (arrangements of a word with given letter counts) as u64 masks. The multiset is given by counts[0..k-1]:
// letter s occurs counts[s] times (a count may be 0), k is from 1 to 8, and the word has n = counts[0] + ... + counts[k-1] letters, n at most 20. A word is the mask in which
// each letter takes three bits, the first letter in the most significant used triple (bits 3n - 1 to 3n - 3) and the last letter in bits 2 to 0. So for the counts {2, 1}
// the words 001, 010, 100 are the masks 1, 8 and 64. The words are ranked in lexicographic order of the letters, which is the numeric order of the masks: the words
// get the ranks 0 to M - 1 with no gaps, M = n! / (counts[0]! ... counts[k-1]!) the multinomial coefficient (M is at most 8^20 and always fits a u64). n = 0 (all counts 0)
// has exactly one word, the empty one, mask 0.
// A mask is valid for the counts when it has no bit at position 3n or above, every letter is below k, and letter s occurs exactly counts[s] times.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no
// global state, no static or constexpr tables (a per-call local array is allowed). Cost: a few thousand elementary steps at most per call; a loop over all words or
// all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::mperm {
constexpr std::uint32_t kMaxK = 8u;
constexpr std::uint32_t kMaxN = 20u;
enum class MpResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5 };
// Check order for every function: a null counts pointer or a null output pointer gives NullArgument; then k = 0, k above 8, any count above 20, or a total above 20
// (the total is checked without overflow: counts near 4294967295 give BadArgument) gives BadArgument; then (functions with a mask) an invalid mask gives BadMask; then
// (mperm_unrank) a rank of M or more gives RankTooLarge; mperm_next gives NoNext when the mask is the last word. Nothing is written to *out on a failure.
//
// mperm_count: *out = M. Examples: {2, 1} gives 3; {2, 2} gives 6; {1, 1, 1} gives 6; {2, 2, 1} gives 30; {0, 3} gives 1; {20} gives 1; {0} gives 1 (n = 0); {1, 1, 1, 1, 1, 1, 1, 1}
// gives 40320; {2, 2, 2, 2, 2, 2, 2, 2} gives 81729648000; {5, 5, 5, 5} gives 11732745024; {4, 4, 4, 4, 4} gives 305540235000; {3, 3, 3, 3, 3, 3, 2} gives
// 26072766720000; {10, 10} gives 184756. BadArgument: k = 0, k = 9, {11, 10} (total 21), {21}, {4294967295, 1}.
MpResult mperm_count(const std::uint32_t* counts, std::uint32_t k, std::uint64_t* out);
// mperm_rank: *out = the rank of the word. Examples: for {2, 1} the masks in rank order are 1, 8, 64; for {2, 2} they are 9, 65, 72, 513, 520, 576; for {1, 2, 0, 1} they start
// 75, 89, 201, 523, 537, 579 (ranks 0 to 5; mask 579 is rank 5), then 600, 705, 712, 1545, 1601, 1608; mask 66 for {1, 1, 1} has rank 2; mask 0x5397E for eight single letters has
// rank 1; mask 0xFAC688 for eight single letters has rank 40319 (the last word); mask 0 for {0} and for {0, 0} has rank 0. Invalid (BadMask) for {2, 2}: 585 (wrong counts, 1111), 0 (wrong
// counts), 1025 (letter 2 with k = 2), 4096 (a bit at position 12 = 3n).
MpResult mperm_rank(std::uint64_t mask, const std::uint32_t* counts, std::uint32_t k, std::uint64_t* out);
// mperm_unrank: *out = the word with the given rank (the inverse of mperm_rank). Examples: ({2, 2}, rank 3) gives 0x201; ({1, 2, 0, 1}, rank 5) gives 0x243;
// ({0, 3}, rank 0) gives 0x49; ({5, 5, 5, 5}, rank 123456) gives 0x526C944B49B; ({2, 2, 2, 2, 2, 2, 2, 2}, rank 10^9) gives 0x55BC6D237CA; ({3, 3, 3, 3, 3, 3, 2}, rank 10^12)
// gives 0x73B6C0B3441913; ({4, 4, 4, 4, 4}, rank 5 * 10^9) gives 0x142D14C888431B; ({10, 10}, rank 100000) gives 0x200209201041041; ({10, 10}, rank 0) gives 0x9249249;
// ({10, 10}, last rank 184755) gives 0x249249240000000; eight single letters rank 0 gives 0x53977 and rank 40319 gives 0xFAC688; ({2, 2}, rank 6) is RankTooLarge; ({0}, rank 1) is
// RankTooLarge.
MpResult mperm_unrank(const std::uint32_t* counts, std::uint32_t k, std::uint64_t rank, std::uint64_t* out);
// mperm_next: *out = the word with the next rank (the next distinct permutation). Examples: ({2, 2}, 9) gives 65; ({2, 2}, 65) gives 72; ({2, 2}, 576) is NoNext; ({1, 2, 0, 1}, 75) gives
// 89; eight single letters: 0x53977 gives 0x5397E and 0xFAC681 gives 0xFAC688, 0xFAC688 is NoNext; ({3, 3, 3, 3, 3, 3, 2}, 0x73B6C0B3441913) gives 0x73B6C0B344191A;
// ({10, 10}, 0x249249208000000) gives 0x249249240000000; ({10, 10}, 0x249249240000000) is NoNext; ({0}, 0) is NoNext.
MpResult mperm_next(std::uint64_t mask, const std::uint32_t* counts, std::uint32_t k, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an
// interpretation.
}  // namespace lumora::mperm
