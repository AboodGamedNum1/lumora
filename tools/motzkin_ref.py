#!/usr/bin/env python3
"""Independent reference for core/motzkin (Python standard library only; no code shared with the C++ library).

Words are strings over U=0, F=1, D=2 (two bits each, first character in the most significant used pair) with height >= 0 and final height 0.
Methods, and where they differ from the library:
  counts  three ways to get M_n: (1) the closed form W(r, h) = sum_d C(r, 2d + h) (C(2d + h, d) - C(2d + h, d - 1)) (ballot paths by the reflection principle, flat steps placed
          among the r positions) taken at h = 0; (2) the three-term recurrence (n + 2) M_n = (2n + 1) M_{n-1} + (3n - 3) M_{n-2}; (3) sum_k C(n, 2k) Cat(k). The library
          uses the step recurrence W(r, h) = W(r-1, h+1) + W(r-1, h) + W(r-1, h-1) in u64; this file uses that recurrence only inside `check`, to cross-check the closed form.
  words   rank and unrank here use the closed-form W (Python big integers) with the same "count the smaller characters first" walk as the library: that walk is the
          one idea the two share. For n <= 16 the order is not taken from any formula: `enum` builds the list of all words by a depth-first search in lexicographic order and
          `check` compares rank, unrank and the neighbour of every word with the list position (so the shared walk is checked against the plain definition).
  masks   the validity test is a straight height loop with a fast pair test; invalid-mask classes are derived as docs/motzkin.md describes.
Digests are FNV-1a over 64-bit words: fold(h, w) = (h ^ w) * 0x100000001b3 mod 2^64, start 0xcbf29ce484222325. Commands: emit (prints the C++ constants), check, header.
"""
import math
import sys

M64 = (1 << 64) - 1
FNV0 = 0xCBF29CE484222325
PRIME = 0x100000001B3
LOW = 0x5555555555555555
MAXN = 32


def fold(h, w):
    return ((h ^ w) * PRIME) & M64


def sm(pos):
    z = (0x9E3779B97F4A7C15 * (pos + 1)) & M64
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
    return z ^ (z >> 31)


def comb(a, b):
    return math.comb(a, b) if 0 <= b <= a else 0


def wclosed(r, h):
    t = 0
    d = 0
    while 2 * d + h <= r:
        m = 2 * d + h
        t += comb(r, m) * (comb(m, d) - comb(m, d - 1))
        d += 1
    return t


WT = [[wclosed(r, h) for h in range(MAXN + 2)] for r in range(MAXN + 1)]


def wrec(r, h, memo={}):
    if h < 0 or h > r:
        return 0
    if r == 0:
        return 1
    k = (r, h)
    if k not in memo:
        memo[k] = wrec(r - 1, h + 1) + wrec(r - 1, h) + wrec(r - 1, h - 1)
    return memo[k]


def count_closed(n):
    return WT[n][0]


def count_three_term(n):
    m = [1, 1]
    for i in range(2, n + 1):
        m.append(((2 * i + 1) * m[i - 1] + (3 * i - 3) * m[i - 2]) // (i + 2))
    return m[n]


def count_catalan(n):
    return sum(comb(n, 2 * k) * (comb(2 * k, k) // (k + 1)) for k in range(n // 2 + 1))


def unrank(n, k):
    s = []
    h = 0
    for i in range(n):
        r = n - i - 1
        a = WT[r][h + 1]
        if k < a:
            s.append(0)
            h += 1
            continue
        k -= a
        b = WT[r][h]
        if k < b:
            s.append(1)
            continue
        k -= b
        s.append(2)
        h -= 1
    return s


def rank(s):
    n = len(s)
    k = 0
    h = 0
    for i, c in enumerate(s):
        r = n - i - 1
        if c == 1:
            k += WT[r][h + 1]
        elif c == 2:
            k += WT[r][h + 1] + WT[r][h]
            h -= 1
        else:
            h += 1
    return k


def enc(s):
    m = 0
    for c in s:
        m = (m << 2) | c
    return m


def valid(m, n):
    if n < 32 and m >> (2 * n):
        return False
    if (m & (m >> 1)) & LOW:
        return False
    h = 0
    for i in range(n):
        c = (m >> (2 * (n - 1 - i))) & 3
        if c == 0:
            h += 1
        elif c == 2:
            if h == 0:
                return False
            h -= 1
    return h == 0


def enum(n):
    """All words of length n in lexicographic order (U < F < D) by depth-first search."""
    out = []
    cur = []

    def go(h):
        left = n - len(cur)
        if left == 0:
            if h == 0:
                out.append(enc(cur))
            return
        for c, nh in ((0, h + 1), (1, h), (2, h - 1)):
            if nh >= 0 and nh <= left - 1:
                cur.append(c)
                go(nh)
                cur.pop()

    go(0)
    return out


def umask(n, r):
    return enc(unrank(n, r))


# ---- extents -------------------------------------------------------------------------------------------------------------------------------------------------
def g4():
    """Every word for n = 0..16: digest of the masks in rank order, count."""
    h = FNV0
    tot = 0
    for n in range(17):
        for m in enum(n):
            h = fold(h, m)
            tot += 1
    return h, tot


def g5():
    """Every 2n-bit mask for n = 0..10: word = rank | code << 32 | next_code << 36 (codes: 0 Ok, 3 BadMask, 5 NoNext)."""
    h = FNV0
    tot = 0
    nvalid = 0
    for n in range(11):
        last = WT[n][0] - 1
        for m in range(4 ** n):
            tot += 1
            if valid(m, n):
                nvalid += 1
                k = rank([(m >> (2 * (n - 1 - i))) & 3 for i in range(n)])
                w = k | (0 << 32) | ((5 if k == last else 0) << 36)
            else:
                w = (3 << 32) | (3 << 36)
            h = fold(h, w)
    return h, tot, nvalid


def g6_ranks(n):
    m = WT[n][0]
    s = set()
    for k in (0, 1, 2, 3, m - 4, m - 3, m - 2, m - 1):
        if 0 <= k < m:
            s.add(k)
    p = 1
    while p < m:
        for k in (p - 1, p, p + 1):
            if 0 <= k < m:
                s.add(k)
        p *= 10
    out = sorted(s)
    seeded = [sm(0x2000000 * n + i) % m for i in range(20000)]
    return out, seeded


def g6():
    """n = 17..32: digest of (n, rank, mask) for boundary ranks then 20000 seeded ranks; digest of 40-step next walks from the first 100 seeded ranks."""
    h = FNV0
    hw = FNV0
    cnt = 0
    cw = 0
    for n in range(17, 33):
        fixed, seeded = g6_ranks(n)
        for k in fixed + seeded:
            h = fold(fold(fold(h, n), k), umask(n, k))
            cnt += 1
        m = WT[n][0]
        for k in seeded[:100]:
            for j in range(1, 41):
                if k + j > m - 1:
                    break
                hw = fold(hw, umask(n, k + j))
                cw += 1
    return h, cnt, hw, cw


def g9():
    """n = 32, the first and the last 100000 words as next chains: digest of the masks along each chain (ranks 0..99999, then M - 100000 .. M - 1)."""
    m = WT[32][0]
    out = []
    for start in (0, m - 100000):
        h = FNV0
        for k in range(start, start + 100000):
            h = fold(h, umask(32, k))
        out.append(h)
    return out


CLASSES = ["flip", "pair", "high", "negp", "fh1", "fh2", "rand"]
NW = 2000


def words(n, count, base):
    m = WT[n][0]
    return [unrank(n, sm(base + i) % m) for i in range(count)]


def g8(lo=1, hi=33, state=None):
    """Edited and random masks. Returns per class: digest over attempted masks (n = 1..32, in generation order), and per (class, n) attempts, valid, distinct invalid."""
    dig, att, val, dis = state or ({k: FNV0 for k in CLASSES}, {k: [0] * 33 for k in CLASSES}, {k: [0] * 33 for k in CLASSES}, {k: [0] * 33 for k in CLASSES})
    for n in range(lo, hi):
        sets = {k: set() for k in CLASSES}
        d = dict(dig)
        a = {k: 0 for k in CLASSES}
        v = {k: 0 for k in CLASSES}

        def add(k, m):
            d[k] = fold(d[k], m)
            a[k] += 1
            if valid(m, n):
                v[k] += 1
            else:
                sets[k].add(m)

        for i, w in enumerate(words(n, NW, 0x1000000 * n)):
            m = enc(w)
            for b in range(2 * n):
                add("flip", m ^ (1 << b))
            for p in range(n):
                add("pair", m | (3 << (2 * p)))
            if n <= 31:
                add("high", m | (1 << (2 * n)))
                add("high", m | (1 << 63))
                add("high", m | (1 << (2 * n + sm(77 + i) % (64 - 2 * n))))
                add("high", m | ((1 + sm(88 + i) % ((1 << (64 - 2 * n)) - 1)) << (2 * n)))
        for w in words(n, NW, 0x3000000 * n):
            add("negp", enc(w[::-1]))
        if n >= 2:
            for w in words(n - 2, NW, 0x5000000 * n):
                add("negp", enc([2] + w + [0]))
        for w in words(n - 1, NW, 0x7000000 * n):
            for p in range(n):
                add("fh1", enc(w[:p] + [0] + w[p:]))
        if n >= 2:
            for i, w in enumerate(words(n - 2, NW, 0x9000000 * n)):
                for p in range(n - 1):
                    t = w[:p] + [0] + w[p:]
                    q = sm(1234 + i * 64 + p) % n
                    add("fh2", enc(t[:q] + [0] + t[q:]))
        for i in range(200000):
            add("rand", sm(0x5000000000 + n * 1000000 + i))
        for k in CLASSES:
            att[k][n] = a[k]
            val[k][n] = v[k]
            dis[k][n] = len(sets[k])
        dig = d
    return dig, att, val, dis


def header_examples():
    ok = True
    ok &= [count_closed(n) for n in (0, 1, 2, 3, 4, 5, 8, 10, 20, 31, 32)] == [1, 1, 2, 4, 9, 21, 323, 2188, 50852019, 4859761676391, 13933569346707]
    ok &= enum(4) == [10, 22, 25, 34, 37, 70, 73, 82, 85] and enum(3) == [6, 9, 18, 21] and enum(2) == [2, 5]
    ok &= umask(5, 10) == 0x92 and umask(8, 100) == 0x1499 and umask(10, 1000) == 0x1920A and umask(16, 12345) == 0x898696
    ok &= umask(20, 10 ** 7) == 0x68141A22A and umask(32, 10 ** 13) == 0x41650044AA856686
    ok &= umask(32, 0) == 0xAAAAAAAA and umask(32, count_closed(32) - 1) == LOW and umask(0, 0) == 0
    ok &= rank([2] * 0) == 0 and rank([0] * 16 + [2] * 16) == 0 and rank([1] * 32) == count_closed(32) - 1
    k32 = 9073807670315  # review finding: the last word that starts with U is U, D and thirty F; its next starts with F
    ok &= unrank(32, k32) == [0, 2] + [1] * 30 and unrank(32, k32 + 1)[0] == 1 and unrank(32, k32 - 1)[0] == 0
    ok &= rank([0, 2] + [1] * 30) == k32
    ok &= not valid(0b1000, 2) and not valid(0b0110, 2) and not valid(0b0100, 2) and not valid(0, 2) and not valid(3, 2) and not valid(0b10010, 2)
    ok &= not valid(0b1000, 2) and valid(0, 0)
    return bool(ok)


def check():
    bad = 0
    for n in range(33):
        c = [count_closed(n), count_three_term(n), count_catalan(n)]
        if n <= 32:
            c.append(wrec(n, 0))
        if len(set(c)) != 1:
            print("count mismatch", n, c)
            bad += 1
    for r in range(33):
        for h in range(33):
            if wrec(r, h) != (WT[r][h] if h <= 32 else 0):
                print("W mismatch", r, h)
                bad += 1
    for n in range(17):
        lst = enum(n)
        if len(lst) != count_closed(n) or lst != sorted(lst) or len(set(lst)) != len(lst):
            print("enum mismatch", n)
            bad += 1
        for i, m in enumerate(lst):
            s = [(m >> (2 * (n - 1 - j))) & 3 for j in range(n)]
            if rank(s) != i or enc(unrank(n, i)) != m:
                print("rank/unrank mismatch", n, i)
                bad += 1
                break
    for n in range(1, 11):
        got = sum(1 for m in range(4 ** n) if valid(m, n))
        if got != count_closed(n):
            print("valid count", n)
            bad += 1
    if not header_examples():
        print("header examples fail")
        bad += 1
    for n in range(17, 33):
        m = count_closed(n)
        prev = None
        for k in [0, 1, m // 3, m - 2, m - 1] + [sm(n * 77 + i) % m for i in range(50)]:
            s = unrank(n, k)
            if rank(s) != k:
                bad += 1
        for k in range(0, 200):
            a, b = umask(n, k), umask(n, k + 1)
            if not a < b:
                bad += 1
    print("check:", "ok" if bad == 0 else "FAILED %d" % bad)
    return bad == 0


def emit():
    import json
    import os
    d4, t4 = g4()
    d5, t5, v5 = g5()
    d6, c6, dw, cw = g6()
    cache = os.environ.get("G8CACHE", "/tmp/motzkin_g8.json")
    lo, state = 1, None
    if os.path.exists(cache):
        o = json.load(open(cache))
        lo, state = o["next"], (o["dig"], o["att"], o["val"], o["dis"])
    budget = float(os.environ.get("G8BUDGET", "1e9"))
    import time
    t0 = time.time()
    while lo < 33:
        state = g8(lo, lo + 1, state)
        lo += 1
        json.dump({"next": lo, "dig": state[0], "att": state[1], "val": state[2], "dis": state[3]}, open(cache, "w"))
        if time.time() - t0 > budget:
            print("partial: next n =", lo)
            return
    dig, att, val, dis = state
    print("// from tools/motzkin_ref.py emit")
    print("constexpr u64 kDigestG4 = 0x%016XULL;\nconstexpr u64 kTotalG4 = %du;" % (d4, t4))
    print("constexpr u64 kDigestG5 = 0x%016XULL;\nconstexpr u64 kTotalG5 = %du;\nconstexpr u64 kValidG5 = %du;" % (d5, t5, v5))
    print("constexpr u64 kDigestG6 = 0x%016XULL;\nconstexpr u64 kTotalG6 = %du;" % (d6, c6))
    print("constexpr u64 kDigestG7 = 0x%016XULL;\nconstexpr u64 kTotalG7 = %du;" % (dw, cw))
    d9 = g9()
    print("constexpr u64 kDigestG9First = 0x%016XULL;\nconstexpr u64 kDigestG9Last = 0x%016XULL;" % (d9[0], d9[1]))
    print("constexpr u64 kM[33] = {%s};" % ", ".join("%du" % count_closed(n) for n in range(33)))
    for k in CLASSES:
        print("constexpr u64 kDigest_%s = 0x%016XULL;" % (k, dig[k]))
    for nm, tb in (("kAtt", att), ("kVal", val), ("kDis", dis)):
        print("constexpr u32 %s[7][33] = {" % nm)
        for k in CLASSES:
            print("    {%s},  // %s" % (", ".join(str(x) for x in tb[k]), k))
        print("};")
    for k in CLASSES:
        print("// total %s: attempts %d valid %d distinct %d" % (k, sum(att[k]), sum(val[k]), sum(dis[k])))


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "emit"
    if cmd == "emit":
        emit()
    elif cmd == "check":
        sys.exit(0 if check() else 1)
    else:
        print("header examples:", "ok" if header_examples() else "FAILED")
