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


def compare(log, receipt, window, mismatch, loss_test=False):
    tid, handle, start, finish = guest_run(log, mismatch)
    require(re.fullmatch('[a-f0-9]{32}', window), 'invalid window identity')
    require(log.endswith('\n') and receipt.endswith('\n'), 'truncated record')
    lines = receipt.splitlines()
    require(3 <= len(lines) <= 50, 'missing or excessive producer records')
    require(lines[0] == f'BEGIN {window} {tid:08X}', 'producer window/thread')
    expected = lines[1:-1]
    require(lines[-1] == f'END {window} {len(expected)} {int(loss_test)}',
            'missing terminal receipt, wrong count or injection state')
    stop = MISMATCH_PC if mismatch else END_PC
    require(expected[0].startswith(f'I {ENTRY:08X} ') and
            expected[-1].startswith(f'I {stop:08X} '), 'producer boundaries')
    require(len(expected) == (17 if mismatch else 34), 'unexpected producer count')
    require(re.fullmatch('S 82010000 [0-9A-F]{8} [0-9A-F]{8}', expected[1]),
            'missing producer stack store')
    actual = []
    state = 0
    for row in TRACE.finditer(log):
        h, text = row.groups()
        text = text.strip()
        if text.startswith('T226 '):
            require(int(h, 16) == handle and start <= row.start() < finish, 'marker scope')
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
    require(state == 2, 'missing capture marker')
    counts = f'producer={len(expected)} sink={len(actual)}'
    if loss_test:
        require(not mismatch and actual == expected[:1] + expected[2:],
                'fault control did not lose exactly the accounted stack store')
        raise LostEvent(f'{counts} missing stack store at ordinal 2')
    if actual != expected:
        first = next((i for i, pair in enumerate(zip(expected, actual))
                      if pair[0] != pair[1]), min(len(expected), len(actual)))
        raise ValueError(f'{counts} first difference at {first+1}: '
                         f'{expected[first:first+1]} vs {actual[first:first+1]}')
    return counts


def verify(profile, case):
    receipt = json.loads((profile / 'run.json').read_text())
    validate_receipt(receipt)
    log = (profile / 'xenia.log').read_text()
    mismatch = case == 'mismatch'
    validate_checkpoints(log, mismatch)
    validate_jit(log, mismatch, 'a64')
    producer = (profile / 'producer.txt').read_text(encoding='ascii')
    try:
        counts = compare(log, producer, receipt['window'], mismatch, case == 'loss')
    except LostEvent as exc:
        if case != 'loss':
            raise
        print(f'LOSS_CONTROL=PASS rejected: {exc}')
        return
    require(case != 'loss', 'injected loss accepted')
    print(f'INTEGRITY_{case}=PASS {counts}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('profile', type=Path)
    parser.add_argument('case', choices=('pass', 'mismatch', 'loss'))
    args = parser.parse_args()
    verify(args.profile, args.case)
