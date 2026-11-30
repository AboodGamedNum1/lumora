#!/usr/bin/env python3
"""Reference for core/binmodp: C(n, k) mod p by Lucas' theorem with exact integer binomials of the base-p digits (math.comb). Usage: python3 tools/binmodp_ref.py N K P | selfcheck."""
import sys
from math import comb


def binom_mod_prime(n, k, p):
    r = 1
    while n or k:
        a, b = n % p, k % p
        if b > a:
            return 0
        r = r * comb(a, b) % p
        n //= p
        k //= p
    return r


if __name__ == "__main__":
    if sys.argv[1:] == ["selfcheck"]:
        for p in (2, 3, 5, 7, 11, 13):
            for n in range(200):
                for k in range(n + 2):
                    assert binom_mod_prime(n, k, p) == comb(n, k) % p
        print("ok")
    else:
        print(binom_mod_prime(*map(int, sys.argv[1:4])))
