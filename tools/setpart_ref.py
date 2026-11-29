#!/usr/bin/env python3
"""Independent reference for core/setpart (Python standard library only, no code shared with the library).

Commands:
  python3 tools/setpart_ref.py check   cross-checks of the reference against itself (Bell numbers three ways, a depth-first enumeration against the closed-form rank and unrank)
  python3 tools/setpart_ref.py emit [all|g4|g6|g7|g8]   prints the constants that tests/setpart/setpart_tests.cpp embeds (digests, totals, class tables)

Methods that differ from the library:
  Bell numbers: Stirling numbers of the second kind summed over k, the Aitken triangle and the binomial recurrence B_n = sum C(n-1, k) B_k (the library uses the Aitken
  triangle for the count and a completion table for rank and unrank, so the Stirling sum and the binomial recurrence are the independent counts).
  Completion counts: F(r, k) = sum over j of C(r, j) k^j B_(r - j) (choose the j digits that go into the k open blocks, the other r - j digits form a set partition into new
  blocks); the library uses the step recurrence F(r, k) = k F(r - 1, k) + F(r - 1, k + 1) and `check` compares the two for every cell.
  Lists of words: a depth-first enumeration (for n up to 9) is the list; for larger n an odometer on a digit list makes the chains, anchored at their start by the closed form.
Digest: FNV-1a over 64-bit values, h = (h xor v) * 0x100000001b3 mod 2^64 from 0xcbf29ce484222325, one step per value.
"""
import sys
from math import comb

M64 = (1 << 64) - 1
FNV0 = 0xCBF29CE484222325
FNVP = 0x100000001B3
NONE = M64  # marks "no next word" in digests


def fold(h, v):
    return ((h ^ (v & M64)) * FNVP) & M64


def sm(s):
    """splitmix64 step: returns (new state, output)."""
    s = (s + 0x9E3779B97F4A7C15) & M64
    z = s
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
    return s, z ^ (z >> 31)


# ---- counts ----------------------------------------------------------------------------------------------------------------------
def stirling_row(n):
    row = [1]  # S(0, 0)
    for m in range(1, n + 1):
        new = [0] * (m + 1)
        for k in range(1, m + 1):
            new[k] = (row[k - 1] if k - 1 < len(row) else 0) + k * (row[k] if k < len(row) else 0)
        row = new
    return row


def bell_stirling(n):
    return sum(stirling_row(n))


def bell_aitken(n):
    row = [1]
    for _ in range(n):
        nr = [row[-1]]
        for v in row:
            nr.append(nr[-1] + v)
        row = nr
    return row[0]


BELL = []
for _n in range(0, 30):
    BELL.append(None)
    BELL[_n] = 1 if _n == 0 else sum(comb(_n - 1, k) * BELL[k] for k in range(_n))


from functools import lru_cache


@lru_cache(maxsize=None)
def F(r, k):
    return sum(comb(r, j) * k ** j * BELL[r - j] for j in range(r + 1))


# ---- words -----------------------------------------------------------------------------------------------------------------------
def digits(mask, n):
    return [(mask >> (4 * (n - 1 - i))) & 15 for i in range(n)]


def to_mask(d):
    m = 0
    for v in d:
        m = (m << 4) | v
    return m


def valid(mask, n):
    if mask >> (4 * n):
        return False
    top = -1
    for v in digits(mask, n):
        if v > top + 1:
            return False
        top = max(top, v)
    return True


def classify(mask, n):
    """Class of an arbitrary mask by precedence: A high bits, B a_0 != 0, C a digit above 1 + the largest before it, V valid."""
    if mask >> (4 * n):
        return 'A'
    d = digits(mask, n)
    if n >= 1 and d[0] != 0:
        return 'B'
    top = -1
    for v in d:
        if v > top + 1:
            return 'C'
        top = max(top, v)
    return 'V'


def skip_after(mask, n):
    """The digits after position 0 contain a digit above 1 + the largest before it (the rest of the word is judged from a_0, whatever it is)."""
    top = -1
    for i, v in enumerate(digits(mask, n)):
        if i > 0 and v > top + 1:
            return True
        top = max(top, v)
    return False


def rank(mask, n):
    d = digits(mask, n)
    r = 0
    k = 1
    for i in range(1, n):
        for c in range(d[i]):
            r += F(n - 1 - i, k)  # c is below k (an open block), so the open count stays k
        if d[i] == k:
            k += 1
    return r


def unrank(n, r):
    if n == 0:
        return 0
    d = [0]
    k = 1
    for i in range(1, n):
        c = 0
        while True:
            w = F(n - 1 - i, k + 1 if c == k else k)
            if r < w:
                break
            r -= w
            c += 1
        if c == k:
            k += 1
        d.append(c)
    return to_mask(d)


def nxt_digits(d):
    """Odometer step on a digit list (in place); False at the last word."""
    n = len(d)
    top = [0] * n
    run = 0
    for i in range(n):
        top[i] = run
        run = max(run, d[i])
    for p in range(n - 1, 0, -1):
        if d[p] <= top[p]:
            d[p] += 1
            for j in range(p + 1, n):
                d[j] = 0
            return True
    return False


def dfs_words(n):
    """All words of length n in lexicographic order by depth-first search (no counts, no rank)."""
    out = []

    def go(pre, top):
        if len(pre) == n:
            out.append(to_mask(pre))
            return
        for c in range(top + 2):
            go(pre + [c], max(top, c))

    if n == 0:
        return [0]
    go([0], 0)
    return out


def last_word(prefix_mask, p, n):
    d = digits(prefix_mask, p)
    top = max(d)
    d += [top + 1 + j for j in range(n - p)]
    return to_mask(d)


# ---- invalid-mask samples (the test writes the same generator out) ---------------------------------------------------------------
KIND = {'A': 1, 'B': 2, 'C': 3, 'D1': 4, 'D2': 5}
TARGET = {'A': 400, 'B': 400, 'C': 400, 'D1': 200, 'D2': 200}


def sample_class(kind, n):
    """Seeded sample of distinct masks of one class at one n. Returns (attempts, distinct count, digest of the attempted masks that were kept as candidates in order)."""
    seed = 0x5E7A27C0DE ^ (KIND[kind] << 40) ^ n
    seen = set()
    att = 0
    h = FNV0
    low_mask = (1 << (4 * n)) - 1
    while len(seen) < TARGET[kind]:
        seed, x = sm(seed)
        seed, y = sm(seed)
        att += 1
        if kind in ('A', 'D1'):
            hi = ((y >> (4 * n)) << (4 * n)) & M64
            if hi == 0:
                continue
            low = x & low_mask
            if kind == 'D1' and classify(low, n) == 'V':
                continue
            m = low | hi
        else:
            m = x & low_mask
            c = classify(m, n)
            if kind == 'B' and c != 'B':
                continue
            if kind == 'C' and c != 'C':
                continue
            if kind == 'D2' and not (c == 'B' and skip_after(m, n)):
                continue
        seen.add(m)
        h = fold(h, m)
    return att, len(seen), h


# ---- cross-checks ----------------------------------------------------------------------------------------------------------------
def check():
    for n in range(0, 27):
        assert bell_stirling(n) == bell_aitken(n) == BELL[n], n
    assert BELL[25] < 2 ** 64 <= BELL[26]
    # step recurrence against the closed form for every cell
    for r in range(0, 16):
        for k in range(1, 17):
            if r == 0:
                assert F(0, k) == 1
            else:
                assert F(r, k) == k * F(r - 1, k) + F(r - 1, k + 1), (r, k)
    for n in range(0, 10):
        words = dfs_words(n)
        assert len(words) == BELL[n] and words == sorted(words), n
        for i, w in enumerate(words):
            assert valid(w, n) and rank(w, n) == i and unrank(n, i) == w
    # odometer against unrank at random points
    s = 12345
    for n in range(1, 16):
        for _ in range(200):
            s, z = sm(s)
            r = z % BELL[n]
            d = digits(unrank(n, r), n)
            ok = nxt_digits(d)
            assert ok == (r + 1 < BELL[n])
            if ok:
                assert to_mask(d) == unrank(n, r + 1)
    # class sizes against a full sweep for small n
    for n in range(1, 5):
        cnt = {'V': 0, 'B': 0, 'C': 0}
        d2 = 0
        for m in range(16 ** n):
            c = classify(m, n)
            cnt[c] += 1
            if c == 'B' and skip_after(m, n):
                d2 += 1
        assert cnt['V'] == BELL[n] and cnt['B'] == 15 * 16 ** (n - 1) and cnt['C'] == 16 ** (n - 1) - BELL[n], n
        assert d2 == d2_size(n)
    print('check ok')


def d2_size(n):
    """Masks with bits only below 4n, a_0 != 0 and some later digit above 1 + the largest before it."""
    if n == 0:
        return 0
    memo = {}

    def ns(r, top):
        if r == 0:
            return 1
        key = (r, top)
        if key not in memo:
            memo[key] = sum(ns(r - 1, max(top, c)) for c in range(min(top + 1, 15) + 1))
        return memo[key]

    return 15 * 16 ** (n - 1) - sum(ns(n - 1, a0) for a0 in range(1, 16))


# ---- emit ------------------------------------------------------------------------------------------------------------------------
def emit(sec):
    print('// B_0..B_25')
    print(', '.join('%du' % BELL[n] if BELL[n] < 2 ** 32 else '%dull' % BELL[n] for n in range(26)))
    # G4: every word n = 0..12
    h = FNV0
    total = 0
    for n in (range(0, 13) if sec in ('all', 'g4') else ()):
        d = digits(0, n)
        for r in range(BELL[n]):
            h = fold(h, to_mask(d) if n else 0)
            total += 1
            if r + 1 < BELL[n]:
                assert nxt_digits(d)
    if sec in ('all', 'g4'):
        print('G4 digest 0x%016XULL total %d' % (h, total))
    # G7 chains and samples for n = 13..15
    for n in ((13, 14, 15) if sec in ('all', 'g7') else ()):
        for name, start in (('first', 0), ('last', BELL[n] - 200000)):
            d = digits(unrank(n, start), n)
            h = FNV0
            for i in range(200000):
                h = fold(fold(h, start + i), to_mask(d))
                if i + 1 < 200000:
                    assert nxt_digits(d)
            print('G7 chain n=%d %s digest 0x%016XULL' % (n, name, h))
        s = 0x5EED5000 + n
        h = FNV0
        for i in range(300000):
            s, z = sm(s)
            r = z % BELL[n]
            h = fold(fold(h, r), unrank(n, r))
        print('G7 sample n=%d digest 0x%016XULL' % (n, h))
    # G6 prefix boundaries
    h = FNV0
    cases = 0
    per_n = {}
    for n in (range(1, 16) if sec in ('all', 'g6') else ()):
        c0 = cases
        for p in range(1, min(n, 7) + 1):
            for pr in range(BELL[p]):
                pm = unrank(p, pr)
                lw = last_word(pm, p, n)
                r = rank(lw, n)
                nx = unrank(n, r + 1) if r + 1 < BELL[n] else NONE
                for v in (n, p, pm, lw, nx):
                    h = fold(h, v)
                cases += 1
        for p in range(8, n + 1):
            s = 0x9E1F0000 + n * 64 + p
            for _ in range(256):
                s, z = sm(s)
                pm = unrank(p, z % BELL[p])
                lw = last_word(pm, p, n)
                r = rank(lw, n)
                nx = unrank(n, r + 1) if r + 1 < BELL[n] else NONE
                for v in (n, p, pm, lw, nx):
                    h = fold(h, v)
                cases += 1
        per_n[n] = cases - c0
    if sec in ('all', 'g6'):
        print('G6 digest 0x%016XULL cases %d' % (h, cases))
        print('G6 per n', per_n)
        short = sum(1 if n == 1 else (3 if n == 2 else 8) for n in range(1, 16))
        print('G6 prefixes of length 1..3 only: cases', short)
    # G6b seeded boundary ranks n = 13..15
    for n in ((13, 14, 15) if sec in ('all', 'g6') else ()):
        s = 0xB00D0000 + n
        h = FNV0
        for _ in range(1000):
            s, z1 = sm(s)
            s, z2 = sm(s)
            p = 4 + z1 % 9
            pm = unrank(p, z2 % BELL[p])
            lw = last_word(pm, p, n)
            r = rank(lw, n)
            nx = unrank(n, r + 1) if r + 1 < BELL[n] else NONE
            for v in (p, pm, lw, nx):
                h = fold(h, v)
        print('G6b n=%d digest 0x%016XULL' % (n, h))
    # G8 invalid samples
    for kind in (('A', 'D1', 'B', 'C', 'D2') if sec in ('all', 'g8') else ()):
        lo = 0 if kind in ('A',) else (1 if kind == 'D1' else 7)
        if kind == 'D1':
            lo = 1
        for n in range(lo, 16):
            if kind in ('B', 'C', 'D2') and n < 7:
                continue
            att, dis, h = sample_class(kind, n)
            print('G8', kind, n, att, dis, '0x%016XULL' % h)
    for n in (range(1, 16) if sec in ('all', 'g8') else ()):
        print('G8 sizes', n, 15 * 16 ** (n - 1), 16 ** (n - 1) - BELL[n], d2_size(n))


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'check':
        check()
    elif len(sys.argv) > 1 and sys.argv[1] == 'emit':
        emit(sys.argv[2] if len(sys.argv) > 2 else 'all')
    else:
        print(__doc__)
