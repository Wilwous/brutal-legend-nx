#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 Wilwous
"""Generate original XEX controls and verify Edge's bounded guest observations."""

import argparse
import json
from dataclasses import dataclass
from pathlib import Path
import re
import struct
import subprocess
import sys

REVISION = "218284ca4e14aa8a12989ea67441d4a8216eaf5e"
BASE = 0x82000000
ENTRY = BASE + 0x10000
DATA = BASE + 0x30000 - 4
INITIAL = (0x11223344, 0xAABBCCDD)
FINAL = (0x55667788, 0x99AABBCC)
GUEST_LOG = r"^\w> f:[0-9a-fA-F]+ ([0-9a-fA-F]{8}) "
CHECKPOINT = re.compile(
    GUEST_LOG + r"log_lr_at_instruction: lr=[0-9A-Fa-f]+"
    + "".join(rf" r{reg}=([0-9A-Fa-f]+)" for reg in range(3, 9)) + r" backtrace:",
    re.MULTILINE,
)
TRACE = re.compile(r"(?m)^t> f:[0-9a-fA-F]+ ([0-9a-fA-F]{8}) (.*)$")
PC = re.compile(r"^([\da-fA-F]{8}) [\da-fA-F]{8} ")
SCALAR32 = re.compile(
    r"^scalar32 (load|store) pc=([0-9A-Fa-f]{8}) tid=([0-9A-Fa-f]{8})"
    r" ea=([0-9A-Fa-f]{8}) value=([0-9A-Fa-f]{8})$"
)
ACCESS = re.compile(
    r"^(?:-?\d+ \(([\da-fA-F]+)\) = load\.(i\d+) ([\da-fA-F]+)"
    r"|store\.(i\d+) ([\da-fA-F]+) = -?\d+ \(([\da-fA-F]+)\))$"
)


@dataclass(frozen=True)
class Access:
    pc: int
    address: int
    width: int
    direction: str
    value: int


# Fixed independently of the assembler. Each operation has a tag in r3 at PC-4.
ACCESSES = (
    Access(ENTRY + 24, DATA, 4, "read", INITIAL[0]),
    Access(ENTRY + 32, DATA + 4, 4, "read", INITIAL[1]),
    Access(ENTRY + 72, DATA, 4, "write", FINAL[0]),
    Access(ENTRY + 80, DATA + 4, 4, "write", FINAL[1]),
    Access(ENTRY + 88, DATA, 4, "read", FINAL[0]),
    Access(ENTRY + 96, DATA + 4, 4, "read", FINAL[1]),
)
END_PC = ENTRY + 104
MISMATCH_PC = ENTRY + 0xA4
CHECK_PCS = (*(event.pc for event in ACCESSES), END_PC)


def word(value):
    return struct.pack(">I", value)


def make_image(source, mismatch):
    head = subprocess.check_output(["git", "-C", str(source), "rev-parse", "HEAD"], text=True)
    if head.strip() != REVISION:
        raise ValueError(f"expected Xenia Edge {REVISION}")
    sys.path.insert(0, str(source / "tools/xex"))
    from ppcasm import Assembler
    from xexbuild import Imports, XBOXKRNL, build

    imports = Imports(ENTRY + 0x1000)
    log = imports.function(XBOXKRNL, 0x03)
    terminate = imports.function(XBOXKRNL, 0x19)
    strings = BASE + 0x40000

    asm = Assembler(ENTRY)
    asm.stwu(1, -128, 1)
    asm.load32(4, DATA)
    asm.li(5, 0)
    asm.li(7, 0)
    asm.li(3, 1)
    asm.lwz(5, 0, 4)
    asm.li(3, 2)
    asm.lwz(7, 4, 4)
    asm.load32(6, INITIAL[0] ^ (0x10000 if mismatch else 0))
    asm.cmpw(5, 6)
    asm.bne("mismatch")
    asm.load32(6, FINAL[0])
    asm.load32(8, FINAL[1])
    asm.li(3, 3)
    asm.stw(6, 0, 4)
    asm.li(3, 4)
    asm.stw(8, 4, 4)
    asm.li(3, 5)
    asm.lwz(5, 0, 4)
    asm.li(3, 6)
    asm.lwz(7, 4, 4)
    asm.li(3, 7)
    if asm.address() != END_PC:
        raise ValueError("instruction layout differs from the oracle")
    asm.cmpw(5, 6)
    asm.bne("mismatch")
    asm.cmpw(7, 8)
    asm.bne("mismatch")
    asm.load32(3, strings)
    asm.call(log)
    asm.li(3, 0)
    asm.call(terminate)
    asm.label("mismatch")
    if asm.address() != MISMATCH_PC:
        raise ValueError("mismatch branch differs from the oracle")
    asm.load32(3, strings + 0x40)
    asm.call(log)
    asm.li(3, 1)
    asm.call(terminate)
    asm.label("halt")
    asm.b("halt")

    code = asm.code().ljust(0x1000, b"\0") + imports.data()
    messages = b"T205_PPC_PASS\0".ljust(0x40, b"\0") + b"T205_PPC_MISMATCH\0"
    pages = [(1, code), (2, bytes(0xFFFC) + word(INITIAL[0])),
             (2, word(INITIAL[1])), (3, messages)]
    return build(BASE, ENTRY, pages, imports=imports)


def guest_run(log, mismatch):
    marker, status = ("MISMATCH", 1) if mismatch else ("PASS", 0)
    pattern = (
        GUEST_LOG + rf"\(DbgPrint\) T205_PPC_{marker}\s*$"
        + r"[\s\S]*?" + GUEST_LOG + rf"ExTerminateThread\({status:08X}\)\s*$"
        + r"[\s\S]*?" + GUEST_LOG
        + r"GuestScheduler: exited tid=([0-9A-Fa-f]{8}) 'Main XThread \("
        + r"([0-9A-Fa-f]{8})\)'"
    )
    result = re.search(pattern, log, re.MULTILINE)
    if not result or len({int(result[i], 16) for i in (1, 2, 3, 5)}) != 1:
        raise ValueError("missing same-thread guest marker, termination or scheduler exit")
    thread_id = int(result[4], 16)
    thread_handle = int(result[1], 16)
    creation = (
        rf"GuestScheduler: created tid={thread_id:08X} 'Main XThread "
        rf"\({thread_handle:08X}\)'[^\n]* entry={ENTRY:08X}(?:\s|$)"
    )
    started = re.search(creation, log[:result.start()], re.IGNORECASE)
    if not started:
        raise ValueError("missing guest creation and entry milestone")
    if len(re.findall(GUEST_LOG + r"\(DbgPrint\) T205_PPC_\w+\s*$", log, re.MULTILINE)) != 1:
        raise ValueError("duplicate or contradictory guest marker")
    return thread_id, thread_handle, started.end(), result.start()


def validate_checkpoints(log, mismatch):
    thread_id, thread_handle, _, _ = guest_run(log, mismatch)
    expected = ((0, 0), (INITIAL[0], 0), INITIAL, INITIAL, INITIAL,
                (FINAL[0], INITIAL[1]), FINAL)
    if mismatch:
        expected = expected[:2]
    rows = [tuple(int(value, 16) for value in match.groups()) for match in CHECKPOINT.finditer(log)]
    actual = [(tag, base & 0xFFFFFFFF, r5, r7) for handle, tag, base, r5, _, r7, _ in rows
              if handle == thread_handle]
    wanted = [(tag, DATA, *values) for tag, values in enumerate(expected, 1)]
    if actual != wanted or len(rows) != len(wanted):
        raise ValueError(f"guest register checkpoints differ: {actual!r}")
    return thread_id, thread_handle


def validate_accesses(events, mismatch):
    check_access_sequence(events, mismatch)
    replay_accesses(events, mismatch)


def check_access_sequence(events, mismatch):
    expected = ACCESSES[:2] if mismatch else ACCESSES
    if tuple(events) != expected:
        raise ValueError(f"scalar data events differ from the oracle: {events!r}")


def replay_accesses(events, mismatch):
    memory = {DATA: INITIAL[0], DATA + 4: INITIAL[1]}
    for event in events:
        if event.direction == "write":
            memory[event.address] = event.value
        elif memory[event.address] != event.value:
            raise ValueError("scalar read differs from replay")
    if tuple(memory.values()) != (INITIAL if mismatch else FINAL):
        raise ValueError("scalar replay has unexpected final memory")


def validate_receipt(receipt):
    if not isinstance(receipt, dict) or receipt.get("stop") != "main_guest_exit_logged":
        raise ValueError(f"missing complete main guest exit receipt: {receipt!r}")
    code = receipt.get("host_returncode")
    # The watcher sends SIGTERM after observing the main guest exit.
    if type(code) is not int or code not in (0, -15):
        raise ValueError(f"unexpected host exit or forced kill: {code!r}")


def validate_jit(log, mismatch, arch):
    events = check_jit_sequence(log, mismatch, arch)
    replay_accesses(events, mismatch)


def check_jit_sequence(log, mismatch, arch):
    thread_id, thread_handle, start, finish = guest_run(log, mismatch)
    last_pc = None
    pcs = []
    events = []
    target_pcs = {event.pc: event for event in ACCESSES}
    for row in TRACE.finditer(log):
        handle, line = row.groups()
        scalar = SCALAR32.fullmatch(line.strip())
        if int(handle, 16) != thread_handle:
            if scalar and int(scalar[2], 16) in target_pcs:
                raise ValueError(f"unexpected handle={handle} for {line.strip()}")
            continue
        in_window = start <= row.start() < finish
        instruction = PC.match(line)
        if instruction:
            last_pc = int(instruction[1], 16)
            if ENTRY <= last_pc <= END_PC or last_pc == MISMATCH_PC:
                if not in_window:
                    raise ValueError("probe instruction outside the guest window")
                pcs.append(last_pc)
            continue
        if scalar:
            operation, pc_text, tid_text, address_text, value_text = scalar.groups()
            pc, tid, address, value = (int(part, 16) for part in
                                       (pc_text, tid_text, address_text, value_text))
            # A corrupted address must not make a probe access disappear.
            # Ignore unrelated stack setup outside the probe's load/store PCs.
            target = target_pcs.get(pc)
            if target and address != target.address:
                raise ValueError(
                    f"scalar data events differ: {operation}32 pc={pc:08X} "
                    f"tid={tid:08X} handle={handle} ea={address:08X} "
                    f"expected={target.address:08X} value={value:08X}")
            if DATA <= address < DATA + 8:
                if not in_window or arch != "a64" or pc != last_pc or tid != thread_id:
                    raise ValueError("A64 scalar record disagrees with window, instruction or thread")
                direction = "read" if operation == "load" else "write"
                events.append(Access(pc, address, 4, direction, value))
            continue
        event = ACCESS.fullmatch(line.strip())
        if not event:
            continue
        read_value, read_width, read_address, write_width, write_address, write_value = event.groups()
        address = int(read_address or write_address, 16)
        width = int((read_width or write_width)[1:]) // 8
        if address >= DATA + 8 or address + width <= DATA:
            continue
        value = int(read_value or write_value, 16)
        if not in_window or arch == "a64":
            raise ValueError("target record outside window or missing explicit A64 identity")
        events.append(Access(last_pc, address, width, "read" if read_width else "write", value))
    stop = ENTRY + 52 if mismatch else END_PC + 4
    expected_pcs = list(range(ENTRY, stop, 4))
    if mismatch:
        expected_pcs.append(MISMATCH_PC)
    if pcs != expected_pcs:
        raise ValueError("instruction trace is missing, reordered or outside the expected window")
    check_access_sequence(events, mismatch)
    return events


def verify_oracle(image, mismatch):
    from unicorn import (
        UC_ARCH_PPC, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_MEM_READ,
        UC_MODE_BIG_ENDIAN, UC_MODE_PPC32, Uc,
    )
    from unicorn.ppc_const import UC_PPC_REG_1, UC_PPC_REG_5, UC_PPC_REG_7, UC_PPC_REG_PC

    header_size = struct.unpack_from(">I", image, 8)[0]
    body = image[header_size:]
    cpu = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
    cpu.mem_map(BASE, len(body))
    cpu.mem_write(BASE, body)
    cpu.mem_map(0x100000, 0x1000)
    cpu.reg_write(UC_PPC_REG_1, 0x100800)
    events = []

    def record(machine, kind, address, width, value, _):
        if address >= DATA + 8 or address + width <= DATA:
            return
        is_read = kind == UC_MEM_READ
        if is_read:
            value = int.from_bytes(machine.mem_read(address, width), "big")
        else:
            value %= 1 << (width * 8)
        pc = machine.reg_read(UC_PPC_REG_PC)
        events.append(Access(pc, address, width, "read" if is_read else "write", value))

    cpu.hook_add(UC_HOOK_MEM_READ, record)
    cpu.hook_add(UC_HOOK_MEM_WRITE, record)
    end = MISMATCH_PC if mismatch else END_PC
    cpu.emu_start(ENTRY, end, timeout=1_000_000, count=30)
    if cpu.reg_read(UC_PPC_REG_PC) != end:
        raise ValueError("PPC oracle did not reach the expected branch boundary")
    validate_accesses(events, mismatch)
    expected = INITIAL if mismatch else FINAL
    regs = (cpu.reg_read(UC_PPC_REG_5), cpu.reg_read(UC_PPC_REG_7))
    final = struct.unpack(">II", cpu.mem_read(DATA, 8))
    if final != expected or regs != expected:
        raise ValueError("PPC oracle final registers or memory differ")
    print(f"PASS PPC32 oracle: {len(events)} events, stop={end:08X}, memory={final[0]:08X}{final[1]:08X}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    subcommands = parser.add_subparsers(dest="command", required=True)
    generate = subcommands.add_parser("generate")
    generate.add_argument("source", type=Path)
    generate.add_argument("output", type=Path)
    verify = subcommands.add_parser("verify")
    verify.add_argument("log", type=Path)
    verify.add_argument("case", choices=("pass", "mismatch"))
    verify.add_argument("--receipt", type=Path)
    verify.add_argument("--jit", choices=("a64", "x64"))
    oracle = subcommands.add_parser("oracle")
    oracle.add_argument("image", type=Path)
    oracle.add_argument("case", choices=("pass", "mismatch"))
    subcommands.add_parser("pcs")
    args = parser.parse_args()
    if args.command == "pcs":
        print(",".join(f"{pc:#x}" for pc in CHECK_PCS))
    elif args.command == "oracle":
        verify_oracle(args.image.read_bytes(), args.case == "mismatch")
    elif args.command == "generate":
        args.output.mkdir(parents=True, exist_ok=True)
        for name in ("pass", "mismatch"):
            (args.output / f"{name}.xex").write_bytes(make_image(args.source.resolve(), name == "mismatch"))
    else:
        if args.receipt is not None:
            validate_receipt(json.loads(args.receipt.read_text(encoding="utf-8")))
        log = args.log.read_text(encoding="utf-8", errors="replace")
        mismatch = args.case == "mismatch"
        tid, handle = validate_checkpoints(log, mismatch)
        print(f"PASS {args.case}: guest tid={tid}, handle={handle:08X}, register checkpoints and exit")
        if args.jit:
            events = check_jit_sequence(log, mismatch, args.jit)
            print(f"VALIDATOR_{args.case}=PASS backend={args.jit} guest_exit={int(mismatch)} "
                  f"accesses={len(events)} writes={sum(e.direction == 'write' for e in events)}")
            replay_accesses(events, mismatch)
            print(f"REPLAY_{args.case}=PASS")


if __name__ == "__main__":
    main()
