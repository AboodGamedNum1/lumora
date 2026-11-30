#!/usr/bin/env python3
"""Independent reference for core/texcache. Exact integers only.

Model: recency is stored as per-ID integer stamps in a dict; the LRU order is DERIVED by
sorting stamps (no ordered list is maintained). Eviction first computes the exact prefix of
smallest-stamp unpinned IDs needed, then applies. The C++ library instead keeps an explicitly
ordered vector and evicts inline; the two share no structure.

Usage:
  python3 tools/texcache_ref.py              self-check (stamp model vs list model cross-check)
  python3 tools/texcache_ref.py --emit-goldens   print the C++ golden block for the tests
"""
import sys

U64 = (1 << 64) - 1
MAXE = 4096
OK, BADSIZE, TOOLARGE, PINNEDPRESSURE, ENTRYLIMIT, NOTFOUND, PINNED = range(7)
STATUS_NAME = ['Ok', 'BadSize', 'TooLarge', 'PinnedPressure', 'EntryLimit', 'NotFound', 'Pinned']

# ---------------------------------------------------------------------------
# FNV-1a 64 over a byte stream built from 8-byte little-endian integers.
def fnv_update(h, *vals):
    for v in vals:
        for i in range(8):
            h ^= (v >> (8 * i)) & 0xFF
            h = (h * 1099511628211) & U64
    return h
FNV_OFFSET = 14695981039346656037

# ---------------------------------------------------------------------------
# Stamp model (reference A).
class StampModel:
    def __init__(self, budget):
        self.budget = budget
        self.data = {}  # id -> [bytes, pinned, stamp]
        self.clock = 0

    def order(self):
        return sorted(self.data, key=lambda i: self.data[i][2])

    def resident(self):
        return sum(v[0] for v in self.data.values())

    def admit(self, tid, nbytes):
        if nbytes == 0: return BADSIZE, []
        if nbytes > self.budget: return TOOLARGE, []
        is_new = tid not in self.data
        if is_new and len(self.data) >= MAXE: return ENTRYLIMIT, []
        headroom = self.budget - nbytes
        live = self.resident() - (0 if is_new else self.data[tid][0])
        evicted = []
        for i in self.order():
            if live <= headroom: break
            if i == tid or self.data[i][1]: continue
            evicted.append(i)
            live -= self.data[i][0]
        if live > headroom: return PINNEDPRESSURE, []
        for i in evicted: del self.data[i]
        pin = False if is_new else self.data[tid][1]
        self.data.pop(tid, None)
        self.clock += 1
        self.data[tid] = [nbytes, pin, self.clock]
        return OK, evicted

    def set_budget(self, b):
        if b == self.budget: return OK, []
        live = self.resident()
        evicted = []
        for i in self.order():
            if live <= b: break
            if self.data[i][1]: continue
            evicted.append(i)
            live -= self.data[i][0]
        if live > b: return PINNEDPRESSURE, []
        for i in evicted: del self.data[i]
        self.budget = b
        return OK, evicted

    def touch(self, tid):
        if tid not in self.data: return NOTFOUND
        self.clock += 1
        self.data[tid][2] = self.clock
        return OK

    def set_pinned(self, tid, flag):
        if tid not in self.data: return NOTFOUND
        self.data[tid][1] = flag
        return OK

    def erase(self, tid):
        if tid not in self.data: return NOTFOUND
        if self.data[tid][1]: return PINNED
        del self.data[tid]
        return OK

    def clear(self):
        self.data.clear()

    def state_tuple(self):
        return tuple((i, self.data[i][0], self.data[i][1]) for i in self.order())

# ---------------------------------------------------------------------------
# List model (reference B, used only to cross-check the stamp model in the self-check).
class ListModel:
    def __init__(self, budget):
        self.budget = budget
        self.e = []
    def _find(self, tid):
        for k, x in enumerate(self.e):
            if x[0] == tid: return k
        return -1
    def resident(self):
        return sum(x[1] for x in self.e)
    def admit(self, tid, nbytes):
        if nbytes == 0: return BADSIZE, []
        if nbytes > self.budget: return TOOLARGE, []
        pos = self._find(tid)
        if pos < 0 and len(self.e) >= MAXE: return ENTRYLIMIT, []
        live = self.resident() - (0 if pos < 0 else self.e[pos][1])
        evicted = []
        for x in self.e:
            if live <= self.budget - nbytes: break
            if x[0] == tid or x[2]: continue
            evicted.append(x[0])
            live -= x[1]
        if live > self.budget - nbytes: return PINNEDPRESSURE, []
        pin = False if pos < 0 else self.e[pos][2]
        self.e = [x for x in self.e if x[0] not in evicted and x[0] != tid]
        self.e.append([tid, nbytes, pin])
        return OK, evicted
    def set_budget(self, b):
        if b == self.budget: return OK, []
        live = self.resident()
        evicted = []
        for x in self.e:
            if live <= b: break
            if x[2]: continue
            evicted.append(x[0])
            live -= x[1]
        if live > b: return PINNEDPRESSURE, []
        self.e = [x for x in self.e if x[0] not in evicted]
        self.budget = b
        return OK, evicted
    def touch(self, tid):
        k = self._find(tid)
        if k < 0: return NOTFOUND
        self.e.append(self.e.pop(k))
        return OK
    def set_pinned(self, tid, flag):
        k = self._find(tid)
        if k < 0: return NOTFOUND
        self.e[k][2] = flag
        return OK
    def erase(self, tid):
        k = self._find(tid)
        if k < 0: return NOTFOUND
        if self.e[k][2]: return PINNED
        del self.e[k]
        return OK
    def clear(self):
        self.e = []
    def state_tuple(self):
        return tuple((x[0], x[1], x[2]) for x in self.e)

# ---------------------------------------------------------------------------
# Operation alphabet (E1). Fixed order; 29 operations.
IDS = [0, 1, U64]
COSTS = [0, 1, 2, 3]
BUDGETS_E1 = [0, 1, 2, 4]
OPS = []
for i in IDS:
    for c in COSTS:
        OPS.append(('admit', i, c))
for i in IDS:
    OPS.append(('touch', i))
for i in IDS:
    OPS.append(('pin', i, True))
    OPS.append(('pin', i, False))
for i in IDS:
    OPS.append(('erase', i))
OPS.append(('clear',))
for b in BUDGETS_E1:
    OPS.append(('budget', b))
assert len(OPS) == 29

def apply(model, op):
    k = op[0]
    if k == 'admit': return model.admit(op[1], op[2])
    if k == 'touch': return model.touch(op[1]), []
    if k == 'pin': return model.set_pinned(op[1], op[2]), []
    if k == 'erase': return model.erase(op[1]), []
    if k == 'clear': model.clear(); return OK, []
    return model.set_budget(op[1])

def digest_record(h, opcode, status, evicted, model):
    h = fnv_update(h, opcode, status, len(evicted))
    for e in evicted:
        h = fnv_update(h, e)
    h = fnv_update(h, model.budget, model.resident(), len(model.state_tuple()))
    for (i, b, p) in model.state_tuple():
        h = fnv_update(h, i, b, 1 if p else 0)
    return h

OPCODE = {'admit': 0, 'touch': 1, 'pin': 2, 'erase': 3, 'clear': 4, 'budget': 5, 'init': 6}

def enumerate_e1(cls):
    """All sequences length 0..4 for each initial budget. Returns per-(budget, depth)
    digests plus tallies."""
    out = {}
    for budget in (0, 2, 4):
        digests = []
        n_ops = 0
        n_status = [0] * 7
        n_kind = [0] * 6
        n_evicted = 0
        n_seq = 0
        for depth in range(5):
            h = FNV_OFFSET
            total = 29 ** depth
            for seq in range(total):
                m = cls(budget)
                x = seq
                if depth == 0:
                    h = digest_record(h, OPCODE['init'], OK, [], m)
                else:
                    for _ in range(depth):
                        op = OPS[x % 29]
                        x //= 29
                        st, ev = apply(m, op)
                        n_ops += 1
                        n_status[st] += 1
                        n_kind[OPCODE[op[0]]] += 1
                        n_evicted += len(ev)
                    h = digest_record(h, OPCODE[op[0]], st, ev, m)
                n_seq += 1
            digests.append(h)
        out[budget] = dict(digests=digests, n_seq=n_seq, n_ops=n_ops,
                           n_status=n_status, n_kind=n_kind, n_evicted=n_evicted)
    return out

# ---------------------------------------------------------------------------
# E2 frozen trace generator. Every step consumes EXACTLY five LCG advances in
# the order kind, ID, cost, pin, budget. draw = updated state >> 11.
LCG_MULT = 6364136223846793005
LCG_INC = 1442695040888963407
SEEDS = [11400714819323198485, 1442695040888963407, 6364136223846793005]
TRACE_STEPS = 200000
TRACE_INIT_BUDGET = 65536
BUDGETS_E2 = [0, 1, 4096, 65536, 1048576]

class Lcg:
    def __init__(self, seed):
        self.s = seed & U64
    def next(self):
        self.s = (self.s * LCG_MULT + LCG_INC) & U64
        return self.s >> 11

def run_trace(cls, seed, steps=TRACE_STEPS, hook=None):
    """Runs the frozen trace. hook(opcode, status, evicted, model) called per step."""
    m = cls(TRACE_INIT_BUDGET)
    g = Lcg(seed)
    edge_cursor = 0
    pin_flag = True
    n_status = [0] * 7
    n_kind = [0] * 6
    n_evicted = 0
    for _ in range(steps):
        kd = g.next(); idd = g.next(); cd = g.next(); pd = g.next(); bd = g.next()
        kind = kd % 20
        r = idd % 64
        tid = 0 if r == 0 else (U64 if r == 1 else idd % 1000)
        rc = cd % 64
        cost = 0 if rc == 0 else (U64 if rc == 1 else 1 + cd % 4096)
        pin = (pd % 2) == 1
        bval = BUDGETS_E2[bd % 5]
        if kind <= 7:
            st, ev = m.admit(tid, cost); oc = 0
        elif kind <= 10:
            st, ev = m.touch(tid), []; oc = 1
        elif kind <= 13:
            st, ev = m.set_pinned(tid, pin), []; oc = 2
        elif kind <= 15:
            st, ev = m.erase(tid), []; oc = 3
        elif kind <= 17:
            st, ev = m.set_budget(bval); oc = 5
        elif kind == 18:
            m.clear(); st, ev = OK, []; oc = 4
        else:
            slot = edge_cursor % 7
            edge_cursor += 1
            if slot == 0: st, ev = m.set_budget(U64)
            elif slot == 1: st, ev = m.set_budget(0)
            elif slot == 2: st, ev = m.admit(U64, U64)
            elif slot == 3: st, ev = m.admit(0, 1)
            elif slot == 4: m.clear(); st, ev = OK, []
            elif slot == 5:
                st, ev = m.set_pinned(0, pin_flag), []
                pin_flag = not pin_flag
            else: st, ev = m.set_budget(m.budget)
            oc = {0: 5, 1: 5, 2: 0, 3: 0, 4: 4, 5: 2, 6: 5}[slot]
        n_status[st] += 1
        n_kind[oc] += 1
        n_evicted += len(ev)
        if hook: hook(oc, st, ev, m)
    return dict(n_status=n_status, n_kind=n_kind, n_evicted=n_evicted,
                final_budget=m.budget, final_resident=m.resident(),
                final_entries=len(m.state_tuple()))

def trace_digest(cls, seed):
    h = FNV_OFFSET
    def hook(oc, st, ev, m):
        nonlocal h
        h = digest_record(h, oc, st, ev, m)
    r = run_trace(cls, seed, hook=hook)
    r['digest'] = h
    return r

# ---------------------------------------------------------------------------
def self_check():
    import random
    rng = random.Random(20261201)
    # Cross-check the two reference models on random streams over wide domains.
    for trial in range(2000):
        b0 = rng.choice([0, 1, 2, 4, 7, 100, 65536])
        a = StampModel(b0); b = ListModel(b0)
        for _ in range(rng.randrange(1, 60)):
            kind = rng.randrange(6)
            tid = rng.choice([0, 1, 2, 3, U64, rng.randrange(50)])
            if kind == 0:
                op = ('admit', tid, rng.choice([0, 1, 2, 3, 5, 100, U64]))
            elif kind == 1: op = ('touch', tid)
            elif kind == 2: op = ('pin', tid, rng.random() < 0.5)
            elif kind == 3: op = ('erase', tid)
            elif kind == 4: op = ('clear',)
            else: op = ('budget', rng.choice([0, 1, 2, 4, 9, 1000, U64]))
            ra = apply(a, op); rb = apply(b, op)
            assert ra == rb, (trial, op, ra, rb)
            assert a.budget == b.budget and a.resident() == b.resident()
            assert a.state_tuple() == b.state_tuple(), (trial, op)
        # invariants
        assert b.resident() == sum(x[1] for x in b.e)
        assert len(set(x[0] for x in b.e)) == len(b.e)
    print('self-check PASSED: 2,000 random streams, stamp model == list model, invariants hold')

def emit_goldens():
    e1 = enumerate_e1(StampModel)
    tr = [trace_digest(StampModel, s) for s in SEEDS]
    print('// Generated by tools/texcache_ref.py --emit-goldens. Regenerate; do not edit.')
    print('#include <cstdint>')
    print('namespace texcache_goldens {')
    print('static constexpr int kE1Budgets[3] = {0, 2, 4};')
    for b in (0, 2, 4):
        r = e1[b]
        d = r['digests']
        print(f'static constexpr std::uint64_t kE1DigestB{b}[5] = {{{", ".join(str(x) + "ull" for x in d)}}};')
        print(f'static constexpr std::uint64_t kE1SeqB{b} = {r["n_seq"]}ull;')
        print(f'static constexpr std::uint64_t kE1OpsB{b} = {r["n_ops"]}ull;')
        print(f'static constexpr std::uint64_t kE1StatusB{b}[7] = {{{", ".join(str(x) + "ull" for x in r["n_status"])}}};')
        print(f'static constexpr std::uint64_t kE1KindB{b}[6] = {{{", ".join(str(x) + "ull" for x in r["n_kind"])}}};')
        print(f'static constexpr std::uint64_t kE1EvictedB{b} = {r["n_evicted"]}ull;')
    print(f'static constexpr std::uint64_t kSeeds[3] = {{{", ".join(str(s) + "ull" for s in SEEDS)}}};')
    for k, r in enumerate(tr):
        print(f'static constexpr std::uint64_t kTraceDigest{k} = {r["digest"]}ull;')
        print(f'static constexpr std::uint64_t kTraceStatus{k}[7] = {{{", ".join(str(x) + "ull" for x in r["n_status"])}}};')
        print(f'static constexpr std::uint64_t kTraceKind{k}[6] = {{{", ".join(str(x) + "ull" for x in r["n_kind"])}}};')
        print(f'static constexpr std::uint64_t kTraceEvicted{k} = {r["n_evicted"]}ull;')
        print(f'static constexpr std::uint64_t kTraceFinalBudget{k} = {r["final_budget"]}ull;')
        print(f'static constexpr std::uint64_t kTraceFinalResident{k} = {r["final_resident"]}ull;')
        print(f'static constexpr std::uint64_t kTraceFinalEntries{k} = {r["final_entries"]}ull;')
    print('} // namespace texcache_goldens')

if __name__ == '__main__':
    if '--emit-goldens' in sys.argv:
        emit_goldens()
    else:
        self_check()
