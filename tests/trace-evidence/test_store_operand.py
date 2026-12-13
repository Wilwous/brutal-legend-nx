#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare old/new emitter bodies on isolated RAM using the pinned Xbyak on Apple Silicon."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from edge_store_build import SOURCE, PATCH, original, check_words

# Use the actual store, address helpers and argument setup. Substitute a
# simple RAM mapping for the TLB, and stop at the CallNative boundary.
PREFIX = r"""
#include <cstdint>
#include <cstdio>
#include "xbyak_aarch64.h"
using namespace Xbyak_aarch64;
struct Op {
  bool is_constant;
  unsigned index;
  uint64_t bits;
  WReg reg() const { return WReg(index); }
  operator WReg() const { return reg(); }
  uint64_t constant() const { return bits; }
};
using I64Op = Op;
struct GuestAddress { const Op& base; const Op* displacement; };
namespace hir { struct Instr { unsigned flags; }; }
enum LoadStoreFlags { LOAD_STORE_BYTE_SWAP = 1 };
namespace xe { uint32_t byte_swap(uint32_t x) { return __builtin_bswap32(x); } }
void TraceMemoryStoreI32() {}
struct A64Emitter : CodeGenerator {
  using CodeGenerator::CodeGenerator;
  size_t after_store = 0;
  uint32_t trace_guest_pc() { return 0x82010048; }
  const XReg& GetMembaseReg() { return x21; }
  void CallNative(void*) {}
};
bool IsTracingData() { return true; }
"""
RAM = r"""
XReg ComputeTraceAddress(A64Emitter& e, const GuestAddress& addr) {
  MoveGuestAddressToW(e, e.w1, addr);
  e.mov(e.w0, e.w1);
  return e.x0;
}
template<class F> void EmitAccess(A64Emitter& e, const GuestAddress& addr, int, bool, F f) {
  auto i=ComputeTraceAddress(e,addr);
  f(ptr(e.x21,i));
  e.after_store=e.getSize();
}
void emit(A64Emitter& e,const hir::Instr* instr,const GuestAddress& addr,const Op& value) {
"""
MAIN = r"""
}
int main() {
  for (unsigned swap=0;swap<2;++swap) for (unsigned alias=0;alias<4;++alias)
  for (unsigned disp=0;disp<3;++disp) {
    alignas(64) uint32_t buf[256]{};
    A64Emitter e(sizeof(buf),buf);
    Op base{false,22,0}, off{disp==1,28,8};
    Op value{alias==3,alias==1?22u:alias==2?28u:23u,0x89ABCDEF};
    hir::Instr instr{swap};
    emit(e,&instr,{base,disp?&off:nullptr},value);
    std::printf("%u %u %u %zu ",swap,alias,disp,e.after_store);
    for(size_t i=0;i<e.getSize();++i) std::printf("%02X",unsigned(e.getCode()[i]));
    std::puts("");
  }
}
"""


def generator(source):
    def part(a, b):
        start = source.index(a)
        return source[start:source.index(b, start)]
    helpers = part('template <typename Op>\nstatic void MoveToW', 'static void* MmioAwareLoad32')
    scalar = part('template <typename T, typename SrcOp,', '// ===')
    body = part('static void EmitStoreI32', 'static void EmitStoreI64')
    store = body[body.index('  auto store ='):body.index('  if (cvars::')]
    tail = body[body.index('    store();'):body.rindex('  }')]
    return PREFIX + helpers + scalar + RAM + store + tail + MAIN


class Store(unittest.TestCase):
    def test_patch(self):
        delta = PATCH.read_text().splitlines()
        self.assertIn('+      MoveToW(e, e.w2, value);', delta)
        self.assertTrue(any(line.startswith('-      e.ldr(e.w2') for line in delta))

    def test_code_filter(self):
        words = [0xB8206AB1, 0x2A1603E2, 0x2A1703E1, 0xF2C00901, 0xF2F04021]
        check_words(0x82010048, words)
        for bad in (0xB8606AA2, 0x2A1603F6, 0xD61F0120, 0x5AC00842):
            with self.subTest(word=bad), self.assertRaises(ValueError):
                check_words(0x82010048, words[:2] + [bad] + words[2:])

    def execute(self, rows, old, work):
        # Assemble Xbyak's words into ordinary linked leaf functions. Between
        # STR and the trace suffix a test-only observer snapshots the test
        # cell and replaces it. The production emitter has no such observer.
        asm = ['.text']
        cpp = ['#include <cassert>', '#include <cstdint>']
        calls = ['int main() {']
        for n, row in enumerate(rows):
            *args, data = row.split()
            swap, alias, disp, cut = map(int,args)
            blob = bytes.fromhex(data)
            words = [w[0] for w in struct.iter_unpack('<I',blob)]
            index = cut//4
            self.assertEqual(words[index-1] & 0xFFFFFFE0, 0xB8206AA0)
            if old:
                self.assertEqual(words[index:].count(0xB8606AA2), 1)
            else:
                check_words(0x82010048, words[index-1:])
            base = 0xAAAAFFFF_FFFFFFFC if disp else 0xBBBBFFFF_00000008
            ea = 4 if disp else 8
            operand = [0xA1B2C3D4,base & 0xFFFFFFFF,8,0x89ABCDEF][alias]
            def bus(v):
                return int.from_bytes(v.to_bytes(4, 'big' if swap else 'little'), 'little')
            rival = 0xDEADBEEF
            name = f'probe{n}'
            asm += [f'.globl _{name}', '.p2align 2', f'_{name}:',
                    'stp x21,x22,[sp,#-32]!', 'stp x23,x28,[sp,#16]',
                    'mov x21,x0', 'mov x22,x1', 'mov w10,w2',
                    'mov w23,#0xc3d4', 'movk w23,#0xa1b2,lsl #16', 'mov w28,#8']
            asm.extend(f'.long 0x{v:08x}' for v in words[:index])
            asm += ['ldr w11,[x21,x0]', 'str w10,[x21,x0]']
            asm.extend(f'.long 0x{v:08x}' for v in words[index:])
            asm += ['stp x1,x2,[x3]', 'stp x11,x21,[x3,#16]',
                    'stp x22,x23,[x3,#32]', 'str x28,[x3,#48]',
                    'ldp x23,x28,[sp,#16]', 'ldp x21,x22,[sp],#32', 'ret']
            cpp.append(f'extern "C" void {name}(uint32_t*,uint64_t,uint32_t,uint64_t*);')
            calls.append(f"""{{
              uint32_t mem[4] = {{}};
              uint64_t out[7] = {{}};
              {name}(mem,{base}ULL,{bus(rival)}u,out);
              assert(out[0] == {0x82010048 << 32 | ea}ULL);
              assert(out[1] == {rival if old else operand}u);
              assert(out[2] == {bus(operand)}u && mem[{ea//4}] == {bus(rival)}u);
              assert(out[3] == uintptr_t(mem) && out[4] == {base}ULL);
              assert(out[5] == 0xA1B2C3D4u && out[6] == 8);
            }}""")
        assembly = work/'controls.s'
        driver = work/'driver.cc'
        assembly.write_text('\n'.join(asm)+'\n')
        driver.write_text('\n'.join(cpp + calls + ['}'])+'\n')
        exe = work/'control'
        subprocess.run(['c++','-std=c++17','-arch','arm64',assembly,driver,'-o',exe],check=True)
        subprocess.run([exe],check=True)

    @unittest.skipUnless(os.environ.get('T227_EDGE'), 'requires configured T225 Edge')
    def test_interleaving(self):
        edge = Path(os.environ['T227_EDGE'])
        lib = edge.parent/'build/obj/macOS/Release/libxbyak_aarch64.a'
        include = edge/'third_party/xbyak_aarch64/xbyak_aarch64'
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/SOURCE
            path.parent.mkdir(parents=True)
            path.write_bytes(original(edge))
            for old in (True, False):
                if not old:
                    subprocess.run(['git','apply',str(PATCH)],cwd=work,check=True)
                src = Path(work)/'emit.cc'
                src.write_text(generator(path.read_text()))
                exe = Path(work)/'emit'
                subprocess.run(['c++','-std=c++17','-arch','arm64','-I',include,src,lib,
                                '-o',exe],check=True)
                rows = subprocess.check_output([exe],text=True).splitlines()
                self.assertEqual(len(set(tuple(r.split()[:3]) for r in rows)),24)
                self.execute(rows, old, Path(work))
                for row in rows:
                    if os.environ.get('T227_WORDS'):
                        print(int(old),row)
                print(f'old={int(old)} A64 cases=24 reads_per_store={int(old)}')


if __name__ == '__main__':
    unittest.main()
