#!/usr/bin/env python3
"""Independent reference for core/ipart (see docs/ipart.md).

Stdlib only. The library ranks by summing completion counts from a per-call DP table
(P(nn, kk, mm) = P(nn, kk, mm - 1) + P(nn - mm, kk - 1, mm)). This reference uses a
different method: it enumerates the partitions directly in lexicographic order by
first-part recursion (the smallest feasible first part first, the tail bounded by the
part above), so the rank of a partition is its position in the enumeration, unrank is
indexing it, count is its length and next is the successor element. No completion sums,
no table. Shared idea, disclosed in docs/ipart.md: both sides use the feasibility bounds
ceil(n / k) <= first part <= min(m, n - (k - 1)) and the cap by the previous part.

Commands:
  selfcheck   header examples, the conjugate-partition identity P(n, k, m) - P(n, k, m - 1)
              == P(n, m, k) - P(n, m, k - 1) for every n, k, m in 1..32, and the population
              totals (34,848 testable triples, 15,323 positive, 1,039,623 partitions, max 919).
  digest      FNV-1a 64 digests of the partition stream per test case (the gold constants the
              test suite freezes; computed once, the method and stream encoding are in docs/ipart.md).
"""
import sys

MAX = 32


def gen(n, k, m, cap):
    # Partitions of n into exactly k parts, each 1..m, non-increasing, first part at most
    # cap, in lexicographic order (parts[0] dominant, smaller first). Enumeration method.
    if k == 0:
        if n == 0:
            yield ()
        return
    lo = max(1, -(-n // k))  # ceil(n / k)
    hi = min(cap, m, n - (k - 1))
    for a in range(lo, hi + 1):
        for t in gen(n - a, k - 1, m, a):
            yield (a,) + t


def partitions(n, k, m):
    return gen(n, k, m, MAX)


def count(n, k, m):
    return sum(1 for _ in partitions(n, k, m))


def selfcheck():
    bad = 0
    counts = {(0, 0, 1): 1, (5, 0, 3): 0, (4, 2, 3): 2, (4, 2, 2): 1, (6, 3, 3): 2,
              (6, 3, 4): 3, (7, 3, 7): 4, (8, 4, 4): 4, (10, 4, 5): 7, (12, 5, 6): 11,
              (16, 6, 8): 31, (20, 7, 9): 70, (24, 8, 12): 174, (30, 9, 10): 411,
              (32, 8, 32): 919, (32, 10, 32): 807, (32, 16, 32): 231, (32, 1, 32): 1,
              (32, 1, 31): 0, (32, 2, 31): 16, (32, 32, 32): 1, (32, 32, 1): 1,
              (5, 5, 1): 1, (5, 2, 1): 0}
    for (n, k, m), v in counts.items():
        if count(n, k, m) != v:
            print("count wrong", n, k, m)
            bad += 1
    ranks = {((2, 2), 4, 2, 3): 0, ((3, 1), 4, 2, 3): 1, ((3, 3, 2, 2), 10, 4, 5): 0,
             ((4, 3, 2, 1), 10, 4, 5): 3, ((5, 2, 2, 1), 10, 4, 5): 5,
             ((5, 3, 1, 1), 10, 4, 5): 6, ((5, 2, 2, 2, 1), 12, 5, 6): 6,
             ((5, 5, 3, 1, 1, 1), 16, 6, 8): 15, ((6, 5, 5, 1, 1, 1, 1), 20, 7, 9): 35,
             ((8, 4, 3, 3, 3, 1, 1, 1), 24, 8, 12): 100,
             ((11, 4, 4, 4, 3, 3, 2, 1), 32, 8, 32): 500,
             ((4, 4, 4, 4, 4, 4, 4, 4), 32, 8, 32): 0,
             ((25, 1, 1, 1, 1, 1, 1, 1), 32, 8, 32): 918, ((31, 1), 32, 2, 31): 15,
             ((32,), 32, 1, 32): 0, ((), 0, 0, 1): 0}
    for (p, n, k, m), r in ranks.items():
        L = list(partitions(n, k, m))
        if p not in L or L.index(p) != r:
            print("rank wrong", p, n, k, m)
            bad += 1
    nxt = [((2, 2), 4, 2, 3, (3, 1)), ((3, 3, 2, 2), 10, 4, 5, (3, 3, 3, 1)),
           ((3, 3, 3, 1), 10, 4, 5, (4, 2, 2, 2)), ((4, 4, 1, 1), 10, 4, 5, (5, 2, 2, 1)),
           ((4,) * 8, 32, 8, 32, (5, 4, 4, 4, 4, 4, 4, 3))]
    for p, n, k, m, w in nxt:
        L = list(partitions(n, k, m))
        if L.index(p) + 1 >= len(L) or L[L.index(p) + 1] != w:
            print("next wrong", p, n, k, m)
            bad += 1
    lasts = [((3, 1), 4, 2, 3), ((5, 3, 1, 1), 10, 4, 5), ((32,), 32, 1, 32), ((), 0, 0, 1)]
    for p, n, k, m in lasts:
        L = list(partitions(n, k, m))
        if L.index(p) != len(L) - 1:
            print("last wrong", p, n, k, m)
            bad += 1
    # Conjugate-partition identity: partitions of n into exactly k parts with the largest
    # exactly m are the conjugates of the partitions of n into exactly m parts with the
    # largest exactly k.
    for n in range(1, MAX + 1):
        for k in range(1, MAX + 1):
            for m in range(1, MAX + 1):
                if count(n, k, m) - count(n, k, m - 1) != count(n, m, k) - count(n, m, k - 1):
                    print("conjugate identity wrong", n, k, m)
                    bad += 1
    triples = 0
    positive = 0
    total = 0
    mx = 0
    for n in range(0, MAX + 1):
        for k in range(0, MAX + 1):
            for m in range(1, MAX + 1):
                triples += 1
                c = count(n, k, m)
                if c:
                    positive += 1
                    total += c
                    mx = max(mx, c)
    expect = (34848, 15323, 1039623, 919)
    if (triples, positive, total, mx) != expect:
        print("population wrong", triples, positive, total, mx, "want", expect)
        bad += 1
    print("selfcheck", "FAILED" if bad else "ok",
          "triples", triples, "positive", positive, "partitions", total, "max", mx)
    return bad != 0


def fnv_update(h, byte):
    h ^= byte
    return (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF


# The digest cases are the U-extent cases of the test suite: n 0-20, n 21-24, n 25-27,
# n 28-29, n 30, n 31, n 32 with m 1-16, n 32 with m 17-32. Stream per case: for every
# (n, k, m) in the case in ascending n, k, m, for every partition in lexicographic order,
# the bytes n, k, m and then the part bytes. FNV-1a 64, offset basis 14695981039346656037.
def digest():
    cases = [((0, 20), (1, 32)), ((21, 24), (1, 32)), ((25, 27), (1, 32)),
             ((28, 29), (1, 32)), ((30, 30), (1, 32)), ((31, 31), (1, 32)),
             ((32, 32), (1, 16)), ((32, 32), (17, 32))]
    total_parts = 0
    for (n0, n1), (m0, m1) in cases:
        h = 14695981039346656037
        parts = 0
        for n in range(n0, n1 + 1):
            for k in range(0, MAX + 1):
                for m in range(m0, m1 + 1):
                    for p in partitions(n, k, m):
                        parts += 1
                        h = fnv_update(h, n)
                        h = fnv_update(h, k)
                        h = fnv_update(h, m)
                        for b in p:
                            h = fnv_update(h, b)
        total_parts += parts
        print("case n %d-%d m %d-%d: partitions %d digest %d" % (n0, n1, m0, m1, parts, h))
    print("total partitions", total_parts)
    return False


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "selfcheck"
    if cmd == "selfcheck":
        sys.exit(1 if selfcheck() else 0)
    if cmd == "digest":
        sys.exit(1 if digest() else 0)
    print("usage: ipart_ref.py selfcheck|digest", file=sys.stderr)
    sys.exit(2)
