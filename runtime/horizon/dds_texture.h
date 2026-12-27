// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "archive_index.h"

namespace brutal::horizon::resources {
// Strict legacy DDS subset, tightly packed 2D DXT1 (BC1) only.
// Archive and its stream must outlive this view. No title format implied.
class DdsTexture {
 public:
  struct Level {uint32_t width,height,row_bytes,bytes;uint64_t offset;};
  static constexpr uint32_t block_bytes=8,max_dimension=8192;
 private:
  ArchiveIndex& archive_;
  const uint32_t entry_;
  std::array<Level,14> levels_{};
  uint32_t count_{};
 public:
  explicit DdsTexture(ArchiveIndex& archive,uint32_t entry)
      :archive_(archive),entry_(entry){
    const auto header=archive.prefix<128>(entry);
    auto le=[&](size_t offset){
      uint32_t value=0;
      for(unsigned i=0;i<4;++i)
        value|=std::to_integer<uint32_t>(header[offset+i])<<(8*i);
      return value;
    };
    if(le(0)!=0x20534444 || le(4)!=124 || le(76)!=32)
      throw Error(Fault::argument,"DDS signature or header size");
    if(le(80)!=4 || le(84)!=0x31545844 || le(24) || le(112))
      throw Error(Fault::unsupported,"DDS requires 2D DXT1");
    for(size_t i=32;i<128;i+=4){
      if((i<76 || (i>=88&&i<108) || i>=116) && le(i))
        throw Error(Fault::unsupported,"DDS noncanonical fields");
    }
    // CAPS | HEIGHT | WIDTH | PIXELFORMAT | LINEARSIZE, optional MIPMAPCOUNT.
    const bool chain=le(8)==0xa1007;
    if((!chain&&le(8)!=0x81007) || le(108)!=(chain?0x401008u:0x1000u))
      throw Error(Fault::argument,"DDS flags or caps");
    uint32_t w=le(16),h=le(12);
    if(!w||!h||w>max_dimension||h>max_dimension)
      throw Error(Fault::bounds,"DDS dimensions");
    count_=chain?le(28):1;
    if((!chain&&le(28)>1)||(chain&&count_<2)||count_>uint32_t(std::bit_width(std::max(w,h))))
      throw Error(Fault::bounds,"DDS mip count");
    uint64_t cursor=128;
    for(uint32_t i=0;i<count_;++i){
      // Dimension cap bounds each pitch to 16384 and level to 32 MiB.
      const auto pitch=((w+3)/4)*block_bytes;
      const auto bytes=pitch*((h+3)/4);
      levels_[i]={w,h,pitch,bytes,cursor};
      cursor+=bytes;
      w=std::max(1u,w/2);h=std::max(1u,h/2);
    }
    if(le(20)!=levels_[0].bytes || cursor!=archive.size(entry))
      throw Error(Fault::bounds,"DDS linear size or physical extent");
  }
  uint32_t count()const{return count_;}
  Level level(uint32_t i)const{
    if(i>=count_)throw Error(Fault::bounds,"DDS mip index");
    return levels_[i];
  }
  // Resume at offset + returned count. Consume only the verified slice,
  // then release the whole allocation before requesting the next chunk.
  ArchiveIndex::Read begin(uint32_t i,uint32_t offset,uint32_t count){
    const auto mip=level(i);
    if(!count||offset>=mip.bytes||count>mip.bytes-offset)
      throw Error(Fault::bounds,"DDS mip range");
    return archive_.begin_at(entry_,mip.offset+offset,count);
  }
};
}
