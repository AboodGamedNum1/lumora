// Tests for core/texcache. Oracle: tools/texcache_ref.py (stamp-based Python state machine,
// different structure from the library). Goldens below are generated once by
// `python3 tools/texcache_ref.py --emit-goldens` and pasted; the extents, generator rules and
// counts are documented in docs/texcache.md.
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <vector>
#ifdef _MSC_VER
#include <malloc.h>
#endif
#include "texcache.h"

using lumora::texcache::Cache;
using lumora::texcache::Entry;
using lumora::texcache::Status;
using lumora::texcache::kMaxEntries;
using lumora::texcache::Result;

namespace {

// ---------------------------------------------------------------------------
// Controlled allocation failure: binary-wide replacement of every new/delete variant
// (plain, array, nothrow, sized, aligned). Disarmed while g_fail_at < 0. Arm strictly
// around the call under test; all observers and CHECKs run disarmed.
long g_alloc_count = 0;
long g_fail_at = -1;
void* xalloc(std::size_t n) {
  if (g_fail_at >= 0 && ++g_alloc_count >= g_fail_at) throw std::bad_alloc();
  void* p = std::malloc(n ? n : 1);
  if (!p) throw std::bad_alloc();
  return p;
}
void* xalloc_al(std::size_t n, std::align_val_t a) {
  if (g_fail_at >= 0 && ++g_alloc_count >= g_fail_at) throw std::bad_alloc();
  const std::size_t al = static_cast<std::size_t>(a);
#ifdef _MSC_VER
  void* p = _aligned_malloc(n ? n : 1, al);
#else
  void* p = std::aligned_alloc(al, (n + al - 1) / al * al);
#endif
  if (!p) throw std::bad_alloc();
  return p;
}
void xfree_al(void* p) {
#ifdef _MSC_VER
  _aligned_free(p);
#else
  std::free(p);
#endif
}

} // namespace

void* operator new(std::size_t n) { return xalloc(n); }
void* operator new[](std::size_t n) { return xalloc(n); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
  try { return xalloc(n); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
  try { return xalloc(n); } catch (...) { return nullptr; }
}
void* operator new(std::size_t n, std::align_val_t a) { return xalloc_al(n, a); }
void* operator new[](std::size_t n, std::align_val_t a) { return xalloc_al(n, a); }
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  try { return xalloc_al(n, a); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  try { return xalloc_al(n, a); } catch (...) { return nullptr; }
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete(void* p, std::align_val_t) noexcept { xfree_al(p); }
void operator delete[](void* p, std::align_val_t) noexcept { xfree_al(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { xfree_al(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { xfree_al(p); }

namespace {

// ---------------------------------------------------------------------------
// FNV-1a 64, fed one 8-byte little-endian integer at a time (matches texcache_ref.py).
constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
std::uint64_t fnv_add(std::uint64_t h, std::uint64_t v) {
  for (int i = 0; i < 8; ++i) {
    h ^= (v >> (8 * i)) & 0xFF;
    h *= 1099511628211ull;
  }
  return h;
}

bool same_entries(const std::vector<Entry>& a, const std::vector<Entry>& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i].id != b[i].id || a[i].bytes != b[i].bytes || a[i].pinned != b[i].pinned) return false;
  }
  return true;
}

std::uint64_t resident_sum(const Cache& c) {
  std::uint64_t s = 0;
  for (const Entry& e : c.entries()) s += e.bytes;
  return s;
}

std::uint64_t digest_state(std::uint64_t h, int opcode, int status,
                           const std::vector<std::uint64_t>& evicted, const Cache& c) {
  h = fnv_add(h, static_cast<std::uint64_t>(opcode));
  h = fnv_add(h, static_cast<std::uint64_t>(status));
  h = fnv_add(h, evicted.size());
  for (std::uint64_t e : evicted) h = fnv_add(h, e);
  h = fnv_add(h, c.budget());
  h = fnv_add(h, c.resident_bytes());
  h = fnv_add(h, c.entries().size());
  for (const Entry& e : c.entries()) {
    h = fnv_add(h, e.id);
    h = fnv_add(h, e.bytes);
    h = fnv_add(h, e.pinned ? 1 : 0);
  }
  return h;
}

// ---------------------------------------------------------------------------
// Alphabet for the exhaustive short sequences (E1). Fixed order, 29 operations:
// admit over ids {0,1,MAX} x costs {0,1,2,3} (12), touch per id (3), pin true/false per id
// (6), erase per id (3), clear (1), set_budget over {0,1,2,4} (4).
struct AlphaOp {
  int kind;  // 0 admit, 1 touch, 2 pin, 3 erase, 4 clear, 5 budget
  std::uint64_t a;
  std::uint64_t b;
};
std::vector<AlphaOp> build_alphabet() {
  const std::uint64_t ids[3] = {0, 1, 0xFFFFFFFFFFFFFFFFull};
  std::vector<AlphaOp> ops;
  for (std::uint64_t i : ids) {
    for (std::uint64_t cst : {0ull, 1ull, 2ull, 3ull}) ops.push_back({0, i, cst});
  }
  for (std::uint64_t i : ids) ops.push_back({1, i, 0});
  for (std::uint64_t i : ids) {
    ops.push_back({2, i, 1});
    ops.push_back({2, i, 0});
  }
  for (std::uint64_t i : ids) ops.push_back({3, i, 0});
  ops.push_back({4, 0, 0});
  for (std::uint64_t b : {0ull, 1ull, 2ull, 4ull}) ops.push_back({5, b, 0});
  return ops;
}

struct OpOut {
  int status;
  std::vector<std::uint64_t> evicted;
};
OpOut apply_op(Cache& c, const AlphaOp& op) {
  switch (op.kind) {
    case 0: {
      Result r = c.admit(op.a, op.b);
      return {static_cast<int>(r.status), std::move(r.evicted)};
    }
    case 1: return {static_cast<int>(c.touch(op.a)), {}};
    case 2: return {static_cast<int>(c.set_pinned(op.a, op.b != 0)), {}};
    case 3: return {static_cast<int>(c.erase(op.a)), {}};
    case 4:
      c.clear();
      return {0, {}};
    default: {
      Result r = c.set_budget(op.a);
      return {static_cast<int>(r.status), std::move(r.evicted)};
    }
  }
}

// Independent in-test invariants, checked per operation without using library internals:
// resident equals the sum of costs, resident never exceeds budget, IDs are unique, and every
// evicted ID was present, unpinned, not the admit target, and in LRU order before the call.
struct InvTally {
  std::uint64_t sum_checks = 0;
  std::uint64_t bound_checks = 0;
  std::uint64_t unique_checks = 0;
  std::uint64_t evicted_checks = 0;
  std::uint64_t bad = 0;
};
void check_invariants(const std::vector<Entry>& before, const AlphaOp& op, const OpOut& out,
                      const Cache& after, InvTally& t) {
  t.sum_checks += 1;
  if (resident_sum(after) != after.resident_bytes()) t.bad += 1;
  t.bound_checks += 1;
  if (after.resident_bytes() > after.budget()) t.bad += 1;
  t.unique_checks += 1;
  {
    const std::vector<Entry>& es = after.entries();
    bool dup = false;
    for (std::size_t i = 0; i < es.size() && !dup; ++i) {
      for (std::size_t j = i + 1; j < es.size(); ++j) {
        if (es[i].id == es[j].id) { dup = true; break; }
      }
    }
    if (dup) t.bad += 1;
  }
  std::size_t prev_pos = before.size();
  bool first = true;
  for (std::uint64_t e : out.evicted) {
    t.evicted_checks += 1;
    std::size_t pos = before.size();
    bool pinned = true;
    for (std::size_t i = 0; i < before.size(); ++i) {
      if (before[i].id == e) { pos = i; pinned = before[i].pinned; break; }
    }
    bool ok_pos = pos < before.size() && !pinned && (op.kind != 0 || e != op.a) &&
                  (first || pos > prev_pos);
    if (!ok_pos) t.bad += 1;
    prev_pos = pos;
    first = false;
  }
}

void run_e1_budget(std::uint64_t budget, const std::uint64_t (&digests)[5],
                   std::uint64_t want_seq, std::uint64_t want_ops,
                   const std::uint64_t (&want_status)[7], const std::uint64_t (&want_kind)[6],
                   std::uint64_t want_evicted) {
  const std::vector<AlphaOp> ops = build_alphabet();
  REQUIRE(ops.size() == 29u);
  std::uint64_t pow29[5] = {1, 29, 841, 24389, 707281};
  std::uint64_t n_seq = 0, n_ops = 0, n_evicted = 0;
  std::uint64_t n_status[7] = {0, 0, 0, 0, 0, 0, 0};
  std::uint64_t n_kind[6] = {0, 0, 0, 0, 0, 0};
  InvTally inv;
  for (int depth = 0; depth < 5; ++depth) {
    std::uint64_t h = kFnvOffset;
    for (std::uint64_t seq = 0; seq < pow29[depth]; ++seq) {
      Cache c(budget);
      if (depth == 0) {
        h = digest_state(h, 6, 0, {}, c);
        ++n_seq;
        continue;
      }
      std::uint64_t x = seq;
      AlphaOp op{4, 0, 0};
      OpOut out{0, {}};
      for (int s = 0; s < depth; ++s) {
        op = ops[x % 29];
        x /= 29;
        const std::vector<Entry> before = c.entries();
        out = apply_op(c, op);
        ++n_ops;
        n_status[out.status] += 1;
        n_kind[op.kind] += 1;
        n_evicted += out.evicted.size();
        check_invariants(before, op, out, c, inv);
      }
      h = digest_state(h, op.kind, out.status, out.evicted, c);
      ++n_seq;
    }
    CHECK(h == digests[depth]);
  }
  CHECK(n_seq == want_seq);
  CHECK(n_ops == want_ops);
  CHECK(n_evicted == want_evicted);
  for (int i = 0; i < 7; ++i) CHECK(n_status[i] == want_status[i]);
  for (int i = 0; i < 6; ++i) CHECK(n_kind[i] == want_kind[i]);
  CHECK(inv.bad == 0u);
  CHECK(inv.sum_checks == want_ops);
  CHECK(inv.bound_checks == want_ops);
  CHECK(inv.unique_checks == want_ops);
  CHECK(inv.evicted_checks == want_evicted);
}

// ---------------------------------------------------------------------------
// E2 frozen trace generator: EVERY step advances the LCG exactly five times in the order
// kind, ID, cost, pin, budget. draw = updated state >> 11. Seeds are not draws.
struct Lcg {
  std::uint64_t s;
  std::uint64_t next() {
    s = s * 6364136223846793005ull + 1442695040888963407ull;
    return s >> 11;
  }
};

void run_trace_seed(std::uint64_t seed, std::uint64_t want_digest,
                    const std::uint64_t (&want_status)[7], const std::uint64_t (&want_kind)[6],
                    std::uint64_t want_evicted, std::uint64_t want_budget,
                    std::uint64_t want_resident, std::uint64_t want_entries) {
  const std::uint64_t kMax = 0xFFFFFFFFFFFFFFFFull;
  const std::uint64_t budgets[5] = {0, 1, 4096, 65536, 1048576};
  Cache c(65536);
  Lcg g{seed};
  int edge_cursor = 0;
  bool pin_flag = true;
  std::uint64_t h = kFnvOffset;
  std::uint64_t n_evicted = 0;
  std::uint64_t n_status[7] = {0, 0, 0, 0, 0, 0, 0};
  std::uint64_t n_kind[6] = {0, 0, 0, 0, 0, 0};
  InvTally inv;
  for (int step = 0; step < 200000; ++step) {
    const std::uint64_t kd = g.next();
    const std::uint64_t idd = g.next();
    const std::uint64_t cd = g.next();
    const std::uint64_t pd = g.next();
    const std::uint64_t bd = g.next();
    const int kind = static_cast<int>(kd % 20);
    const std::uint64_t rid = idd % 64;
    const std::uint64_t id = rid == 0 ? 0 : (rid == 1 ? kMax : idd % 1000);
    const std::uint64_t rc = cd % 64;
    const std::uint64_t cost = rc == 0 ? 0 : (rc == 1 ? kMax : 1 + cd % 4096);
    const bool pin = (pd % 2) == 1;
    const std::uint64_t bval = budgets[bd % 5];
    AlphaOp op{4, 0, 0};
    if (kind <= 7) op = {0, id, cost};
    else if (kind <= 10) op = {1, id, 0};
    else if (kind <= 13) op = {2, id, pin ? 1ull : 0ull};
    else if (kind <= 15) op = {3, id, 0};
    else if (kind <= 17) op = {5, bval, 0};
    else if (kind == 18) op = {4, 0, 0};
    else {
      const int slot = edge_cursor % 7;
      edge_cursor += 1;
      if (slot == 0) op = {5, kMax, 0};
      else if (slot == 1) op = {5, 0, 0};
      else if (slot == 2) op = {0, kMax, kMax};
      else if (slot == 3) op = {0, 0, 1};
      else if (slot == 4) op = {4, 0, 0};
      else if (slot == 5) {
        op = {2, 0, pin_flag ? 1ull : 0ull};
        pin_flag = !pin_flag;
      } else op = {5, c.budget(), 0};
    }
    const std::vector<Entry> before = c.entries();
    OpOut out = apply_op(c, op);
    n_status[out.status] += 1;
    n_kind[op.kind] += 1;
    n_evicted += out.evicted.size();
    check_invariants(before, op, out, c, inv);
    h = digest_state(h, op.kind, out.status, out.evicted, c);
  }
  CHECK(h == want_digest);
  CHECK(n_evicted == want_evicted);
  for (int i = 0; i < 7; ++i) CHECK(n_status[i] == want_status[i]);
  for (int i = 0; i < 6; ++i) CHECK(n_kind[i] == want_kind[i]);
  CHECK(c.budget() == want_budget);
  CHECK(c.resident_bytes() == want_resident);
  CHECK(c.entries().size() == want_entries);
  CHECK(inv.bad == 0u);
  CHECK(inv.sum_checks == 200000u);
  CHECK(inv.evicted_checks == want_evicted);
}

// ---------------------------------------------------------------------------
// E4 helpers: snapshot and sweep.
struct Snap {
  std::uint64_t budget;
  std::uint64_t resident;
  std::vector<Entry> entries;
};
Snap take_snap(const Cache& c) { return {c.budget(), c.resident_bytes(), c.entries()}; }
bool same_snap(const Snap& s, const Cache& c) {
  return s.budget == c.budget() && s.resident == c.resident_bytes() &&
         same_entries(s.entries, c.entries());
}
bool same_snap(const Snap& a, const Snap& b) {
  return a.budget == b.budget && a.resident == b.resident && same_entries(a.entries, b.entries);
}

// Return captured from the call under test: status plus the ordered evicted IDs for
// Result-returning methods, status only for Status-returning ones; constructor and clear
// are state-only. The evicted vector is MOVED, so capture adds no allocation.
struct Ret {
  int status = -1;
  std::vector<std::uint64_t> evicted;
  bool has_ret = false;
};
// Sweeps allocation-failure points 1, 2, ... over one armed call per attempt, each attempt
// on a fresh identical pre-state built while disarmed. The injector stays armed through
// result construction and return. Returns the number of allocations the call performs.
// Every throw must be std::bad_alloc with the pre-state fully preserved; the first
// successful attempt must match the uninjected oracle run in BOTH the returned value
// (status and ordered evicted IDs) and the full state.
template <typename Make, typename Call>
std::uint64_t sweep_call(Make make, Call call) {
  Cache oracle = make();
  const Ret expected = call(oracle);
  const Snap post = take_snap(oracle);
  Cache fresh = make();
  const Snap pre = take_snap(fresh);
  for (long n = 1; n < 1000; ++n) {
    Cache c = make();
    const Snap pre_n = take_snap(c);
    g_alloc_count = 0;
    g_fail_at = n;
    bool threw = false;
    Ret got;
    try {
      got = call(c);
    } catch (const std::bad_alloc&) {
      threw = true;
    }
    g_fail_at = -1;
    if (threw) {
      CHECK(same_snap(pre_n, c));
      continue;
    }
    CHECK(got.has_ret == expected.has_ret);
    CHECK(got.status == expected.status);
    CHECK(got.evicted.size() == expected.evicted.size());
    for (std::size_t k = 0; k < got.evicted.size(); ++k) CHECK(got.evicted[k] == expected.evicted[k]);
    CHECK(same_snap(post, c));
    CHECK(same_snap(pre, pre_n));
    return static_cast<std::uint64_t>(g_alloc_count);
  }
  FAIL("sweep did not terminate");
  return 0;
}

} // namespace

// ---------------------------------------------------------------------------
TEST_CASE("texcache header examples and validation precedence", "[texcache]") {
  {
    // Header example 1, verbatim.
    Cache c(10);
    Result r1 = c.admit(1, 4);
    CHECK(static_cast<int>(r1.status) == 0);
    CHECK(r1.evicted.empty());
    CHECK(c.admit(2, 4).status == Status::Ok);
    CHECK(c.touch(1) == Status::Ok);
    Result r3 = c.admit(3, 5);
    CHECK(r3.status == Status::Ok);
    REQUIRE(r3.evicted.size() == 1u);
    CHECK(r3.evicted[0] == 2u);
    REQUIRE(c.entries().size() == 2u);
    CHECK(c.entries()[0].id == 1u);
    CHECK(c.entries()[1].id == 3u);
    CHECK(c.resident_bytes() == 9u);
  }
  {
    // Header replacement example, verbatim.
    Cache c(10);
    c.admit(1, 4);
    c.admit(2, 4);
    c.admit(3, 2);
    Result r = c.admit(1, 7);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 1u);
    CHECK(r.evicted[0] == 2u);
    REQUIRE(c.entries().size() == 2u);
    CHECK(c.entries()[0].id == 3u);
    CHECK(c.entries()[0].bytes == 2u);
    CHECK(c.entries()[1].id == 1u);
    CHECK(c.entries()[1].bytes == 7u);
    CHECK(c.resident_bytes() == 9u);
  }
  {
    // Same with 2 pinned: PinnedPressure, nothing changes.
    Cache c(10);
    c.admit(1, 4);
    c.admit(2, 4);
    c.admit(3, 2);
    c.set_pinned(2, true);
    const Snap pre = take_snap(c);
    Result r = c.admit(1, 7);
    CHECK(r.status == Status::PinnedPressure);
    CHECK(r.evicted.empty());
    CHECK(same_snap(pre, c));
  }
  {
    // Precedence: BadSize (bytes == 0) before everything, also on budget 0.
    Cache c(0);
    CHECK(c.admit(1, 0).status == Status::BadSize);
    CHECK(c.admit(1, 1).status == Status::TooLarge);
  }
  {
    // EntryLimit: new ID at cap fails even though byte eviction could free a slot; an
    // existing ID at cap replaces fine. TooLarge beats EntryLimit.
    Cache c(4096);
    for (std::uint64_t i = 0; i < kMaxEntries; ++i) {
      REQUIRE(c.admit(i, 1).status == Status::Ok);
    }
    CHECK(c.entries().size() == kMaxEntries);
    Result r = c.admit(999999, 1);
    CHECK(r.status == Status::EntryLimit);
    CHECK(r.evicted.empty());
    CHECK(c.admit(999999, 4097).status == Status::TooLarge);
    // Precedence at cap under real pinned pressure: budget 4096 fully pinned at cap, so a
    // new ID has both EntryLimit and PinnedPressure applicable; EntryLimit must win.
    Cache p(4096);
    for (std::uint64_t i = 0; i < kMaxEntries; ++i) REQUIRE(p.admit(i, 1).status == Status::Ok);
    for (std::uint64_t i = 0; i < kMaxEntries; ++i) REQUIRE(p.set_pinned(i, true) == Status::Ok);
    CHECK(p.admit(424242, 1).status == Status::EntryLimit);
    // Replacement of an existing ID at cap is allowed; growing it to the full budget
    // evicts every other entry.
    Result rr = c.admit(0, 4096);
    CHECK(rr.status == Status::Ok);
    CHECK(rr.evicted.size() == kMaxEntries - 1u);
    REQUIRE(c.entries().size() == 1u);
    CHECK(c.entries()[0].id == 0u);
    CHECK(c.resident_bytes() == 4096u);
  }
  {
    // Boundary: bytes == budget admitted; bytes == budget + 1 is TooLarge. Budget 0 admits
    // nothing positive.
    Cache c(5);
    CHECK(c.admit(1, 5).status == Status::Ok);
    CHECK(c.admit(2, 6).status == Status::TooLarge);
    CHECK(c.resident_bytes() == 5u);
  }
}

TEST_CASE("texcache admission, eviction and recency policy", "[texcache]") {
  {
    // Minimal eviction: only the LRU prefix that makes room is evicted.
    Cache c(10);
    c.admit(1, 3);
    c.admit(2, 3);
    c.admit(3, 3);
    Result r = c.admit(4, 4);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 1u);
    CHECK(r.evicted[0] == 1u);
    CHECK(c.resident_bytes() == 10u);
    REQUIRE(c.entries().size() == 3u);
    CHECK(c.entries()[0].id == 2u);
    CHECK(c.entries()[2].id == 4u);
  }
  {
    // Pinned entries are skipped but keep their relative order; eviction proceeds past them.
    Cache c(10);
    c.admit(1, 3);
    c.admit(2, 3);
    c.admit(3, 3);
    c.set_pinned(1, true);
    Result r = c.admit(4, 4);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 1u);
    CHECK(r.evicted[0] == 2u);
    REQUIRE(c.entries().size() == 3u);
    CHECK(c.entries()[0].id == 1u);
    CHECK(c.entries()[1].id == 3u);
    CHECK(c.entries()[2].id == 4u);
  }
  {
    // Ordered multi-eviction: evicted list is in actual LRU order.
    Cache c(10);
    c.admit(1, 3);
    c.admit(2, 3);
    c.admit(3, 3);
    Result r = c.admit(4, 5);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 2u);
    CHECK(r.evicted[0] == 1u);
    CHECK(r.evicted[1] == 2u);
    CHECK(c.resident_bytes() == 8u);
    REQUIRE(c.entries().size() == 2u);
    CHECK(c.entries()[0].id == 3u);
    CHECK(c.entries()[1].id == 4u);
  }
  {
    // The incoming target is never evicted, even when it is the LRU entry.
    Cache c(6);
    c.admit(1, 3);
    c.admit(2, 3);
    Result r = c.admit(1, 6);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 1u);
    CHECK(r.evicted[0] == 2u);
    REQUIRE(c.entries().size() == 1u);
    CHECK(c.entries()[0].id == 1u);
    CHECK(c.entries()[0].bytes == 6u);
  }
  {
    // Replacement preserves the pin flag and makes the target MRU even at equal cost.
    Cache c(10);
    c.admit(1, 4);
    c.admit(2, 4);
    c.set_pinned(1, true);
    Result r = c.admit(1, 4);
    CHECK(r.status == Status::Ok);
    CHECK(r.evicted.empty());
    REQUIRE(c.entries().size() == 2u);
    CHECK(c.entries()[0].id == 2u);
    CHECK(c.entries()[1].id == 1u);
    CHECK(c.entries()[1].pinned);
  }
  {
    // Failed admits do not touch recency: order identical after each failure status.
    Cache c(9);
    c.admit(1, 3);
    c.admit(2, 3);
    c.admit(3, 3);
    const Snap pre = take_snap(c);
    CHECK(c.admit(2, 0).status == Status::BadSize);
    CHECK(same_snap(pre, c));
    CHECK(c.admit(2, 10).status == Status::TooLarge);
    CHECK(same_snap(pre, c));
    c.set_pinned(1, true);
    c.set_pinned(2, true);
    c.set_pinned(3, true);
    const Snap pre2 = take_snap(c);
    CHECK(c.admit(4, 1).status == Status::PinnedPressure);
    CHECK(same_snap(pre2, c));
  }
  {
    // touch moves to MRU; missing is NotFound; pin state unaffected.
    Cache c(10);
    c.admit(1, 2);
    c.admit(2, 2);
    c.admit(3, 2);
    c.set_pinned(1, true);
    CHECK(c.touch(9) == Status::NotFound);
    CHECK(c.touch(1) == Status::Ok);
    REQUIRE(c.entries().size() == 3u);
    CHECK(c.entries()[2].id == 1u);
    CHECK(c.entries()[2].pinned);
  }
}

TEST_CASE("texcache budget, pins, erase, clear and u64 extremes", "[texcache]") {
  {
    // set_budget: decrease evicts LRU-first in order; increase is a no-op for entries; the
    // same budget is a no-op; empty cache may shrink to 0.
    Cache c(10);
    c.admit(1, 3);
    c.admit(2, 3);
    c.admit(3, 3);
    Result r = c.set_budget(4);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 2u);
    CHECK(r.evicted[0] == 1u);
    CHECK(r.evicted[1] == 2u);
    CHECK(c.budget() == 4u);
    CHECK(c.resident_bytes() == 3u);
    Result same = c.set_budget(4);
    CHECK(same.status == Status::Ok);
    CHECK(same.evicted.empty());
    Result up = c.set_budget(1000);
    CHECK(up.status == Status::Ok);
    CHECK(up.evicted.empty());
    REQUIRE(c.entries().size() == 1u);
    CHECK(c.entries()[0].id == 3u);
    Cache e(50);
    Result z = e.set_budget(0);
    CHECK(z.status == Status::Ok);
    CHECK(z.evicted.empty());
    CHECK(e.budget() == 0u);
  }
  {
    // set_budget failure leaves budget, entries and resident unchanged.
    Cache c(6);
    c.admit(1, 3);
    c.admit(2, 3);
    c.set_pinned(1, true);
    const Snap pre = take_snap(c);
    Result r = c.set_budget(2);
    CHECK(r.status == Status::PinnedPressure);
    CHECK(r.evicted.empty());
    CHECK(same_snap(pre, c));
  }
  {
    // Repeated pin/unpin; pin on missing ID; pin survives failed admits.
    Cache c(10);
    c.admit(1, 2);
    CHECK(c.set_pinned(9, true) == Status::NotFound);
    CHECK(c.set_pinned(1, true) == Status::Ok);
    CHECK(c.set_pinned(1, true) == Status::Ok);
    CHECK(c.entries()[0].pinned);
    CHECK(c.set_pinned(1, false) == Status::Ok);
    CHECK(!c.entries()[0].pinned);
    CHECK(c.set_pinned(1, false) == Status::Ok);
  }
  {
    // erase: missing, pinned, then ok; no touch, no eviction list; resident adjusted.
    Cache c(10);
    c.admit(1, 4);
    c.admit(2, 4);
    CHECK(c.erase(9) == Status::NotFound);
    c.set_pinned(1, true);
    CHECK(c.erase(1) == Status::Pinned);
    c.set_pinned(1, false);
    CHECK(c.erase(1) == Status::Ok);
    CHECK(c.resident_bytes() == 4u);
    REQUIRE(c.entries().size() == 1u);
    CHECK(c.entries()[0].id == 2u);
  }
  {
    // clear removes everything including pinned entries, keeps the budget, allows reuse.
    Cache c(10);
    c.admit(1, 4);
    c.admit(2, 4);
    c.set_pinned(1, true);
    c.clear();
    CHECK(c.entries().empty());
    CHECK(c.resident_bytes() == 0u);
    CHECK(c.budget() == 10u);
    CHECK(c.admit(3, 10).status == Status::Ok);
    CHECK(c.resident_bytes() == 10u);
  }
  {
    // ID extremes 0 and UINT64_MAX coexist with a normal ID.
    const std::uint64_t kMax = 0xFFFFFFFFFFFFFFFFull;
    Cache c(100);
    CHECK(c.admit(0, 5).status == Status::Ok);
    CHECK(c.admit(kMax, 5).status == Status::Ok);
    CHECK(c.admit(7, 5).status == Status::Ok);
    REQUIRE(c.entries().size() == 3u);
    CHECK(c.touch(kMax) == Status::Ok);
    CHECK(c.entries()[2].id == kMax);
    CHECK(c.set_pinned(0, true) == Status::Ok);
    CHECK(c.erase(kMax) == Status::Ok);
    CHECK(c.erase(0) == Status::Pinned);
  }
  {
    // u64 accounting extremes: budget UINT64_MAX, cost UINT64_MAX, no overflow anywhere.
    const std::uint64_t kMax = 0xFFFFFFFFFFFFFFFFull;
    Cache c(kMax);
    CHECK(c.admit(9, kMax).status == Status::Ok);
    CHECK(c.resident_bytes() == kMax);
    CHECK(c.resident_bytes() == resident_sum(c));
    Result r = c.admit(10, 1);
    CHECK(r.status == Status::Ok);
    REQUIRE(r.evicted.size() == 1u);
    CHECK(r.evicted[0] == 9u);
    CHECK(c.resident_bytes() == 1u);
    Result r2 = c.admit(11, kMax);
    CHECK(r2.status == Status::Ok);
    REQUIRE(r2.evicted.size() == 1u);
    CHECK(r2.evicted[0] == 10u);
    CHECK(c.resident_bytes() == kMax);
    // A second UINT64_MAX-cost entry forces eviction of the first (headroom 0).
    Result r3 = c.admit(12, kMax);
    CHECK(r3.status == Status::Ok);
    REQUIRE(r3.evicted.size() == 1u);
    CHECK(r3.evicted[0] == 11u);
    // TooLarge is impossible at budget UINT64_MAX; budget 1 rejects cost UINT64_MAX.
    Cache d(1);
    CHECK(d.admit(1, kMax).status == Status::TooLarge);
    CHECK(d.resident_bytes() == 0u);
  }
}

TEST_CASE("texcache allocation failure safety", "[texcache]") {
  // Constructor allocates nothing (armed at the first allocation).
  g_alloc_count = 0;
  g_fail_at = 1;
  {
    Cache c(123);
    (void)c;
  }
  g_fail_at = -1;

  // Replacement-allocator behavior on the actual target. Ordinary and aligned helpers:
  // zero-size requests return freeable non-null pointers and over-aligned requests honor
  // their alignment, each released with its matching helper. A normal C++ over-aligned
  // object new/delete and new[]/delete[] round trip exercises the aligned replacement
  // operator pair. An armed failure on the aligned path throws std::bad_alloc.
  {
    void* pz = xalloc(0);
    CHECK(pz != nullptr);
    std::free(pz);
    void* pa0 = xalloc_al(0, std::align_val_t(64));
    CHECK(pa0 != nullptr);
    xfree_al(pa0);
    void* pa = xalloc_al(128, std::align_val_t(64));
    CHECK(pa != nullptr);
    CHECK(reinterpret_cast<std::uintptr_t>(pa) % 64u == 0u);
    xfree_al(pa);
    struct alignas(64) OverAligned {
      std::uint64_t words[8];
    };
    OverAligned* po = new OverAligned();
    CHECK(reinterpret_cast<std::uintptr_t>(po) % 64u == 0u);
    for (std::size_t i = 0; i < 8; ++i) {
      po->words[i] = i * 3u;
    }
    std::size_t rt_bad = 0;
    for (std::size_t i = 0; i < 8; ++i) {
      rt_bad += (po->words[i] == i * 3u) ? 0u : 1u;
    }
    CHECK(rt_bad == 0u);
    delete po;
    OverAligned* parr = new OverAligned[2];
    CHECK(reinterpret_cast<std::uintptr_t>(parr) % 64u == 0u);
    parr[1].words[7] = 42u;
    CHECK(parr[1].words[7] == 42u);
    delete[] parr;
    g_alloc_count = 0;
    g_fail_at = 1;
    bool threw_al = false;
    try {
      void* pf = ::operator new(64, std::align_val_t(32));
      // Broken injector returned a pointer: free it with the matching form before the
      // failed CHECK below, so the test cannot leak.
      ::operator delete(pf, std::align_val_t(32));
    } catch (const std::bad_alloc&) {
      threw_al = true;
    }
    g_fail_at = -1;
    CHECK(threw_al);
  }

  // admit new ID without eviction.
  CHECK(sweep_call([] { return Cache(10); }, [](Cache& c) { Result r = c.admit(1, 4); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 1u);
  // admit new ID with 2 evictions (vectors: evicted, evicted_idx, next).
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 3);
              c.admit(2, 3);
              c.admit(3, 3);
              return c;
            },
            [](Cache& c) { Result r = c.admit(4, 8); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 3u);
  // admit replacement with an eviction.
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              c.admit(2, 4);
              c.admit(3, 2);
              return c;
            },
            [](Cache& c) { Result r = c.admit(1, 7); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 3u);
  // admit replacement without eviction.
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              c.admit(2, 4);
              return c;
            },
            [](Cache& c) { Result r = c.admit(1, 6); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 1u);
  // Failing admits: every status path.
  CHECK(sweep_call([] { return Cache(10); }, [](Cache& c) { Result r = c.admit(1, 0); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  CHECK(sweep_call([] { return Cache(10); }, [](Cache& c) { Result r = c.admit(1, 11); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(0xFFFFFFFFFFFFFFFFull);
              for (std::uint64_t i = 0; i < kMaxEntries; ++i) c.admit(i, 1);
              return c;
            },
            [](Cache& c) { Result r = c.admit(999999, 1); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(9);
              c.admit(1, 3);
              c.admit(2, 3);
              c.admit(3, 3);
              c.set_pinned(1, true);
              c.set_pinned(2, true);
              c.set_pinned(3, true);
              return c;
            },
            [](Cache& c) { Result r = c.admit(4, 1); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  // set_budget: grow (0), shrink with evictions (3), same (0), failing shrink (0).
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 3);
              return c;
            },
            [](Cache& c) { Result r = c.set_budget(100); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 3);
              c.admit(2, 3);
              c.admit(3, 3);
              return c;
            },
            [](Cache& c) { Result r = c.set_budget(4); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 3u);
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 3);
              return c;
            },
            [](Cache& c) { Result r = c.set_budget(10); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(6);
              c.admit(1, 3);
              c.admit(2, 3);
              c.set_pinned(1, true);
              return c;
            },
            [](Cache& c) { Result r = c.set_budget(2); return Ret{static_cast<int>(r.status), std::move(r.evicted), true}; }) == 0u);
  // touch found and missing; set_pinned; erase found, pinned, missing; clear with pins.
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              c.admit(2, 4);
              return c;
            },
            [](Cache& c) { return Ret{static_cast<int>(c.touch(1)), {}, true}; }) == 0u);
  CHECK(sweep_call([] { return Cache(10); }, [](Cache& c) { return Ret{static_cast<int>(c.touch(9)), {}, true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              return c;
            },
            [](Cache& c) { return Ret{static_cast<int>(c.set_pinned(1, true)), {}, true}; }) == 0u);
  CHECK(sweep_call([] { return Cache(10); }, [](Cache& c) { return Ret{static_cast<int>(c.set_pinned(9, true)), {}, true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              return c;
            },
            [](Cache& c) { return Ret{static_cast<int>(c.erase(1)), {}, true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              c.set_pinned(1, true);
              return c;
            },
            [](Cache& c) { return Ret{static_cast<int>(c.erase(1)), {}, true}; }) == 0u);
  CHECK(sweep_call([] { return Cache(10); }, [](Cache& c) { return Ret{static_cast<int>(c.erase(9)), {}, true}; }) == 0u);
  CHECK(sweep_call(
            [] {
              Cache c(10);
              c.admit(1, 4);
              c.set_pinned(1, true);
              return c;
            },
            [](Cache& c) { c.clear(); return Ret{}; }) == 0u);
}

// Paste of tools/texcache_ref.py --emit-goldens output (regenerate; do not edit by hand).
// Generated by tools/texcache_ref.py --emit-goldens. Regenerate; do not edit.
#include <cstdint>
namespace texcache_goldens {
static constexpr int kE1Budgets[3] = {0, 2, 4};
static constexpr std::uint64_t kE1DigestB0[5] = {1056726484083402083ull, 1381898833374767655ull, 15813296392934233936ull, 14315378421963020615ull, 4212961749637170968ull};
static constexpr std::uint64_t kE1SeqB0 = 732541ull;
static constexpr std::uint64_t kE1OpsB0 = 2904002ull;
static constexpr std::uint64_t kE1StatusB0[7] = {592412ull, 300414ull, 816966ull, 72ull, 0ull, 1194120ull, 18ull};
static constexpr std::uint64_t kE1KindB0[6] = {1201656ull, 300414ull, 600828ull, 300414ull, 100138ull, 400552ull};
static constexpr std::uint64_t kE1EvictedB0 = 7503ull;
static constexpr std::uint64_t kE1DigestB2[5] = {13932708620597072033ull, 6241183516006023733ull, 4249360498116156370ull, 4657735551432038436ull, 1802874351441693980ull};
static constexpr std::uint64_t kE1SeqB2 = 732541ull;
static constexpr std::uint64_t kE1OpsB2 = 2904002ull;
static constexpr std::uint64_t kE1StatusB2[7] = {1168757ull, 300414ull, 328461ull, 2775ull, 0ull, 1102968ull, 627ull};
static constexpr std::uint64_t kE1KindB2[6] = {1201656ull, 300414ull, 600828ull, 300414ull, 100138ull, 400552ull};
static constexpr std::uint64_t kE1EvictedB2 = 106098ull;
static constexpr std::uint64_t kE1DigestB4[5] = {12198250358475165415ull, 7239951055220774793ull, 2959354959594782559ull, 14977894100298106660ull, 7095527636411997299ull};
static constexpr std::uint64_t kE1SeqB4 = 732541ull;
static constexpr std::uint64_t kE1OpsB4 = 2904002ull;
static constexpr std::uint64_t kE1StatusB4[7] = {1455449ull, 300414ull, 84150ull, 3690ull, 0ull, 1059372ull, 927ull};
static constexpr std::uint64_t kE1KindB4[6] = {1201656ull, 300414ull, 600828ull, 300414ull, 100138ull, 400552ull};
static constexpr std::uint64_t kE1EvictedB4 = 144054ull;
static constexpr std::uint64_t kSeeds[3] = {11400714819323198485ull, 1442695040888963407ull, 6364136223846793005ull};
static constexpr std::uint64_t kTraceDigest0 = 3703843504482991736ull;
static constexpr std::uint64_t kTraceStatus0[7] = {81947ull, 1272ull, 35769ull, 69ull, 0ull, 80943ull, 0ull};
static constexpr std::uint64_t kTraceKind0[6] = {82996ull, 29732ull, 31464ull, 19988ull, 11511ull, 24309ull};
static constexpr std::uint64_t kTraceEvicted0 = 27923ull;
static constexpr std::uint64_t kTraceFinalBudget0 = 1048576ull;
static constexpr std::uint64_t kTraceFinalResident0 = 6317ull;
static constexpr std::uint64_t kTraceFinalEntries0 = 3ull;
static constexpr std::uint64_t kTraceDigest1 = 6509530774614828284ull;
static constexpr std::uint64_t kTraceStatus1[7] = {82224ull, 1237ull, 35578ull, 55ull, 0ull, 80906ull, 0ull};
static constexpr std::uint64_t kTraceKind1[6] = {83040ull, 29845ull, 31479ull, 19826ull, 11345ull, 24465ull};
static constexpr std::uint64_t kTraceEvicted1 = 27642ull;
static constexpr std::uint64_t kTraceFinalBudget1 = 0ull;
static constexpr std::uint64_t kTraceFinalResident1 = 0ull;
static constexpr std::uint64_t kTraceFinalEntries1 = 0ull;
static constexpr std::uint64_t kTraceDigest2 = 5659106525891124886ull;
static constexpr std::uint64_t kTraceStatus2[7] = {81666ull, 1230ull, 36104ull, 100ull, 0ull, 80900ull, 0ull};
static constexpr std::uint64_t kTraceKind2[6] = {82997ull, 29787ull, 31298ull, 20073ull, 11542ull, 24303ull};
static constexpr std::uint64_t kTraceEvicted2 = 27493ull;
static constexpr std::uint64_t kTraceFinalBudget2 = 1ull;
static constexpr std::uint64_t kTraceFinalResident2 = 0ull;
static constexpr std::uint64_t kTraceFinalEntries2 = 0ull;
} // namespace texcache_goldens
using namespace texcache_goldens;

TEST_CASE("texcache exhaustive short sequences, initial budget 0", "[texcache][e1]") {
  run_e1_budget(0, kE1DigestB0, kE1SeqB0, kE1OpsB0, kE1StatusB0, kE1KindB0, kE1EvictedB0);
}
TEST_CASE("texcache exhaustive short sequences, initial budget 2", "[texcache][e1]") {
  run_e1_budget(2, kE1DigestB2, kE1SeqB2, kE1OpsB2, kE1StatusB2, kE1KindB2, kE1EvictedB2);
}
TEST_CASE("texcache exhaustive short sequences, initial budget 4", "[texcache][e1]") {
  run_e1_budget(4, kE1DigestB4, kE1SeqB4, kE1OpsB4, kE1StatusB4, kE1KindB4, kE1EvictedB4);
}

TEST_CASE("texcache seeded trace, seed 1", "[texcache][e2]") {
  run_trace_seed(kSeeds[0], kTraceDigest0, kTraceStatus0, kTraceKind0, kTraceEvicted0,
                 kTraceFinalBudget0, kTraceFinalResident0, kTraceFinalEntries0);
}
TEST_CASE("texcache seeded trace, seed 2", "[texcache][e2]") {
  run_trace_seed(kSeeds[1], kTraceDigest1, kTraceStatus1, kTraceKind1, kTraceEvicted1,
                 kTraceFinalBudget1, kTraceFinalResident1, kTraceFinalEntries1);
}
TEST_CASE("texcache seeded trace, seed 3", "[texcache][e2]") {
  run_trace_seed(kSeeds[2], kTraceDigest2, kTraceStatus2, kTraceKind2, kTraceEvicted2,
                 kTraceFinalBudget2, kTraceFinalResident2, kTraceFinalEntries2);
}
