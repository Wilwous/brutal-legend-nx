#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Generate authored bytes and independent hashlib receipts before admission.
import hashlib
import pathlib
import struct
import sys
root=pathlib.Path(sys.argv[1]); resources=root/'romfs'/'resources'; resources.mkdir(parents=True)
data=bytes((i*7+(i>>10))%256 for i in range(131072))
movie=bytearray(131072)
words=[0x694b4942,131064,3,131072-142,3,640,360,30000,1001,0,2,0x20000,0x10000,0x3000bb80,0x1000ac44,17,23,85,104,143,131072]
struct.pack_into('<21I',movie,0,*words)
(resources/'ordinary.bin').write_bytes(data); (resources/'movie.bik').write_bytes(movie)
values=[data[65535:69636],data[100000:104096],movie[:84],movie[-4:]]
(root/'receipts.h').write_text('#pragma once\n#include <array>\n#include <cstdint>\n'+''.join('inline constexpr std::array<uint8_t,32> receipt%d={%s};\n'%(i,','.join(str(b) for b in hashlib.sha256(v).digest())) for i,v in enumerate(values)))
