#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Isolated scalar store TU, reusing the checked T226 tracer and A64 archive."""
from pathlib import Path
import argparse
import hashlib
import json
import shlex
import shutil
import subprocess

from edge_accounting_build import ARCHIVE, digest, prepare

SOURCE = 'src/xenia/cpu/backend/a64/a64_seq_memory.cc'
PATCH = Path(__file__).resolve().parents[2]/'patches/xenia-edge/t227-store-operand.patch'
PREIMAGE = 'baa6789cbf0b473c2ccc501dd3938cc54be57c32c5ec67917867ae59ce5c2f7c'


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def original(edge):
    data = (edge/SOURCE).read_bytes()
    require(hashlib.sha256(data).hexdigest() == PREIMAGE, 'unexpected T225 store source')
    return data


# Emitter-side test observer only. No injected guest instructions or calls.
# Record STR and the argument setup immediately before CallNative.
OBSERVER = r"""
      const auto pc = e.trace_guest_pc();
      if (pc == 0x82010000 || pc == 0x82010048 || pc == 0x82010050) {
        const auto* code = e.getCode();
        if (trace_start >= 4 && e.getSize() > trace_start) {
          char buf[512];
          int n = std::snprintf(buf, sizeof(buf), "T227_CODE %08X ", unsigned(pc));
          for (size_t i = trace_start - 4; i < e.getSize() && n < 508; ++i) {
            n += std::snprintf(buf + n, sizeof(buf) - n, "%02X", unsigned(code[i]));
          }
          std::fprintf(stderr, "%s\n", buf);
          std::fflush(stderr);
        }
      }
"""


def instrument(path):
    s = path.read_text()
    i = s.index('    store();\n    if (IsTracingData()) {', s.index('static void EmitStoreI32'))
    j = s.index('      e.CallNative(reinterpret_cast<void*>(TraceMemoryStoreI32));', i)
    core = s[i:j]
    require('MoveToW(e, e.w2, value);' in core and 'e.ldr(' not in core, 'store patch missing')
    core = core.replace('if (IsTracingData()) {', 'if (IsTracingData()) {\n      const auto trace_start = e.getSize();')
    path.write_text('#include <cstdio>\n' + s[:i] + core + OBSERVER + s[j:])


def check_words(pc, words):
    require(5 <= len(words) <= 24, 'incomplete STR/argument block')
    require(words[0] & 0xFFE00C00 == 0xB8200800, 'expected register-offset STR W')
    require((words[0] >> 5) & 31 in (16, 21), 'unexpected host base')
    require(words[-2:] == [0xF2C00001 | ((pc & 65535) << 5),
                           0xF2E00001 | ((pc >> 16) << 5)], 'wrong PC in x1')
    written = set()
    for word in words[1:-2]:
        dst = word & 31
        wide = word & 0x7F800000 in (0x12800000, 0x52800000, 0x72800000)
        immediate = word & 0x7F8003E0 == 0x320003E0
        move = word & 0x7FE0FFE0 == 0x2A0003E0
        add = word & 0xFFE0FC00 == 0x0B000000 and dst == 1
        require(dst in (0, 1, 2) and (wide or immediate or move or add),
                f'unexpected argument instruction {word:08X}')
        if move:
            require(22 <= (word >> 16) & 31 <= 28, 'non-allocated argument source')
        written.add(dst)
    require({1, 2} <= written, 'missing EA or operand')


def verify(run):
    for case in ('pass', 'mismatch', 'loss'):
        seen = set()
        for row in (run/case/'stdout.log').read_text(errors='replace').splitlines():
            if 'T227_CODE ' not in row:
                continue
            address, data = row.split('T227_CODE ', 1)[1].split()
            pc = int(address, 16)
            raw = bytes.fromhex(data)
            require(len(raw) % 4 == 0, 'incomplete A64 word')
            words = [int.from_bytes(raw[i:i+4], 'little') for i in range(0,len(raw),4)]
            check_words(pc, words)
            seen.add(pc)
            print(case, address, ' '.join(f'{v:08X}' for v in words))
        required = {0x82010000}
        if case != 'mismatch':
            required.update((0x82010048, 0x82010050))
        require(required <= seen, f'{case} missing emitted stores {required-seen}')
    print('MACHINE_CODE=PASS STR through argument setup')


def build_one(build, previous, dest):
    require((previous/'inputs.json').is_file(), 'missing T226 lock')
    prepare(build, previous)
    edge = build.parent/'edge-source'
    dest.mkdir()
    source = dest/SOURCE
    source.parent.mkdir(parents=True)
    source.write_bytes(original(edge))
    subprocess.run(['git', 'apply', str(PATCH)], cwd=dest, check=True)
    instrument(source)
    lines = subprocess.check_output(['ninja','-f','build-Release.ninja','-t','commands','xenia-app'],
                                    cwd=build, text=True).splitlines()
    line, = [s for s in lines if s.endswith('/'+SOURCE)]
    cc = shlex.split(line)
    old = cc[cc.index('-o')+1]
    require(Path(cc[0]).name == 'clang++' and cc[cc.index('-arch')+1] == 'arm64'
            and Path(cc[-1]).resolve() == (edge/SOURCE).resolve()
            and Path(old).name == 'a64_seq_memory.cc.o', 'wrong source or compiler')
    obj = dest/Path(old).name
    cc[-1] = str(source)
    for switch in ('-MT','-MF','-o'):
        cc[cc.index(switch)+1] = str(obj) + ('.d' if switch == '-MF' else '')
    archive = dest/Path(ARCHIVE).name
    shutil.copyfile(previous/archive.name, archive)

    def members():
        return subprocess.check_output(['xcrun','ar','-t',str(archive)], text=True).splitlines()
    prior = members()
    require(prior.count(obj.name) == 1 and prior.count('a64_tracers.cc.o') == 1, 'archive members')
    for cmd in (cc, ['xcrun','ar','-r',str(archive),str(obj)], ['xcrun','ranlib',str(archive)]):
        print(shlex.join(cmd), flush=True)
        subprocess.run(cmd, check=True, cwd=build)
    require(sorted(members()) == sorted(prior), 'member set changed')
    for member in [obj, previous/'a64_tracers.cc.o']:
        data = subprocess.check_output(['xcrun','ar','-p',str(archive),member.name])
        require(data == member.read_bytes(), f'archive mismatch {member.name}')
    paths = [source, obj, previous/'inputs.json', archive, PATCH, Path(__file__),
             build/'CMakeFiles/impl-Release.ninja', edge/SOURCE]
    (dest/'store.json').write_text(json.dumps({str(p):digest(p) for p in paths},indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--verify', type=Path)
    parser.add_argument('--build', type=Path, nargs=3)
    args = parser.parse_args()
    if args.verify:
        verify(args.verify)
    elif args.build:
        build_one(*(x.resolve() for x in args.build))
    else:
        parser.error('specify --verify RUN or --build BUILD T226_OBJECTS NEW_DIR')
