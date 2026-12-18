#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare a bounded pre-logger record with A64 output, independently of replay."""
import argparse
import json
from pathlib import Path
import re

from edge_xex_probe import (ENTRY, END_PC, MISMATCH_PC, SCALAR32, TRACE,
                            guest_run, validate_checkpoints, validate_jit, validate_receipt)


class LostEvent(ValueError):
    pass


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


# Inclusive instruction boundaries. The terminal instruction's effects are out.
LEGACY = (ENTRY, END_PC, 6, 48)
WINDOWS = {
    'pass': LEGACY, 'loss': LEGACY, 'mismatch': (ENTRY, MISMATCH_PC, 6, 48),
    'bounded': (ENTRY+68, ENTRY+100, 6, 48),
    'overflow': (ENTRY+68, ENTRY+100, 6, 12),
    'incomplete': (ENTRY+68, MISMATCH_PC, 6, 48),
}


def encode(bounds, window):
    require(isinstance(window, str) and re.fullmatch('[a-f0-9]{32}', window),
            'invalid window identity')
    begin, end, tid, limit = bounds
    require(all(type(x) is int and 0 < x <= 0xffffffff for x in bounds)
            and begin < end and not ((begin | end) & 3) and limit <= 48,
            'invalid capture configuration')
    return ''.join(f'{x:08x}' for x in bounds)


class Overflow(ValueError):
    pass


class Incomplete(ValueError):
    pass


def compare(log, receipt, window, mismatch, loss_test=False, bounds=None):
    tid, handle, start, finish = guest_run(log, mismatch)
    legacy = WINDOWS['mismatch' if mismatch else 'pass']
    config = legacy if bounds is None else bounds
    spec = encode(config, window)
    begin, stop, selected, limit = config
    require(selected == tid, 'thread mismatch')
    require(log.endswith('\n'), 'truncated log')
    if not receipt:
        markers = [(int(m[1],16),m[2].strip()) for m in TRACE.finditer(log)
                   if start <= m.start() < finish and m[2].startswith('T226 ')]
        require(markers, 'missing BEGIN')
        require(markers == [(handle, f'T226 BEGIN {window} tid={tid:08X}')],
                'missing producer receipt or invalid markers')
        pcs = [int(m[2][:8], 16) for m in TRACE.finditer(log)
               if start <= m.start() < finish and int(m[1],16) == handle
               and re.match(r'^[0-9A-Fa-f]{8} ',m[2])]
        require(pcs.count(begin) == 1 and stop not in pcs, 'missing producer receipt')
        raise Incomplete('missing terminal')
    require(receipt.endswith('\n'), 'truncated receipt')
    lines = receipt.splitlines()
    require(3 <= len(lines) <= limit+2, 'missing or excessive producer records')
    suffix = '' if bounds is None else ' '+spec
    require(lines[0] == f'BEGIN {window} {tid:08X}{suffix}', 'producer window/thread mismatch')
    expected = lines[1:-1]
    if lines[-1].startswith(f'ERROR {window} THREAD '):
        raise ValueError('thread mismatch')
    if lines[-1].startswith(f'ERROR {window} REPEATED_BEGIN '):
        raise ValueError('repeated BEGIN')
    require(expected[0].startswith(f'I {begin:08X} '), 'producer entry')
    require(not any(r.startswith(f'I {begin:08X} ') for r in expected[1:]), 'repeated BEGIN')
    overflow = lines[-1] == f'ERROR {window} OVERFLOW {limit}'
    if overflow:
        require(len(expected) == limit, 'bad overflow receipt')
    else:
        require(lines[-1] == f'END {window} {len(expected)} {int(loss_test)}',
                'missing terminal or producer failure: '+lines[-1][:80])
        require(expected[-1].startswith(f'I {stop:08X} '), 'producer terminal')
        if config == legacy:
            require(len(expected) == (17 if mismatch else 34), 'unexpected producer count')
            require(re.fullmatch('S 82010000 [0-9A-F]{8} [0-9A-F]{8}', expected[1]),
                    'missing producer stack store')
    require(not any(r.startswith(f'I {stop:08X} ') for r in expected[:-1]), 'early terminal')
    actual = []
    state = 0
    for row in TRACE.finditer(log):
        h, text = row.groups()
        text = text.strip()
        if text.startswith('T226 '):
            require(int(h, 16) == handle and start <= row.start() < finish, 'marker scope')
            if text.startswith('T226 END') and state == 0:
                raise ValueError('missing BEGIN')
            if text.startswith('T226 BEGIN') and state:
                raise ValueError('repeated BEGIN')
            phase = 'BEGIN' if state == 0 else 'END'
            require(state < 2 and text == f'T226 {phase} {window} tid={tid:08X}',
                    'bad window marker')
            state += 1
        elif state == 1:
            pc = re.match(r'^([0-9a-fA-F]{8}) ([0-9a-fA-F]{8})(?: |$)', text)
            scalar = SCALAR32.fullmatch(text)
            if pc or scalar:
                require(int(h, 16) == handle, 'wrong event handle')
            if pc:
                actual.append(f'I {pc[1].upper()} {pc[2].upper()} 00000000')
            elif scalar:
                op, address, thread, ea, value = scalar.groups()
                require(int(thread, 16) == tid, 'wrong scalar thread')
                tag = 'L' if op == 'load' else 'S'
                actual.append(f'{tag} {address} {ea} {value}'.upper())
            elif text.startswith('scalar32'):
                raise ValueError('malformed scalar record')
    require(state, 'missing BEGIN')
    if overflow:
        require(state == 1 and len(actual) > limit and actual[:limit] == expected,
                'invalid overflow prefix or terminal')
        raise Overflow(f'overflow at event {limit+1}')
    require(state == 2, 'missing terminal marker')
    counts = f'producer={len(expected)} sink={len(actual)}'
    if loss_test:
        require(not mismatch and actual == expected[:1] + expected[2:],
                'fault control did not lose exactly the accounted stack store')
        raise LostEvent(f'{counts} missing stack store at ordinal 2')
    if len(actual) < len(expected):
        raise ValueError(f'sink loss {counts}')
    if actual != expected:
        first = next((i for i, pair in enumerate(zip(expected, actual))
                      if pair[0] != pair[1]), min(len(expected), len(actual)))
        raise ValueError(f'sink mismatch {counts} first difference at {first+1}: '
                         f'{expected[first:first+1]} vs {actual[first:first+1]}')
    return counts


def verify(profile, case, historical=False):
    receipt = json.loads((profile / 'run.json').read_text())
    validate_receipt(receipt)
    log = (profile / 'xenia.log').read_text()
    mismatch = case == 'mismatch'
    validate_checkpoints(log, mismatch)
    validate_jit(log, mismatch, 'a64')
    config = WINDOWS[case]
    if historical:
        require(case in ('pass','mismatch','loss') and 'spec' not in receipt, 'not a legacy receipt')
        config = None
    else:
        require(receipt.get('spec') == encode(config, receipt['window']), 'wrong profile')
    path = profile / 'producer.txt'
    require(not (profile/'producer.txt.part').exists(), 'partial receipt')
    producer = path.read_text(encoding='ascii') if path.exists() else ''
    try:
        counts = compare(log, producer, receipt['window'], mismatch, case == 'loss', config)
    except (Overflow, Incomplete) as exc:
        if case != ('overflow' if isinstance(exc, Overflow) else 'incomplete'):
            raise
        print(f'CONTROL_{case}=PASS rejected: {exc}')
        return
    except LostEvent as exc:
        if case != 'loss':
            raise
        print(f'LOSS_CONTROL=PASS rejected: {exc}')
        return
    require(case in ('pass','mismatch','bounded'), 'negative control accepted')
    if case == 'bounded':
        require(counts == 'producer=13 sink=13', 'bounded oracle count')
    print(f'INTEGRITY_{case}=PASS {counts}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('profile', type=Path)
    parser.add_argument('case', choices=tuple(WINDOWS))
    parser.add_argument('--historical', action='store_true', help='offline T226/T227 receipts only')
    args = parser.parse_args()
    verify(args.profile, args.case, args.historical)
