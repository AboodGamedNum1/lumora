#!/usr/bin/env python3
"""Independent reference for core/hdyck (height-bounded Dyck words of semilength n, heights in [0, h], as u64 masks: '(' is a 0 bit, ')' is a 1 bit, the first character is bit 2n - 1, numeric order). Exact Python integers.

Methods used here (none of them is the library's w[l][y] table):
  count   the reflection principle: the number of paths of L steps from a to b that stay inside [0, h] is the alternating sum over reflections at -1 and h + 1,
          W(L, a, b) = sum over k of N(b - a + 2k(h + 2)) - N(-b - 2 - a + 2k(h + 2)), N(d) = C(L, (L + d) / 2). D(n, h) = W(2n, 0, 0).
  rank    first character first: at every ')' add W(remaining, y + 1, 0) when y + 1 <= h (the words that took '(' there), by the closed form.
  unrank  the same walk, greedy, with the closed form.
  list    depth-first lists with a plain feasibility test for the digests, brute force over all masks for small cases (selfcheck).
The reference has no successor rule: next is unrank(rank + 1).
Shared with the library (disclosed in docs/hdyck.md): the lexicographic block counting idea, and the header counts. The digests are computed once, by this script.
Digest: FNV-1a style over whole 64-bit values: h = (h ^ x) * 0x100000001b3 mod 2^64, from 0xcbf29ce484222325.
Usage: hdyck_ref.py selfcheck | gold PART OUTFILE [FROM TO]   (PART: a, walk (group index range), c, d, e (group index range), groups)
"""
import sys
from math import comb
M64 = (1 << 64) - 1
FNV0 = 0xcbf29ce484222325
FNVP = 0x100000001b3
U_MAX = 9            # extent U: n up to this, h 0..32, every mask below 2^(2n + 1)
B_LIM = 300000       # extent B: n above U_MAX and 1 <= count <= this (complete walks)
B_STEP = 64
C_RANKS = 16
D_PAIRS = [(32, 32), (32, 31), (32, 24), (32, 20), (32, 16), (32, 14), (32, 12), (32, 10), (31, 31), (31, 16), (30, 15), (29, 15)]
D_RANKS = 20000


def mix(h, x):
    return ((h ^ x) * FNVP) & M64


def W(L, a, b, h):
    m = h + 2
    s = 0
    for k in range(-(L // m) - 2, L // m + 3):
        for sign, d in ((1, b - a + 2 * k * m), (-1, -b - 2 - a + 2 * k * m)):
            if abs(d) <= L and (L + d) % 2 == 0:
                s += sign * comb(L, (L + d) // 2)
    return s


def count(n, h):
    return W(2 * n, 0, 0, h)


def rank(mask, n, h):
    y = 0
    r = 0
    for i in range(2 * n - 1, -1, -1):
        if (mask >> i) & 1:
            if y + 1 <= h:
                r += W(i, y + 1, 0, h)
            y -= 1
        else:
            y += 1
    return r


def unrank(n, h, rk):
    y = 0
    m = 0
    for i in range(2 * n - 1, -1, -1):
        op = W(i, y + 1, 0, h) if y + 1 <= h else 0
        if rk < op:
            y += 1
        else:
            rk -= op
            m |= 1 << i
            y -= 1
    return m


def valid(mask, n, h):
    if mask >> (2 * n):
        return False
    y = 0
    for i in range(2 * n - 1, -1, -1):
        y += -1 if (mask >> i) & 1 else 1
        if y < 0 or y > h:
            return False
    return y == 0


def words(n, h):
    """All valid masks in numeric order ('(' = 0 first): depth-first with a plain feasibility test."""
    out = []

    def go(i, y, m):
        if i == 0:
            if y == 0:
                out.append(m)
            return
        if y + 1 <= h and y + 1 <= i - 1:
            go(i - 1, y + 1, m << 1)
        if y >= 1:
            go(i - 1, y - 1, (m << 1) | 1)
    go(2 * n, 0, 0)
    return out


def xs(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x


def tri_seed(n, h):
    return (n << 8) | h


def seed_c(n, h):
    return ((tri_seed(n, h) * 0x9E3779B97F4A7C15) + 0x1234567) & M64


def seed_d(n, h):
    return ((tri_seed(n, h) * 0xD1B54A32D192ED03) + 0x7654321) & M64


def c_ranks(n, h):
    N = count(n, h)
    out = [0, N - 1, 1, N - 2]
    seen = set(out)
    x = seed_c(n, h)
    rej = 0
    while len(out) < C_RANKS:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        out.append(v)
    return out, rej


def d_ranks(n, h):
    N = count(n, h)
    seen = set(c_ranks(n, h)[0])
    out = []
    x = seed_d(n, h)
    rej = 0
    while len(out) < D_RANKS:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        out.append(v)
    return out, rej


def pref(p, y, h, small):
    """The numerically smallest (small) or largest valid prefix of p characters that ends at height y inside [0, h], as a string."""
    out = []
    c = 0
    for i in range(p):
        q = p - i - 1
        for ch in (('(', ')') if small else (')', '(')):
            nc = c + 1 if ch == '(' else c - 1
            if nc < 0 or nc > h:
                continue
            if abs(y - nc) <= q and (q - abs(y - nc)) % 2 == 0:
                out.append(ch)
                c = nc
                break
    return ''.join(out)


def smallest_tail(y, r, h):
    s = []
    for i in range(r, 0, -1):
        if y + 1 <= h and y + 1 <= i - 1:
            s.append('(')
            y += 1
        else:
            s.append(')')
            y -= 1
    return ''.join(s)


def tomask(s):
    m = 0
    for ch in s:
        m = (m << 1) | (1 if ch == ')' else 0)
    return m


def carry_cases(n, h):
    """Yields (mask, expected next, p, y, kind): the character p (from the first) is the carry '(' at prefix height y >= 1, the tail after it is the largest completion from height y + 1."""
    for p in range(2 * n):
        r = 2 * n - p - 1
        for y in range(1, min(p, h) + 1):
            if (p - y) % 2 or y + 1 > h or r < y + 1 or (r - (y + 1)) % 2:
                continue
            seen = set()
            for small in (True, False):
                pf = pref(p, y, h, small)
                if pf in seen:
                    continue
                seen.add(pf)
                m = tomask(pf + '(' + ')' * (y + 1) + '()' * ((r - y - 1) // 2))
                nxt = tomask(pf + ')' + smallest_tail(y - 1, r, h))
                yield m, nxt, p, y


def tail_binds(y, r, h):
    """Flags for the smallest tail from height y with r characters left: (a step where only h stops the '(', a step where only the length stops it, a step where both do)."""
    ho = lo = bo = False
    for i in range(r, 0, -1):
        hb = y + 1 > h
        lb = y + 1 > i - 1
        if hb and lb:
            bo = True
        elif hb:
            ho = True
        elif lb:
            lo = True
        if not hb and not lb:
            y += 1
        else:
            y -= 1
    return ho, lo, bo


def e_groups():
    return [(1, 13), (14, 19), (20, 24), (25, 29), (30, 32)]


def walk_groups():
    gr = [(0, 6, 0, 32), (7, 8, 0, 32), (9, 9, 0, 32)]
    cur, acc = U_MAX + 1, 0
    for n in range(U_MAX + 1, 33):
        w = sum(count(n, h) for h in range(33) if 0 < count(n, h) <= B_LIM)
        if acc + w > 3500000 and n > cur:
            gr.append((cur, n - 1, 0, 32))
            cur, acc = n, 0
        acc += w
    gr.append((cur, 32, 0, 32))
    return gr


def selfcheck():
    for n in range(0, 33):
        for h in range(0, 33):
            # DP cross-check of the closed form
            f = [1] + [0] * (h + 1)
            for _ in range(2 * n):
                g = [0] * (h + 2)
                for y in range(h + 1):
                    g[y] = (f[y + 1] if y + 1 <= h else 0) + (f[y - 1] if y >= 1 else 0)
                f = g
            assert f[0] == count(n, h), (n, h)
    for n in range(0, 7):
        for h in range(0, 8):
            ws = [m for m in range(1 << (2 * n)) if valid(m, n, h)]
            assert ws == words(n, h)
            assert len(ws) == count(n, h)
            for i, w in enumerate(ws):
                assert rank(w, n, h) == i and unrank(n, h, i) == w
    assert count(32, 32) == 55534064877048198


def gold_a(L):
    h0 = FNV0
    vals = []
    for n in range(33):
        for h in range(33):
            c = count(n, h)
            vals.append(c)
            h0 = mix(h0, c)
    L.append('constexpr u64 kCountDigest = 0x%016xULL;' % h0)
    L.append('constexpr u32 kDistinctCounts = %d;' % len(set(vals)))
    L.append('constexpr u32 kPositive = %d, kZero = %d, kOnes = %d;' % (sum(1 for v in vals if v), sum(1 for v in vals if not v), sum(1 for v in vals if v == 1)))
    rt = 0
    bp = 0
    for n in range(U_MAX + 1, 33):
        for h in range(33):
            c = count(n, h)
            if 0 < c <= B_LIM:
                bp += 1
                rt += len(set(range(0, c, B_STEP)) | {0, c - 1})
    L.append('constexpr u64 kBRoundTrips = %d;' % rt)
    cases = cells = dup = 0
    for h in range(1, 33):
        for n in range(1, 33):
            for p in range(2 * n):
                r = 2 * n - p - 1
                for y in range(1, min(p, h) + 1):
                    if (p - y) % 2 or y + 1 > h or r < y + 1 or (r - (y + 1)) % 2:
                        continue
                    cells += 1
                    a = pref(p, y, h, True)
                    b = pref(p, y, h, False)
                    if a == b:
                        dup += 1
                    cases += 1 if a == b else 2
    L.append('constexpr u64 kECases = %d, kECells = %d, kEDup = %d;' % (cases, cells, dup))


def gold_walk(L, g0, g1):
    gr = walk_groups()
    for gi in range(g0, min(g1, len(gr) - 1) + 1):
        n0, n1, h0_, h1 = gr[gi]
        dg = FNV0
        wd = tr = hi = ne = fin = ab = 0
        for n in range(n0, n1 + 1):
            for h in range(h0_, h1 + 1):
                c = count(n, h)
                if n <= U_MAX or 0 < c <= B_LIM:
                    if c > 0:
                        tr += 1
                        for w in words(n, h):
                            dg = mix(dg, w)
                        wd += c
        if n1 <= U_MAX:
            nh = h1 - h0_ + 1
            for n in range(n0, n1 + 1):
                for mask in range(1 << (2 * n + 1)):
                    if mask >> (2 * n):
                        hi += nh
                        continue
                    y = 0
                    mn = 0
                    mx = 0
                    for i in range(2 * n - 1, -1, -1):
                        y += -1 if (mask >> i) & 1 else 1
                        mn = min(mn, y)
                        mx = max(mx, y)
                    if mn < 0:
                        ne += nh
                    elif y != 0:
                        fin += nh
                    else:
                        ab += sum(1 for h in range(h0_, h1 + 1) if h < mx)
        L.append('  {%d, %d, %d, %d, 0x%016xULL, %d, %d, %d, %d, %d, %d},' % (n0, n1, h0_, h1, dg, wd, tr, hi, ne, fin, ab))


def gold_c(L):
    for n in range(0, 33):
        if n <= U_MAX:
            L.append('  {0, 0, 0, 0},')
            continue
        dg = FNV0
        prs = ranks = rej = 0
        for h in range(33):
            c = count(n, h)
            if c > B_LIM:
                rk, rj = c_ranks(n, h)
                prs += 1
                rej += rj
                for v in rk:
                    dg = mix(mix(dg, v), unrank(n, h, v))
                    ranks += 1
        L.append('  {0x%016xULL, %d, %d, %d},  // n %d' % (dg, prs, ranks, rej, n))


def gold_d(L):
    for (n, h) in D_PAIRS:
        rk, rj = d_ranks(n, h)
        dg = FNV0
        for v in rk:
            dg = mix(mix(dg, v), unrank(n, h, v))
        L.append('  {0x%016xULL, 1, %d, %d},  // (%d, %d) count %d' % (dg, len(rk), rj, n, h, count(n, h)))


def gold_e(L, g0, g1):
    gr = e_groups()
    for gi in range(g0, min(g1, len(gr) - 1) + 1):
        hlo, hhi = gr[gi]
        dg = FNV0
        cases = 0
        nho = nlo = nbo = 0
        for h in range(hlo, hhi + 1):
            for n in range(1, 33):
                for m, nxt, p, y in carry_cases(n, h):
                    fo, fl, fb = tail_binds(y - 1, 2 * n - p - 1, h)
                    nho += fo
                    nlo += fl
                    nbo += fb
                    rm = rank(m, n, h)
                    assert valid(m, n, h) and valid(nxt, n, h) and nxt > m and rank(nxt, n, h) == rm + 1 and unrank(n, h, rm + 1) == nxt
                    dg = mix(mix(dg, m), nxt)
                    cases += 1
        L.append('  {%d, %d, 0x%016xULL, %d, %d, %d, %d},' % (hlo, hhi, dg, cases, nho, nlo, nbo))


def gold(part, out, x0=0, x1=0):
    L = []
    if part == 'a':
        gold_a(L)
    elif part == 'walk':
        gold_walk(L, x0, x1)
    elif part == 'c':
        gold_c(L)
    elif part == 'd':
        gold_d(L)
    elif part == 'e':
        gold_e(L, x0, x1)
    elif part == 'groups':
        L.append('walk groups: %s' % (walk_groups(),))
        L.append('e groups: %s' % (e_groups(),))
    open(out, 'w').write('\n'.join(L) + '\n')


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'selfcheck':
        selfcheck()
        print('selfcheck ok')
    elif len(sys.argv) > 1 and sys.argv[1] == 'gold':
        gold(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 0, int(sys.argv[5]) if len(sys.argv) > 5 else 0)
    else:
        print(__doc__)
