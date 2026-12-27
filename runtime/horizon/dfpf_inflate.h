// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "space.h"

namespace brutal::horizon::resources::detail {
// RFC 1950/1951 subset observed in short receipted frames. One final
// dynamic block, complete trees, no dictionary or concatenated members.
class FrameInflate {
  std::span<const std::byte> data_;
  size_t bit_{};
  static void check(bool valid){
    if(!valid)throw Error(Fault::argument,"invalid frame deflate stream");
  }
  unsigned bits(unsigned n){
    check(n<=13 && bit_+n<=data_.size()*8);
    unsigned value=0;
    for(unsigned i=0;i<n;++i,++bit_)
      value|=((std::to_integer<unsigned>(data_[bit_/8])>>(bit_%8))&1u)<<i;
    return value;
  }
  struct Tree {
    std::array<unsigned,16> counts{};
    std::array<uint16_t,288> symbols{};
    explicit Tree(std::span<const uint8_t> widths){
      check(widths.size()<=symbols.size());
      for(auto w:widths){check(w<=15);if(w)++counts[w];}
      unsigned available=1,pos=0;
      for(unsigned w=1;w<=15;++w){
        available*=2;
        check(counts[w]<=available);
        available-=counts[w];
        for(size_t i=0;i<widths.size();++i)
          if(widths[i]==w)symbols[pos++]=uint16_t(i);
      }
      check(available==0);
    }
    unsigned next(FrameInflate& input)const{
      unsigned first=0,base=0,code=0;
      for(unsigned w=1;w<=15;++w){
        code=2*code+input.bits(1);
        if(code>=first && code-first<counts[w])return symbols[base+code-first];
        base+=counts[w];first=2*(first+counts[w]);
      }
      throw Error(Fault::argument,"invalid frame code");
    }
  };
 public:
  static constexpr uint32_t max_output=16384;
  static std::vector<uint8_t> decode(std::span<const std::byte> input,uint32_t expected,
                                     const std::atomic_bool& stop){
    if(input.size()<8||input.size()>4096||!expected||expected>max_output)
      throw Error(Fault::bounds,"frame decode budget");
    check(input[0]==std::byte{0x78}&&input[1]==std::byte{0xda});
    FrameInflate reader;
    reader.data_=input.subspan(2,input.size()-6);
    auto get=[&](unsigned n){return reader.bits(n);};
    check(get(3)==5);
    const unsigned literals=get(5)+257;
    const unsigned distances=get(5)+1;
    const unsigned codes=get(4)+4;
    check(literals<=286&&distances<=30);
    constexpr unsigned order[]{16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    std::array<uint8_t,19> alphabet{};
    for(unsigned i=0;i<codes;++i)alphabet[order[i]]=uint8_t(get(3));
    Tree lengths(alphabet);
    std::array<uint8_t,316> widths{};
    const unsigned total=literals+distances;
    for(unsigned i=0;i<total;){
      const auto x=lengths.next(reader);
      if(x<16){widths[i++]=uint8_t(x);continue;}
      check(x!=16||i!=0);
      const auto n=x==16?3+get(2):x==17?3+get(3):11+get(7);
      check(n<=total-i);
      const uint8_t value=x==16?widths[i-1]:0;
      std::fill_n(widths.begin()+i,n,value);i+=n;
    }
    check(widths[256]!=0);
    Tree literal(std::span<const uint8_t>(widths.data(),literals));
    Tree distance(std::span<const uint8_t>(widths.data()+literals,distances));
    constexpr unsigned sizes[]{3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
                               35,43,51,59,67,83,99,115,131,163,195,227,258};
    std::vector<uint8_t> out(expected);
    size_t pos=0;
    for(;;){
      if(stop.load())throw Error(Fault::stale,"frame cancelled");
      const auto x=literal.next(reader);
      if(x==256)break;
      check(pos<expected);
      if(x<256){out[pos++]=uint8_t(x);continue;}
      check(x<=285);
      const auto n=sizes[x-257]+get(x<265||x==285?0:(x-261)/4);
      const auto d=distance.next(reader);
      const auto extra=d<4?0:d/2-1;
      const auto back=d<4?d+1:((2+(d&1))<<extra)+1+get(extra);
      check(!(x==284&&n==258));
      check(back<=pos&&n<=expected-pos);
      for(unsigned j=0;j<n;++j){out[pos]=out[pos-back];++pos;}
    }
    check(pos==expected&&(reader.bit_+7)/8==reader.data_.size());
    uint32_t a=1,b=0,sum=0;
    for(auto byte:out){a=(a+byte)%65521;b=(b+a)%65521;}
    for(auto byte:input.last(4))sum=(sum<<8)|std::to_integer<uint32_t>(byte);
    check(sum==((b<<16)|a));
    return out;
  }
};
}
