# SPDX-License-Identifier: GPL-3.0-only
"""Cross-check a private startup stream against the verified T228 producer."""
import json
from pathlib import Path
import re
import sys

from edge_integrity import require, verify
from edge_xex_probe import BASE, DATA, ENTRY, INITIAL, ACCESSES, END_PC, MISMATCH_PC


def check(text, window, producer, mismatch):
    require(text.endswith('\n') and 0 < len(text.splitlines()) <= 64, 'incomplete startup stream')
    rows = []
    for n, line in enumerate(text.splitlines(), 1):
        fields = line.split(' ')
        require(len(fields) == 10 and fields[:2] == [window, str(n)]
                and all(re.fullmatch('[0-9a-f]{1,16}', s) for s in fields[4:]),
                f'window or sequence at {n}')
        rows.append((fields[2], fields[3], tuple(int(x, 16) for x in fields[4:])))
    epoch = 0

    def take(tag, transition=False):
        nonlocal epoch
        epoch += int(transition)
        require(rows and rows[0][:2] == (tag, str(epoch)),
                f'expected {tag} epoch {epoch}, got {rows[0][:2] if rows else "EOF"}')
        return rows.pop(0)[2]

    base, size, state, *pad = take('FIXED', True)
    require(base == BASE and 0x50000 <= size <= 2**32-BASE and size % 4096 == 0
            and state == 3 and not any(pad), 'fixed reservation/commit')
    owner = take('OWN')
    require(owner[0] == BASE and 0x50000 <= owner[1] <= size and not any(owner[2:]), 'image owner')
    module = (BASE, 0, 0, 0, 0, 0)
    require(take('MATERIALIZED') == module, 'materialization')
    spans = (DATA, DATA+4)
    protected = set()
    while rows and rows[0][0] == 'PROTECT':
        address, length, flags, *pad = take('PROTECT', True)
        covered = {a for a in spans if address <= a and a+4 <= address+length}
        require(BASE <= address and address+length <= BASE+size and flags == 3
                and covered and protected.isdisjoint(covered) and not any(pad), 'ambiguous protection')
        protected.update(covered)
    require(protected == set(spans) and take('LOADED') == module, 'image protection/load')
    context = take('TLS_READY')
    tid, start, pcr, tls, length, pad = context
    require(tid == 6 and start == ENTRY and 0 < pcr < 2**32 and tls and length
            and tls+length <= 2**32 and not pad, 'entry PCR/TLS')
    for tag in ('ATTACH_BEGIN', 'ATTACH_END', 'APC_BEGIN', 'APC_END'):
        require(take(tag) == context, tag+' context changed')

    records = producer.splitlines()[1:-1]
    require(len(records) == (17 if mismatch else 34), 'producer count')
    stack = records[1].split()
    require(stack[:2] == ['S', f'{ENTRY:08X}'], 'entry stack')
    heap = None

    def sample(tag, pc, ordinal):
        nonlocal heap
        thread, observed, sp, r13, seq, owned = take(tag)
        require((thread, observed, r13, seq, owned) == (tid, pc, pcr, ordinal, 1),
                f'{tag} context or owner at {ordinal}')
        if tag == 'ENTRY':
            require(sp == int(stack[3], 16) == int(stack[2], 16)+128, 'entry SP')
        for address, initial in zip(spans, INITIAL):
            page = take('PAGE')
            if heap is None:
                heap = page[1]
            require(heap <= BASE and page == (address, heap, BASE, size, 3, 3),
                    f'{tag} mapping/state/RW at {address:x}')
            if tag == 'ENTRY':
                require(take('BYTES') == (address, initial, 0, 0, 0, 0), 'initial bytes')

    sample('ENTRY', ENTRY, 1)
    events = []
    for ordinal, row in enumerate(records, 1):
        op, pc, ea, value = row.split()
        if op in ('L', 'S') and int(ea, 16) in spans:
            sample('LOAD' if op == 'L' else 'STORE', int(pc, 16), ordinal)
            events.append((op, int(pc, 16), int(ea, 16), int(value, 16)))
    oracle = ACCESSES[:2] if mismatch else ACCESSES
    expected = [('L' if a.direction == 'read' else 'S', a.pc, a.address, a.value)
                for a in oracle]
    require(events == expected, 'observer/write/readback order')
    stop = MISMATCH_PC if mismatch else END_PC
    sample('STOP', stop, len(records))
    require(take('END') == (tid, stop, len(records), 0, 0, 0) and not rows, 'terminal')
    return len(events)


if __name__ == '__main__':
    profile, case = Path(sys.argv[1]), sys.argv[2]
    require(case in ('pass', 'mismatch', 'loss'), 'unsupported case')
    verify(profile, case)
    nonce = json.loads((profile/'run.json').read_text())['window']
    count = check((profile/'startup.log').read_text('ascii'), nonce,
                  (profile/'producer.txt').read_text('ascii'), case == 'mismatch')
    verdict = 'EXPECTED_LOSS' if case == 'loss' else 'PASS'
    print(f'STARTUP_{case}={verdict} observations={count}')
