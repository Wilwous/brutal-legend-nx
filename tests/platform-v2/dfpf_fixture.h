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

// zlib level 9 on the authored body below. One dynamic block.
struct PackedFixture : FrameFixture {
  static constexpr std::array<uint8_t,86> encoded{{
    0x78,0xda,0xed,0xc9,0xbd,0x0d,0x80,0x20,0x10,0x80,0xd1,0x9b,
    0xc2,0x35,0x0c,0xfe,0x54,0x84,0x84,0xd6,0x31,0x2c,0x4e,0x28,
    0x34,0x18,0x38,0x2b,0xe3,0x4e,0x8e,0xe8,0x14,0x76,0xdf,0x6b,
    0x9f,0x48,0xf7,0xba,0xc5,0xf4,0xb8,0x53,0x2d,0xd7,0x19,0xa2,
    0x69,0xb3,0x7e,0xd7,0x75,0xf3,0xc5,0xb2,0xd6,0xe0,0x86,0x71,
    0x9a,0x3d,0x49,0x92,0x24,0x49,0x92,0x24,0x49,0x92,0x24,0x49,
    0x92,0x24,0x49,0x92,0x24,0x49,0xfe,0x9c,0x8f,0x7c,0x67,0x17,
    0xd7,0xd0,
  }};
  std::vector<uint8_t> plain;
  PackedFixture():FrameFixture(true){
    std::string text="1Item{";
    for(unsigned i=0;i<200;++i)text+="group=@test/leaf;other=12345;";
    text+='}';
    plain.resize(4+text.size()+1);
    put(plain,0,uint32_t(text.size()+1));
    std::copy(text.begin(),text.end(),plain.begin()+4);
    put(header,2064,uint32_t(plain.size()*512));
    put(header,2068,uint32_t(encoded.size()*2));
    put(header,2076,(6u<<11)|0x14);
    std::copy(encoded.begin(),encoded.end(),payload.begin()+offset);
  }
  brutal::horizon::resources::DfpfFrame::Compressed compressed()const{
    using brutal::horizon::native_image::digest;
    auto r=receipt();
    r.length=encoded.size();
    r.frame=digest(encoded);
    return {r,uint32_t(plain.size()),digest(plain)};
  }
};
