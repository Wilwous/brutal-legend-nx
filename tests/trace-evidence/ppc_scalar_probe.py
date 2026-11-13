#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 Wilwous
"""Check an original scalar PPC trace against a fixed independent oracle."""

from dataclasses import dataclass, replace
import struct

from unicorn import (
    UC_ARCH_PPC,
    UC_HOOK_MEM_READ,
    UC_HOOK_MEM_WRITE,
    UC_MEM_READ,
    UC_MODE_BIG_ENDIAN,
    UC_MODE_PPC32,
    UC_PROT_EXEC,
    UC_PROT_READ,
    UC_PROT_WRITE,
    Uc,
)
from unicorn.ppc_const import UC_PPC_REG_5, UC_PPC_REG_7, UC_PPC_REG_PC

ENTRY = 0x10000
FIRST_WORD = 0x2FFFC
SECOND_WORD = 0x30000
INITIAL = bytes.fromhex("11223344 aabbccdd")
FINAL = bytes.fromhex("55667788 99aabbcc")

PPC_WORDS = (
    0x3C800003,  # lis r4,3
    0x3884FFFC,  # addi r4,r4,-4
    0x80A40000,  # lwz r5,0(r4)
    0x80E40004,  # lwz r7,4(r4)
    0x3CC05566,  # lis r6,0x5566
    0x60C67788,  # ori r6,r6,0x7788
    0x90C40000,  # stw r6,0(r4)
    0x3D0099AA,  # lis r8,0x99aa
    0x6108BBCC,  # ori r8,r8,0xbbcc
    0x91040004,  # stw r8,4(r4)
    0x80A40000,  # lwz r5,0(r4)
    0x80E40004,  # lwz r7,4(r4)
)


@dataclass(frozen=True)
class Access:
    seq: int
    pc: int
    direction: str
    address: int
    data: bytes


EXPECTED = (
    Access(1, 0x10008, "read", 0x2FFFC, bytes.fromhex("11223344")),
    Access(2, 0x1000C, "read", 0x30000, bytes.fromhex("aabbccdd")),
    Access(3, 0x10018, "write", 0x2FFFC, bytes.fromhex("55667788")),
    Access(4, 0x10024, "write", 0x30000, bytes.fromhex("99aabbcc")),
    Access(5, 0x10028, "read", 0x2FFFC, bytes.fromhex("55667788")),
    Access(6, 0x1002C, "read", 0x30000, bytes.fromhex("99aabbcc")),
)


def collect():
    cpu = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
    code = struct.pack(f">{len(PPC_WORDS)}I", *PPC_WORDS)
    cpu.mem_map(ENTRY, 0x1000, UC_PROT_READ | UC_PROT_EXEC)
    cpu.mem_write(ENTRY, code)
    cpu.mem_map(0x2F000, 0x1000, UC_PROT_READ | UC_PROT_WRITE)
    cpu.mem_map(SECOND_WORD, 0x1000, UC_PROT_READ | UC_PROT_WRITE)
    cpu.mem_write(FIRST_WORD, INITIAL)
    events = []

    def record(machine, access, address, size, value, _):
        if access == UC_MEM_READ:
            direction = "read"
            # Reading backing bytes here records the pre-load snapshot.
            data = bytes(machine.mem_read(address, size))
        else:
            direction = "write"
            data = (value % (1 << (size * 8))).to_bytes(size, "big")
        pc = machine.reg_read(UC_PPC_REG_PC)
        events.append(Access(len(events) + 1, pc, direction, address, data))

    cpu.hook_add(UC_HOOK_MEM_READ, record)
    cpu.hook_add(UC_HOOK_MEM_WRITE, record)
    end = ENTRY + len(code)
    cpu.emu_start(ENTRY, end, timeout=1_000_000, count=len(PPC_WORDS))
    if cpu.reg_read(UC_PPC_REG_PC) != end:
        raise ValueError("guest program did not reach its end")
    if (cpu.reg_read(UC_PPC_REG_5), cpu.reg_read(UC_PPC_REG_7)) != (0x55667788, 0x99AABBCC):
        raise ValueError("guest registers disagree with the expected readback")
    return tuple(events), bytes(cpu.mem_read(FIRST_WORD, len(INITIAL)))


def check(events, final):
    if events != EXPECTED:
        raise ValueError(f"trace differs from scalar PPC oracle: {events!r}")
    replay = bytearray(INITIAL)
    for event in events:
        start = event.address - FIRST_WORD
        stop = start + len(event.data)
        if event.direction == "write":
            replay[start:stop] = event.data
        elif replay[start:stop] != event.data:
            raise ValueError("read disagrees with replay")
    if replay != final or final != FINAL:
        raise ValueError("replay disagrees with the final memory snapshot")


def main():
    first = collect()
    if collect() != first:
        raise SystemExit("FAIL: repeated runs disagree")
    events, final = first
    check(events, final)
    missing = (event for event in events if event.seq != 2)
    renumbered = tuple(replace(event, seq=index) for index, event in enumerate(missing, 1))
    try:
        check(renumbered, final)
    except ValueError:
        print("PASS: independent oracle rejected an omitted, renumbered read")
    else:
        raise SystemExit("FAIL: the oracle accepted an omitted read")
    for event in events:
        print(f"{event.seq} {event.pc:08x} {event.direction:5s} {event.address:08x} {event.data.hex()}")
    print(f"PASS: six scalar PPC32 events and replay, final bytes {final.hex()}")


if __name__ == "__main__":
    main()
