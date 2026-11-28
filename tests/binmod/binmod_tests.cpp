// Tests for core/binmod. Expected values come from the header's examples, from FNV-1a 64-bit digests made by tools/binmod_ref.py (Python standard library only:
// exact big-integer binomials up to about 20000 bits, Lucas with a factorial table and Legendre digit sums beyond; see docs/binmod.md), and from test-only oracles of a
// different method than the library: (A) exact u64 Pascal rows for n <= 67 (C(67, 33) < 2^64) with the exponent by exact division, (B) Pascal's rule mod p row by row,
// (C) Legendre's digit-sum formula for the exponent, (D) p = 2 by bit tests (C(n, k) is odd iff k & ~n = 0; popcounts), (E) closed forms (C(p^m - 1, k) = (-1)^s(k) mod p,
// the exponent of p in C(p^m, k) is m - v_p(k)), and Lucas with a Pascal digit table for p <= 7. Extents G1 to G9 are listed in docs/binmod.md. Checks are collected
// in counters and asserted once per case (a loop of millions of calls is one assertion).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "binmod.h"

namespace {
using lumora::binmod::BmResult;
using lumora::binmod::binom_mod;
using lumora::binmod::binom_pvaluation;
using lumora::binmod::kMaxPrime;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kFnv0 = 0xcbf29ce484222325ull;
constexpr u32 kCell = 0x12345678u;
constexpr u64 kM64 = ~0ull;

constexpr u64 kDigestPrimes = 0x1991105AA846236Cull;
constexpr u64 kDigestPool = 0xCC48B594D4D2DAA0ull;  // 448 primes
constexpr u64 kDigestG4 = 0x46112CEB5F66287Aull;
constexpr u64 kTotalG4 = 16237244u;
constexpr u64 kNonzeroG4 = 15331198u;
constexpr u64 kValOkG4 = 15347532u;
constexpr u32 kMaxValG4 = 6u;
constexpr u64 kDigestG5 = 0xEBF042FD8CD0D7AFull;
constexpr u64 kTotalG5 = 45393138u;
constexpr u64 kNonzeroG5 = 22861525u;
constexpr u64 kValOkG5 = 45315869u;
constexpr u32 kMaxValG5 = 10u;
constexpr u64 kDigestG6a = 0xBA22B1CCE3289A52ull;
constexpr u64 kTotalG6a = 4194304u;
constexpr u64 kNonzeroG6a = 177147u;
constexpr u64 kValOkG6a = 2098176u;
constexpr u32 kMaxValG6a = 10u;
constexpr u64 kDigestG6b = 0x385E22BE06A129EAull;
constexpr u64 kTotalG6b = 153664u;
constexpr u64 kNonzeroG6b = 13249u;
constexpr u64 kValOkG6b = 77224u;
constexpr u32 kMaxValG6b = 63u;
constexpr u64 kDigestG6c = 0x359E39E48DC8586Full;
constexpr u64 kTotalG6c = 80000u;
constexpr u64 kNonzeroG6c = 8654u;
constexpr u64 kValOkG6c = 60058u;
constexpr u32 kMaxValG6c = 48u;
constexpr u64 kDigestG7 = 0x34D64EA8695C8005ull;
constexpr u64 kTotalG7 = 86212u;
constexpr u64 kNonzeroG7 = 31784u;
constexpr u64 kValOkG7 = 81502u;
constexpr u32 kMaxValG7 = 63u;  // 2358 n values
constexpr u64 kDigestG7x = 0x446E0C9639A0565Cull;
constexpr u64 kTotalG7x = 282800u;
constexpr u64 kNonzeroG7x = 141435u;
constexpr u64 kValOkG7x = 280044u;
constexpr u32 kMaxValG7x = 63u;  // 707 n values
constexpr u64 kDigestG8a = 0x07EBC7A8A587899Eull;
constexpr u64 kTotalG8a = 60000u;
constexpr u64 kNonzeroG8a = 24980u;
constexpr u64 kValOkG8a = 44956u;
constexpr u32 kMaxValG8a = 35u;
constexpr u64 kDigestG8b = 0xD95DB9E46A6BC130ull;
constexpr u64 kTotalG8b = 20000u;
constexpr u64 kNonzeroG8b = 16708u;
constexpr u64 kValOkG8b = 20000u;
constexpr u32 kMaxValG8b = 13u;
constexpr u64 kDigestG8c = 0x73C078479827231Dull;
constexpr u64 kTotalG8c = 20000u;
constexpr u64 kNonzeroG8c = 16726u;
constexpr u64 kValOkG8c = 20000u;
constexpr u32 kMaxValG8c = 15u;
constexpr u64 kDigestG8d = 0xBC8BEC580123431Cull;
constexpr u64 kTotalG8d = 268912u;
constexpr u64 kNonzeroG8d = 31702u;
constexpr u64 kValOkG8d = 135142u;
constexpr u32 kMaxValG8d = 63u;
constexpr u64 kDigestG8e = 0x6590E80FDA051729ull;
constexpr u64 kTotalG8e = 102027u;
constexpr u64 kNonzeroG8e = 37075u;
constexpr u64 kValOkG8e = 101704u;
constexpr u32 kMaxValG8e = 63u;

u64 fold(u64 h, u64 w) { return (h ^ w) * 0x100000001b3ull; }

u64 sm(u64 pos) {
  u64 z = 0x9E3779B97F4A7C15ull * (pos + 1u);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

std::vector<u32> sieve_primes() {
  std::vector<bool> comp(kMaxPrime + 1u, false);
  std::vector<u32> pr;
  for (u32 i = 2u; i <= kMaxPrime; ++i) {
    if (comp[i]) continue;
    pr.push_back(i);
    for (u32 j = i * 2u; j <= kMaxPrime; j += i) comp[j] = true;
  }
  return pr;
}

const std::vector<u32>& primes() {
  static const std::vector<u32> pr = sieve_primes();
  return pr;
}

std::vector<u32> p_small() {
  std::vector<u32> v;
  for (u32 p : primes()) {
    if (p < 300u) v.push_back(p);
  }
  return v;
}

std::vector<u32> pool() {
  std::vector<u32> v = p_small();
  const std::vector<u32>& pr = primes();
  for (std::size_t i = 0; i < pr.size(); i += 17u) v.push_back(pr[i]);
  const u32 named[5] = {997u, 4093u, 32749u, 65519u, 65521u};
  for (u32 q : named) v.push_back(q);
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
  return v;
}

std::vector<u64> structured_values() {
  std::vector<u64> v = {0u, 1u, 2u, 3u, kM64};
  for (u32 i = 0u; i < 64u; ++i) {
    const u64 x = 1ull << i;
    v.push_back(x);
    v.push_back(x - 1u);
    v.push_back(x + 1u);
  }
  const u64 extra[6] = {0x5555555555555555ull, 0xAAAAAAAAAAAAAAAAull, 0x3333333333333333ull, 0xCCCCCCCCCCCCCCCCull, 0x0F0F0F0F0F0F0F0Full, 0xF0F0F0F0F0F0F0F0ull};
  for (u64 x : extra) v.push_back(x);
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
  return v;
}

void pair_draw(u64 base, u64* n, u64* k) {
  const u64 a = sm(base);
  const u64 b = sm(base + 1u);
  const u64 sel = sm(base + 2u);
  *n = a >> (sel % 64u);
  *k = b >> ((sel >> 8) % 64u);
  if (*k > *n && ((sel >> 20) & 1u) != 0u && *n != kM64) *k %= *n + 1u;
}

u64 seeded_k(u64 n, u64 pos) {
  const u64 r = sm(pos);
  return n >= kM64 - 2u ? r : r % (n + 3u);
}

u64 digit_sum(u64 x, u32 p) {
  u64 s = 0u;
  while (x != 0u) {
    s += x % p;
    x /= p;
  }
  return s;
}

// Legendre / Kummer in digit-sum form: v_p(C(n, k)) = (s(k) + s(n - k) - s(n)) / (p - 1), for k <= n.
u32 legendre(u64 n, u64 k, u32 p) { return static_cast<u32>((digit_sum(k, p) + digit_sum(n - k, p) - digit_sum(n, p)) / (p - 1u)); }

u32 popcount(u64 x) {
  u32 c = 0u;
  while (x != 0u) {
    c += static_cast<u32>(x & 1u);
    x >>= 1u;
  }
  return c;
}

// Lucas with a Pascal digit table (p <= 7): C(a, b) mod p for digits below 7 by Pascal's rule, no inverse involved.
u32 lucas_pascal(u64 n, u64 k, u32 p) {
  u32 t[8][8];
  for (u32 a = 0u; a < 8u; ++a) {
    for (u32 b = 0u; b < 8u; ++b) t[a][b] = 0u;
    t[a][0] = 1u % p;
    for (u32 b = 1u; b <= a; ++b) t[a][b] = (t[a - 1u][b - 1u] + (b <= a - 1u ? t[a - 1u][b] : 0u)) % p;
  }
  u32 r = 1u % p;
  while (k != 0u || n != 0u) {
    const u32 nd = static_cast<u32>(n % p);
    const u32 kd = static_cast<u32>(k % p);
    r = r * (kd > nd ? 0u : t[nd][kd]) % p;
    n /= p;
    k /= p;
  }
  return r;
}

struct Res {
  BmResult mc;
  u32 mv;
  BmResult vc;
  u32 vv;
  bool clean;  // guard cells intact and *out untouched on every failure
};

Res call(u64 n, u64 k, u32 p) {
  Res r{};
  u32 a[3] = {kCell, kCell, kCell};
  u32 b[3] = {kCell, kCell, kCell};
  r.mc = binom_mod(n, k, p, &a[1]);
  r.vc = binom_pvaluation(n, k, p, &b[1]);
  r.clean = a[0] == kCell && a[2] == kCell && b[0] == kCell && b[2] == kCell;
  if (r.mc != BmResult::Ok && a[1] != kCell) r.clean = false;
  if (r.vc != BmResult::Ok && b[1] != kCell) r.clean = false;
  r.mv = r.mc == BmResult::Ok ? a[1] : 0u;
  r.vv = r.vc == BmResult::Ok ? b[1] : 0u;
  return r;
}

u64 word_of(const Res& r) {
  return static_cast<u64>(r.mv) | (static_cast<u64>(r.mc) << 20) | (static_cast<u64>(r.vv) << 24) | (static_cast<u64>(r.vc) << 32);
}

struct Acc {
  u64 h = kFnv0;
  u64 total = 0u;
  u64 nonzero = 0u;
  u64 valok = 0u;
  u32 maxv = 0u;
  u64 unclean = 0u;
  u64 bad_code = 0u;  // a code other than Ok / (Ok or ZeroBinomial for the exponent)
  void add(const Res& r) {
    h = fold(h, word_of(r));
    ++total;
    if (r.mv != 0u) ++nonzero;
    if (r.vc == BmResult::Ok) {
      ++valok;
      if (r.vv > maxv) maxv = r.vv;
    }
    if (!r.clean) ++unclean;
    if (r.mc != BmResult::Ok || (r.vc != BmResult::Ok && r.vc != BmResult::ZeroBinomial)) ++bad_code;
  }
  void add_call(u64 n, u64 k, u32 p, Res* out) {
    h = fold(fold(fold(h, n), k), p);
    *out = call(n, k, p);
    add(*out);
  }
};

bool digest_matches(const Acc& a, u64 digest, u64 total, u64 nonzero, u64 valok, u32 maxv) {
  const bool d = a.h == digest;
  const bool t = a.total == total;
  const bool z = a.nonzero == nonzero;
  const bool v = a.valok == valok;
  const bool m = a.maxv == maxv;
  return d && t && z && v && m && a.unclean == 0u && a.bad_code == 0u;
}

// Checks one result against an independent mod value and exponent (valid for k <= n; for k > n: mod 0, ZeroBinomial).
bool res_equals(const Res& r, u64 n, u64 k, u32 mod_expect, u32 val_expect) {
  if (k > n) return r.mc == BmResult::Ok && r.mv == 0u && r.vc == BmResult::ZeroBinomial && r.vv == 0u;
  return r.mc == BmResult::Ok && r.mv == mod_expect && r.vc == BmResult::Ok && r.vv == val_expect;
}

// Pascal's rule C(n, k) = C(n - 1, k - 1) + C(n - 1, k) (n, k >= 1) as an independent check on the mod result; true when it holds.
bool pascal_rule_ok(u64 n, u64 k, u32 p, u32 mv) {
  if (n == 0u || k == 0u) return true;
  u32 a = 0u;
  u32 b = 0u;
  const bool oka = binom_mod(n - 1u, k - 1u, p, &a) == BmResult::Ok;
  const bool okb = binom_mod(n - 1u, k, p, &b) == BmResult::Ok;
  return oka && okb && (a + b) % p == mv;
}

std::vector<u64> g7_ns(u32 p) {
  std::vector<u64> pw;
  u64 q = 1u;
  for (;;) {
    pw.push_back(q);
    if (q > kM64 / p) break;
    q *= p;
  }
  std::vector<u64> ns;
  for (u64 x : pw) {
    ns.push_back(x - 1u);
    ns.push_back(x);
    if (x != kM64) ns.push_back(x + 1u);
  }
  if (p == 2u || p == 3u) {
    ns.push_back(kM64);
    ns.push_back(kM64 - 1u);
  }
  std::sort(ns.begin(), ns.end());
  ns.erase(std::unique(ns.begin(), ns.end()), ns.end());
  return ns;
}

std::vector<u64> g7_ks(u64 n, u32 p) {
  std::vector<u64> ks = {0u, 1u, n};
  if (n >= 1u) ks.push_back(n - 1u);
  u64 q = 1u;
  while (q <= n) {
    ks.push_back(q - 1u);
    ks.push_back(q);
    if (q != kM64) ks.push_back(q + 1u);
    ks.push_back(n - q);
    if (q > kM64 / p) break;
    q *= p;
  }
  if (n < kM64) ks.push_back(n + 1u);
  ks.push_back(kM64);
  std::sort(ks.begin(), ks.end());
  ks.erase(std::unique(ks.begin(), ks.end()), ks.end());
  return ks;
}

struct Mn {
  u32 m;
  u64 n;
  bool minus;  // n = p^m - 1
};

std::vector<Mn> g7x_ns(u32 p) {
  std::vector<Mn> out;
  u64 q = p;
  u32 m = 1u;
  for (;;) {
    out.push_back({m, q - 1u, true});
    out.push_back({m, q, false});
    if (q > kM64 / p) break;
    q *= p;
    ++m;
  }
  if (p == 2u) out.push_back({64u, kM64, true});
  return out;
}

const u32 kP23[23] = {2u, 3u, 5u, 7u, 11u, 13u, 17u, 19u, 23u, 29u, 31u, 37u, 41u, 43u, 47u, 53u, 59u, 251u, 1009u, 4093u, 32749u, 65519u, 65521u};
const u32 kP7[5] = {997u, 4093u, 32749u, 65519u, 65521u};

// Symmetry, zero iff positive exponent, exponent at most 64, Pascal's rule, for one (n, k, p) with k <= n.
bool invariants_ok(u64 n, u64 k, u32 p, const Res& r) {
  if (k > n) return true;
  const Res s = call(n, n - k, p);
  const bool sym = s.mc == r.mc && s.mv == r.mv && s.vc == r.vc && s.vv == r.vv;
  const bool zero_iff = (r.mv == 0u) == (r.vv > 0u);
  const bool small = r.vv <= 64u;
  return sym && zero_iff && small && pascal_rule_ok(n, k, p, r.mv);
}
}  // namespace

TEST_CASE("binmod G1: the header examples", "[binmod]") {
  struct Ex {
    u64 n, k;
    u32 p, mv, vv;
    bool has_val;
  };
  const Ex ex[] = {{10u, 3u, 7u, 1u, 0u, true},
                   {100u, 50u, 7u, 4u, 0u, true},
                   {1000u, 500u, 13u, 0u, 1u, true},
                   {1ull << 20, 12345u, 65521u, 0u, 1u, true},
                   {(1ull << 40) + 12345u, (1ull << 20) + 7u, 3u, 0u, 6u, true},
                   {0u, 0u, 2u, 1u, 0u, true},
                   {kM64, 1ull << 63, 2u, 1u, 0u, false},
                   {kM64, 12345u, 5u, 0u, 4u, true},
                   {kM64, 1ull << 32, 65521u, 30337u, 0u, true}};
  u32 bad = 0u;
  for (const Ex& e : ex) {
    const Res r = call(e.n, e.k, e.p);
    if (!(r.mc == BmResult::Ok && r.mv == e.mv && r.clean)) ++bad;
    if (e.has_val && !(r.vc == BmResult::Ok && r.vv == e.vv)) ++bad;
  }
  CHECK(bad == 0u);
  const Res z = call(5u, 7u, 11u);  // k above n
  CHECK(z.mc == BmResult::Ok);
  CHECK(z.mv == 0u);
  CHECK(z.vc == BmResult::ZeroBinomial);
  CHECK(z.clean);
  u32 vz = 0u;
  CHECK(binom_pvaluation(kM64, 1ull << 63, 2u, &vz) == BmResult::Ok);  // C(2^64 - 1, 2^63): every digit pair is (1, 0 or 1), no carry
  CHECK(vz == 0u);
  const u32 bad_primes[4] = {4u, 1u, 0u, 65537u};
  for (u32 p : bad_primes) {
    const Res r = call(6u, 2u, p);
    CHECK(r.mc == BmResult::BadPrime);
    CHECK(r.vc == BmResult::BadPrime);
    CHECK(r.clean);
  }
  u32 o = kCell;  // (n, 0, p) = 1 and (n, n, p) = 1
  u32 trivial_bad = 0u;
  const u64 ns[5] = {0u, 1u, 12345u, kM64 - 1u, kM64};
  for (u64 n : ns) {
    if (binom_mod(n, 0u, 65521u, &o) != BmResult::Ok || o != 1u) ++trivial_bad;
    if (binom_mod(n, n, 65521u, &o) != BmResult::Ok || o != 1u) ++trivial_bad;
    if (binom_pvaluation(n, 0u, 3u, &o) != BmResult::Ok || o != 0u) ++trivial_bad;
    if (binom_pvaluation(n, n, 3u, &o) != BmResult::Ok || o != 0u) ++trivial_bad;
  }
  CHECK(trivial_bad == 0u);
}

TEST_CASE("binmod G2: the prime check against a sieve", "[binmod]") {
  const std::vector<u32>& pr = primes();
  u64 pd = kFnv0;
  for (u32 p : pr) pd = fold(pd, p);
  CHECK(pr.size() == 6542u);
  CHECK(pd == kDigestPrimes);
  std::vector<bool> is_prime(70001u, false);
  for (u32 p : pr) is_prime[p] = true;
  u64 bad = 0u;
  u64 accepted = 0u;
  for (u32 p = 0u; p <= 70000u; ++p) {
    const Res r = call(0u, 0u, p);
    const BmResult want = is_prime[p] ? BmResult::Ok : BmResult::BadPrime;
    if (r.mc != want || r.vc != want || !r.clean) ++bad;
    if (r.mc == BmResult::Ok) ++accepted;
  }
  CHECK(bad == 0u);
  CHECK(accepted == 6542u);
  u64 bad_big = 0u;
  for (u64 i = 0u; i < 200000u; ++i) {
    const u64 r = sm(0x700000000ull + i);
    const u32 p = (i % 2u == 0u) ? static_cast<u32>(70001u + r % (0xFFFFFFFFull - 70001u + 1u)) : static_cast<u32>(70001u + r % (1048576u - 70001u + 1u));
    const Res x = call(i, i / 2u, p);
    if (x.mc != BmResult::BadPrime || x.vc != BmResult::BadPrime || !x.clean) ++bad_big;
  }
  const u32 edge[4] = {0xFFFFFFFFu, 0xFFFFFFFEu, 0x80000000u, 65536u};
  for (u32 p : edge) {
    const Res x = call(7u, 3u, p);
    if (x.mc != BmResult::BadPrime || x.vc != BmResult::BadPrime || !x.clean) ++bad_big;
  }
  CHECK(bad_big == 0u);
}

TEST_CASE("binmod G3: the check order", "[binmod]") {
  // out null: NullArgument before everything else.
  const u32 ps[3] = {7u, 4u, 65537u};
  u32 bad = 0u;
  for (u32 p : ps) {
    if (binom_mod(10u, 3u, p, nullptr) != BmResult::NullArgument) ++bad;
    if (binom_pvaluation(10u, 3u, p, nullptr) != BmResult::NullArgument) ++bad;
    if (binom_mod(3u, 10u, p, nullptr) != BmResult::NullArgument) ++bad;
    if (binom_pvaluation(3u, 10u, p, nullptr) != BmResult::NullArgument) ++bad;
  }
  CHECK(bad == 0u);
  // bad prime before k above n; nothing written.
  for (u32 p : ps) {
    if (p == 7u) continue;
    const Res r = call(3u, 10u, p);
    CHECK(r.mc == BmResult::BadPrime);
    CHECK(r.vc == BmResult::BadPrime);
    CHECK(r.clean);
  }
  // valid prime, k above n: Ok with 0 for the mod, ZeroBinomial for the exponent, nothing written by the exponent.
  const u64 ks[3] = {4u, 100u, kM64};
  for (u64 k : ks) {
    const Res r = call(3u, k, 7u);
    CHECK(r.mc == BmResult::Ok);
    CHECK(r.mv == 0u);
    CHECK(r.vc == BmResult::ZeroBinomial);
    CHECK(r.clean);
  }
  // k = n + 1 for n = 2^64 - 1 does not exist, k = u64 max is n there.
  const Res m = call(kM64, kM64, 5u);
  CHECK(m.mc == BmResult::Ok);
  CHECK(m.mv == 1u);
  CHECK(m.vc == BmResult::Ok);
  CHECK(m.vv == 0u);
}

TEST_CASE("binmod G4: every prime, n <= 67, k <= n + 2, against exact u64 Pascal rows", "[binmod]") {
  static u64 pas[68][68];
  for (u32 n = 0u; n < 68u; ++n) {
    pas[n][0] = 1u;
    pas[n][n] = 1u;
    for (u32 k = 1u; k < n; ++k) pas[n][k] = pas[n - 1u][k - 1u] + pas[n - 1u][k];
  }
  Acc acc;
  u64 mism = 0u;
  for (u32 p : primes()) {
    for (u32 n = 0u; n < 68u; ++n) {
      for (u32 k = 0u; k <= n + 2u; ++k) {
        const Res r = call(n, k, p);
        acc.add(r);
        u32 mv = 0u;
        u32 vv = 0u;
        if (k <= n) {
          u64 c = pas[n][k];
          mv = static_cast<u32>(c % p);
          while (c % p == 0u) {
            c /= p;
            ++vv;
          }
        }
        if (!res_equals(r, n, k, mv, vv)) ++mism;
      }
    }
  }
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG4, kTotalG4, kNonzeroG4, kValOkG4, kMaxValG4));
}

TEST_CASE("binmod G5: Pascal's rule mod p and Legendre", "[binmod]") {
  Acc acc;
  u64 mism = 0u;
  const std::vector<u32> small = p_small();
  const u32 big[7] = {307u, 1009u, 4093u, 32749u, 40009u, 65519u, 65521u};
  std::vector<u32> plist = small;
  for (u32 p : big) plist.push_back(p);
  for (std::size_t pi = 0; pi < plist.size(); ++pi) {
    const u32 p = plist[pi];
    const u32 nmax = pi < small.size() ? 1200u : 400u;
    std::vector<u32> row(nmax + 2u, 0u);
    std::vector<u32> vf(nmax + 2u, 0u);
    for (u32 i = 2u; i < nmax + 2u; ++i) {
      u32 x = i;
      u32 e = 0u;
      while (x % p == 0u) {
        x /= p;
        ++e;
      }
      vf[i] = vf[i - 1u] + e;
    }
    row[0] = 1u % p;
    for (u32 n = 0u; n <= nmax; ++n) {
      if (n > 0u) {
        row[n] = 1u;
        for (u32 k = n - 1u; k >= 1u; --k) row[k] = (row[k] + row[k - 1u]) % p;
      }
      for (u32 k = 0u; k <= n + 1u; ++k) {
        const Res r = call(n, k, p);
        acc.add(r);
        if (!res_equals(r, n, k, k <= n ? row[k] : 0u, k <= n ? vf[n] - vf[k] - vf[n - k] : 0u)) ++mism;
      }
    }
  }
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG5, kTotalG5, kNonzeroG5, kValOkG5, kMaxValG5));
}

TEST_CASE("binmod G6a: p = 2, all n and k below 2^11, against bit tests", "[binmod]") {
  Acc acc;
  u64 mism = 0u;
  for (u32 n = 0u; n < 2048u; ++n) {
    for (u32 k = 0u; k < 2048u; ++k) {
      const Res r = call(n, k, 2u);
      acc.add(r);
      const u32 mv = (static_cast<u64>(k) & ~static_cast<u64>(n)) == 0u ? 1u : 0u;
      const u32 vv = k <= n ? popcount(k) + popcount(n - k) - popcount(n) : 0u;
      if (!res_equals(r, n, k, mv, vv)) ++mism;
    }
  }
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG6a, kTotalG6a, kNonzeroG6a, kValOkG6a, kMaxValG6a));
}

TEST_CASE("binmod G6b: p = 2, 3, 5, 7 on structured u64 pairs", "[binmod]") {
  const std::vector<u64> v = structured_values();
  CHECK(v.size() == 196u);
  Acc acc;
  u64 mism = 0u;
  const u32 ps[4] = {2u, 3u, 5u, 7u};
  for (u32 p : ps) {
    for (u64 n : v) {
      for (u64 k : v) {
        Res r;
        acc.add_call(n, k, p, &r);
        const u32 mv = k <= n ? lucas_pascal(n, k, p) : 0u;
        const u32 vv = k <= n ? legendre(n, k, p) : 0u;
        bool ok = res_equals(r, n, k, mv, vv);
        if (p == 2u && k <= n) {
          const bool bit = r.mv == ((k & ~n) == 0u ? 1u : 0u) && r.vv == popcount(k) + popcount(n - k) - popcount(n);
          ok = ok && bit;
        }
        if (!ok) ++mism;
      }
    }
  }
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG6b, kTotalG6b, kNonzeroG6b, kValOkG6b, kMaxValG6b));
}

TEST_CASE("binmod G6c: p = 2, 3, 5, 7 on seeded u64 pairs, with invariants", "[binmod]") {
  Acc acc;
  u64 mism = 0u;
  u64 inv_bad = 0u;
  const u32 ps[4] = {2u, 3u, 5u, 7u};
  for (u32 p : ps) {
    for (u64 i = 0u; i < 20000u; ++i) {
      u64 n = 0u;
      u64 k = 0u;
      pair_draw(0x100000000ull + p * 0x1000000ull + 3u * i, &n, &k);
      Res r;
      acc.add_call(n, k, p, &r);
      const u32 mv = k <= n ? lucas_pascal(n, k, p) : 0u;
      const u32 vv = k <= n ? legendre(n, k, p) : 0u;
      if (!res_equals(r, n, k, mv, vv)) ++mism;
      if (!invariants_ok(n, k, p, r)) ++inv_bad;
    }
  }
  CHECK(mism == 0u);
  CHECK(inv_bad == 0u);
  CHECK(digest_matches(acc, kDigestG6c, kTotalG6c, kNonzeroG6c, kValOkG6c, kMaxValG6c));
}

TEST_CASE("binmod G7: powers of p, their neighbours and the k families", "[binmod]") {
  std::vector<u32> plist = p_small();
  for (u32 q : kP7) plist.push_back(q);
  Acc acc;
  u64 mism = 0u;
  u64 nn = 0u;
  for (u32 p : plist) {
    for (u64 n : g7_ns(p)) {
      ++nn;
      for (u64 k : g7_ks(n, p)) {
        Res r;
        acc.add_call(n, k, p, &r);
        bool ok;
        if (k > n) {
          ok = res_equals(r, n, k, 0u, 0u);
        } else {
          ok = r.mc == BmResult::Ok && r.vc == BmResult::Ok && r.vv == legendre(n, k, p) && pascal_rule_ok(n, k, p, r.mv);
          if (k == 0u || k == n) ok = ok && r.mv == 1u && r.vv == 0u;
          if (r.mv == 0u) ok = ok && r.vv > 0u;
        }
        if (!ok) ++mism;
      }
    }
  }
  CHECK(plist.size() == 67u);
  CHECK(nn == 2358u);
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG7, kTotalG7, kNonzeroG7, kValOkG7, kMaxValG7));
}

TEST_CASE("binmod G7x: 400 seeded k for n = p^m - 1 and n = p^m, against closed forms", "[binmod]") {
  Acc acc;
  u64 mism = 0u;
  u64 nn = 0u;
  u64 ctr = 0u;
  for (u32 p : kP23) {
    for (const Mn& e : g7x_ns(p)) {
      ++nn;
      const bool is_minus = e.minus;
      for (u32 j = 0u; j < 400u; ++j) {
        const u64 k = seeded_k(e.n, 0x500000000ull + ctr);
        ++ctr;
        Res r;
        acc.add_call(e.n, k, p, &r);
        bool ok;
        if (k > e.n) {
          ok = res_equals(r, e.n, k, 0u, 0u);
        } else if (is_minus) {
          const u32 mv = (digit_sum(k, p) % 2u == 0u) ? 1u : p - 1u;  // (-1)^s(k) mod p
          ok = res_equals(r, e.n, k, mv, 0u);
        } else {
          u32 vk = 0u;  // v_p(k)
          if (k != 0u) {
            u64 t = k;
            while (t % p == 0u) {
              t /= p;
              ++vk;
            }
          }
          const bool edge = (k == 0u || k == e.n);
          ok = edge ? res_equals(r, e.n, k, 1u, 0u) : res_equals(r, e.n, k, 0u, e.m - vk);
        }
        if (!ok) ++mism;
      }
    }
  }
  CHECK(nn == 707u);
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG7x, kTotalG7x, kNonzeroG7x, kValOkG7x, kMaxValG7x));
}

TEST_CASE("binmod G8a: 60000 seeded triples with a prime from the pool", "[binmod]") {
  const std::vector<u32> pl = pool();
  CHECK(pl.size() == 448u);
  u64 pd = kFnv0;
  for (u32 p : pl) pd = fold(pd, p);
  CHECK(pd == kDigestPool);
  Acc acc;
  for (u64 i = 0u; i < 60000u; ++i) {
    const u64 base = 0x200000000ull + 4u * i;
    u64 n = 0u;
    u64 k = 0u;
    pair_draw(base, &n, &k);
    Res r;
    acc.add_call(n, k, pl[sm(base + 3u) % pl.size()], &r);
  }
  CHECK(digest_matches(acc, kDigestG8a, kTotalG8a, kNonzeroG8a, kValOkG8a, kMaxValG8a));
}

TEST_CASE("binmod G8b: 20000 seeded triples with k <= 3000", "[binmod]") {
  const std::vector<u32> pl = pool();
  Acc acc;
  for (u64 i = 0u; i < 20000u; ++i) {
    const u64 base = 0x300000000ull + 4u * i;
    const u64 sel = sm(base + 2u);
    const u64 k = sm(base + 1u) % 3001u;
    u64 n = sm(base) >> (sel % 56u);
    if (n < k) n += k;
    Res r;
    acc.add_call(n, k, pl[sm(base + 3u) % pl.size()], &r);
  }
  CHECK(digest_matches(acc, kDigestG8b, kTotalG8b, kNonzeroG8b, kValOkG8b, kMaxValG8b));
}

TEST_CASE("binmod G8c: 20000 seeded triples with n - k <= 3000", "[binmod]") {
  const std::vector<u32> pl = pool();
  Acc acc;
  for (u64 i = 0u; i < 20000u; ++i) {
    const u64 base = 0x400000000ull + 4u * i;
    const u64 sel = sm(base + 2u);
    const u64 m = sm(base + 1u) % 3001u;
    u64 n = sm(base) >> (sel % 56u);
    if (n < m) n += m;
    Res r;
    acc.add_call(n, n - m, pl[sm(base + 3u) % pl.size()], &r);
  }
  CHECK(digest_matches(acc, kDigestG8c, kTotalG8c, kNonzeroG8c, kValOkG8c, kMaxValG8c));
}

TEST_CASE("binmod G8d: structured pairs for p = 2, 3, 5, 7, 13, 251, 1009", "[binmod]") {
  const std::vector<u64> v = structured_values();
  const u32 ps[7] = {2u, 3u, 5u, 7u, 13u, 251u, 1009u};
  Acc acc;
  u64 mism = 0u;
  for (u32 p : ps) {
    for (u64 n : v) {
      for (u64 k : v) {
        Res r;
        acc.add_call(n, k, p, &r);
        if (k <= n && r.vv != legendre(n, k, p)) ++mism;
      }
    }
  }
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG8d, kTotalG8d, kNonzeroG8d, kValOkG8d, kMaxValG8d));
}

TEST_CASE("binmod G8e: digit boundaries t p^a +- 1 for ten primes", "[binmod]") {
  const u32 ps[10] = {2u, 3u, 5u, 7u, 13u, 251u, 1009u, 4093u, 32749u, 65521u};
  Acc acc;
  u64 mism = 0u;
  for (u32 p : ps) {
    u64 q = p;
    for (;;) {
      const u64 ts[3] = {1u, 2u, p - 1u};
      for (u64 t : ts) {
        if (q > kM64 / t) continue;
        const u64 base = t * q;
        const u64 cand[3] = {base - 1u, base, base + 1u};
        for (u64 n : cand) {
          if (base == kM64 && n == base + 1u) continue;
          std::vector<u64> ks = {n / 2u, n / 2u + 1u, n - n / 2u};
          u64 r = 1u;
          while (r <= n) {
            ks.push_back(r - 1u);
            ks.push_back(r);
            ks.push_back(r + 1u);
            if (r > kM64 / p) break;
            r *= p;
          }
          std::sort(ks.begin(), ks.end());
          ks.erase(std::unique(ks.begin(), ks.end()), ks.end());
          for (u64 k : ks) {
            Res x;
            acc.add_call(n, k, p, &x);
            if (k <= n && x.vv != legendre(n, k, p)) ++mism;
          }
        }
      }
      if (q > kM64 / p) break;
      q *= p;
    }
  }
  CHECK(mism == 0u);
  CHECK(digest_matches(acc, kDigestG8e, kTotalG8e, kNonzeroG8e, kValOkG8e, kMaxValG8e));
}

TEST_CASE("binmod G9: invariants on the first 4000 G8a triples", "[binmod]") {
  const std::vector<u32> pl = pool();
  u64 bad = 0u;
  for (u64 i = 0u; i < 4000u; ++i) {
    const u64 base = 0x200000000ull + 4u * i;
    u64 n = 0u;
    u64 k = 0u;
    pair_draw(base, &n, &k);
    const u32 p = pl[sm(base + 3u) % pl.size()];
    const Res r = call(n, k, p);
    if (!invariants_ok(n, k, p, r)) ++bad;
    if (k <= n && r.vv != legendre(n, k, p)) ++bad;
  }
  CHECK(bad == 0u);
}
