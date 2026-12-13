#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 Wilwous
"""Check known corruption and truncation cases for the scalar Edge oracle."""

from dataclasses import replace
from pathlib import Path
import subprocess
import tempfile
import unittest

from edge_xex_probe import ACCESSES, DATA, END_PC, ENTRY, MISMATCH_PC, validate_accesses, validate_jit


def sample_record(mismatch=False):
    handle = "01000024"
    header = f"i> f:0000000 {handle} "
    trace = f"t> f:0000000 {handle} "
    rows = [
        f"{header}GuestScheduler: created tid=00000006 'Main XThread ({handle})' "
        f"prio=13 cpu=0 entry={ENTRY:08X} ctx=00000000 suspended=1"
    ]
    accesses = {event.pc: event for event in (ACCESSES[:2] if mismatch else ACCESSES)}
    stop = ENTRY + 52 if mismatch else END_PC + 4
    for pc in range(ENTRY, stop, 4):
        rows.append(f"{trace}{pc:08X} 60000000 fixture")
        event = accesses.get(pc)
        if event:
            operation = "load" if event.direction == "read" else "store"
            rows.append(f"{trace}scalar32 {operation} pc={pc:08X} tid=00000006 "
                        f"ea={event.address:08X} value={event.value:08X}")
    if mismatch:
        rows.append(f"{trace}{MISMATCH_PC:08X} 60000000 fixture")
    marker, status = ("MISMATCH", 1) if mismatch else ("PASS", 0)
    rows.extend((
        f"{header}(DbgPrint) T205_PPC_{marker}",
        f"d> f:0000000 {handle} ExTerminateThread({status:08X})",
        f"{header}GuestScheduler: exited tid=00000006 'Main XThread ({handle})'",
    ))
    return "\n".join(rows) + "\n"


class ScalarOracle(unittest.TestCase):
    def test_positive_and_negative_control(self):
        validate_accesses(ACCESSES, False)
        validate_accesses(ACCESSES[:2], True)
        validate_jit(sample_record(), False, "a64")
        validate_jit(sample_record(True), True, "a64")

    def test_corruption(self):
        first, second, *tail = ACCESSES
        variants = {
            "removed": (first, *tail),
            "duplicate": (first, first, second, *tail),
            "reordered": (second, first, *tail),
            "address": (replace(first, address=DATA + 1), second, *tail),
            "width": (replace(first, width=2), second, *tail),
            "value": (replace(first, value=0), second, *tail),
        }
        for name, events in variants.items():
            with self.subTest(name=name), self.assertRaises(ValueError):
                validate_accesses(events, False)

    def test_truncated_window(self):
        lines = sample_record().splitlines()
        for removed in (0, 1, len(lines) - 1):
            with self.subTest(index=removed), self.assertRaises(ValueError):
                validate_jit("\n".join(lines[:removed] + lines[removed + 1:]), False, "a64")

    def test_wrong_reported_thread_and_pc(self):
        log = sample_record()
        with self.assertRaises(ValueError):
            validate_jit(log.replace(" tid=00000006 ea=", " tid=00000007 ea=", 1), False, "a64")
        with self.assertRaises(ValueError):
            validate_jit(log.replace(f"pc={ACCESSES[0].pc:08X}", "pc=82010000", 1), False, "a64")

    def test_trace_outside_guest_window(self):
        lines = sample_record().splitlines()
        trace = lines.pop(1)
        for index in (0, len(lines)):
            with self.subTest(index=index), self.assertRaises(ValueError):
                validate_jit("\n".join(lines[:index] + [trace] + lines[index:]), False, "a64")

    def test_negative_branch_requires_target_instruction(self):
        log = sample_record(True).replace(f"{MISMATCH_PC:08X} 60000000", "820100A8 60000000")
        with self.assertRaises(ValueError):
            validate_jit(log, True, "a64")


class ConverterPreflight(unittest.TestCase):
    def test_cache_hit_requires_verified_converter(self):
        launcher = Path(__file__).with_name("edge_mac_trace.sh").read_text()
        guard = launcher[launcher.index("verify_converter()"):launcher.index('git -C "$source_dir" apply')]
        self.assertIn('python xenia-build.py msc\nverify_converter "$PWD"', launcher)
        with tempfile.TemporaryDirectory() as root:
            library = Path(root) / ".metal-shader-converter/4.0-beta2/libmetalirconverter.dylib"
            library.parent.mkdir(parents=True)
            library.touch()
            for code in (1, 0):
                script = ('set -eu\nsource_dir=$1\ncodesign() { echo called; return ' +
                          str(code) + '; }\n' + guard + 'echo ready\n')
                result = subprocess.run(["bash", "-c", script, "test", root],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, code)
                self.assertIn("called", result.stdout)
                self.assertEqual("ready" in result.stdout, code == 0)


if __name__ == "__main__":
    unittest.main()
