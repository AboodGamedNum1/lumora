#!/usr/bin/env python3
"""Independent reference for core/mahon (Mahonian permutation ranking).

Three methods, deliberately different from the library's per-call prefix-sum
recurrence table:

  A. Counts by polynomial multiplication: M(n, k) is the coefficient of x^k
     in prod_{i=1..n} (1 + x + ... + x^{i-1}), exact Python integers.
  B. Direct enumeration with itertools.permutations for n <= 9: inversion
     counts by definition, ranks by enumeration order (itertools yields
     lexicographic order for sorted input).
  C. Greedy constructions that use no counting at all: first/last word of a
     cell by feasibility (remaining positions can still reach k), and the
     successor by rightmost-bump plus greedy refill.

Ranking/unranking for goldens uses method A counts with a positional walk;
the walk is validated exhaustively against method B for n <= 9, and method C
successors are cross-checked against unrank(rank + 1) wherever both exist.

Usage:
  python3 tools/mahon_ref.py --selfcheck      validate A/C against B (n <= 9)
  python3 tools/mahon_ref.py --emit-goldens   print the C++ golden block
"""
import itertools
import sys

MAX_N = 16
MAX_K = 120
WALK_LIMIT = 100000
LCG_A = 6364136223846793005
LCG_C = 1442695040888963407
LCG_SEED = 0x9E3779B97F4A7C15
FNV_OFF = 1469598103934665603
FNV_MUL = 1099511628211
MASK = (1 << 64) - 1


# ---------------------------------------------------------------- counts (A)
def mahonian_rows():
    """rows[n][k] = M(n, k) by polynomial multiplication."""
    rows = {0: [1]}
    poly = [1]
    for n in range(1, MAX_N + 1):
        f = [1] * n
        out = [0] * (len(poly) + n - 1)
        for i, a in enumerate(poly):
            if a:
                for j, b in enumerate(f):
                    out[i + j] += a * b
        poly = out
        rows[n] = poly
    return rows


ROWS = mahonian_rows()


def mcount(n, k):
    row = ROWS[n]
    return row[k] if 0 <= k < len(row) else 0


# ------------------------------------------------------------ inversions
def inversions(perm):
    return sum(1 for i in range(len(perm)) for j in range(i + 1, len(perm)) if perm[i] > perm[j])


# ------------------------------------------------------- enumeration (B)
def enum_cell(n, k):
    """All permutations of range(n) with exactly k inversions, lex order."""
    return [p for p in itertools.permutations(range(n)) if inversions(p) == k]


# ------------------------------------------------- positional walk (A-based)
def ref_rank(perm, n, k):
    used = [False] * n
    rank = 0
    inv = 0
    for i in range(n):
        rem = n - 1 - i
        below = 0
        for v in range(perm[i]):
            if used[v]:
                continue
            if inv + below <= k:
                rank += mcount(rem, k - inv - below)
            below += 1
        inv += below
        used[perm[i]] = True
    return rank


def ref_unrank(n, k, rank):
    if rank < 0 or rank >= mcount(n, k):
        raise ValueError("rank out of range")
    used = [False] * n
    rem_k = k
    out = []
    for i in range(n):
        rem = n - 1 - i
        below = 0
        for v in range(n):
            if used[v]:
                continue
            cnt = mcount(rem, rem_k - below) if rem_k >= below else 0
            if rank < cnt:
                out.append(v)
                used[v] = True
                rem_k -= below
                break
            rank -= cnt
            below += 1
    return tuple(out)


# ---------------------------------------------------- greedy constructions (C)
def greedy_first(values, k):
    """Lex-smallest arrangement of the sorted distinct values with k inversions."""
    vals = sorted(values)
    n = len(vals)
    out = []
    rem_k = k
    for i in range(n):
        rem = n - 1 - i
        for j, v in enumerate(vals):
            c = j  # values below v still unused
            if rem_k >= c and rem_k - c <= rem * (rem - 1) // 2:
                out.append(v)
                vals.pop(j)
                rem_k -= c
                break
        else:
            raise ValueError("infeasible")
    if rem_k != 0:
        raise ValueError("infeasible")
    return tuple(out)


def greedy_last(values, k):
    vals = sorted(values)
    n = len(vals)
    out = []
    rem_k = k
    for i in range(n):
        rem = n - 1 - i
        for j in range(len(vals) - 1, -1, -1):
            c = j
            if rem_k >= c and rem_k - c <= rem * (rem - 1) // 2:
                out.append(vals[j])
                vals.pop(j)
                rem_k -= c
                break
        else:
            raise ValueError("infeasible")
    if rem_k != 0:
        raise ValueError("infeasible")
    return tuple(out)


def next_greedy(perm, n, k):
    """Successor without any counting table: rightmost bump + greedy refill.

    Cross inversions between the fixed prefix and the suffix multiset depend
    only on the multiset, so rearranging the suffix keeps them constant.
    """
    for p in range(n - 1, -1, -1):
        prefix = perm[:p]
        avail = sorted(perm[p:])
        inv_pre = inversions(prefix)
        cross = sum(1 for a in prefix for b in avail if a > b)
        k_suf_total = k - inv_pre - cross
        if k_suf_total < 0:
            continue
        for v in avail:
            if v <= perm[p]:
                continue
            rest = list(avail)
            rest.remove(v)
            c = sum(1 for r in rest if r < v)  # inversions v creates inside the suffix
            k_rest = k_suf_total - c
            if 0 <= k_rest <= len(rest) * (len(rest) - 1) // 2:
                return tuple(prefix) + (v,) + greedy_first(rest, k_rest)
    return None


# ------------------------------------------------------------------ LCG
class Lcg:
    def __init__(self, seed=LCG_SEED):
        self.state = seed

    def draw(self):
        self.state = (LCG_A * self.state + LCG_C) & MASK
        return self.state


# ------------------------------------------------------------------ FNV-1a
def fnv_update(h, byte):
    h ^= byte
    return (h * FNV_MUL) & MASK


def fnv_words(words):
    h = FNV_OFF
    for w in words:
        for b in w:
            h = fnv_update(h, b)
    return h


# ------------------------------------------------------------- walk cells
def walk_cells():
    """(n, k) cells with n in 10..16 and 0 < M(n, k) <= WALK_LIMIT."""
    out = []
    for n in range(10, 17):
        for k in range(n * (n - 1) // 2 + 1):
            m = mcount(n, k)
            if 0 < m <= WALK_LIMIT:
                out.append((n, k, m))
    return out


def sample_cells():
    out = []
    for n in range(10, 17):
        for k in range(n * (n - 1) // 2 + 1):
            if mcount(n, k) > WALK_LIMIT:
                out.append((n, k, mcount(n, k)))
    return out


def sampled_ranks(cells):
    """{0, M-1} plus 3 deduplicated LCG draws per cell, in cell order."""
    lcg = Lcg()
    per_cell = []
    for n, k, m in cells:
        ranks = [0, m - 1]
        seen = set(ranks)
        for _ in range(3):
            r = lcg.draw() % m
            if r not in seen:
                seen.add(r)
                ranks.append(r)
        per_cell.append((n, k, m, sorted(ranks)))
    return per_cell


def walk_digest(n, k, m):
    """Walk the whole cell with the greedy successor; FNV over all words."""
    w = greedy_first(range(n), k)
    h = FNV_OFF
    count = 0
    while w is not None:
        for b in w:
            h = fnv_update(h, b)
        count += 1
        w = next_greedy(w, n, k)
    if count != m:
        raise AssertionError((n, k, count, m))
    return h


# --------------------------------------------------------- census (n <= 9)
def census_small():
    """census[n][k] = [transitions by first-changed position] for n in 0..9."""
    out = {}
    for n in range(0, 10):
        kmax = n * (n - 1) // 2
        for k in range(kmax + 1):
            words = enum_cell(n, k)
            counts = [0] * n
            for a, b in zip(words, words[1:]):
                p = next(i for i in range(n) if a[i] != b[i])
                counts[p] += 1
            out[(n, k)] = counts
    return out


# ------------------------------------------- E6 constructed next arrays
def construct_transition(n, k, p):
    """A word of (n, k) whose successor first differs at position p.

    Splits the values into a prefix set P (size p) and a suffix set S
    (size L = n - p); cross inversions depend only on the sets. With i1
    inversions inside the prefix and k_suf inside the suffix, k = i1 +
    cross(P, S) + k_suf, and i1 ranges over [0, p(p-1)/2]. Inside the
    suffix, pick adjacent values v0 < v1 = v0 + 1 both feasible as the
    first element (k_suf - c in [0, kmax(L-1)], c = suffix values below
    the pick); the word v0 ++ greedy_last(rest, k_suf - c0) is the last
    word starting with v0, so its successor is v1 ++ greedy_first(rest,
    k_suf - c1) and the transition starts exactly at position p.
    """
    L = n - p
    kmax_l1 = (L - 1) * (L - 2) // 2
    for sset in itertools.combinations(range(n), L):
        pset = [v for v in range(n) if v not in sset]
        cross = sum(1 for a in pset for b in sset if a > b)
        base = k - cross  # = i1 + k_suf
        i1_lo = max(0, base - L * (L - 1) // 2)
        i1_hi = min(p * (p - 1) // 2, base)
        below = {v: sum(1 for s in sset if s < v) for v in sset}
        for i1 in range(i1_lo, i1_hi + 1):
            k_suf = base - i1
            for v0 in sset:
                v1 = v0 + 1
                if v1 not in below:
                    continue
                c0, c1 = below[v0], below[v1]
                if not (0 <= k_suf - c0 <= kmax_l1):
                    continue
                if not (0 <= k_suf - c1 <= kmax_l1):
                    continue
                prefix = tuple(pset[v] for v in ref_unrank(p, i1, 0))
                rest0 = [s for s in sset if s != v0]
                rest1 = [s for s in sset if s != v1]
                word = prefix + (v0,) + greedy_last(rest0, k_suf - c0)
                expected = prefix + (v1,) + greedy_first(rest1, k_suf - c1)
                if inversions(word) != k:
                    raise AssertionError("construction has wrong inversion count")
                nxt = next_greedy(word, n, k)
                if nxt != expected:
                    continue  # not adjacent in the class; try another split
                if next(i for i in range(n) if word[i] != expected[i]) != p:
                    raise AssertionError("constructed transition at wrong position")
                r = ref_rank(word, n, k)
                if ref_unrank(n, k, r + 1) != expected:
                    raise AssertionError("next paths disagree")
                return word, expected
    return None


def e6_positions(n, k):
    """Constructed (input, expected) per position p in 0..n-3, or None."""
    out = {}
    for p in range(0, n - 2):
        r = construct_transition(n, k, p)
        if r is not None:
            out[p] = r
    return out


# ---------------------------------------------------------------- selfcheck
def selfcheck():
    total = 0
    for n in range(0, 10):
        kmax = n * (n - 1) // 2
        for k in range(kmax + 1):
            words = enum_cell(n, k)
            assert len(words) == mcount(n, k), (n, k)
            if words:
                assert greedy_first(range(n), k) == words[0], (n, k)
                assert greedy_last(range(n), k) == words[-1], (n, k)
            for idx, w in enumerate(words):
                assert ref_rank(w, n, k) == idx, (n, k, idx)
                assert ref_unrank(n, k, idx) == w, (n, k, idx)
                g = next_greedy(w, n, k)
                if idx + 1 < len(words):
                    assert g == words[idx + 1], (n, k, idx)
                else:
                    assert g is None, (n, k, idx)
            total += len(words)
    print("selfcheck ok: n 0..9,", total, "words")
    # greedy next vs counting unrank on the E3 sampled cells' drawn ranks
    for n, k, m, ranks in sampled_ranks(sample_cells()):
        for r in ranks:
            w = ref_unrank(n, k, r)
            if r + 1 < m:
                assert next_greedy(w, n, k) == ref_unrank(n, k, r + 1), (n, k, r)
            else:
                assert next_greedy(w, n, k) is None, (n, k, r)
    print("selfcheck ok: E3 sample cross-checks")
    for n, k, m in walk_cells():
        w = greedy_first(range(n), k)
        assert w == ref_unrank(n, k, 0), (n, k)
        assert greedy_last(range(n), k) == ref_unrank(n, k, m - 1), (n, k)
    print("selfcheck ok: walk cell first/last,", len(walk_cells()), "cells")


# ---------------------------------------------------------------- emit
def emit():
    lines = []
    a = lines.append
    a("// Generated by tools/mahon_ref.py --emit-goldens. Do not edit by hand.")
    # G1: full count table
    a("static const std::uint64_t kCountTable[17][121] = {")
    for n in range(17):
        row = ROWS[n] + [0] * (121 - len(ROWS[n]))
        a("    {" + ", ".join(str(v) for v in row) + "},")
    a("};")
    # G2: census n 0..9, flat; cell (n,k) contributes n entries
    off = {}
    flat = []
    for n in range(10):
        off[n] = len(flat)
        kmax = n * (n - 1) // 2
        for k in range(kmax + 1):
            flat.extend([0] * n)
    a("static const std::uint32_t kCensusOffset[10] = {" + ", ".join(str(off[n]) for n in range(10)) + "};")
    a("static const std::uint32_t kCensusGolden[%d] = {" % len(flat))
    census = census_small()
    flat = []
    for n in range(10):
        kmax = n * (n - 1) // 2
        for k in range(kmax + 1):
            flat.extend(census[(n, k)])
    for i in range(0, len(flat), 16):
        a("    " + ", ".join(str(v) for v in flat[i:i + 16]) + ",")
    a("};")
    # G3: walk digests
    a("struct WalkCell { std::uint8_t n, k; std::uint64_t count, digest; };")
    a("static const WalkCell kWalkCells[] = {")
    for n, k, m in walk_cells():
        d = walk_digest(n, k, m)
        a("    {%d, %d, %dull, %dull}," % (n, k, m, d))
    a("};")
    # G4: sampled rows
    a("struct SampleRow { std::uint8_t n, k; std::uint64_t rank; std::uint8_t word[16]; std::uint8_t next[16]; std::uint8_t has_next; };")
    a("static const SampleRow kSampleRows[] = {")
    nrows = 0
    for n, k, m, ranks in sampled_ranks(sample_cells()):
        for r in ranks:
            w = ref_unrank(n, k, r)
            if r + 1 < m:
                nw = ref_unrank(n, k, r + 1)
                hn = 1
            else:
                nw = tuple([0] * n)
                hn = 0
            wa = list(w) + [0] * (16 - n)
            na = list(nw) + [0] * (16 - n)
            a("    {%d, %d, %dull, {%s}, {%s}, %d}," % (
                n, k, r,
                ", ".join(str(b) for b in wa),
                ", ".join(str(b) for b in na), hn))
            nrows += 1
    a("};")
    # G5: E6 constructed transitions, n 10..16, k in {1, mid, kmax-1}
    a("struct NextCase { std::uint8_t n, k, pos; std::uint8_t input[16]; std::uint8_t expected[16]; };")
    a("static const NextCase kNextConstructed[] = {")
    ncases = 0
    for n in range(10, 17):
        kmax = n * (n - 1) // 2
        for k in (1, kmax // 2, kmax - 1):
            pos = e6_positions(n, k)
            for p in sorted(pos):
                w, e = pos[p]
                wa = list(w) + [0] * (16 - n)
                ea = list(e) + [0] * (16 - n)
                a("    {%d, %d, %d, {%s}, {%s}}," % (
                    n, k, p,
                    ", ".join(str(b) for b in wa),
                    ", ".join(str(b) for b in ea)))
                ncases += 1
    a("};")
    a("// Sample rows: %d. Constructed next cases: %d." % (nrows, ncases))
    print("\n".join(lines))


if __name__ == "__main__":
    if "--selfcheck" in sys.argv:
        selfcheck()
    if "--emit-goldens" in sys.argv:
        emit()
