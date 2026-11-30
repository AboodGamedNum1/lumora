#!/usr/bin/env python3
"""Independent reference for core/revdoor (revolving door order of the k-subsets of n elements, as u64 masks). Stdlib only, Python integers.
The order is built from its definition by recursion (list level): R(n, 0) = [empty]; R(n, k) = R(n - 1, k) + reversed(R(n - 1, k - 1)) with n - 1 added. rank and unrank here are the closed forms
checked against that list for every n up to 12 (selfcheck); next is the list successor. Usage: python3 tools/revdoor_ref.py selfcheck | rank N K MASK | unrank N K RANK."""
import sys
from math import comb


def gen(n, k):
    if k == 0:
        return [()]
    if k > n:
        return []
    return gen(n - 1, k) + [s + (n - 1,) for s in reversed(gen(n - 1, k - 1))]


def tomask(s):
    return sum(1 << e for e in s)


def rank(s):
    r = 0
    for j, c in enumerate(s, 1):
        r = comb(c + 1, j) - 1 - r
    return r


def unrank(n, k, r):
    if r >= comb(n, k):
        return None
    out = []
    top = n
    for t in range(k, 0, -1):
        e = top - 1
        while comb(e, t) > r:
            e -= 1
        out.append(e)
        r = comb(e + 1, t) - 1 - r
        top = e
    return tuple(reversed(out))


def selfcheck():
    for n in range(13):
        for k in range(n + 1):
            lst = gen(n, k)
            assert len(lst) == comb(n, k)
            for i, s in enumerate(lst):
                assert rank(s) == i and unrank(n, k, i) == s
                if i:
                    assert len(set(s) ^ set(lst[i - 1])) == 2
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selfcheck"]:
        selfcheck()
    elif a[:1] == ["rank"]:
        m = int(a[3], 0)
        print(rank(tuple(i for i in range(64) if m >> i & 1)))
    elif a[:1] == ["unrank"]:
        print(hex(tomask(unrank(int(a[1]), int(a[2]), int(a[3])))))
