#!/usr/bin/env python3
"""Independent reference for core/binmod (Python standard library only; no code shared with the C++ library).

For a prime p and u64 n, k the reference returns (mod code, mod value, valuation code, valuation value) with these methods:
  exact   when k' * bitlen(n) <= EXACT_BITS (k' = min(k, n - k), so C(n, k') has at most that many bits): the exact big integer math.comb(n, k'), reduced mod p, and the
          exponent of p by repeated exact division;
  lucas   otherwise, the mod value by Lucas' theorem with digits taken from the most significant end (library: least significant end) and each digit binomial from a
          factorial table with inverse factorials (library: short product and a Fermat inverse); the valuation by Legendre's digit-sum formula
          (s(k) + s(n - k) - s(n)) / (p - 1) (library: counting carries, Kummer's form).
The `check` command cross-checks the two methods against each other on exact-sized and on larger (up to about 200000 bit) coefficients, and against Pascal's
rule and the header examples. Digests are FNV-1a over 64-bit words (fold(h, w) = (h ^ w) * 0x100000001b3 mod 2^64, start 0xcbf29ce484222325). One call is folded
as the word  mv | mc << 20 | vv << 24 | vc << 32  (mc, vc: result codes 0 Ok, 3 ZeroBinomial; mv, vv: values, 0 when the code is not Ok); the sets G6b, G6c, G7, G7x and
G8 first fold n, k and p as three words. Commands: emit (prints the C++ constants), check, header.
"""
import math
import sys

M64 = (1 << 64) - 1
FNV0 = 0xCBF29CE484222325
PRIME = 0x100000001B3
EXACT_BITS = 20000
MAXP = 65521


def sm(pos):
    z = (0x9E3779B97F4A7C15 * (pos + 1)) & M64
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
    return z ^ (z >> 31)


def sieve(top):
    s = bytearray([1]) * (top + 1)
    s[0:2] = b"\0\0"
    for i in range(2, int(top ** 0.5) + 1):
        if s[i]:
            s[i * i::i] = bytearray(len(s[i * i::i]))
    return [i for i in range(top + 1) if s[i]]


PRIMES = sieve(MAXP)
P_SMALL = [p for p in PRIMES if p < 300]
P7 = P_SMALL + [997, 4093, 32749, 65519, 65521]
P23 = [p for p in PRIMES if p < 60] + [251, 1009, 4093, 32749, 65519, 65521]
POOL = sorted(set(PRIMES[::17]) | set(P_SMALL) | {997, 4093, 32749, 65519, 65521})
P5B = [307, 1009, 4093, 32749, 40009, 65519, 65521]
P8D = [2, 3, 5, 7, 13, 251, 1009]
P8E = [2, 3, 5, 7, 13, 251, 1009, 4093, 32749, 65521]
_tabs = {}


def tables(p):
    t = _tabs.get(p)
    if t is None:
        f = [1] * p
        for i in range(1, p):
            f[i] = f[i - 1] * i % p
        inv = [1] * p
        inv[p - 1] = pow(f[p - 1], -1, p)
        for i in range(p - 1, 0, -1):
            inv[i - 1] = inv[i] * i % p
        if len(_tabs) > 40:
            _tabs.clear()
        t = _tabs[p] = (f, inv)
    return t


def digits_be(x, p):
    d = []
    while x:
        x, r = divmod(x, p)
        d.append(r)
    d.reverse()
    return d


def dsum(x, p):
    s = 0
    while x:
        x, r = divmod(x, p)
        s += r
    return s


def lucas_ref(n, k, p):
    f, inv = tables(p)
    nd = digits_be(n, p)
    kd = digits_be(k, p)
    kd = [0] * (len(nd) - len(kd)) + kd
    r = 1
    for a, b in zip(nd, kd):
        if b > a:
            return 0
        r = r * f[a] % p * inv[b] % p * inv[a - b] % p
    return r


def legendre_ref(n, k, p):
    t = dsum(k, p) + dsum(n - k, p) - dsum(n, p)
    assert t % (p - 1) == 0
    return t // (p - 1)


def exact_ref(n, k, p):
    c = math.comb(n, min(k, n - k))
    mv = c % p
    v = 0
    while c % p == 0:
        c //= p
        v += 1
    return mv, v


def use_exact(n, k):
    return min(k, n - k) * n.bit_length() <= EXACT_BITS


def ref(n, k, p):
    """(mc, mv, vc, vv)"""
    if k > n:
        return 0, 0, 3, 0
    if use_exact(n, k):
        mv, vv = exact_ref(n, k, p)
    else:
        mv, vv = lucas_ref(n, k, p), legendre_ref(n, k, p)
    return 0, mv, 0, vv


def word(mc, mv, vc, vv):
    return mv | (mc << 20) | (vv << 24) | (vc << 32)


def fold(h, w):
    return ((h ^ w) * PRIME) & M64


class Acc:
    def __init__(self):
        self.h = FNV0
        self.total = 0
        self.nonzero = 0
        self.valok = 0
        self.maxv = 0

    def add_word(self, mc, mv, vc, vv):
        self.h = fold(self.h, word(mc, mv, vc, vv))
        self.total += 1
        self.nonzero += 1 if mv else 0
        if vc == 0:
            self.valok += 1
            if vv > self.maxv:
                self.maxv = vv

    def add_call(self, n, k, p):
        self.h = fold(fold(fold(self.h, n), k), p)
        self.add_word(*ref(n, k, p))


# ---- value families -------------------------------------------------------------------------------------------------------------------------
def structured_values():
    v = {0, 1, 2, 3, M64}
    for i in range(64):
        for d in (-1, 0, 1):
            x = (1 << i) + d
            if 0 <= x <= M64:
                v.add(x)
    v.update([0x5555555555555555, 0xAAAAAAAAAAAAAAAA, 0x3333333333333333, 0xCCCCCCCCCCCCCCCC, 0x0F0F0F0F0F0F0F0F, 0xF0F0F0F0F0F0F0F0])
    return sorted(v)


V = structured_values()


def pair_draw(base):
    """(n, k) from stream positions base, base + 1, base + 2: mixed bit lengths, about half of the pairs with k <= n."""
    a, b, sel = sm(base), sm(base + 1), sm(base + 2)
    n = a >> (sel % 64)
    k = b >> ((sel >> 8) % 64)
    if k > n and (sel >> 20) & 1 and n != M64:
        k %= n + 1
    return n, k


def seeded_k(n, pos):
    r = sm(pos)
    return r if n >= M64 - 2 else r % (n + 3)


def g7_ns(p):
    pw = []
    q = 1
    while q < (1 << 64):
        pw.append(q)
        q *= p
    ns = set()
    for q in pw:
        ns.update([q - 1, q, q + 1])
    if p in (2, 3):
        ns.update([M64, M64 - 1])
    return sorted(x for x in ns if 0 <= x <= M64)


def g7_ks(n, p):
    ks = {0, 1, n}
    if n >= 1:
        ks.add(n - 1)
    q = 1
    while q <= n:
        ks.update([q - 1, q, q + 1, n - q])
        q *= p
    if n < M64:
        ks.add(n + 1)
    ks.add(M64)
    return sorted(x for x in ks if 0 <= x <= M64)


def g7x_ns(p):
    out = []
    q = p
    while q <= (1 << 64):
        m = 0
        t = q
        while t > 1:
            t //= p
            m += 1
        out.append((m, q - 1))
        if q <= M64:
            out.append((m, q))
        q *= p
    return out


def hdr(h):
    print("  %s" % h)


# ---- sets -----------------------------------------------------------------------------------------------------------------------------------
def set_g4():
    rows = [[math.comb(n, k) for k in range(n + 1)] for n in range(68)]
    acc = Acc()
    h = acc.h
    tot = nz = vok = mx = 0
    for p in PRIMES:
        for n in range(68):
            row = rows[n]
            for k in range(n + 3):
                if k > n:
                    mv, vc, vv = 0, 3, 0
                else:
                    c = row[k]
                    mv = c % p
                    vc = 0
                    vv = 0
                    if p <= n:
                        while c % p == 0:
                            c //= p
                            vv += 1
                h = ((h ^ (mv | (vv << 24) | (vc << 32))) * PRIME) & M64
                tot += 1
                if mv:
                    nz += 1
                if vc == 0:
                    vok += 1
                    if vv > mx:
                        mx = vv
    acc.h, acc.total, acc.nonzero, acc.valok, acc.maxv = h, tot, nz, vok, mx
    return acc


def set_g5():
    acc = Acc()
    h = acc.h
    tot = nz = vok = mx = 0
    for plist, nmax in ((P_SMALL, 1200), (P5B, 400)):
        for p in plist:
            vf = [0] * (nmax + 2)
            for i in range(2, nmax + 2):
                x, e = i, 0
                while x % p == 0:
                    x //= p
                    e += 1
                vf[i] = vf[i - 1] + e
            row = [1]
            for n in range(nmax + 1):
                if n:
                    row = [1] + [(a + b) % p for a, b in zip(row, row[1:])] + [1]
                vn = vf[n]
                for k in range(n + 1):
                    mv = row[k]
                    vv = vn - vf[k] - vf[n - k]
                    h = ((h ^ (mv | (vv << 24))) * PRIME) & M64
                    tot += 1
                    if mv:
                        nz += 1
                    vok += 1
                    if vv > mx:
                        mx = vv
                for k in (n + 1,):
                    h = ((h ^ (3 << 32)) * PRIME) & M64
                    tot += 1
    acc.h, acc.total, acc.nonzero, acc.valok, acc.maxv = h, tot, nz, vok, mx
    return acc


def set_g6a():
    acc = Acc()
    for n in range(2048):
        for k in range(2048):
            mc, mv, vc, vv = ref(n, k, 2)
            acc.add_word(mc, mv, vc, vv)
    return acc


def set_g6b():
    acc = Acc()
    for p in (2, 3, 5, 7):
        for n in V:
            for k in V:
                acc.add_call(n, k, p)
    return acc


def set_g6c():
    acc = Acc()
    for p in (2, 3, 5, 7):
        for i in range(20000):
            n, k = pair_draw(0x100000000 + p * 0x1000000 + 3 * i)
            acc.add_call(n, k, p)
    return acc


def set_g7():
    acc = Acc()
    nn = 0
    for p in P7:
        for n in g7_ns(p):
            nn += 1
            for k in g7_ks(n, p):
                acc.add_call(n, k, p)
    acc.nn = nn
    return acc


def set_g7x():
    acc = Acc()
    ctr = 0
    nn = 0
    for p in P23:
        for m, n in g7x_ns(p):
            nn += 1
            for j in range(400):
                k = seeded_k(n, 0x500000000 + ctr)
                ctr += 1
                acc.add_call(n, k, p)
    acc.nn = nn
    return acc


def set_g8(which):
    acc = Acc()
    if which == "a":
        for i in range(60000):
            base = 0x200000000 + 4 * i
            n, k = pair_draw(base)
            acc.add_call(n, k, POOL[sm(base + 3) % len(POOL)])
    elif which == "b":
        for i in range(20000):
            base = 0x300000000 + 4 * i
            sel = sm(base + 2)
            k = sm(base + 1) % 3001
            n = sm(base) >> (sel % 56)
            if n < k:
                n += k
            acc.add_call(n, k, POOL[sm(base + 3) % len(POOL)])
    elif which == "c":
        for i in range(20000):
            base = 0x400000000 + 4 * i
            sel = sm(base + 2)
            m = sm(base + 1) % 3001
            n = sm(base) >> (sel % 56)
            if n < m:
                n += m
            acc.add_call(n, n - m, POOL[sm(base + 3) % len(POOL)])
    elif which == "d":
        for p in P8D:
            for n in V:
                for k in V:
                    acc.add_call(n, k, p)
    elif which == "e":
        for p in P8E:
            q = p
            while q <= M64:
                for t in (1, 2, p - 1):
                    base = t * q
                    if base > M64:
                        continue
                    for n in (base - 1, base, base + 1):
                        if n > M64:
                            continue
                        ks = {n // 2, n // 2 + 1, n - n // 2}
                        r = 1
                        while r <= n:
                            ks.update([r - 1, r, r + 1])
                            r *= p
                        for k in sorted(x for x in ks if x <= M64):
                            acc.add_call(n, k, p)
                q *= p
    return acc


SETS = [("G4", set_g4), ("G5", set_g5), ("G6a", set_g6a), ("G6b", set_g6b), ("G6c", set_g6c), ("G7", set_g7), ("G7x", set_g7x),
        ("G8a", lambda: set_g8("a")), ("G8b", lambda: set_g8("b")), ("G8c", lambda: set_g8("c")), ("G8d", lambda: set_g8("d")), ("G8e", lambda: set_g8("e"))]


def emit(names):
    print("// primes: %d  sum of primes: %d  pool: %d  structured values: %d  p5b-check: %s" % (len(PRIMES), sum(PRIMES), len(POOL), len(V), all(p in PRIMES for p in P5B)))
    pfold = FNV0
    for p in PRIMES:
        pfold = fold(pfold, p)
    print("constexpr u64 kDigestPrimes = 0x%016Xull;" % pfold)
    pf = FNV0
    for p in POOL:
        pf = fold(pf, p)
    print("constexpr u64 kDigestPool = 0x%016Xull;  // %d primes" % (pf, len(POOL)))
    for name, fn in SETS:
        if names and name not in names:
            continue
        a = fn()
        extra = ("  // %d n values" % a.nn) if hasattr(a, "nn") else ""
        print("constexpr u64 kDigest%s = 0x%016Xull;" % (name, a.h))
        print("constexpr u64 kTotal%s = %du;" % (name, a.total))
        print("constexpr u64 kNonzero%s = %du;" % (name, a.nonzero))
        print("constexpr u64 kValOk%s = %du;" % (name, a.valok))
        print("constexpr u32 kMaxVal%s = %du;%s" % (name, a.maxv, extra))
        sys.stdout.flush()


def check():
    import random
    rng = random.Random(7)
    bad = 0
    # Pascal's rule, exact versus lucas/legendre on exact-sized coefficients
    n_cmp = 0
    for _ in range(4000):
        p = POOL[rng.randrange(len(POOL))]
        n = rng.getrandbits(rng.randrange(1, 65))
        k = rng.getrandbits(rng.randrange(1, 65)) % (n + 1)
        if min(k, n - k) * n.bit_length() > 60000:
            continue
        a = exact_ref(n, k, p)
        b = (lucas_ref(n, k, p), legendre_ref(n, k, p))
        n_cmp += 1
        if a != b:
            bad += 1
            print("MISMATCH", n, k, p, a, b)
    print("exact vs lucas/legendre: %d compared, %d mismatches" % (n_cmp, bad))
    # larger coefficients (up to about 200000 bits)
    big = 0
    for i in range(300):
        base = 0x300000000 + 4 * i
        sel = sm(base + 2)
        k = sm(base + 1) % 3001
        n = sm(base) >> (sel % 56)
        if n < k:
            n += k
        p = POOL[sm(base + 3) % len(POOL)]
        a = exact_ref(n, k, p)
        b = (lucas_ref(n, k, p), legendre_ref(n, k, p))
        big += 1
        if a != b:
            bad += 1
            print("MISMATCH big", n, k, p)
    print("large (k <= 3000) exact vs lucas/legendre: %d compared" % big)
    # Pascal's rule with the reference itself on large n
    pc = 0
    for i in range(3000):
        n, k = pair_draw(0x600000000 + 3 * i)
        p = POOL[i % len(POOL)]
        if n == 0 or k == 0:
            continue
        lhs = ref(n, k, p)[1]
        rhs = (ref(n - 1, k - 1, p)[1] + ref(n - 1, k, p)[1]) % p
        pc += 1
        if lhs != rhs:
            bad += 1
            print("PASCAL", n, k, p)
    print("pascal rule: %d checked" % pc)
    print("prime count %d (expected 6542), POOL %d" % (len(PRIMES), len(POOL)))
    print("RESULT:", "FAIL" if bad else "ok")
    return bad


def header():
    ex = [(10, 3, 7, 1, 0), (100, 50, 7, 4, 0), (1000, 500, 13, 0, 1), (1 << 20, 12345, 65521, 0, 1), ((1 << 40) + 12345, (1 << 20) + 7, 3, 0, 6),
          (0, 0, 2, 1, 0), (M64, 1 << 63, 2, 1, None), (M64, 12345, 5, 0, 4), (M64, 1 << 32, 65521, 30337, 0)]
    for n, k, p, mv, vv in ex:
        r = ref(n, k, p)
        print(n, k, p, "mod", r[1], "val", r[3], "OK" if r[1] == mv and (vv is None or r[3] == vv) else "DIFF")


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "emit"
    if cmd == "emit":
        emit(set(sys.argv[2:]))
    elif cmd == "check":
        sys.exit(1 if check() else 0)
    elif cmd == "header":
        header()
    else:
        sys.exit("commands: emit [set ...], check, header")
