// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#include "runtime/horizon/archive_index.h"
#include "runtime/horizon/bink_stream.h"
#include "receipts.h"
#include <cstdio>
#ifdef __SWITCH__
#include <switch.h>
extern "C" {u32 __nx_applet_type=AppletType_Default;size_t __nx_heap_size=16*1024*1024;}
#endif
#ifndef BUILD_REVISION
#define BUILD_REVISION "host-validation"
#endif
using namespace brutal::horizon;
namespace r=resources;
int exercise(const char* root){
 unsigned verified=0,refusals=0;
 try {
  const std::array<r::Manifest,2> files{{{"ordinary.bin",131072,std::nullopt,true},{"movie.bik",131072,std::nullopt,true}}};
  r::Service service(root,files); Space space(256*1024); r::Stream stream(service,space);
  auto need=[](bool ok){if(!ok)throw std::runtime_error("probe invariant");};
  auto deny=[&](auto f,Fault fault){try{f();}catch(const Error&e){need(e.fault==fault);++refusals;return;}throw std::runtime_error("expected refusal missing");};
  auto begin=[&](uint64_t offset,uint32_t length,r::Digest hash){return stream.begin_range({"demo:/ordinary.bin",length,hash},{offset,131072,{},true});};
  auto complete=[&](r::Stream::Token t){while(!stream.step(t).ready){};++verified;return stream.take(t);};
  r::ArchiveIndex archive(stream,{{1,"demo:/ordinary.bin",131072}},
    {{1,1,65535,4101,{{0,4101,receipt0}}},{2,1,100000,4096,{{0,4096,receipt1}}}});
  auto a=archive.begin_at(1,0,4101).token,b=archive.begin_at(2,0,4096).token;
  need(stream.step(a,17).transferred==17&&stream.step(b,31).transferred==31);
  auto x=complete(a),y=complete(b);
  for(uint32_t i=0;i<x.size;++i)need(space.load<uint8_t>(x.address+i)==uint8_t((65535+i)*7+((65535+i)>>10)));
  for(uint32_t i=0;i<y.size;++i)need(space.load<uint8_t>(y.address+i)==uint8_t((100000+i)*7+((100000+i)>>10)));
  space.release(x);space.release(y);
  deny([&]{begin(131071,2,receipt0);},Fault::bounds);
  auto bad=receipt0;bad[0]^=1;auto t=begin(65535,4101,bad);
  deny([&]{while(!stream.step(t).ready){};},Fault::argument);
  t=begin(65535,4101,receipt0);stream.step(t,1);stream.cancel(t);
  deny([&]{stream.take(t);},Fault::stale);
  t=stream.begin_range({"demo:/movie.bik",84,receipt2},{0,131072,{},true});
  x=complete(t);auto index=r::bink::inspect_prefix(space,x,131072,receipt2);space.release(x);
  need(index.frames.size()==3);
  t=r::bink::begin_frame_chunk(stream,"demo:/movie.bik",index,2,index.frames.back().length-4,4,receipt3);
  x=complete(t);need(space.load<uint32_t>(x.address)==0);space.release(x);
  need(!stream.live()&&!service.live()&&!space.live()&&!space.leases());
  stream.shutdown();service.shutdown();auto stats=service.file_stats();need(!stats.open_files&&verified==4&&refusals==3);
  std::printf("ROMFS/file result: PASS\nFile seek: PASS\nVerified chunks: %u\nExpected refusals: %u\nBytes read: %llu\nBuffer size: %u\nOpen file handles: %zu\nAllocations: %zu\nLeases: %zu\nPASS=1 FAIL=0\n",verified,refusals,(unsigned long long)stats.bytes,r::Service::max_read,stats.open_files,space.live(),space.leases());return 0;
 }catch(const std::exception&e){std::printf("FAIL=1: %s\n",e.what());return 1;}
}
#ifdef __SWITCH__
int main(){
 if(!consoleInit(nullptr))return 2;
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);PadState pad{};padInitializeDefault(&pad);
 auto rc=romfsInit();std::printf("T550 synthetic filesystem probe\nPlatform init: %s\nSD: NOT TESTED\nBuild: %s\n",R_SUCCEEDED(rc)?"PASS":"FAIL",BUILD_REVISION);
 int result=1;if(R_SUCCEEDED(rc)){result=exercise("romfs:/resources");romfsExit();}else std::puts("FAIL=1");
 std::puts("Photograph screen; PLUS returns to hbmenu.");consoleUpdate(nullptr);
 while(appletMainLoop()){padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;svcSleepThread(16666667);}
 consoleExit(nullptr);return result;
}
#else
int main(int argc,char**argv){return argc==2?exercise(argv[1]):2;}
#endif
