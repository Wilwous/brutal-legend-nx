// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "resource_stream.h"
namespace brutal::horizon::resources {
// Trusted, independently produced descriptors only. No format parser or
// digest derivation from admitted input. Stream must outlive the index.
// Entries within a source may not overlap, including exact aliases.
// Each published allocation represents exactly one independently verified
// chunk; previously delivered chunks are not revoked by a later failure.
class ArchiveIndex {
 public:
  static constexpr size_t max_entries=128,max_chunks=1024;
  struct Source {uint32_t id;std::string path;uint64_t extent;};
  struct Chunk {uint64_t offset;uint32_t length;Digest sha256;};
  struct Entry {uint32_t id,source;uint64_t offset,length;std::vector<Chunk> chunks;};
  struct Read {Stream::Token token;uint64_t chunk_offset;uint32_t chunk_length,skip,count;};
 private:
  Stream& stream_;
  const std::vector<Source> sources_;
  const std::vector<Entry> entries_;
  static void need(bool ok,Fault f,const char* why){if(!ok)throw Error(f,why);}
  const Source& source(uint32_t id)const {
    for(const auto& s:sources_)if(s.id==id)return s;
    throw Error(Fault::argument,"unknown archive source");
  }
  const Entry& entry(uint32_t id)const {
    for(const auto& e:entries_)if(e.id==id)return e;
    throw Error(Fault::argument,"unknown archive entry");
  }
 public:
  ArchiveIndex(Stream& stream,std::vector<Source> sources,std::vector<Entry> entries)
    :stream_(stream),sources_(std::move(sources)),entries_(std::move(entries)){
    need(!sources_.empty()&&sources_.size()<=Service::max_files&&!entries_.empty()&&entries_.size()<=max_entries,
         Fault::bounds,"archive descriptor budget");
    for(size_t i=0;i<sources_.size();++i){
      const auto& s=sources_[i];
      need(s.id&&s.extent&&s.path.size()<=246,Fault::argument,"archive source descriptor");
      for(size_t j=0;j<i;++j)need(s.id!=sources_[j].id&&s.path!=sources_[j].path,Fault::argument,"duplicate archive source");
    }
    size_t total=0;
    for(size_t i=0;i<entries_.size();++i){
      const auto& e=entries_[i];const auto& s=source(e.source);
      need(e.id&&e.length&&e.offset<=s.extent&&e.length<=s.extent-e.offset,Fault::bounds,"archive entry extent");
      need(!e.chunks.empty()&&e.chunks.size()<=max_chunks-total,Fault::bounds,"archive chunk budget");total+=e.chunks.size();
      uint64_t covered=0;
      for(const auto& c:e.chunks){
        need(c.offset==covered&&c.length&&c.length<=Service::max_file&&c.length<=e.length-covered,Fault::bounds,"archive chunk coverage");
        need(c.sha256!=Digest{},Fault::argument,"archive missing trusted digest");covered+=c.length;
      }
      need(covered==e.length,Fault::bounds,"archive incomplete coverage");
      for(size_t j=0;j<i;++j){
        const auto& p=entries_[j];
        need(e.id!=p.id,Fault::argument,"duplicate archive entry");
        need(e.source!=p.source||e.offset>=p.offset+p.length||p.offset>=e.offset+e.length,Fault::argument,"overlapping archive entries");
      }
    }
    for(const auto& s:sources_)stream_.validate_file_source(s.path,s.extent);
  }
  ArchiveIndex(const ArchiveIndex&)=delete;
  ArchiveIndex& operator=(const ArchiveIndex&)=delete;
  uint64_t size(uint32_t id)const{return entry(id).length;}
  // Synchronous metadata only. Never return a partial prefix on failure.
  template<size_t N> std::array<std::byte,N> prefix(uint32_t id){
    static_assert(N>0&&N<=4096);
    need(size(id)>=N,Fault::bounds,"archive short prefix");
    std::array<std::byte,N> bytes{};
    for(size_t pos=0;pos<N;){
      auto r=begin_at(id,pos,N-pos);
      while(!stream_.step(r.token).ready){}
      auto h=stream_.take(r.token);
      auto& space=stream_.space_;
      try{
        auto part=space.read(h.address+r.skip,r.count);
        std::copy(part.begin(),part.end(),bytes.begin()+pos);
      }catch(...){space.release(h);throw;}
      space.release(h);
      pos+=r.count;
    }
    return bytes;
  }
  // Returns the complete verified chunk covering offset. The caller consumes
  // only [skip,skip+count) and releases the allocation before proceeding.
  // count may end at a chunk boundary; resume at offset+count.
  Read begin_at(uint32_t id,uint64_t offset,uint64_t count){
    const auto& e=entry(id);const auto& s=source(e.source);
    need(count&&offset<e.length&&count<=e.length-offset,Fault::bounds,"archive read extent");
    for(const auto& c:e.chunks)if(offset>=c.offset&&offset-c.offset<c.length){
      auto skip=uint32_t(offset-c.offset);
      auto token=stream_.begin_range({s.path,c.length,c.sha256},{e.offset+c.offset,s.extent,{},true});
      return {token,c.offset,c.length,skip,uint32_t(std::min<uint64_t>(count,c.length-skip))};
    }
    throw Error(Fault::bounds,"archive chunk not covered");
  }
};
}
