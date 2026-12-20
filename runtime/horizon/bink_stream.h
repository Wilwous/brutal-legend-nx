// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "bink_metadata.h"
#include "space.h"
#include <cstring>

namespace brutal::horizon::resources::bink {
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
