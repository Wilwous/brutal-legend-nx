// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#include "runtime/horizon/dds_texture.h"
#include "tests/platform-v2/dfpf_fixture.h"
#include "runtime/horizon/ansi.h"
#include "runtime/horizon/bink_stream.h"
#include "tests/bink-metadata/fixture.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <source_location>
#include <cstdlib>
#include <chrono>
using namespace brutal::horizon;
namespace r=resources;namespace fs=std::filesystem;
namespace {
unsigned checks{},refusals{},compared{},steps{};
void check(bool value,std::source_location at=std::source_location::current()){if(!value)throw std::runtime_error("stream assertion line "+std::to_string(at.line()));++checks;}
template<class F>void no(F f,Fault expected){try{f();}catch(const Error&e){check(e.fault==expected);++refusals;return;}throw std::runtime_error("missing streaming refusal");}
struct Temp {fs::path path;Temp(){auto name=(fs::canonical(fs::temp_directory_path())/"brutal-stream-XXXXXX").string();auto*p=::mkdtemp(name.data());if(!p)throw std::runtime_error("stream temporary root");path=p;}~Temp(){std::error_code ec;fs::remove_all(path,ec);}};
r::Digest unhex(std::string_view text){r::Digest result{};if(text.size()!=64)throw std::runtime_error("fixture digest length");auto digit=[](char c){return c<='9'?c-'0':c-'a'+10;};for(size_t i=0;i<32;++i)result[i]=uint8_t((digit(text[2*i])<<4)|digit(text[2*i+1]));return result;}
void put(const fs::path&p,std::span<const uint8_t>b){std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));if(!f)throw std::runtime_error("stream fixture write");}
void zero(r::Stream&s,Space&space,r::Service&source){check(s.live()==0&&s.bytes()==0&&s.reserved_bytes()==0&&space.live()==0&&space.leases()==0&&source.live()==0);}
}
int main(){try{
 Temp temp;std::vector<uint8_t> data(9001);for(size_t i=0;i<data.size();++i)data[i]=uint8_t(i*13+(i>>8));std::vector<uint8_t> small{4,9,16,25,36};
 // One outstanding result. A new owner invalidates all old handles.
 {
  PackedFixture f;
  auto receipt=f.compressed();
  std::atomic_bool stop{false};
  auto empty=[]{
    check(Space::totals()==std::pair<size_t,size_t>{0,0});
  };
  auto prepare=[&](const FrameFixture& pair){
    put(temp.path/"pair.~h",pair.header);put(temp.path/"pair.~p",pair.payload);
  };
  prepare(f);
  {
    r::Service disk(temp.path.string(),f.files());
    r::FrameWindow window(disk);
    auto reject=[&](auto bad,Fault why){
      no([&]{window.load(bad,stop);},why);
      check(!window.live()&&!disk.live());empty();
    };
    stop=true;reject(receipt,Fault::stale);stop=false;
    auto bad=receipt;bad.decoded[0]^=1;reject(bad,Fault::argument);
    bad=receipt;bad.stored.frame[0]^=1;reject(bad,Fault::argument);
    bad=receipt;bad.logical=16385;reject(bad,Fault::bounds);
    bad.logical=UINT32_MAX;reject(bad,Fault::bounds);
    bad=receipt;bad.stored.offset=UINT64_MAX;reject(bad,Fault::bounds);
    no([&]{window.load(receipt.stored);},Fault::unsupported);
    Space::Handle prior{};
    for(unsigned i=0;i<256;++i){
      auto h=window.load(receipt,stop);
      check(h.size==f.plain.size()&&window.live()&&!disk.live());
      check(Space::totals()==std::pair<size_t,size_t>{1,0});
      if(!i){
        auto output=window.read(h,0,h.size);
        check(std::equal(output.begin(),output.end(),std::as_bytes(std::span(f.plain)).begin()));
        compared+=h.size;
        no([&]{window.load(receipt,stop);},Fault::ownership);
        no([&]{window.read(h,h.size-1,2);},Fault::bounds);
        no([&]{window.read(h,UINT32_MAX,1);},Fault::bounds);
        auto forged=h;forged.size++;
        no([&]{window.release(forged);},Fault::ownership);
      }else{
        check(prior.owner!=h.owner&&prior.address==h.address);
        no([&]{window.read(prior,0,1);},Fault::ownership);
        no([&]{window.release(prior);},Fault::ownership);
      }
      check(window.read(h,h.size-1,1)[0]==std::byte{0});
      window.release(h);prior=h;empty();
    }
    no([&]{window.read(prior,0,1);},Fault::stale);
    disk.shutdown();check(!disk.file_stats().open_files);
  }
  FrameFixture raw(true);prepare(raw);
  {
    r::Service disk(temp.path.string(),raw.files());
    r::FrameWindow window(disk);
    for(unsigned i=0;i<256;++i){
      auto h=window.load(raw.receipt());
      check(h.size==raw.length);window.release(h);empty();
    }
  }
  auto input=std::as_bytes(std::span(f.encoded));
  auto decode=[&](std::span<const std::byte> bytes,uint32_t n){
    return r::detail::FrameInflate::decode(bytes,n,stop);
  };
  for(size_t n=0;n<input.size();++n)
    no([&]{decode(input.first(n),receipt.logical);},n<8?Fault::bounds:Fault::argument);
  for(unsigned n:{receipt.logical-1,receipt.logical+1})
    no([&]{decode(input,n);},Fault::argument);
  no([&]{decode(input,16385);},Fault::bounds);
  stop=true;no([&]{decode(input,receipt.logical);},Fault::stale);stop=false;
  std::vector<std::byte> extra(input.begin(),input.end());
  extra.insert(extra.end()-4,std::byte{0});
  no([&]{decode(extra,receipt.logical);},Fault::argument);
  for(unsigned i:{0u,2u,4u,85u}){
    auto broken=f;broken.payload[f.offset+i]^=1;prepare(broken);
    auto pinned=receipt;
    pinned.stored.frame=native_image::digest(std::span(broken.payload).subspan(f.offset,f.encoded.size()));
    r::Service disk(temp.path.string(),broken.files());
    r::FrameWindow window(disk);
    no([&]{window.load(pinned,stop);},Fault::argument);
    check(!window.live()&&!disk.live());empty();
  }
 }
 // The original receipt stays fixed for on-disk corruption controls.
 for(bool compact:{false,true}){
  FrameFixture good(compact);
  auto receipt=good.receipt();
  auto run=[&](const FrameFixture& f,const r::DfpfFrame::Receipt& expected,
               std::optional<Fault> failure){
    put(temp.path/"pair.~h",f.header);put(temp.path/"pair.~p",f.payload);
    r::Service disk(temp.path.string(),f.files());Space memory(4096);
    r::Stream stream(disk,memory);
    auto load=[&]{return r::DfpfFrame::read(stream,expected);};
    if(failure)no(load,*failure);
    else{
      auto h=load();check(h.size==f.length);
      for(unsigned j=0;j<h.size;++j){
        check(memory.load<uint8_t>(h.address+j)==f.payload[f.offset+j]);++compared;
      }
      no([&]{memory.store<uint8_t>(h.address,0);},Fault::protection);
      memory.release(h);
    }
    zero(stream,memory,disk);disk.shutdown();check(!disk.file_stats().open_files);
  };
  run(good,receipt,{});
  for(auto i:{0,2064,2085,2086,2098}){
    auto f=good;f.header[i]^=1;run(f,receipt,Fault::argument);
  }
  for(auto i:{0u,4u,14u,good.length-1}){
    auto f=good;f.payload[f.offset+i]^=1;
    run(f,receipt,Fault::argument);
    run(f,f.receipt(),Fault::argument);
  }
  auto bad=receipt;bad.offset=UINT64_MAX;run(good,bad,Fault::bounds);
  bad=receipt;bad.ordinal=UINT32_MAX;run(good,bad,Fault::bounds);
  bad=receipt;bad.name="test/fake";run(good,bad,Fault::argument);
  bad=receipt;bad.frame={};run(good,bad,Fault::argument);
  bad=receipt;bad.payload_size++;run(good,bad,Fault::argument);
  bad=receipt;bad.header_size++;run(good,bad,Fault::argument);
  bad=receipt;bad.offset+=2048;run(good,bad,compact?Fault::argument:Fault::bounds);
  auto mutate=[&](size_t at,uint32_t value,Fault fault){
    auto f=good;f.put(f.header,at,value);run(f,f.receipt(),fault);
  };
  mutate(4,0,Fault::unsupported);mutate(32,UINT32_MAX,Fault::bounds);
  mutate(60,UINT32_MAX,Fault::bounds);mutate(80,0,Fault::bounds);
  mutate(2064,0,Fault::argument);mutate(2068,0,Fault::argument);
  mutate(2072,1,Fault::argument);mutate(2076,6,Fault::unsupported);
  mutate(2076,0xfffff802,Fault::bounds);
 }
 for(auto name:{"pair.~h/leaf","pair.~x","pair.~p.bak",".~p"}){
   std::array<r::Manifest,1> files{{{name,64,{},true}}};
   no([&]{r::Service disk(temp.path.string(),files);},Fault::argument);
 }
 // Authored 9x5 BC1 with 4x2, 2x1 and 1x1 tail levels.
 {
  std::vector<uint8_t> image(200);
  auto word=[&](size_t pos,uint32_t value){
    for(unsigned i=0;i<4;++i)image[pos+i]=uint8_t(value>>(8*i));
  };
  word(0,0x20534444);word(4,124);word(8,0xa1007);word(12,5);word(16,9);
  word(20,48);word(28,4);word(76,32);word(80,4);word(84,0x31545844);word(108,0x401008);
  for(unsigned i=128;i<200;++i)image[i]=uint8_t(i);
  auto exercise=[&](int corrupt,auto test){
    using Index=r::ArchiveIndex;
    Index::Entry entry{7,1,3,image.size(),{}};
    uint32_t pos=0;
    for(uint32_t limit:{17u,87u,139u,177u,uint32_t(image.size())}){
      if(pos==image.size())break;
      auto end=std::min(limit,uint32_t(image.size()));
      auto hash=native_image::digest(std::span(image).subspan(pos,end-pos));
      entry.chunks.push_back({pos,end-pos,hash});pos=end;
    }
    std::vector<uint8_t> file{1,2,3};file.insert(file.end(),image.begin(),image.end());
    if(corrupt>=0)file.at(3+corrupt)^=1;
    put(temp.path/"map.dds",file);
    const std::array<r::Manifest,1> files{{{"map.dds",file.size(),std::nullopt,true}}};
    r::Service service(temp.path.string(),files);
    Space memory(65536);r::Stream stream(service,memory);
    Index archive(stream,{{1,"demo:/map.dds",file.size()}},{entry});
    test(archive,stream,memory);
    zero(stream,memory,service);service.shutdown();check(!service.file_stats().open_files);
  };
  exercise(-1,[&](auto& archive,auto& stream,auto& memory){
    r::DdsTexture tex(archive,7);
    check(tex.count()==4&&tex.level(0).row_bytes==24&&tex.level(0).bytes==48);
    check(tex.level(1).width==4&&tex.level(1).height==2&&tex.level(1).offset==176);
    check(tex.level(2).offset==184&&tex.level(3).offset==192&&tex.level(3).bytes==8);
    no([&]{tex.level(4);},Fault::bounds);
    no([&]{tex.begin(0,47,2);},Fault::bounds);
    no([&]{tex.begin(0,0,0);},Fault::bounds);
    no([&]{tex.begin(1,UINT32_MAX,1);},Fault::bounds);
    uint32_t expected=128;
    for(unsigned i=0;i<4;++i){
      auto size=tex.level(i).bytes;
      for(uint32_t pos=0;pos<size;){
        auto part=tex.begin(i,pos,size-pos);
        while(!stream.step(part.token,7).ready){}
        auto h=stream.take(part.token);
        for(unsigned j=0;j<part.count;++j){
          check(memory.template load<uint8_t>(h.address+part.skip+j)==expected++);++compared;
        }
        memory.release(h);pos+=part.count;
      }
    }
    check(expected==200);
    auto pending=tex.begin(3,0,8);stream.step(pending.token,1);stream.cancel(pending.token);
  });
  auto invalid=[&](Fault fault,int corrupt=-1){
    exercise(corrupt,[&](auto& archive,auto&,auto&){
      no([&]{r::DdsTexture texture(archive,7);},fault);
    });
  };
  invalid(Fault::argument,80);
  exercise(190,[&](auto& archive,auto& stream,auto&){
    r::DdsTexture texture(archive,7);
    auto part=texture.begin(3,0,8);
    no([&]{while(!stream.step(part.token).ready){}},Fault::argument);
  });
  auto change=[&](unsigned at,uint32_t value,Fault fault){
    auto saved=image;word(at,value);invalid(fault);image=saved;
  };
  for(auto at:{0,4,8,76,108})change(at,0,Fault::argument);
  for(auto at:{24,32,80,84,88,112,124})change(at,1,Fault::unsupported);
  for(auto at:{12,16,20,28})change(at,0,Fault::bounds);
  change(16,UINT32_MAX,Fault::bounds);change(28,5,Fault::bounds);
  image.push_back(0);invalid(Fault::bounds);
  image.resize(199);invalid(Fault::bounds);
  image.resize(136);word(8,0x81007);word(108,0x1000);word(28,0);
  word(12,1);word(16,1);word(20,8);
  exercise(-1,[&](auto& archive,auto&,auto&){
    r::DdsTexture tex(archive,7);check(tex.count()==1&&tex.level(0).bytes==8);
  });
  image.resize(127);invalid(Fault::bounds);
 }
 // Carry independently checked manifest identities through actual stream transfer.
 {
  auto file=original_bink::make();
  const std::array<uint8_t,6> label{'a','.','b','i','k',0};
  put(temp.path/"a.bik",file);
  put(temp.path/"label.bin",label);
  const std::array<r::Manifest,2> files{{
    {"a.bik",file.size(),native_image::digest(file)},
    {"label.bin",label.size(),native_image::digest(label)}}};
  r::Service service(temp.path.string(),files);
  Space memory(65536);
  r::Stream reader(service,memory);
  auto load=[&](const r::Manifest& m){
    auto token=reader.begin({"demo:/"+m.path,uint32_t(m.expected_size),*m.sha256});
    while(!reader.step(token,17).ready){}
    return reader.take(token);
  };
  auto name=load(files[1]);
  memory.seal_read_only(name);
  auto descriptor=memory.allocate(8);
  {
    auto borrow=compatibility::init_ansi_string(memory,descriptor,descriptor.address,
        compatibility::AnsiSource{name,name.address,name.size});
    check(borrow && memory.load<uint32_t>(descriptor.address)==0x00050006);
    check(memory.load<uint32_t>(descriptor.address+4)==name.address);
    no([&]{memory.release(name);},Fault::ownership);
  }
  memory.release(descriptor);memory.release(name);
  for(bool replace:{false,true}){
    auto h=load(files[0]);
    if(replace){
      memory.protect(h,Permission::read_write);
      memory.store<uint8_t>(h.address+84,99);
    }
    memory.seal_read_only(h);
    auto read=[&]{
      r::bink::IndexedFile movie(memory,h,*files[0].sha256);
      check(movie.chunk(0,0,1).front()==std::byte{0});
    };
    if(replace)no(read,Fault::argument);else read();
    memory.release(h);
  }
  zero(reader,memory,service);
 }
 put(temp.path/"geometry.bin",data);put(temp.path/"scene.bin",small);
 // Independent Python hashlib values; neither streaming nor native_image's
 // implementation serves as the sole content-identity oracle.
 auto hash=unhex("d2d8d7aa5b75f21809995d1efdefcd3580feb9fd663c086a93f9bbd45d65cb1b"),small_hash=unhex("54c9eaefb5d87ac60f705d9304ad7e599f5ab2911c479a370bef9b2b8b252d5e");
 std::vector<r::Manifest> manifest{{"geometry.bin",data.size(),hash},{"scene.bin",small.size(),small_hash}};
 std::vector<std::vector<uint8_t>> boundaries;
 const std::array<std::pair<unsigned,std::string_view>,7> lengths{{
  {55,"a84613fd22efecac05ebf81968d16aaf263eb4f2e4b36023d5fbd5acea984bd9"},
  {56,"41e30705dcb5d9088a720913e58d4a77cac0edb227beb862ea5785d0fa80e9b3"},
  {63,"88ba89e7e5fc33a44f73337963bf961a337b45728dafcdc979234098f692be3c"},
  {64,"07f49d6dbb014ae057b0222a8a8259d381619c27823dd0443edba0df501f1f5d"},
  {65,"ce5b8e57d94dadc5a963a58b7b7eaee35531e6e92fbf4b769e74be3ba2aeb935"},
  {4096,"6c1eb2a3c4696aba55b734662bf880a5702b288a82ca0f8b9f72eeb8f2cffd07"},
  {65536,"45af25ec7eeeec0163eeceae355e863fe05298409dd7af977bab20158a651be9"}}};
 for(auto [length,digest]:lengths){boundaries.emplace_back(length);auto&b=boundaries.back();for(size_t i=0;i<b.size();++i)b[i]=uint8_t(i*3+length);auto name="hash-"+std::to_string(length)+".bin";put(temp.path/name,b);manifest.push_back({name,b.size(),unhex(digest)});}
 // Standard SHA256 short-message and two-padding-block test vectors.
 for(auto [text,digest]:std::array<std::pair<std::string_view,std::string_view>,2>{{
  {"abc","ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
  {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq","248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"}}}){
  boundaries.emplace_back(text.begin(),text.end());auto name="standard-"+std::to_string(text.size())+".bin";put(temp.path/name,boundaries.back());manifest.push_back({name,text.size(),unhex(digest)});
 }
 r::Service source(temp.path.string(),manifest);
 const r::Stream::Expected expected{"demo:/geometry.bin",uint32_t(data.size()),hash},tiny{"demo:/scene.bin",uint32_t(small.size()),small_hash};
 {Space space(65536);r::Stream stream(source,space);
  // An authored archive-like byte range crosses two delivery steps, with
  // independently checked full-source and slice identities.
  const r::Stream::Expected slice{expected.path,4101,unhex("ac21868fcd598360e763331f83a5e173c05010ad1a8fdcce2aad1ea250f12424")};
  const r::Stream::SourceRange range{123,data.size(),hash};
  auto wrong=range;wrong.source_sha256[0]^=1;
  no([&]{stream.begin_range(slice,wrong);},Fault::argument);
  wrong=range;wrong.physical_extent++;no([&]{stream.begin_range(slice,wrong);},Fault::argument);
  wrong=range;wrong.offset=UINT64_MAX;no([&]{stream.begin_range(slice,wrong);},Fault::bounds);
  wrong=range;wrong.offset=data.size()-4100;no([&]{stream.begin_range(slice,wrong);},Fault::bounds);
  zero(stream,space,source);
  auto a=stream.begin_range(slice,range),b=stream.begin_range(slice,range);
  check(stream.reserved_bytes()==16384);
  for(auto t:{a,b}){
    check(stream.step(t,4096).transferred==4096);
    check(stream.step(t,4096).transferred==4101);
    check(!stream.step(t,4096).ready);
    check(stream.step(t,4096).ready);
    auto h=stream.take(t);auto bytes=space.read(h.address,h.size);
    check(bytes.size()==4101&&std::equal(bytes.begin(),bytes.end(),std::as_bytes(std::span(data)).begin()+123));
    compared+=h.size;space.release(h);
  }
  zero(stream,space,source);
  auto end=stream.begin_range({tiny.path,2,unhex("21180c1fd2b6fd2408aae0b2b94021bdd27066a58bf14c0da6c1d27e1f51f4a2")},{3,5,small_hash});
  while(!stream.step(end,1).ready){}
  auto last=stream.take(end);check(space.load<uint16_t>(last.address)==0x1924);space.release(last);
  zero(stream,space,source);
  const std::array<r::Manifest,1> unchecked{{{"scene.bin",5,std::nullopt}}};
  r::Service unverified(temp.path.string(),unchecked);r::Stream denied(unverified,space);
  no([&]{denied.begin_range(tiny,{0,5,small_hash});},Fault::argument);
  zero(denied,space,unverified);
 }
 {Space space(65536);r::Stream stream(source,space);
  const r::Stream::Expected slice{expected.path,4101,unhex("ac21868fcd598360e763331f83a5e173c05010ad1a8fdcce2aad1ea250f12424")};
  const r::Stream::SourceRange range{123,data.size(),hash};
  auto invalid=slice;invalid.sha256[0]^=1;
  auto bad=stream.begin_range(invalid,range);
  while(stream.progress(bad).transferred<slice.size)stream.step(bad);
  while(stream.progress(bad).verified<4096)stream.step(bad);
  {
    auto pin=space.pin(0x10000000,1);
    no([&]{stream.step(bad);},Fault::ownership);
    no([&]{stream.step(bad);},Fault::stale);
    no([&]{stream.take(bad);},Fault::uncommitted);
  }
  stream.cancel(bad);zero(stream,space,source);
 }
 // A recoverable protection error must not resurrect a failed job if a
 // competing lease initially prevents rollback.
 {Space space(65536);r::Stream stream(source,space);auto marker=space.allocate(4);auto job=stream.begin(tiny);
  {
    auto pin=space.pin(marker.address+4096,1);
    auto staged=Space::Handle{marker.owner,marker.id+1,marker.address+4096,tiny.size};
    space.protect(staged,Permission::read);
    no([&]{stream.step(job);},Fault::ownership);
    space.protect(staged,Permission::read_write);
    no([&]{stream.step(job);},Fault::stale);
  }
  stream.cancel(job);space.release(marker);zero(stream,space,source);
 }
 {Space space(1024*1024);r::Stream stream(source,space);zero(stream,space,source);
  no([&]{r::Stream bad(source,space,4095);},Fault::argument);no([&]{stream.begin({expected.path,0,hash});},Fault::bounds);
  no([&]{stream.begin({expected.path,r::Service::max_file+1,hash});},Fault::bounds);no([&]{stream.begin({expected.path,expected.size,{}});},Fault::argument);
  no([&]{stream.begin({"demo:/../geometry.bin",expected.size,hash});},Fault::argument);no([&]{stream.begin({"demo:/absent.bin",expected.size,hash});},Fault::unsupported);
  no([&]{stream.begin({expected.path,expected.size-1,hash});},Fault::argument);zero(stream,space,source);
  auto job=stream.begin(expected);check(stream.bytes()==9001&&stream.reserved_bytes()==12288&&stream.live()==1&&space.live()==1&&space.leases()==1);
  auto token=job;token.owner++;no([&]{stream.progress(token);},Fault::ownership);token=job;token.slot=r::Stream::max_jobs;no([&]{stream.take(token);},Fault::ownership);
  no([&]{stream.take(job);},Fault::uncommitted);no([&]{stream.step(job,0);},Fault::bounds);no([&]{stream.step(job,4097);},Fault::bounds);check(stream.progress(job).transferred==0);
  fs::remove(temp.path/"geometry.bin");uint32_t transferred=0,verified=0;
  while(!stream.progress(job).ready){auto p=stream.step(job,128);++steps;check(p.transferred>=transferred&&p.verified>=verified&&(p.transferred-transferred)+(p.verified-verified)>0&&(p.transferred-transferred)+(p.verified-verified)<=128&&p.total==data.size());transferred=p.transferred;verified=p.verified;
   if(p.transferred==data.size()&&!p.verified)no([&]{space.write(0x10000000,std::array<std::byte,1>{});},Fault::protection);}
  check(transferred==data.size()&&verified==data.size()&&steps==142&&source.live()==0);check(stream.step(job,1).ready);no([&]{stream.take(job,Permission::none);},Fault::argument);
  auto output=stream.take(job);check(space.info(output).permission==Permission::read&&space.leases()==0);auto copy=space.read(output.address,output.size);
  check(std::equal(copy.begin(),copy.end(),std::as_bytes(std::span(data)).begin()));compared+=uint32_t(copy.size());no([&]{space.write(output.address,std::array<std::byte,1>{});},Fault::protection);
  no([&]{stream.progress(job);},Fault::stale);no([&]{stream.take(job);},Fault::stale);space.release(output);zero(stream,space,source);
  auto reused=stream.begin(tiny);check(reused.slot==job.slot&&reused.generation!=job.generation);no([&]{stream.cancel(job);},Fault::stale);
  auto p=stream.step(reused,2);check(p.transferred==2&&!p.ready);stream.cancel(reused);no([&]{stream.progress(reused);},Fault::stale);zero(stream,space,source);
  auto writable=stream.begin(tiny);check(!stream.step(writable).ready);check(stream.step(writable).ready);auto rw=stream.take(writable,Permission::read_write);space.write(rw.address,std::array<std::byte,1>{std::byte{8}});check(space.load<uint8_t>(rw.address)==8);space.release(rw);
  auto bad_hash=small_hash;bad_hash[3]^=1;auto corrupt=stream.begin({tiny.path,tiny.size,bad_hash});check(!stream.step(corrupt).ready);no([&]{stream.step(corrupt);},Fault::argument);no([&]{stream.progress(corrupt);},Fault::stale);zero(stream,space,source);
  for(size_t i=2;i<manifest.size();++i){const auto&m=manifest[i];auto boundary=stream.begin({"demo:/"+m.path,uint32_t(m.expected_size),*m.sha256});
   while(!stream.progress(boundary).ready)stream.step(boundary,m.expected_size==3?1:127);
   auto h=stream.take(boundary);auto b=space.read(h.address,h.size);check(std::equal(b.begin(),b.end(),std::as_bytes(std::span(boundaries[i-2])).begin()));compared+=uint32_t(b.size());space.release(h);
  }zero(stream,space,source);
  // A fully delivered but unverified object still owns its pin/allocation.
  auto verifying=stream.begin(tiny);check(!stream.step(verifying).ready&&stream.progress(verifying).verified==0);no([&]{stream.take(verifying);},Fault::uncommitted);stream.cancel(verifying);zero(stream,space,source);
  r::Stream foreign(source,space);auto another=stream.begin(tiny);no([&]{foreign.take(another);},Fault::ownership);no([&]{foreign.cancel(another);},Fault::ownership);stream.cancel(another);foreign.shutdown();
  stream.shutdown();no([&]{stream.begin(tiny);},Fault::stale);zero(stream,space,source);
 }
 {Space space(4096);r::Stream stream(source,space,4096);auto block=space.allocate(4096);no([&]{stream.begin(tiny);},Fault::exhausted);check(source.live()==0&&stream.live()==0&&space.leases()==0);space.release(block);}
 {Space space(65536);r::Stream stream(source,space,4096);auto a=stream.begin(tiny);no([&]{stream.begin(tiny);},Fault::exhausted);check(source.live()==1&&stream.bytes()==5&&stream.reserved_bytes()==4096);stream.cancel(a);zero(stream,space,source);}
 {Space space(65536);r::Stream stream(source,space,32768);std::array<r::Stream::Token,8> jobs{};for(auto&j:jobs)j=stream.begin(tiny);
  no([&]{stream.begin(tiny);},Fault::exhausted);check(space.live()==8&&space.leases()==8&&source.live()==8);stream.shutdown();zero(stream,space,source);for(auto j:jobs)no([&]{stream.progress(j);},Fault::stale);
 }
 {Space space(65536);r::Stream stream(source,space);auto a=stream.begin(tiny);auto b=stream.begin(tiny);{
   auto pin=space.pin(0x10000000,1);no([&]{stream.cancel(a);},Fault::ownership);no([&]{stream.shutdown();},Fault::ownership);check(stream.live()==2&&space.live()==2&&source.live()==2&&space.leases()==3);check(stream.progress(b).transferred==0);
  }stream.cancel(a);stream.cancel(b);zero(stream,space,source);
 }
 {Space space(65536);r::Stream stream(source,space);auto job=stream.begin(tiny);stream.step(job,2);
  space.write(0x10000000,std::array<std::byte,1>{std::byte{99}});stream.step(job);no([&]{stream.step(job);},Fault::argument);zero(stream,space,source);
 }
 // Reproduce the prior hash-prefix mutation with the exact staging identity
 // in a fresh deterministic arena. The native owner still cannot restore write
 // rights during verification through protect, commit or a competing pin.
 {Space space(65536);r::Stream stream(source,space);auto marker=space.allocate(4);auto job=stream.begin(tiny);
  Space::Handle staged{marker.owner,marker.id+1,marker.address+4096,tiny.size};check(space.info(staged).committed);stream.step(job);check(stream.step(job,2).verified==2);
  no([&]{space.protect(staged,Permission::read_write);},Fault::protection);no([&]{space.commit(staged);},Fault::protection);
  {Space::Lease other(space,staged);no([&]{space.publish_frozen(other,Permission::read_write);},Fault::ownership);no([&]{stream.cancel(job);},Fault::ownership);}
  no([&]{space.store<uint8_t>(staged.address,99);},Fault::protection);check(stream.step(job).ready);
  space.protect(staged,Permission::none);no([&]{stream.take(job,Permission::read_write);},Fault::protection);check(stream.progress(job).ready);space.protect(staged,Permission::read);
  auto result=stream.take(job,Permission::read_write);check(result.id==staged.id);auto copy=space.read(result.address,result.size);check(std::equal(copy.begin(),copy.end(),std::as_bytes(std::span(small)).begin()));compared+=small.size();
  space.store<uint8_t>(result.address,99);check(space.load<uint8_t>(result.address)==99);space.release(result);space.release(marker);zero(stream,space,source);
 }
 {Space space(65536);auto h=space.allocate(16),other=space.allocate(16);
  {Space::Lease lease(space,h),foreign(space,other);no([&]{space.freeze_writes(h,foreign);},Fault::ownership);space.freeze_writes(h,lease);auto moved=std::move(lease);no([&]{space.publish_frozen(lease,Permission::read);},Fault::ownership);
   space.seal_read_only(h);no([&]{space.publish_frozen(moved,Permission::read_write);},Fault::protection);space.publish_frozen(moved,Permission::read);}
  no([&]{space.protect(h,Permission::read_write);},Fault::protection);space.release(h);space.release(other);check(space.live()==0&&space.leases()==0);
 }
 {Space space(65536);{r::Stream stream(source,space);auto job=stream.begin(tiny);stream.step(job,1);}check(space.live()==0&&space.leases()==0&&source.live()==0);}
 {Space space(65536);r::Stream stream(source,space);auto job=stream.begin(tiny);stream.step(job,1);source.shutdown();no([&]{stream.step(job);},Fault::stale);zero(stream,space,source);}
 // Opt-in native files: independent staged cursors and authenticated slices.
 // Sparse authored payload probes >4 GiB offsets without allocating the file.
 {
  auto started=std::chrono::steady_clock::now();
  constexpr uint64_t high=(uint64_t{1}<<32)+17,physical=high+5;
  std::vector<uint8_t> ordinary(131072);
  for(size_t i=0;i<ordinary.size();++i)ordinary[i]=uint8_t(i*7+(i>>10));
  put(temp.path/"ordinary.bin",ordinary);
  {std::ofstream f(temp.path/"sparse.bin",std::ios::binary);
   f.seekp(std::streamoff(high));f.write(reinterpret_cast<const char*>(small.data()),5);check(bool(f));}
  check(fs::file_size(temp.path/"sparse.bin")==physical);
  struct stat sparse_stat{};
  check(::stat((temp.path/"sparse.bin").c_str(),&sparse_stat)==0);
  auto sparse_bytes=uint64_t(sparse_stat.st_blocks)*512;
  check(sparse_bytes<1024*1024);
  auto movie=original_bink::make();
  original_bink::put(movie,4,131072-8);
  original_bink::put(movie,12,131072-142);
  original_bink::put(movie,80,131072);
  {std::ofstream f(temp.path/"large.bik",std::ios::binary);
   f.write(reinterpret_cast<const char*>(movie.data()),movie.size());f.seekp(131071);f.put(0);check(bool(f));}
  const std::array<r::Manifest,3> files{{
    {"ordinary.bin",ordinary.size(),std::nullopt,true},
    {"sparse.bin",physical,std::nullopt,true},
    {"large.bik",131072,std::nullopt,true}
  }};
  auto bad_manifest=files;bad_manifest[0].sha256=hash;
  no([&]{r::Service invalid(temp.path.string(),bad_manifest);},Fault::argument);
  r::Service disk(temp.path.string(),files);
  Space memory(1024*1024);r::Stream stream(disk,memory);
  auto st=disk.file_stats();check(st.open_files==3&&st.reads==0&&st.bytes==0);
  const r::Stream::Expected entry{"demo:/ordinary.bin",4101,unhex("c12785b8d0157aee7d3e473a49f29c392ac95abe934464fad99715ca0699f5a5")};
  const r::Stream::SourceRange range{65535,ordinary.size(),{},true};
  auto wrong=range;wrong.file_backed=false;
  no([&]{stream.begin_range(entry,wrong);},Fault::argument);
  wrong=range;wrong.source_sha256=hash;
  no([&]{stream.begin_range(entry,wrong);},Fault::argument);
  wrong=range;wrong.offset=UINT64_MAX;
  no([&]{stream.begin_range(entry,wrong);},Fault::bounds);
  wrong=range;wrong.physical_extent++;
  no([&]{stream.begin_range(entry,wrong);},Fault::argument);
  no([&]{stream.begin_range({entry.path,0,entry.sha256},range);},Fault::bounds);
  auto raw=disk.open(entry.path);auto output=memory.allocate(4);
  no([&]{disk.read(raw,memory,output,output.address,4);},Fault::unsupported);
  check(disk.position(raw)==0);disk.close(raw);memory.release(output);
  auto a=stream.begin_range(entry,range),b=stream.begin_range(entry,range);
  check(stream.step(a,4096).transferred==4096);
  check(stream.step(b,4096).transferred==4096);
  for(auto token:{a,b}){
    while(!stream.step(token).ready){}
    auto h=stream.take(token);auto bytes=memory.read(h.address,h.size);
    check(std::equal(bytes.begin(),bytes.end(),std::as_bytes(std::span(ordinary)).begin()+65535));
    memory.release(h);
  }
  st=disk.file_stats();check(st.reads==4&&st.bytes==8202);
  // Independently computed receipts for a 96 KiB entry starting at byte 123.
  using Index=r::ArchiveIndex;
  std::vector<Index::Source> sources{{1,"demo:/ordinary.bin",ordinary.size()}};
  Index::Entry indexed{9,1,123,98304,{}};
  indexed.chunks.push_back({0,32768,unhex("50b373c332bf7b4dd488b45bbe9ecf5f480eadae77524c16fdd330f31765a4f3")});
  indexed.chunks.push_back({32768,32768,unhex("52d6b2ba0ad63c8a718014fb493b124f71f197a8dcd102d7d71af335d77633e5")});
  indexed.chunks.push_back({65536,32768,unhex("cbe90eadc9a5928fde569cbec9921af4435c4627405ce770bf9cfda06a681dbe")});
  Index archive(stream,sources,{indexed});
  check(archive.size(9)==98304);
  auto reject=[&](Index::Entry bad,Fault fault){no([&]{Index invalid(stream,sources,{bad});},fault);};
  auto bad=indexed;bad.chunks.pop_back();reject(bad,Fault::bounds);
  bad=indexed;std::swap(bad.chunks[0],bad.chunks[1]);reject(bad,Fault::bounds);
  bad=indexed;bad.chunks[1]=bad.chunks[0];reject(bad,Fault::bounds);
  bad=indexed;bad.chunks[0].sha256={};reject(bad,Fault::argument);
  bad=indexed;bad.offset=UINT64_MAX;reject(bad,Fault::bounds);
  bad=indexed;bad.source=2;reject(bad,Fault::argument);
  bad=indexed;bad.id=10;
  no([&]{Index invalid(stream,sources,{indexed,bad});},Fault::argument);
  no([&]{Index invalid(stream,sources,{indexed,indexed});},Fault::argument);
  auto wrong_source=sources;wrong_source[0].extent++;
  no([&]{Index invalid(stream,wrong_source,{indexed});},Fault::argument);
  no([&]{archive.begin_at(9,98303,2);},Fault::bounds);
  no([&]{archive.begin_at(9,UINT64_MAX,1);},Fault::bounds);
  uint64_t cursor=1;
  while(cursor<archive.size(9)){
    auto read=archive.begin_at(9,cursor,archive.size(9)-cursor);
    no([&]{stream.take(read.token);},Fault::uncommitted);
    while(!stream.step(read.token).ready){}
    auto allocation=stream.take(read.token);
    auto bytes=memory.read(allocation.address+read.skip,read.count);
    check(std::equal(bytes.begin(),bytes.end(),std::as_bytes(std::span(ordinary)).begin()+123+cursor));
    compared+=read.count;cursor+=read.count;memory.release(allocation);
  }
  auto substituted=sources;substituted[0].path="demo:/large.bik";
  Index substitute(stream,substituted,{indexed});
  auto replaced=substitute.begin_at(9,0,1);
  no([&]{while(!stream.step(replaced.token).ready){};},Fault::argument);
  zero(stream,memory,disk);
  auto cancelled=archive.begin_at(9,0,1);stream.step(cancelled.token,1);
  stream.cancel(cancelled.token);zero(stream,memory,disk);
  // Same-size change in a later chunk: the first chunk remains a valid
  // publication, but the changed chunk cannot be published.
  auto first=archive.begin_at(9,0,1);while(!stream.step(first.token).ready){}
  auto retained=stream.take(first.token);
  {std::fstream f(temp.path/"ordinary.bin",std::ios::binary|std::ios::in|std::ios::out);
   f.seekp(123+32768);f.put(char(ordinary[123+32768]^1));check(bool(f));}
  auto later=archive.begin_at(9,32768,1);
  no([&]{while(!stream.step(later.token).ready){};},Fault::argument);
  no([&]{stream.take(later.token);},Fault::stale);
  check(memory.load<uint8_t>(retained.address)==ordinary[123]);memory.release(retained);
  zero(stream,memory,disk);
  fs::resize_file(temp.path/"ordinary.bin",131071);
  auto truncated=archive.begin_at(9,0,1);
  no([&]{stream.step(truncated.token);},Fault::argument);zero(stream,memory,disk);
  st=disk.file_stats();const auto archive_reads=st.reads-4,archive_bytes=st.bytes-8202;
  // A reordered path cannot replace a descriptor already held by Service.
  fs::rename(temp.path/"sparse.bin",temp.path/"retained.bin");
  put(temp.path/"sparse.bin",small);
  const r::Stream::Expected tail{"demo:/sparse.bin",5,small_hash};
  auto token=stream.begin_range(tail,{high,physical,{},true});
  while(!stream.step(token,3).ready){}
  auto h=stream.take(token);check(memory.load<uint8_t>(h.address+4)==36);memory.release(h);
  auto wrong_digest=tail;wrong_digest.sha256=hash;
  token=stream.begin_range(wrong_digest,{high,physical,{},true});
  check(!stream.step(token).ready);
  no([&]{stream.step(token);},Fault::argument);zero(stream,memory,disk);
  // Cancel before publication, then truncate the actual open source.
  token=stream.begin_range(tail,{high,physical,{},true});
  check(!stream.step(token,1).ready);stream.cancel(token);zero(stream,memory,disk);
  fs::resize_file(temp.path/"retained.bin",high+2);
  token=stream.begin_range(tail,{high,physical,{},true});
  no([&]{stream.step(token);},Fault::argument);zero(stream,memory,disk);
  // Verified detached BIKi prefix and a bounded opaque chunk of its last frame.
  auto prefix=std::span(movie).first(original_bink::prefix_size);
  auto prefix_hash=native_image::digest(prefix);
  token=stream.begin_range({"demo:/large.bik",uint32_t(prefix.size()),prefix_hash},
                           {0,131072,{},true});
  while(!stream.step(token,31).ready){}
  h=stream.take(token);
  auto index=r::bink::inspect_prefix(memory,h,131072,prefix_hash);
  check(index.frames.size()==3&&index.frames.back().length==131072-142);
  memory.release(h);
  std::array<uint8_t,4> zeros{};
  no([&]{r::bink::begin_frame_chunk(stream,"demo:/large.bik",index,3,0,4,native_image::digest(zeros));},Fault::bounds);
  no([&]{r::bink::begin_frame_chunk(stream,"demo:/large.bik",index,2,index.frames.back().length-3,4,native_image::digest(zeros));},Fault::bounds);
  token=r::bink::begin_frame_chunk(stream,"demo:/large.bik",index,2,index.frames.back().length-4,4,native_image::digest(zeros));
  while(!stream.step(token).ready){}
  h=stream.take(token);check(memory.load<uint32_t>(h.address)==0);memory.release(h);
  zero(stream,memory,disk);
  st=disk.file_stats();
  check(st.reads==12+archive_reads&&st.bytes==8301+archive_bytes&&st.open_files==3);
  disk.shutdown();check(disk.file_stats().open_files==0);
  std::cerr<<"file-backend extent="<<physical<<" offset="<<high
      <<" reads="<<st.reads<<" bytes="<<st.bytes<<" buffer="<<r::Service::max_read
      <<" peak_open_files="<<st.open_files<<" open_files=0"
      <<" sparse_allocated_bytes="<<sparse_bytes
      <<" elapsed_us="<<std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-started).count()<<"\n";
 }
 check(r::Service::totals()==std::pair<size_t,size_t>{0,0});check(Space::totals()==std::pair<size_t,size_t>{0,0});
 std::cout<<"{\"suite\":\"resource-stream\",\"checks\":"<<checks<<",\"refusals\":"<<refusals<<",\"byte_comparisons\":"<<compared<<",\"budgeted_steps\":"<<steps<<",\"live_jobs\":0,\"allocations\":0,\"leases\":0}\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
