// Motzkin word ranking (contract in motzkin.h); the method and its bounds are in docs/motzkin.md.
// W(r, h) is the number of ways to finish from height h with r characters left and end at height 0: W(0, 0) = 1 and W(r, h) = W(r - 1, h + 1) + W(r - 1, h) +
// W(r - 1, h - 1) (a step up, flat or down; a term with a height below 0 or above r - 1 is 0). M_n = W(n, 0). After n - r characters the height is at most n - r and
// at most r, so a call fills only the cells with h <= min(r, n - r). The largest value is M_32 = 13933569346707, so no sum leaves u64.
#include "motzkin.h"

namespace lumora::motzkin {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u32 kU = 0u;  // the two-bit codes of the characters
constexpr u32 kF = 1u;
constexpr u32 kD = 2u;

struct Counts {
  u64 w[kMaxN + 1u][kMaxN + 1u];
};

u32 hmax(u32 n, u32 r) { return r < n - r ? r : n - r; }

void fill(Counts* c, u32 n) {
  for (u32 r = 0u; r <= n; ++r) {
    const u32 top = hmax(n, r);
    for (u32 h = 0u; h <= top; ++h) {
      if (r == 0u) {
        c->w[0][h] = 1u;  // only h = 0 is in range for r = 0
        continue;
      }
      u64 v = 0u;
      if (h + 1u <= r - 1u && h + 1u <= hmax(n, r - 1u)) v += c->w[r - 1u][h + 1u];
      if (h <= r - 1u) v += c->w[r - 1u][h];
      if (h >= 1u) v += c->w[r - 1u][h - 1u];
      c->w[r][h] = v;
    }
  }
}

// W(r, h) for the filled cells, 0 outside them (a height above min(r, n - r) cannot occur or cannot finish).
u64 ways(const Counts& c, u32 n, u32 r, u32 h) { return h > hmax(n, r) ? 0u : c.w[r][h]; }

u32 char_at(u64 mask, u32 n, u32 i) { return static_cast<u32>((mask >> (2u * (n - 1u - i))) & 3u); }

// A mask is valid for n: no bit at 2n or above, no pair 0b11, no prefix height below 0, final height 0. (For n = 32 there is no bit at 2n or above to test.)
bool valid_mask(u64 mask, u32 n) {
  if (n < kMaxN && (mask >> (2u * n)) != 0u) return false;
  u32 h = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 c = char_at(mask, n, i);
    if (c == 3u) return false;
    if (c == kU) {
      ++h;
    } else if (c == kD) {
      if (h == 0u) return false;
      --h;
    }
  }
  return h == 0u;
}
}  // namespace

MoResult motzkin_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) return MoResult::NullArgument;
  if (n > kMaxN) return MoResult::BadArgument;
  Counts c;
  fill(&c, n);
  *out = c.w[n][0];
  return MoResult::Ok;
}

MoResult motzkin_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) return MoResult::NullArgument;
  if (n > kMaxN) return MoResult::BadArgument;
  if (!valid_mask(mask, n)) return MoResult::BadMask;
  Counts c;
  fill(&c, n);
  u64 rank = 0u;
  u32 h = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 left = n - i - 1u;  // characters after this one
    const u32 ch = char_at(mask, n, i);
    // The words that agree so far and have a smaller character here come first: U is skipped by F and D, F by D.
    if (ch == kF) {
      rank += ways(c, n, left, h + 1u);
    } else if (ch == kD) {
      rank += ways(c, n, left, h + 1u) + ways(c, n, left, h);
      --h;
    } else {
      ++h;
    }
  }
  *out = rank;
  return MoResult::Ok;
}

MoResult motzkin_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return MoResult::NullArgument;
  if (n > kMaxN) return MoResult::BadArgument;
  Counts c;
  fill(&c, n);
  if (rank >= c.w[n][0]) return MoResult::RankTooLarge;
  u64 mask = 0u;
  u32 h = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 left = n - i - 1u;
    const u64 with_u = ways(c, n, left, h + 1u);
    u32 ch;
    if (rank < with_u) {
      ch = kU;
      ++h;
    } else {
      rank -= with_u;
      const u64 with_f = ways(c, n, left, h);
      if (rank < with_f) {
        ch = kF;
      } else {
        rank -= with_f;
        ch = kD;
        --h;
      }
    }
    mask = (mask << 2u) | ch;
  }
  *out = mask;
  return MoResult::Ok;
}

// No table: walk from the last character to the first, tracking the height before each character, and raise the rightmost character that can be raised (U to F or
// D, F to D) so that the rest still ends at height 0; the characters after it become the smallest completion (U while a U still lets the word end at 0, else F
// while an F does, else D).
MoResult motzkin_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) return MoResult::NullArgument;
  if (n > kMaxN) return MoResult::BadArgument;
  if (!valid_mask(mask, n)) return MoResult::BadMask;
  u32 after = 0u;  // the height after the character under test
  for (u32 j = 0u; j < n; ++j) {
    const u32 sh = 2u * j;  // bit position of the character j places from the end
    const u32 ch = static_cast<u32>((mask >> sh) & 3u);
    const u32 left = j;  // characters after it
    u32 before = after;
    if (ch == kU) {
      before = after - 1u;
    } else if (ch == kD) {
      before = after + 1u;
    }
    u32 raised = 3u;
    if (ch == kU && before <= left) {
      raised = kF;  // F keeps the height, so the rest must descend from before in left steps
    } else if (ch != kD && before >= 1u && before - 1u <= left) {
      raised = kD;
    }
    if (raised != 3u) {
      const u32 keep = sh + 2u;  // the bits above the raised character stay; for the first character of an n = 32 word keep is 64 and nothing is kept (no shift by 64)
      u64 m = (keep >= 64u ? 0u : ((mask >> keep) << keep)) | (static_cast<u64>(raised) << sh);
      u32 h = raised == kD ? before - 1u : before;
      for (u32 k = left; k > 0u; --k) {  // k characters still to place, the first of them goes to bit position 2 (k - 1)
        u32 pick;
        if (h + 1u <= k - 1u) {
          pick = kU;
          ++h;
        } else if (h <= k - 1u) {
          pick = kF;
        } else {
          pick = kD;
          --h;
        }
        m |= static_cast<u64>(pick) << (2u * (k - 1u));
      }
      *out = m;
      return MoResult::Ok;
    }
    after = before;
  }
  return MoResult::NoNext;
}
}  // namespace lumora::motzkin
