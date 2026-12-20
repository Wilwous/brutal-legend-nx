// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "bink_metadata.h"
#include "native_image_plan.h"
#include <cstring>

namespace brutal::horizon::resources::bink {
// A detached prefix can fit the existing stream even when the movie cannot.
// Both expected values come from the same trusted external file receipt.
// Returns detached metadata only, never permission to read the absent payload.
inline Metadata inspect_prefix(Space& s,Space::Handle prefix,uint64_t physical_extent,
                               const native_image::Digest& expected) {
  if(prefix.size<header_size || prefix.size>max_prefix || prefix.size>65536)
    throw Error(Fault::bounds,"BIKi stream prefix extent");
  Space::Lease pin(s,prefix);
  const auto bytes=s.read(prefix.address,prefix.size);
  std::vector<uint8_t> snapshot(bytes.size());
  std::memcpy(snapshot.data(),bytes.data(),bytes.size());
  if(expected==native_image::Digest{} || native_image::digest(snapshot)!=expected)
    throw Error(Fault::argument,"BIKi detached prefix identity");
  return parse(snapshot,physical_extent);
}

// A complete, immutable standalone file after stream ownership transfer.
// Never accept a caller-supplied prefix length in place of its physical size.
class IndexedFile {
  Space& space_;
  const Space::Handle file_;
  Space::Lease pin_;
  Metadata index_;
 public:
  IndexedFile(const IndexedFile&)=delete;
  IndexedFile(Space& s,Space::Handle file):space_(s),file_(file),pin_(s,file) {
    if (!s.info(file).read_only_sealed)
      throw Error(Fault::ownership,"BIKi backing must be sealed");
    index_=inspect(file.size,[&](size_t offset,std::span<uint8_t> out){
      if(offset>file.size || out.size()>file.size-offset)
        throw Error(Fault::bounds,"BIKi metadata extent");
      auto bytes=s.read(file.address+uint32_t(offset),uint32_t(out.size()));
      std::memcpy(out.data(),bytes.data(),bytes.size());
      return bytes.size();
    });
  }
  const Metadata& metadata()const & {return index_;}
  const Metadata& metadata()const && =delete;
  // Opaque bytes only. No packet interpretation, decode or title mapping.
  std::vector<std::byte> chunk(size_t frame,uint32_t offset,uint32_t count)const {
    if(frame>=index_.frames.size())throw Error(Fault::bounds,"BIKi frame index");
    auto f=index_.frames[frame];
    if(!count || count>65536 || offset>=f.length || count>f.length-offset)
      throw Error(Fault::bounds,"BIKi frame chunk");
    return space_.read(file_.address+f.offset+offset,count);
  }
};
}
