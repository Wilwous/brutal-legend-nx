#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 Wilwous
"""Check known corruption and truncation cases for the scalar Edge oracle."""

from dataclasses import replace
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from edge_relink import stage_bundle
from edge_xex_probe import ACCESSES, DATA, END_PC, ENTRY, MISMATCH_PC, validate_accesses, validate_jit, validate_receipt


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


class MacCapture(unittest.TestCase):
    def test_load_destination_alias_is_not_an_address(self):
        log = sample_record(True)
        for event in ACCESSES[:2]:
            wrong = event.value + event.address - DATA
            log = log.replace(f"ea={event.address:08X}", f"ea={wrong:08X}")
        with self.assertRaisesRegex(ValueError, r"pc=82010018 .*ea=11223344 expected=8202FFFC"):
            validate_jit(log, True, "a64")

    def test_stray_bad_ea_cannot_hide_behind_valid_pair(self):
        log = sample_record(True)
        row = next(r for r in log.splitlines() if "scalar32 load pc=82010020" in r)
        bad = row.replace("ea=82030000", "ea=AABBCCE1")
        with self.assertRaisesRegex(ValueError, "ea=AABBCCE1 expected=82030000"):
            validate_jit(log.replace(row, bad + "\n" + row), True, "a64")
        stack = row.replace("pc=82010020", "pc=82010000").replace("ea=82030000", "ea=7004FED0")
        validate_jit(log.replace(row, stack + "\n" + row), True, "a64")

    def test_relink_never_inherits_runtime_log_or_signature(self):
        with tempfile.TemporaryDirectory() as work:
            old, new = Path(work) / "old.app", Path(work) / "new.app"
            for name in ("Info.plist", "Resources/AppIcon.icns", "MacOS/Xenia-edge",
                         "MacOS/xenia.log", "_CodeSignature/CodeResources"):
                item = old / "Contents" / name
                item.parent.mkdir(parents=True, exist_ok=True)
                item.write_text(name)
            stage_bundle(old, new)
            self.assertEqual(list((new / "Contents/MacOS").iterdir()), [])
            self.assertFalse((new / "Contents/_CodeSignature").exists())
            self.assertTrue((new / "Contents/Resources/AppIcon.icns").is_file())
            self.assertTrue((old / "Contents/MacOS/xenia.log").exists())
            with self.assertRaises(FileExistsError):
                stage_bundle(old, new)

    def test_capture_patch_order_and_opt_in(self):
        here = Path(__file__).parent
        patch = (here.parents[1] / "patches/xenia-edge/t225-capture.patch").read_text()
        self.assertLess(patch.index("+      MoveGuestAddressToW"), patch.index("    load();"))
        self.assertIn("DEFINE_transient_bool(t225_skip_profile_prompt, false", patch)
        launcher = (here / "edge_mac_trace.sh").read_text()
        self.assertIn("--t225_skip_profile_prompt=true", launcher)
        self.assertIn('git apply "$capture_patch"', launcher)

    def test_receipt_requires_guest_completion_and_clean_reap(self):
        for code in (0, -15):
            validate_receipt(dict(stop="main_guest_exit_logged", host_returncode=code))
        for stop, code in (("deadline", -15), ("host_exit", 0), ("main_guest_exit_logged", -9),
                           ("main_guest_exit_logged", -6), ("main_guest_exit_logged", None)):
            with self.assertRaises(ValueError):
                validate_receipt(dict(stop=stop, host_returncode=code))
        launcher = Path(__file__).with_name("edge_mac_trace.sh").read_text()
        self.assertIn('--jit a64 --receipt "$out/$case/run.json"', launcher)

    @unittest.skipUnless(sys.platform == "darwin", "macOS clone copy")
    def test_clone_isolated_with_nested_build(self):
        script = Path(__file__).with_name("edge_mac_trace.sh").read_text()
        copy = script[script.index('mkdir "$out/edge-source"'):script.index('cd "$out/edge-source"')]
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            src, dst = root / "input path", root / "edge-source"
            for name in (".git", "build", "scratch", "build-old", "tools/build"):
                (src / name).mkdir(parents=True)
            (src / "tools/build/file").write_text("original")
            (src / "alias").symlink_to("tools/build/file")
            subprocess.run(["bash", "-ec", 'source_dir=$1; out=$2\n' + copy,
                            "test", str(src), work], check=True)
            self.assertEqual(sorted(p.name for p in dst.iterdir()), [".git", "alias", "tools"])
            self.assertTrue((dst / "alias").is_symlink())
            (dst / "alias").write_text("changed")
            self.assertEqual((src / "tools/build/file").read_text(), "original")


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
