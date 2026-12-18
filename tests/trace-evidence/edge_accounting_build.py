#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build a private A64 archive without touching the configured Ninja tree."""
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import shutil
import subprocess

from edge_relink import link_plan

ARCHIVE = 'obj/macOS/Release/libxenia-cpu-backend-a64.a'
SOURCE = 'src/xenia/cpu/backend/a64/a64_tracers.cc'
HERE = Path(__file__).resolve().parent
PATCH = HERE.parents[1] / 'patches/xenia-edge/t226-producer.patch'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def prepare(build, destination, store=None):
    edge = build.parent / 'edge-source'
    if subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=edge, text=True).strip() != (
            '218284ca4e14aa8a12989ea67441d4a8216eaf5e'):
        raise ValueError('unexpected Edge revision')
    commands = subprocess.check_output(
        ['ninja', '-f', 'build-Release.ninja', '-t', 'commands', 'xenia-app'],
        cwd=build, text=True).splitlines()
    compile_line, = [line for line in commands if line.endswith('/' + SOURCE)]
    archive_line, = [line for line in commands if 'a64_tracers.cc.o' in line and ' && ' in line]
    cc = shlex.split(compile_line)
    groups = [shlex.split(step) for step in archive_line.split(' && ')]
    ar, ranlib = groups[2:4]
    if (Path(cc[0]).name != 'clang++' or cc[cc.index('-arch')+1] != 'arm64'
            or '-DXE_OPTION_TRACE_INSTR=1' not in cc or '-DXE_OPTION_TRACE_DATA=1' not in cc
            or Path(ar[0]).name != 'ar' or ar[2] != ARCHIVE
            or Path(ranlib[0]).name != 'ranlib' or ranlib[-1] != ARCHIVE):
        raise ValueError('unexpected Ninja recipe')
    old = cc[cc.index('-o')+1]
    obj = destination / Path(old).name
    archive = destination / Path(ARCHIVE).name
    source = destination / SOURCE
    inputs = [edge / SOURCE, PATCH, HERE / 'edge_integrity.h', Path(__file__),
              build / 'CMakeFiles/impl-Release.ninja'] + [build / x for x in ar[3:] if x != old]
    if store:
        # Keep the verified T227 memory emitter, replacing only the tracer.
        memory, = [x for x in ar[3:] if x.endswith('/a64_seq_memory.cc.o')]
        obj227 = store/'a64_seq_memory.cc.o'
        lock227 = json.loads((store/'store.json').read_text())
        if digest(obj227) != lock227[str(obj227)]:
            raise ValueError('T227 object mismatch')
        ar[ar.index(memory)] = str(obj227)
        inputs.extend([obj227, store/'store.json'])
    hashes = {str(p): digest(p) for p in inputs}
    lock = destination / 'inputs.json'
    if lock.exists():
        previous = json.loads(lock.read_text())
        if previous != dict(inputs=hashes, archive=digest(archive)):
            raise ValueError('stale incremental archive')
        print('Reusing checked A64 archive')
        return
    source.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(edge / SOURCE, source)
    shutil.copyfile(HERE / 'edge_integrity.h', source.with_name('edge_integrity.h'))
    subprocess.run(['git', 'apply', str(PATCH)], cwd=destination, check=True)
    if 't226::capture' not in source.read_text():
        raise ValueError('producer patch missing')
    cc[-1] = str(source)
    for switch in ('-MT', '-MF', '-o'):
        cc[cc.index(switch)+1] = str(obj) + ('.d' if switch == '-MF' else '')
    ar[ar.index(old)] = str(obj)
    ar[2] = ranlib[-1] = str(archive)
    for command in [cc, ar, ranlib]:
        print(shlex.join(command), flush=True)
        subprocess.run(command, cwd=build, check=True)
    link, _, _ = link_plan(build, destination / 'plan.app')
    if link.count(ARCHIVE) != 1:
        raise ValueError('unexpected A64 link inputs')
    lock.write_text(json.dumps(dict(inputs=hashes, archive=digest(archive)), indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('build', type=Path)
    parser.add_argument('destination', type=Path)
    parser.add_argument('--store', type=Path)
    args = parser.parse_args()
    prepare(args.build.resolve(), args.destination.resolve(), args.store.resolve() if args.store else None)
