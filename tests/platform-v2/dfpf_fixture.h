// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "runtime/horizon/dfpf_frame.h"

// Authored test pair. Two rows, one selected frame, no title data.
struct FrameFixture {
  std::array<uint8_t,2116> header{};
  std::array<uint8_t,4096> payload{};
  static constexpr std::string_view name="test/leaf";
  static constexpr char body[]="1Item{Ref=@test/leaf;}";
  static constexpr uint32_t length=4+sizeof(body);
  uint32_t offset;
  static void put(auto& buf,size_t pos,uint32_t value){
    for(unsigned i=0;i<4;++i)buf[pos+i]=uint8_t(value>>(24-i*8));
  }
  explicit FrameFixture(bool compact):offset(compact?36:2048){
    put(header,0,0x64667066);put(header,4,compact?0x02010001:0x02000001);
    put(header,12,2048);put(header,20,2080);put(header,28,16);put(header,32,2);
    put(header,52,4096);put(header,60,2048);put(header,68,2096);
    put(header,76,2100);put(header,80,1);
    put(header,2064,length*512);put(header,2068,length*2);
    put(header,2072,offset*8+1);put(header,2076,(6u<<11)|(compact?0x82:2));
    std::copy_n("first",5,header.begin()+2080);
    std::copy(name.begin(),name.end(),header.begin()+2086);
    put(payload,offset,sizeof(body));
    std::copy_n(body,sizeof(body),payload.begin()+offset+4);
  }
  brutal::horizon::resources::DfpfFrame::Receipt receipt()const{
    using brutal::horizon::native_image::digest;
    return {"pair",std::string(name),header.size(),payload.size(),1,offset,length,
            digest(std::span(header).first(88)),digest(std::span(header).subspan(2064,16)),
            digest(std::span(payload).subspan(offset,length))};
  }
  std::array<brutal::horizon::resources::Manifest,2> files()const{
    return {{{"pair.~h",header.size(),{},true},{"pair.~p",payload.size(),{},true}}};
  }
};
