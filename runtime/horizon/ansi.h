// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "space.h"
#include <cstring>
#include <optional>

namespace brutal::horizon::compatibility {
// Caller supplies a readable extent, never an unbounded host C string.
struct AnsiSource { Space::Handle owner; uint32_t address, extent; };

inline std::vector<std::byte> ansi_bytes(Space& s, AnsiSource a) {
  if (!a.address || !a.extent || a.extent > 65535)
    throw Error(Fault::bounds,"ANSI source extent");
  Space::Lease pin(s,a.owner);
  s.validate_owned_window(a.owner,a.address,a.extent,Access::read);
  if (!s.info(a.owner).read_only_sealed)
    throw Error(Fault::ownership,"ANSI source requires sealed backing");
  return s.read(a.address,a.extent);
}

// xboxkrnl 300. Keep the returned lease while using the borrowed pointer.
// The caller owns descriptor storage. No pointer is exported to a title.
[[nodiscard]] inline std::optional<Space::Lease> init_ansi_string(
    Space& s, Space::Handle output, uint32_t address, std::optional<AnsiSource> source) {
  if (!address || address%4) throw Error(Fault::argument,"ANSI destination alignment");
  Space::Lease destination(s,output);
  s.validate_owned_window(output,address,8,Access::write);
  std::optional<Space::Lease> pin;
  std::array<std::byte,8> wire{};
  if (source) {
    pin.emplace(s,source->owner);
    auto bytes=ansi_bytes(s,*source);
    auto end=std::find(bytes.begin(),bytes.end(),std::byte{});
    if (end==bytes.end()) throw Error(Fault::bounds,"unterminated ANSI source");
    uint32_t n=uint32_t(end-bytes.begin());
    wire[0]=std::byte(n>>8); wire[1]=std::byte(n&255);
    wire[2]=std::byte((n+1)>>8); wire[3]=std::byte((n+1)&255);
    for (unsigned i=0;i<4;i++) wire[4+i]=std::byte((source->address>>(24-8*i))&255);
  }
  s.write(address,wire);
  return pin;
}

// xboxkrnl 285, case-sensitive explicit lengths only. The SDK compares
// min(lengths) with strncmp, without a length tie-break. Only sign is portable.
inline int compare_string_n(Space& s, AnsiSource a, AnsiSource b, uint32_t insensitive) {
  if (insensitive || a.extent>=65535 || b.extent>=65535)
    throw Error(Fault::unsupported,"ANSI case folding or sentinel length");
  Space::Lease left(s,a.owner),right(s,b.owner);
  auto x=ansi_bytes(s,a),y=ansi_bytes(s,b);
  return std::strncmp(reinterpret_cast<const char*>(x.data()),
                      reinterpret_cast<const char*>(y.data()),std::min(x.size(),y.size()));
}
}
