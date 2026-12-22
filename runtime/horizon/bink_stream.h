// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "bink_metadata.h"
#include "native_image_plan.h"
#include "resource_stream.h"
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

// Only use a caller-verified metadata prefix and independent chunk digest.
// The Stream binds the requested source extent to the actual held file.
inline Stream::Token begin_frame_chunk(Stream& stream,std::string path,const Metadata& index,
                                      size_t frame,uint32_t offset,uint32_t count,
                                      const native_image::Digest& digest){
  if(frame>=index.frames.size())throw Error(Fault::bounds,"BIKi frame index");
  const auto f=index.frames[frame];
  if(!count||offset>=f.length||count>f.length-offset||
     f.offset<index.layout.prefix_size||uint64_t(f.offset)+f.length>index.layout.extent)
    throw Error(Fault::bounds,"BIKi file frame chunk");
  return stream.begin_range({std::move(path),count,digest},
                            {uint64_t(f.offset)+offset,index.layout.extent,{},true});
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
  IndexedFile(Space& s,Space::Handle file,const native_image::Digest& expected):space_(s),file_(file),pin_(s,file) {
    if (!s.info(file).read_only_sealed)
      throw Error(Fault::ownership,"BIKi backing must be sealed");
    // A caller can regain write permission between Stream::take and seal.
    // Bind the entire sealed allocation, including bytes outside the index.
    if(file.size<header_size || file.size>65536)
      throw Error(Fault::bounds,"BIKi whole-file stream budget");
    auto data=s.read(file.address,file.size);
    std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(data.data()),data.size());
    if(expected==native_image::Digest{} || native_image::digest(bytes)!=expected)
      throw Error(Fault::argument,"BIKi sealed file identity");
    auto layout=header(bytes,file.size);
    index_=parse(bytes.first(layout.prefix_size),file.size);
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
