#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Separate persisted-log mutations from the compiled pre-sink fault test."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from edge_integrity import compare, LostEvent
from edge_xex_probe import ACCESSES, ENTRY, MISMATCH_PC, validate_jit
from test_edge_xex_probe import sample_record

WINDOW = "1b" * 16
PREFIX = "t> f:0000000 01000024 "
HERE = Path(__file__).parent


def fixture(mismatch=False):
    lines = sample_record(mismatch).splitlines()
    start = next(i for i, line in enumerate(lines) if "82010000 60000000" in line)
    lines.insert(start, PREFIX + f"T226 BEGIN {WINDOW} tid=00000006")
    lines.insert(start + 2, PREFIX + "scalar32 store pc=82010000 tid=00000006 ea=7004FED0 value=7004FF50")
    lines.insert(-3, PREFIX + f"T226 END {WINDOW} tid=00000006")
    events = []
    for pc in range(ENTRY, ENTRY + (52 if mismatch else 108), 4):
        events.append(f"I {pc:08X} 60000000 00000000")
        if pc == ENTRY:
            events.append("S 82010000 7004FED0 7004FF50")
        for a in ACCESSES:
            if a.pc == pc:
                op = 'L' if a.direction == 'read' else 'S'
                events.append(f"{op} {pc:08X} {a.address:08X} {a.value:08X}")
    if mismatch:
        events.append(f"I {MISMATCH_PC:08X} 60000000 00000000")
    receipt = [f"BEGIN {WINDOW} 00000006", *events, f"END {WINDOW} {len(events)} 0"]
    return "\n".join(lines)+"\n", "\n".join(receipt)+"\n"


class Integrity(unittest.TestCase):
    def test_both(self):
        for mismatch in (False, True):
            compare(*fixture(mismatch), WINDOW, mismatch)

    def test_mutations(self):
        log, receipt = fixture()
        lines = log.splitlines(True)
        stack = next(row for row in lines if "7004FED0" in row)
        next_row = lines[lines.index(stack)+1]
        cases = dict(
            lost=log.replace(stack, ''), duplicate=log.replace(stack, stack*2),
            address=log.replace('7004FED0', '7004FED4'),
            value=log.replace('7004FF50', '7004FF51'),
            reorder=log.replace(stack+next_row, next_row+stack),
            tid=log.replace('tid=00000006 ea=', 'tid=00000007 ea=', 1),
            handle=log.replace(stack, stack.replace('01000024','01000025')),
            opcode=log.replace('60000000', '60000001', 1),
            nonce=log.replace(WINDOW, 'a'*32),
            truncate=log[:log.index('T226 END')], partial=log[:-1])
        for name, mutant in cases.items():
            with self.subTest(name=name), self.assertRaises(ValueError):
                compare(mutant, receipt, WINDOW, False)
        for name, mutant in dict(missing='', terminal=receipt.split('END')[0],
                                  count=receipt.replace('34 0','33 0'),
                                  producer=receipt.replace('7004FED0','7004FED1'),
                                  cutoff=receipt[:-1], injected=receipt.replace('34 0','34 1')).items():
            with self.subTest(name=name), self.assertRaises(ValueError):
                compare(log, mutant, WINDOW, False)

    def test_compiled_producer_drop_before_sink(self):
        # Feed the header a synthetic sequence independent of any persisted log.
        # The return value gates delivery, exactly as in the trace hook.
        source = r"""
#include "edge_integrity.h"
#include <iostream>
int main() {
  char op;
  unsigned pc, a, b;
  while (std::cin >> op >> std::hex >> pc >> a >> b) {
    if (op == 'I') {
      char line[64];
      std::snprintf(line, sizeof(line), "%08X %08X fixture", pc, a);
      if (t226::capture.instruction(6, line))
        std::printf("t> f:0000000 01000024 T226 BEGIN %s tid=00000006\n", t226::capture.window);
      std::printf("t> f:0000000 01000024 %s\n", line);
      if (t226::capture.done)
        std::printf("t> f:0000000 01000024 T226 END %s tid=00000006\n", t226::capture.window);
    } else if (!t226::capture.scalar(6, op, (uint64_t(pc)<<32)|a, b)) {
      std::printf("t> f:0000000 01000024 scalar32 %s pc=%08X tid=00000006 ea=%08X value=%08X\n",
                  op == 'L' ? "load" : "store", pc, a, b);
    }
  }
}
"""
        with tempfile.TemporaryDirectory() as work:
            exe = Path(work)/'test'
            subprocess.run(['c++', '-std=c++17', '-I', str(HERE), '-x', 'c++', '-',
                            '-o', str(exe)], text=True, input=source, check=True)
            for loss in (False, True):
                log, receipt = fixture()
                path = Path(work)/str(loss)
                env = dict(os.environ, T226_WINDOW=WINDOW, T226_RECEIPT=str(path))
                env.pop('T226_DROP_STACK', None)
                if loss:
                    env['T226_DROP_STACK'] = '1'
                result = subprocess.run([exe], text=True, env=env, capture_output=True,
                                        input='\n'.join(receipt.splitlines()[1:-1]), check=True)
                rows = log.splitlines(True)
                sink = rows[0] + result.stdout + ''.join(rows[-3:])
                self.assertEqual(len(result.stdout.splitlines()), 35 if loss else 36)
                validate_jit(sink, False, 'a64')
                raw = path.read_text()
                if loss:
                    with self.assertRaises(LostEvent):
                        compare(sink, raw, WINDOW, False, True)
                    with self.assertRaises(ValueError):
                        compare(sink, raw, WINDOW, False)
                else:
                    compare(sink, raw, WINDOW, False)


if __name__ == '__main__':
    unittest.main()
