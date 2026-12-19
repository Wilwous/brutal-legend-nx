#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compile four private overrides from the pinned T225-patched source."""
import json
from pathlib import Path
import shlex
import shutil
import subprocess as sp
import sys

from edge_accounting_build import digest
from edge_store_build import original

HERE = Path(__file__).resolve().parent
SOURCES = ['memory.cc', 'kernel/xthread.cc', 'cpu/xex_module.cc',
           'cpu/backend/a64/a64_tracers.cc']


def build_objects(build, dest):
    edge = build.parent/'edge-source'
    if sp.check_output(['git', 'rev-parse', 'HEAD'], cwd=edge, text=True).strip() != (
            '218284ca4e14aa8a12989ea67441d4a8216eaf5e'):
        raise ValueError('Edge revision')
    original(edge)
    lines = sp.check_output(['ninja','-f','build-Release.ninja','-t','commands','xenia-app'],
                            text=True,cwd=build).splitlines()
    dest.mkdir(exist_ok=True)
    inputs = [build/'CMakeFiles/impl-Release.ninja',Path(__file__).resolve()]
    for f in SOURCES:
        rel = Path('src/xenia')/f
        src = edge/rel
        inputs.append(src)
        if f != SOURCES[-1] and sp.check_output(['git','show','HEAD:'+str(rel)],cwd=edge)!=src.read_bytes():
            raise ValueError('unexpected changes to '+f)
    for name in ['edge_startup.h','edge_integrity.h']:
        inputs.append(HERE/name)
    patches = [HERE.parents[1]/'patches/xenia-edge'/p for p in
               ['t226-producer.patch','t229-startup.patch']]
    inputs.extend(patches)
    hashes = {str(p):digest(p) for p in inputs}
    lock = dest/'objects.json'
    if lock.exists():
        record=json.loads(lock.read_text())
        if record['inputs']!=hashes or any(digest(Path(p))!=h for p,h in record['objects'].items()):
            raise ValueError('stale objects')
        print('Reused verified startup objects')
        return
    for f in SOURCES:
        rel = Path('src/xenia')/f
        (dest/rel).parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(edge/rel,dest/rel)
    for patch in patches:
        sp.run(['git','apply','--check',patch],cwd=dest,check=True)
        sp.run(['git','apply',patch],cwd=dest,check=True)
    objects={}
    for f in SOURCES:
        src=Path('src/xenia')/f
        line, = [l for l in lines if l.endswith('/'+str(src))]
        cc=shlex.split(line)
        if Path(cc[0]).name!='clang++' or cc[cc.index('-arch')+1]!='arm64' or cc[-1]!=str(edge/src):
            raise ValueError('unexpected compiler recipe')
        if f==SOURCES[-1] and not {'-DXE_OPTION_TRACE_INSTR=1','-DXE_OPTION_TRACE_DATA=1'}<=set(cc):
            raise ValueError('missing tracer defines')
        obj=dest/(src.name+'.o')
        cc[-1]=str(dest/src)
        cc[1:1]=['-I',str(HERE),'-I',str((edge/src).parent)]
        for flag in ('-MT','-MF','-o'):
            cc[cc.index(flag)+1]=str(obj)+('.d' if flag=='-MF' else '')
        if not obj.exists() or obj.stat().st_mtime < max(p.stat().st_mtime for p in inputs):
            print(shlex.join(cc),flush=True)
            sp.run(cc,cwd=build,check=True)
        objects[str(obj)]=digest(obj)
    lock.write_text(json.dumps(dict(inputs=hashes,objects=objects),indent=2))


if __name__=='__main__':
    build_objects(*(Path(p).resolve() for p in sys.argv[1:]))
