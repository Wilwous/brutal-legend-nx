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
  const char* spec = std::getenv("T228_SPEC");
  uint32_t thread = 0, entry = 0, terminal = 0, limit = 0;

  Capture() {
    const char* digits = "0123456789abcdef";
    invalid = !path || !*path || !window || std::strlen(window) != 32 ||
              std::strspn(window, digits) != 32 || !spec ||
              std::strlen(spec) != 32 || std::strspn(spec, digits) != 32 ||
              std::sscanf(spec, "%8x%8x%8x%8x", &entry, &terminal,
                          &thread, &limit) != 4 ||
              !thread || !entry || terminal <= entry || ((entry | terminal) & 3) ||
              !limit || limit > 48;
  }
  unsigned count = 0;
  bool active = false;
  bool done = false;
  bool invalid = false;
  bool injected = false;
  char records[48][64]{};

  void fail(const char* reason) {
    active = false;
    invalid = true;
    persist(reason);
  }

  void append(uint32_t tid, char kind, uint32_t pc, uint32_t a, uint32_t b) {
    if (count >= limit || tid != thread) {
      fail(tid != thread ? "THREAD" : "OVERFLOW");
      return;
    }
    std::snprintf(records[count], sizeof(records[0]), "%c %08X %08X %08X",
                  kind, pc, a, b);
    ++count;
  }

  // The disassembly string is the argument to TraceString, before IPRINT.
  bool instruction(uint32_t tid, const char* text) {
    if (invalid || done) return false;
    if (tid != thread) {
      if (active) fail("THREAD");
      return false;
    }
    unsigned pc, opcode;
    if (std::sscanf(text, "%8x %8x", &pc, &opcode) != 2 ||
        std::strlen(text) < 17 || text[8] != ' ') return false;
    if (active && pc == entry) {
      fail("REPEATED_BEGIN");
      return false;
    }
    const bool begin = pc == entry;
    if (begin) {
      active = true;
    }
    if (!active) return false;
    append(tid, 'I', pc, opcode, 0);
    if (!invalid && pc == terminal) {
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

  void persist(const char* error = nullptr) const {
    // A partial write or failed close must not leave a valid final receipt.
    char tmp[1024];
    int n = std::snprintf(tmp, sizeof(tmp), "%s.part", path);
    if (n < 0 || static_cast<size_t>(n) >= sizeof(tmp)) return;
    auto* f = std::fopen(tmp, "wx");
    if (!f) return;
    std::fprintf(f, "BEGIN %s %08X %s\n", window, thread, spec);
    for (unsigned i = 0; i < count; ++i) std::fprintf(f, "%s\n", records[i]);
    if (error) std::fprintf(f, "ERROR %s %s %u\n", window, error, count);
    else std::fprintf(f, "END %s %u %u\n", window, count, unsigned(injected));
    const bool ok = !std::ferror(f);
    if (std::fclose(f) == 0 && ok) std::rename(tmp, path);
  }
};
inline thread_local Capture capture;
}  // namespace t226
