// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "archive_index.h"
#include "dfpf_inflate.h"

namespace brutal::horizon::resources {
// Narrow, independently receipted, length-prefixed text frames only.
// The trusted caller supplies the source pair, selected metadata identities
// and a separately observed physical interval. Never infer a digest from I/O.
class DfpfFrame {
 public:
  struct Receipt {
    std::string stem,name;
    uint64_t header_size,payload_size;
    uint32_t ordinal;
    uint64_t offset;
    uint32_t length;
    Digest header88,record16,frame;
  };
  struct Compressed { Receipt stored;uint32_t logical;Digest decoded; };
 private:
  friend class FrameWindow;
  static void need(bool ok,Fault fault=Fault::argument){
    if(!ok)throw Error(fault,"DFPF frame contract");
  }
  static uint32_t be(std::span<const std::byte> bytes,size_t i){
    need(i<=bytes.size()&&bytes.size()-i>=4,Fault::bounds);
    uint32_t v=0;
    for(unsigned j=0;j<4;++j)v=(v<<8)|std::to_integer<uint32_t>(bytes[i+j]);
    return v;
  }
  // Inspect the frozen job only after its complete digest matches. Metadata
  // is retired internally. Only a validated payload is transferred to caller.
  static std::vector<std::byte> inspect(Stream& s,Stream::Token t){
    while(!s.step(t).ready){}
    try{
      auto h=s.owned(t).job->output;
      return s.space_.read(h.address,h.size);
    }catch(...){s.cancel(t);throw;}
  }
  static Stream::Token begin(Stream& s,const Receipt& r,uint32_t logical,bool compressed){
    need(!r.stem.empty()&&r.stem.size()<=237&&r.name.size()>=8&&r.name.size()<=240);
    need(r.name.find('/')!=std::string::npos&&r.name.find('\0')==std::string::npos);
    need(r.length>=8&&r.length<=4096&&r.offset<=r.payload_size&&
         r.length<=r.payload_size-r.offset,Fault::bounds);
    const auto path="demo:/"+r.stem;
    need(s.alive_,Fault::stale);
    // Four small reads consume four pages in the monotonic arena. Keep
    // them out of the caller's address space, using the same held files.
    Space scratch(4*foundation::Memory::page_size);
    Stream reader(s.service_,scratch,4096);
    auto metadata=[&](uint64_t off,uint32_t n,Digest digest){
      need(off<=r.header_size&&n<=r.header_size-off,Fault::bounds);
      need(digest!=Digest{});
      auto t=reader.begin_range({path+".~h",n,digest},{off,r.header_size,{},true});
      auto bytes=inspect(reader,t);
      reader.cancel(t);
      return bytes;
    };
    auto h=metadata(0,88,r.header88);
    auto u=[&](size_t i){return uint64_t(be(h,i));};
    need(u(0)==0x64667066&&u(12)==2048);
    need(u(4)==0x02000001||u(4)==0x02010001,Fault::unsupported);
    const uint64_t alignment=u(4)==0x02000001?2048:4;
    need(u(8)==0&&u(16)==0&&u(48)==0&&u(56)==0&&u(64)==0&&u(72)==0);
    need(r.ordinal<u(32)&&u(60)>=2048&&u(60)+16*u(32)==u(20)&&
         ((u(20)+u(28)+3)&~uint64_t(3))==u(68)&&u(68)+2*u(32)==u(76)&&
         u(76)+16*u(80)==r.header_size,Fault::bounds);
    need(u(52)<=r.payload_size&&r.offset+r.length<=u(52)&&
         r.offset%alignment==0,Fault::bounds);
    const uint64_t ordinal=r.ordinal;
    auto row=metadata(u(60)+16*ordinal,16,r.record16);
    const auto tag=be(row,12)&2047;
    if(compressed){
      need(alignment==4&&(tag==0x14||tag==0x24),Fault::unsupported);
      need(logical>r.length&&logical<=detail::FrameInflate::max_output,Fault::bounds);
    }else need(tag==2||tag==0x82||tag==0x172,Fault::unsupported);
    need(be(row,0)==logical*512&&be(row,4)==r.length*2&&
         (be(row,8)&7)==1&&(be(row,8)>>3)==r.offset);
    const uint64_t name=be(row,12)>>11;
    need(name>0&&name+r.name.size()<u(28),Fault::bounds);
    std::vector<uint8_t> expected{0};
    expected.insert(expected.end(),r.name.begin(),r.name.end());
    expected.push_back(0);
    metadata(u(20)+name-1,uint32_t(expected.size()),native_image::digest(expected));
    metadata(u(68)+2*ordinal,2,native_image::digest(std::array<uint8_t,2>{}));
    ArchiveIndex index(s,{{1,path+".~p",r.payload_size}},
                       {{1,1,r.offset,r.length,{{0,r.length,r.frame}}}});
    return index.begin_at(1,0,r.length).token;
  }
 public:
  static Space::Handle read(Stream& s,const Receipt& r){
    auto t=begin(s,r,r.length,false);
    auto bytes=inspect(s,t);
    try{
      std::string_view body(reinterpret_cast<const char*>(bytes.data()+4),bytes.size()-4);
      need(be(bytes,0)==r.length-4&&body.front()=='1'&&body.ends_with(std::string_view("}\0",2))&&
           body.find('\0')==body.size()-1&&body.find('{')!=body.npos);
      const auto key="@"+r.name;
      need(body.find(key+";")!=body.npos||body.find(key+"_")!=body.npos);
      return s.take(t);
    }catch(...){s.cancel(t);throw;}
  }
};

// Serialized single-result window. Service outlives the window. No borrowed
// address or raw Space escapes. Each operation gets a distinct Space owner,
// so even an identical address and allocation id cannot revive an old handle.
class FrameWindow {
  Service& service_;
  std::unique_ptr<Space> result_;
  static void poll(const std::atomic_bool& stop){
    if(stop.load())throw Error(Fault::stale,"frame cancelled");
  }
  void available()const{
    if(result_)throw Error(Fault::ownership,"release the current frame first");
  }
  Space& current()const{
    if(!result_)throw Error(Fault::stale,"no active frame");
    return *result_;
  }
 public:
  explicit FrameWindow(Service& service):service_(service){}
  FrameWindow(const FrameWindow&)=delete;
  FrameWindow& operator=(const FrameWindow&)=delete;
  bool live()const{return bool(result_);}
  Space::Handle load(const DfpfFrame::Receipt& receipt){
    available();
    auto space=std::make_unique<Space>(4096);
    Stream reader(service_,*space,4096);
    auto h=DfpfFrame::read(reader,receipt);
    result_=std::move(space);
    return h;
  }
  Space::Handle load(const DfpfFrame::Compressed& r,const std::atomic_bool& stop){
    available();poll(stop);
    if(r.decoded==Digest{})throw Error(Fault::argument,"missing decoded frame identity");
    Space scratch(4096);
    Stream reader(service_,scratch,4096);
    auto token=DfpfFrame::begin(reader,r.stored,r.logical,true);
    auto input=DfpfFrame::inspect(reader,token);
    reader.cancel(token);
    auto out=detail::FrameInflate::decode(input,r.logical,stop);
    auto bytes=std::as_bytes(std::span(out));
    if(native_image::digest(out)!=r.decoded||DfpfFrame::be(bytes,0)!=out.size()-4||
       out[4]!='1'||out[out.size()-2]!='}'||out.back()!=0||
       std::find(out.begin()+4,out.end()-1,0)!=out.end()-1||
       std::find(out.begin()+4,out.end()-1,'{')==out.end()-1)
      throw Error(Fault::argument,"decoded frame verification");
    poll(stop);
    auto space=std::make_unique<Space>(detail::FrameInflate::max_output);
    auto h=space->allocate(r.logical);
    space->write(h.address,bytes);
    space->seal_read_only(h);
    poll(stop);
    result_=std::move(space);
    return h;
  }
  std::vector<std::byte> read(Space::Handle h,uint32_t offset,uint32_t count)const{
    if(!count||offset>=h.size||count>h.size-offset)throw Error(Fault::bounds,"frame slice");
    auto& space=current();
    space.validate_owned_window(h,h.address+offset,count,Access::read);
    return space.read(h.address+offset,count);
  }
  void release(Space::Handle h){
    current().release(h);
    result_.reset();
  }
};
}
