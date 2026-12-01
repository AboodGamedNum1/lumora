#!/usr/bin/env python3
"""Independent oracle for core/picount: an exact-integer segmented sieve of Eratosthenes.

The library counts primes with the Lucy_Hedgehog recurrence over floor(x / i). This script shares
no logic with it: it marks composites in 4 MiB segments and counts what is left. Standard library
only, integers only.

Usage:
  picount_ref.py pi X      number of primes <= X
  picount_ref.py sum X     sum of primes <= X
  picount_ref.py nth N     the N-th prime
  picount_ref.py golden    print the C++ golden tables used by tests/picount/picount_tests.cpp
  picount_ref.py digest    print the SHA-256 of the golden tables text
"""
import bisect
import hashlib
import math
import random
import sys

SEG = 1 << 22
SEED = 20261130
PI_MAX = 10**9
SUM_MAX = 10**8
NTH_MAX = 5761455


def base_primes(limit):
    """Primes <= limit by a plain sieve (limit is at most about 31623 here)."""
    s = bytearray([1]) * (limit + 1)
    for i in range(min(2, limit + 1)):
        s[i] = 0
    i = 2
    while i * i <= limit:
        if s[i]:
            s[i * i::i] = bytes(len(range(i * i, limit + 1, i)))
        i += 1
    return [i for i in range(2, limit + 1) if s[i]]


def scan(limit, want_pi=(), want_sum=(), want_idx=()):
    """One segmented pass over [0, limit]; answers pi(x), sum(x) and the n-th prime queries."""
    bp = base_primes(math.isqrt(limit) + 1)
    wp, ws, wi = sorted(set(want_pi)), sorted(set(want_sum)), sorted(set(want_idx))
    rp, rs, rn = {}, {}, {}
    ip = is_ = ii = 0
    cnt = tot = 0
    lo = 0
    while lo <= limit:
        hi = min(lo + SEG - 1, limit)
        seg = bytearray([1]) * (hi - lo + 1)
        for p in bp:
            if p * p > hi:
                break
            st = max(p * p, ((lo + p - 1) // p) * p)
            seg[st - lo::p] = bytes(len(range(st - lo, hi - lo + 1, p)))
        for z in range(lo, min(2, hi + 1)):
            seg[z - lo] = 0
        primes = [lo + i for i in range(len(seg)) if seg[i]]
        pref = [0]
        if ws:
            for p in primes:
                pref.append(pref[-1] + p)
        while ip < len(wp) and wp[ip] <= hi:
            rp[wp[ip]] = cnt + bisect.bisect_right(primes, wp[ip])
            ip += 1
        while is_ < len(ws) and ws[is_] <= hi:
            rs[ws[is_]] = tot + pref[bisect.bisect_right(primes, ws[is_])]
            is_ += 1
        while ii < len(wi) and wi[ii] <= cnt + len(primes):
            rn[wi[ii]] = primes[wi[ii] - cnt - 1]
            ii += 1
        cnt += len(primes)
        tot += pref[-1] if ws else 0
        lo = hi + 1
    return rp, rs, rn


def pi(x):
    return scan(x, want_pi=[x])[0][x] if x >= 2 else 0


def psum(x):
    return scan(x, want_sum=[x])[1][x] if x >= 2 else 0


def nth(n):
    return scan(max(100, 30 * n), want_idx=[n])[2][n]


def sets():
    """The golden extents: name -> sorted list of arguments, per function."""
    rnd = random.Random(SEED)
    bp = base_primes(31622)
    pi_s, sum_s, nth_s = {}, {}, {}

    def add(d, name, vals, hi):
        d.setdefault(name, set()).update(v for v in vals if 0 <= v <= hi)

    for k in range(10):
        add(pi_s, "pow", [10**k + d for d in range(-2, 3)], PI_MAX)
    for k in range(9):
        add(sum_s, "pow", [10**k + d for d in range(-2, 3)], SUM_MAX)
    for i, p in enumerate(bp):
        if p <= 1000 or i % 40 == 0 or p == bp[-1]:
            add(pi_s, "prime_sq", [p * p - 1, p * p, p * p + 1], PI_MAX)
        if p <= 300 or (p <= 10000 and i % 7 == 0) or p == 9973:
            add(sum_s, "prime_sq", [p * p - 1, p * p, p * p + 1], SUM_MAX)
    for k in list(range(2, 301)) + list(range(31600, 31623)):
        add(pi_s, "sqrt_sq", [k * k - 1, k * k, k * k + k - 1, k * k + k, k * k + 2 * k], PI_MAX)
    for k in list(range(2, 301)) + list(range(9960, 10001)):
        add(sum_s, "sqrt_sq", [k * k - 1, k * k, k * k + k - 1, k * k + k, k * k + 2 * k], SUM_MAX)
    for q in (10**9, 999999937, 123456789, 777777777):
        r = math.isqrt(q)
        for i in list(range(1, 21)) + list(range(r - 10, r + 3)):
            add(pi_s, "transition", [q // i - 1, q // i, q // i + 1], PI_MAX)
    for q in (10**8, 99999989, 12345678, 77777777):
        r = math.isqrt(q)
        for i in list(range(1, 21)) + list(range(r - 10, r + 3)):
            add(sum_s, "transition", [q // i - 1, q // i, q // i + 1], SUM_MAX)
    add(pi_s, "top_prime", range(999999937 - 3, 999999937 + 4), PI_MAX)
    add(sum_s, "top_prime", list(range(99999989 - 3, 99999989 + 4)) + list(range(10**8 - 3, 10**8 + 1)), SUM_MAX)
    for k in range(31593, 31623):
        add(pi_s, "top_k", [k * k - 1, k * k, k * k + 1], PI_MAX)
    for k in range(9971, 10001):
        add(sum_s, "top_k", [k * k - 1, k * k, k * k + 1], SUM_MAX)
    add(pi_s, "random", [rnd.randint(500000000, PI_MAX) for _ in range(150)], PI_MAX)
    add(sum_s, "random", [rnd.randint(50000000, SUM_MAX) for _ in range(60)], SUM_MAX)
    for c in (664579, 1000000, 3000000, 5000000):
        add(nth_s, "window", range(c - 10, c + 10), NTH_MAX)
    add(nth_s, "window", range(NTH_MAX - 19, NTH_MAX + 1), NTH_MAX)
    add(nth_s, "edge", [1, 2, NTH_MAX - 2, NTH_MAX - 1, NTH_MAX], NTH_MAX)
    add(nth_s, "random", [rnd.randint(1, NTH_MAX) for _ in range(20)], NTH_MAX)
    srt = lambda d: {k: sorted(v) for k, v in d.items()}
    return srt(pi_s), srt(sum_s), srt(nth_s)


def golden_text():
    pi_s, sum_s, nth_s = sets()
    allp = sorted({x for v in pi_s.values() for x in v})
    alls = sorted({x for v in sum_s.values() for x in v})
    alln = sorted({x for v in nth_s.values() for x in v})
    rp, _, _ = scan(PI_MAX, want_pi=allp)
    _, rs, rn = scan(SUM_MAX, want_sum=alls, want_idx=alln)
    out = []

    def emit(ctype, name, d, fn):
        for cat, vals in d.items():
            out.append("const %s %s_%s[] = {" % (ctype, name, cat))
            line = "   "
            for x in vals:
                item = " {%du, %s}," % (x, fn(x))
                if len(line) + len(item) > 100:
                    out.append(line)
                    line = "   "
                line += item
            if line.strip():
                out.append(line)
            out.append("};")

    emit("Gold64", "kPi", pi_s, lambda x: "%dULL" % (rp[x] if x >= 2 else 0))
    emit("Gold64", "kSum", sum_s, lambda x: "%dULL" % (rs[x] if x >= 2 else 0))
    emit("Gold32", "kNth", nth_s, lambda x: "%du" % rn[x])
    return "\n".join(out) + "\n", pi_s, sum_s, nth_s


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "pi":
        print(pi(int(sys.argv[2])))
    elif cmd == "sum":
        print(psum(int(sys.argv[2])))
    elif cmd == "nth":
        print(nth(int(sys.argv[2])))
    elif cmd == "golden":
        sys.stdout.write(golden_text()[0])
    elif cmd == "digest":
        print(hashlib.sha256(golden_text()[0].encode()).hexdigest())
    else:
        sys.exit(__doc__)
