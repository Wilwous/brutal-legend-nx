// SPDX-License-Identifier: GPL-3.0-only
// One synthetic main guest per process. Persist an exact, bounded pre-log copy.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace t226 {
struct Capture {
  const char* window = std::getenv("T226_WINDOW");
  const char* path = std::getenv("T226_RECEIPT");
  uint32_t thread = 0;
  unsigned count = 0;
  bool active = false;
  bool done = false;
  bool invalid = false;
  bool injected = false;
  char records[48][64]{};

  void append(uint32_t tid, char kind, uint32_t pc, uint32_t a, uint32_t b) {
    if (count >= 48 || tid != thread) {
      invalid = true;
      return;
    }
    std::snprintf(records[count], sizeof(records[0]), "%c %08X %08X %08X",
                  kind, pc, a, b);
    ++count;
  }

  // The disassembly string is the argument to TraceString, before IPRINT.
  bool instruction(uint32_t tid, const char* text) {
    if (!window || !path || done) return false;
    unsigned pc, opcode;
    if (std::sscanf(text, "%8x %8x", &pc, &opcode) != 2 ||
        std::strlen(text) < 17 || text[8] != ' ') return false;
    const bool begin = !active && pc == 0x82010000;
    if (begin) {
      active = true;
      thread = tid;
    }
    if (!active) return false;
    append(tid, 'I', pc, opcode, 0);
    if (pc == 0x82010068 || pc == 0x820100A4) {
      active = false;
      done = true;
      if (!invalid) persist();
    }
    return begin;
  }

  bool scalar(uint32_t tid, char kind, uint64_t location, uint32_t value) {
    if (!active) return false;
    const auto pc = static_cast<uint32_t>(location >> 32);
    append(tid, kind, pc, static_cast<uint32_t>(location), value);
    // Suppress only the stack store's log call, after accounting. The guest
    // store already executed. Neither target data nor guest state is changed.
    if (!invalid && !injected && kind == 'S' && pc == 0x82010000 &&
        std::getenv("T226_DROP_STACK")) {
      injected = true;
      return true;
    }
    return false;
  }

  void persist() const {
    // A partial write or failed close must not leave a valid final receipt.
    char tmp[1024];
    int n = std::snprintf(tmp, sizeof(tmp), "%s.part", path);
    if (n < 0 || static_cast<size_t>(n) >= sizeof(tmp)) return;
    auto* f = std::fopen(tmp, "wx");
    if (!f) return;
    std::fprintf(f, "BEGIN %s %08X\n", window, thread);
    for (unsigned i = 0; i < count; ++i) std::fprintf(f, "%s\n", records[i]);
    std::fprintf(f, "END %s %u %u\n", window, count, unsigned(injected));
    const bool ok = !std::ferror(f);
    if (std::fclose(f) == 0 && ok) std::rename(tmp, path);
  }
};
inline thread_local Capture capture;
}  // namespace t226
