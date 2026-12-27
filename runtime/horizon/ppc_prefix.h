// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "generated.h"

namespace brutal::horizon {
// Compile-time lowering only. An authored root and a separately placed
// direct helper. No instruction fetch from guest pointers or fallback.
template<uint32_t Base,size_t Split,auto Words>
struct PpcPrefix {
  static constexpr size_t count=Words.size();
  static_assert(count<=19&&Split>1&&Split<count&&Base&&!(Base&3));
  static_assert(uint64_t(Base)+4*count<=UINT32_MAX);

  static constexpr uint32_t stop_pc=Base+4*(Split-1);
  static constexpr size_t call=[]{
    size_t index=count;
    for(size_t i=0;i<count;++i)if(Words[i]>>26==18){
      if(index!=count||i>=Split-1||(Words[i]&3)!=1)return count;
      index=i;
    }
    return index;
  }();
  static_assert(call<Split-1&&Words[count-1]==0x4e800020u&&Words[Split-1]>>26==36);
  static constexpr int64_t displacement=int64_t(Words[call]&0x03fffffc)-
      ((Words[call]&0x02000000)?0x04000000:0);
  static constexpr int64_t target=int64_t(Base)+4*int64_t(call)+displacement;
  static_assert(target>0&&target+4*int64_t(count-Split)<=UINT32_MAX);
  static_assert(target>stop_pc||target+4*int64_t(count-Split)<=Base);
  static constexpr uint32_t helper_pc=uint32_t(target);
  static constexpr uint32_t pc(size_t i){
    return i<Split?uint32_t(Base+4*i):uint32_t(helper_pc+4*(i-Split));
  }
  static constexpr uint32_t link=Base+4*(call+1);
 private:
  friend class native_image::Binding;
  // PPCContext registers are not stored in architectural index order.
  static PPCRegister& reg(PPCContext& c,unsigned i){
    static constexpr PPCRegister PPCContext::* fields[]={
      &PPCContext::r0,&PPCContext::r1,&PPCContext::r2,&PPCContext::r3,
      &PPCContext::r4,&PPCContext::r5,&PPCContext::r6,&PPCContext::r7,
      &PPCContext::r8,&PPCContext::r9,&PPCContext::r10,&PPCContext::r11,
      &PPCContext::r12,&PPCContext::r13,&PPCContext::r14,&PPCContext::r15,
      &PPCContext::r16,&PPCContext::r17,&PPCContext::r18,&PPCContext::r19,
      &PPCContext::r20,&PPCContext::r21,&PPCContext::r22,&PPCContext::r23,
      &PPCContext::r24,&PPCContext::r25,&PPCContext::r26,&PPCContext::r27,
      &PPCContext::r28,&PPCContext::r29,&PPCContext::r30,&PPCContext::r31};
    return c.*fields[i];
  }
  template<size_t I> static void step(PPCContext& c){
    constexpr uint32_t w=Words[I],op=w>>26,t=(w>>21)&31,a=(w>>16)&31,b=(w>>11)&31;
    constexpr int64_t imm=int16_t(w&65535);
    auto& scope=Scope::current(c);
    scope.point(pc(I));
    if constexpr(op==18){
      c.lr=link;Scope::direct(&helper,c,nullptr);
    }else if constexpr(op==19){
      static_assert(I==count-1&&w==0x4e800020u);
    }else if constexpr(op==36||op==37||op==62){
      static_assert(a!=0&&(op!=62||(w&3)==0)&&(op!=37||(a==1&&t==1)));
      const auto base=reg(c,a).u64;
      // LIS sign extends. Accept only canonical zero/sign extension,
      // and never turn a wrapping displacement into a valid address.
      const auto low=uint32_t(base);
      const auto wide=int64_t(low)+imm;
      if((base!=low&&base!=uint64_t(int64_t(int32_t(low))))||wide<0||wide>UINT32_MAX)
        Scope::deny_instruction(c);
      auto ea=uint32_t(wide);
      if constexpr(op==62)Scope::store<uint64_t>(c,ea,reg(c,t).u64);
      if constexpr(op==36)Scope::store<uint32_t>(c,ea,uint32_t(reg(c,t).u64));
      if constexpr(op==37)Scope::store_update_sp<uint32_t>(c,ea,uint32_t(base));
    }else if constexpr(op==14||op==15){
      static_assert(t!=1&&t!=2&&t!=13);
      reg(c,t).u64=(a?reg(c,a).u64:0)+uint64_t(imm*(op==15?65536:1));
    }else if constexpr((w&0xfc1fffffu)==0x7c0802a6u){
      static_assert(t!=1&&t!=2&&t!=13);
      reg(c,t).u64=c.lr;
    }else if constexpr(op==31&&(w&2047)==888&&t==b){
      static_assert(a!=1&&a!=2&&a!=13);
      reg(c,a).u64=reg(c,t).u64;
    }else static_assert(w==0x60000000u,"unsupported prefix instruction");
  }
  template<size_t First,size_t... I> static void run(PPCContext& c,uint8_t* base,std::index_sequence<I...>){
    auto& s=Scope::current(c);
    if(base||!s.prefix_active())Scope::deny_instruction(c);
    (step<First+I>(c),...);
  }
 public:
  static void entry(PPCContext& c,uint8_t* base){run<0>(c,base,std::make_index_sequence<Split>{});}
  static void helper(PPCContext& c,uint8_t* base){run<Split>(c,base,std::make_index_sequence<count-Split>{});}
};
}
