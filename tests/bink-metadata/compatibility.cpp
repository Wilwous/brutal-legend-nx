// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#include "runtime/horizon/ansi.h"
#include "runtime/horizon/dds_texture.h"
#include "tests/platform-v2/dfpf_fixture.h"
#include "runtime/horizon/bink_stream.h"
#include "fixture.h"
#include <cstdio>

namespace h=brutal::horizon;
namespace c=h::compatibility;
using h::Space;
using h::resources::bink::IndexedFile;
static unsigned checks,refusals;
static void check(bool ok) {
  if(!ok) throw std::runtime_error("compatibility check failed");
  ++checks;
}
static void reject(h::Fault fault,auto f) {
  try { f(); } catch(const h::Error& e) {
    if(e.fault!=fault) throw;
    ++refusals; return;
  }
  throw std::runtime_error("missing refusal");
}
int main(int argc,char** argv){
  // Optional synthetic-only link probe keeps the real ROMFS/seek path in the
  // compatibility ELF. No packaged fixture or target execution is implied.
  if(argc==2&&std::string_view(argv[1])=="--packed-probe"){
#ifdef __SWITCH__
    PackedFixture fixture;
    h::resources::Service service("romfs:/resources",fixture.files());
    h::resources::FrameWindow window(service);
    std::atomic_bool stop{false};
    auto h=window.load(fixture.compressed(),stop);
    auto bytes=window.read(h,0,4);
    window.release(h);service.shutdown();
    return bytes.size()!=4||service.file_stats().open_files!=0;
#else
    return 2;
#endif
  }
  if(argc==2&&std::string_view(argv[1])=="--frame-probe"){
#ifdef __SWITCH__
    FrameFixture fixture(true);
    h::resources::Service service("romfs:/resources",fixture.files());
    Space space(16384);
    h::resources::Stream stream(service,space);
    auto result=h::resources::DfpfFrame::read(stream,fixture.receipt());
    space.release(result);stream.shutdown();service.shutdown();
    return service.file_stats().open_files!=0;
#else
    return 2;
#endif
  }
  if(argc==2&&std::string_view(argv[1])=="--file-probe"){
#ifdef __SWITCH__
    namespace r=h::resources;
    const std::array<r::Manifest,1> files{{{"probe.bin",1,std::nullopt,true}}};
    r::Service service("romfs:/resources",files);Space space(4096);
    r::Stream stream(service,space,4096);const std::array<uint8_t,1> data{};
    auto job=stream.begin_range({"demo:/probe.bin",1,h::native_image::digest(data)},{0,1,{},true});
    while(!stream.step(job).ready){}
    auto result=stream.take(job);space.release(result);service.shutdown();
    return service.file_stats().open_files!=0;
#else
    return 2;
#endif
  }
  if(argc==2&&std::string_view(argv[1])=="--dds-probe"){
#ifdef __SWITCH__
    namespace r=h::resources;
    const std::array<r::Manifest,1> files{{{"probe.bin",136,std::nullopt,true}}};
    r::Service service("romfs:/resources",files);Space space(4096);
    r::Stream stream(service,space,4096);std::array<uint8_t,136> data{};
    auto put=[&](size_t pos,uint32_t word){
      for(unsigned i=0;i<4;++i)data[pos+i]=uint8_t(word>>(8*i));
    };
    put(0,0x20534444);put(4,124);put(8,0x81007);put(12,4);put(16,4);
    put(20,8);put(76,32);put(80,4);put(84,0x31545844);put(108,0x1000);
    r::ArchiveIndex archive(stream,{{1,"demo:/probe.bin",136}},
        {{1,1,0,136,{{0,136,h::native_image::digest(data)}}}});
    r::DdsTexture texture(archive,1);
    auto job=texture.begin(0,0,8).token;
    while(!stream.step(job).ready){}
    auto result=stream.take(job);space.release(result);service.shutdown();
    return service.file_stats().open_files!=0;
#else
    return 2;
#endif
  }
  using h::Fault;
  Space s;
  auto out=s.allocate(16),src=s.allocate(10);
  auto p=out.address+4,q=src.address;
  const uint8_t bytes[]{'A','b',0,'z','A','c',0,0,0xff,1};
  s.write(q,std::as_bytes(std::span(bytes)));
  s.store<uint32_t>(p,0xdeadbeef);
  c::AnsiSource a{src,q,4},b{src,q+4,3};
  auto init=[&](auto arg){return c::init_ansi_string(s,out,p,arg);};
  reject(Fault::ownership,[&]{(void)init(a);});
  s.seal_read_only(src);
  reject(Fault::bounds,[&]{(void)init(c::AnsiSource{src,q,2});});
  reject(Fault::bounds,[&]{(void)init(c::AnsiSource{src,q+9,2});});
  reject(Fault::argument,[&]{(void)c::init_ansi_string(s,out,p+1,a);});
  reject(Fault::bounds,[&]{(void)c::init_ansi_string(s,out,p+8,a);});
  check(s.load<uint32_t>(p)==0xdeadbeef && !s.load<uint32_t>(p+4));
  {
    auto pin=init(a);
    check(pin && s.load<uint32_t>(p)==0x00020003 && s.load<uint32_t>(p+4)==q);
    reject(Fault::ownership,[&]{s.release(src);});
    check(c::compare_string_n(s,a,b,0)<0 && c::compare_string_n(s,b,a,0)>0);
    check(!c::compare_string_n(s,a,{src,q+4,1},0));
    check(!c::compare_string_n(s,{src,q+2,2},{src,q+6,2},0));
    check(c::compare_string_n(s,{src,q+8,1},{src,q+9,1},0)>0);
    reject(Fault::unsupported,[&]{c::compare_string_n(s,a,b,1);});
    reject(Fault::unsupported,[&]{c::compare_string_n(s,{src,q,65535},b,0);});
  }
  check(!init(std::nullopt) && !s.load<uint64_t>(p));
  s.protect(out,h::Permission::read);
  reject(Fault::protection,[&]{(void)init(a);});
  check(!s.load<uint64_t>(p));
  s.release(src);
  reject(Fault::stale,[&]{c::compare_string_n(s,a,b,0);});
  s.release(out);
  auto file=original_bink::make();
  for(size_t i=original_bink::prefix_size;i<file.size();++i)file[i]=uint8_t(i);
  auto file_digest=h::native_image::digest(file);
  auto movie=s.allocate(file.size());
  s.write(movie.address,std::as_bytes(std::span(file)));
  reject(Fault::ownership,[&]{IndexedFile f(s,movie,file_digest);});
  s.seal_read_only(movie);
  {
    IndexedFile f(s,movie,file_digest);
    check(f.metadata().frames.size()==3 && f.metadata().tracks.size()==2);
    check(f.chunk(0,19,1)[0]==std::byte{103});
    check(f.chunk(1,0,38).back()==std::byte{141});
    check(f.chunk(2,17,1)[0]==std::byte{159});
    reject(Fault::bounds,[&]{f.chunk(0,19,2);});
    reject(Fault::bounds,[&]{f.chunk(0,UINT32_MAX,1);});
    reject(Fault::bounds,[&]{f.chunk(3,0,1);});
    reject(Fault::bounds,[&]{f.chunk(0,0,0);});
    reject(Fault::ownership,[&]{s.decommit(movie);});
    s.protect(movie,h::Permission::none);
    reject(Fault::protection,[&]{f.chunk(1,0,1);});
  }
  s.release(movie);
  auto changed=s.allocate(file.size());
  s.write(changed.address,std::as_bytes(std::span(file)));
  s.store<uint8_t>(changed.address+84,99);
  s.seal_read_only(changed);
  reject(Fault::argument,[&]{IndexedFile f(s,changed,file_digest);});
  check(s.leases()==0);
  s.release(changed);
  auto longer=s.allocate(file.size()+1);
  s.write(longer.address,std::as_bytes(std::span(file)));
  s.seal_read_only(longer);
  std::vector<uint8_t> suffix(file.begin(),file.end());
  suffix.push_back(0);
  reject(Fault::bounds,[&]{IndexedFile f(s,longer,h::native_image::digest(suffix));});
  s.release(longer);
  // Large logical movie, only the original synthetic index is resident.
  constexpr uint32_t extent=408183500;
  original_bink::put(file,4,extent-8);
  original_bink::put(file,12,extent-142);
  original_bink::put(file,80,extent);
  auto prefix=std::span(file).first(original_bink::prefix_size);
  auto handle=s.allocate(prefix.size());
  s.write(handle.address,std::as_bytes(prefix));
  auto expected=h::native_image::digest(prefix);
  using h::resources::bink::inspect_prefix;
  auto detached=inspect_prefix(s,handle,extent,expected);
  check(detached.frames.back().length==extent-142);
  reject(Fault::bounds,[&]{inspect_prefix(s,handle,extent+2,expected);});
  reject(Fault::argument,[&]{inspect_prefix(s,handle,extent,{});});
  s.store<uint32_t>(handle.address+68,0);
  reject(Fault::argument,[&]{inspect_prefix(s,handle,extent,expected);});
  s.release(handle);
  check(detached.frames[0].offset==84);
  reject(Fault::stale,[&]{inspect_prefix(s,handle,extent,expected);});
  check(!s.leases() && !Space::totals().first);
  std::printf("checks=%u refusals=%u\n",checks,refusals);
}
