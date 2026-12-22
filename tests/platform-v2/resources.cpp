// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#include "runtime/horizon/resource_stream.h"
#include "runtime/horizon/ansi.h"
#include "runtime/horizon/bink_stream.h"
#include "tests/bink-metadata/fixture.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <source_location>
#include <cstdlib>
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
 check(r::Service::totals()==std::pair<size_t,size_t>{0,0});check(Space::totals()==std::pair<size_t,size_t>{0,0});
 std::cout<<"{\"suite\":\"resource-stream\",\"checks\":"<<checks<<",\"refusals\":"<<refusals<<",\"byte_comparisons\":"<<compared<<",\"budgeted_steps\":"<<steps<<",\"live_jobs\":0,\"allocations\":0,\"leases\":0}\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
