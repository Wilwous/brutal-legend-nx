// SPDX-License-Identifier: GPL-3.0-only
// One process, one synthetic XEX instance, two four-byte spans. Private output.
#pragma once
#include "xenia/memory.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace startup_probe {
constexpr uint32_t image = 0x82000000, entry = 0x82010000, first = 0x8202fffc;
inline bool relevant(uint32_t address, uint64_t size) {
  return address < first + 8 && uint64_t(address) + size > first;
}

// All state below is guarded by Edge's recursive heap critical region.
// This serializes observations and page table changes, not other guest stores.
struct Stream {
  const char* path = std::getenv("EDGE_STARTUP");
  const char* id = std::getenv("T226_WINDOW");
  FILE* file = nullptr;
  unsigned seq = 0;
  bool stopped = false;
  const void* owner = nullptr;
  xe::Memory* memory = nullptr;
  unsigned epoch = 0;

  void put(const char* tag, uint64_t a=0, uint64_t b=0, uint64_t c=0,
           uint64_t d=0, uint64_t e=0, uint64_t f=0) {
    if (!path || stopped) return;
    if (!file && id && std::strlen(id)==32) file = std::fopen(path,"wx");
    if (!file || seq >= 64 ||
        std::fprintf(file,"%s %u %s %u %llx %llx %llx %llx %llx %llx\n",
          id, ++seq, tag, epoch, static_cast<unsigned long long>(a),
          static_cast<unsigned long long>(b), static_cast<unsigned long long>(c),
          static_cast<unsigned long long>(d), static_cast<unsigned long long>(e),
          static_cast<unsigned long long>(f)) < 0 || std::fflush(file)) stopped=true;
  }
};
inline Stream stream;

inline void mapping(const char* op, uint32_t base, uint64_t size, uint32_t flags) {
  if (!stream.path || !relevant(base,size)) return;
  auto lock = xe::global_critical_region::AcquireDirect();
  if (stream.stopped) return;
  ++stream.epoch;
  stream.put(op,base,size,flags);
}

inline void module(const char* op, xe::Memory* m, const void* object,
                   uint32_t base, uint32_t size=0) {
  if (!stream.path || base!=image) return;
  auto lock = xe::global_critical_region::AcquireDirect();
  if (!stream.owner && size) {
    stream.owner=object;
    stream.memory=m;
  }
  stream.put(stream.owner==object && stream.memory==m ? op : "FOREIGN",base,size);
}

inline void thread(const char* phase, uint32_t tid, uint32_t start,
                   uint32_t pcr, uint32_t tls, uint32_t bytes) {
  if (!stream.path || start!=entry) return;
  auto lock = xe::global_critical_region::AcquireDirect();
  stream.put(phase,tid,start,pcr,tls,bytes);
}

inline void sample(xe::Memory* m, const char* phase, uint32_t tid,
                   uint32_t pc, uint64_t sp, uint64_t r13, unsigned ordinal) {
  if (!stream.path) return;
  auto lock = xe::global_critical_region::AcquireDirect();
  if (stream.stopped) return;
  stream.put(phase,tid,pc,sp,r13,ordinal,m==stream.memory && stream.owner);
  for (uint32_t a : {first,first+4}) {
    auto* heap=m->LookupHeap(a);
    xe::HeapAllocationInfo q{};
    if (!heap || !heap->QueryRegionInfo(a,&q,4)) {
      stream.put("UNKNOWN",a);
      continue;
    }
    stream.put("PAGE",a,heap->heap_base(),q.allocation_base,q.allocation_size,
               q.state,q.protect);
    if (!std::strcmp(phase,"ENTRY") && stream.memory==m && q.allocation_base==image &&
        (q.state & xe::kMemoryAllocationCommit) && (q.protect & xe::kMemoryProtectRead) &&
        uint64_t(a)+4 <= uint64_t(image)+q.allocation_size && q.region_size>=4) {
      auto* p=m->TranslateVirtual(a);
      uint8_t bytes[4];
      std::memcpy(bytes,p,4);
      stream.put("BYTES",a,(uint32_t(bytes[0])<<24)|(uint32_t(bytes[1])<<16)|
                           (uint32_t(bytes[2])<<8)|bytes[3]);
    }
  }
  if (!std::strcmp(phase,"STOP")) {
    stream.put("END",tid,pc,ordinal);
    stream.stopped=true;
    if (stream.file) std::fclose(stream.file);
  }
}
}  // namespace startup_probe
