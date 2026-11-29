// Ranking of set partitions of {0, ..., n - 1}, n at most 15, as restricted growth strings stored in u64 masks. The block number of each element is a digit
// a_0, a_1, ..., a_(n-1) with a_0 = 0 and a_i at most 1 plus the largest earlier digit (so the first element is in block 0 and a new block gets the next unused
// number). Each digit takes four bits: the digit of element 0 sits in the most significant used nibble (bits 4n - 1 to 4n - 4) and the digit of element n - 1 in
// bits 3 to 0. The string 0, 1, 2 for n = 3 is the mask 0x012, and the string 0, 1, 0, 1 for n = 4 is 0x0101. The strings are ranked in lexicographic order of
// the digits, which is the numeric order of the masks: the partitions of n elements get the ranks 0 to B_n - 1 with no gaps, B_n the n-th Bell number (B_0 = 1;
// B_15 = 1382958545). The count function also works for n up to 25 (B_25 = 4638590332229999353 is the largest Bell number below 2^64).
// A mask is valid for n when it has no bit at position 4n or above (for n = 15 that is bit 60 and up; nothing is shifted by 64), a_0 = 0 and every digit is at
// most 1 plus the largest digit before it (so every digit is below 15). n = 0 has one partition, the empty one, mask 0.
// Pure integer: no floating point, no libm, no 128-bit types (no __int128, no compiler builtins or intrinsics: MSVC), no allocation, no recursion, no
// global state, no static tables. Cost: at most a few thousand elementary steps per call (a per-call local table of completion counts is allowed, at most 26 by
// 27 cells); a loop over all partitions or all ranks is not acceptable.
// Evidence label: unit tests only.
#pragma once
#include <cstdint>
namespace lumora::setpart {
constexpr std::uint32_t kMaxN = 15u;       // rank, unrank, next
constexpr std::uint32_t kMaxCountN = 25u;  // setpart_count
enum class SpResult : std::uint8_t { Ok = 0, NullArgument = 1, BadArgument = 2, BadMask = 3, RankTooLarge = 4, NoNext = 5, TooLarge = 6 };
// Check order: a null output pointer gives NullArgument; then the size limit (setpart_count: n above 25 gives TooLarge, since B_26 does not fit a u64; the other
// functions: n above 15 gives BadArgument); then (functions with a mask) an invalid mask gives BadMask; then (setpart_unrank) a rank of B_n or more gives
// RankTooLarge; setpart_next gives NoNext when the mask is the last partition. Nothing is written to *out on a failure.
//
// setpart_count: *out = B_n. Examples: B_0 = 1, B_1 = 1, B_2 = 2, B_3 = 5, B_4 = 15, B_5 = 52, B_6 = 203, B_7 = 877, B_8 = 4140, B_9 = 21147, B_10 = 115975,
// B_11 = 678570, B_12 = 4213597, B_15 = 1382958545, B_25 = 4638590332229999353; n = 26 and n = 4294967295 give TooLarge.
SpResult setpart_count(std::uint32_t n, std::uint64_t* out);
// setpart_rank: *out = the rank of the partition. Examples: for n = 3 the five masks in rank order are 0x000, 0x001, 0x010, 0x011, 0x012; for n = 4 they are
// 0x0, 0x1, 0x10, 0x11, 0x12, 0x100, 0x101, 0x102, 0x110, 0x111, 0x112, 0x120, 0x121, 0x122, 0x123; mask 0x01201 (n = 5) has rank 36; mask 0x00120 (n = 5) has
// rank 11; mask 0x01234 (n = 5) has rank 51 = B_5 - 1; mask 0x123456789ABCDE (n = 15) has rank B_15 - 1 = 1382958544; mask 0 (n = 15) and mask 0 (n = 0) have
// rank 0. Invalid (BadMask): 0x10 for n = 2 (a_0 is 1), 0x002 for n = 3 and 0x013 for n = 3 (a digit above 1 plus the largest before it), 0x100 for n = 2 (a bit
// at position 8 = 4n), 0x1 for n = 0 (a bit at position 4n or above), 0x1000000000000000 for n = 15 (bit 60).
SpResult setpart_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// setpart_unrank: *out = the partition with the given rank (the inverse of setpart_rank). Examples: (n = 5, rank 20) gives 0x1012; (n = 6, rank 100) gives 0x11101;
// (n = 8, rank 1000) gives 0x1002233; (n = 10, rank 50000) gives 0x112232324; (n = 12, rank 1000000) gives 0x10220345042; (n = 15, rank 12345678) gives
// 0x120234135001; (n = 15, rank 10^9) gives 0x1231456527891A; (n = 15, rank 1) gives 0x1; (n = 15, rank B_15 - 1) gives 0x123456789ABCDE; (n = 4, rank 14) gives
// 0x123; (n = 0, rank 0) gives 0; (n = 3, rank 5) is RankTooLarge; (n = 0, rank 1) is RankTooLarge.
SpResult setpart_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out);
// setpart_next: *out = the partition with the next rank. Examples: (0x1, 3) gives 0x10; (0x11, 3) gives 0x12; (0x12, 3) is NoNext; (0x122, 4) gives 0x123;
// (0x123, 4) is NoNext; (0x0, 4) gives 0x1; (0x123456789ABCDD, 15) gives 0x123456789ABCDE; (0x123456789ABCDE, 15) is NoNext; (0, 0) is NoNext.
SpResult setpart_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out);
// Decisions: the method is free as long as the contract above holds. A header ambiguity found later is a question to the maintainer, not an
// interpretation.
}  // namespace lumora::setpart
