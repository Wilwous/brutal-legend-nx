// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
// Host proof harness only. No title instruction, execution grant or module export.
#include "runtime/horizon/writable_image.h"
#include <cstdio>
#include <thread>

namespace h=brutal::horizon;
namespace rw=h::writable_image;
using Pair=std::array<uint32_t,2>;
using Slot=std::shared_ptr<const Pair>;
constexpr Pair result{0x12345678,0xabcdef01};
static void check(bool ok){if(!ok)throw std::runtime_error("isolation assertion");}
static void denied(h::Fault fault,auto f){
  try{f();}catch(const h::Error& e){check(e.fault==fault);return;}
  throw std::runtime_error("unexpected acceptance");
}
struct Abort {};
// Only this thread can reach Space, Region, borrows and module. In particular,
// never pass this Space to a guest, callback, diagnostic sink or another thread.
static bool prepare(Slot& slot,int fail,uint8_t seed){
  check(!brutal::diagnostic::current_trace());
  h::Space space(65536);
  h::ModuleLife module(17);
  std::array<uint8_t,8> initial{};
  initial.fill(seed);
  auto hash=rw::digest(initial);
  constexpr uint32_t base=0x200000;
  rw::Source src{module.identity,module.instance,0,8,base,hash,hash,rw::Authority::original_synthetic};
  Pair snapshot{};
  int stage=0;
  auto point=[&]{if(stage++==fail)throw Abort{};};
  try{
    rw::Region region(space,module,src,initial,rw::identity(src));
    {
      auto access=region.acquire(module,region.reference());
      auto handle=access.registration();
      denied(h::Fault::ownership,[&]{space.decommit(handle);});
      point();
      for(unsigned i=0;i<2;++i){
        std::array<std::byte,4> wire{};
        for(unsigned j=0;j<4;++j)wire[j]=std::byte((result[i]>>(24-j*8))&255);
        // Deliberately model torn stores. Production store width is unchanged.
        access.write(i*4,std::span(wire).first(2));
        point();
        if(fail==6 && i==1)space.protect(handle,h::Permission::read);
        access.write(i*4+2,std::span(wire).last(2));
        point();
      }
      for(unsigned i=0;i<2;++i)snapshot[i]=space.load<uint32_t>(base+4*i);
      check(snapshot==result);
    }
    check(region.close());
    denied(h::Fault::bounds,[&]{space.read(base,4);});
    check(module.close() && !space.live() && !space.leases());
    auto value=std::make_shared<const Pair>(snapshot);
    point();
    std::shared_ptr<const Pair> empty;
    return std::atomic_compare_exchange_strong_explicit(&slot,&empty,value,std::memory_order_release,std::memory_order_relaxed);
  }catch(const Abort&){return false;}
}
static void geometry(){
  h::Space s(65536),other(65536);
  constexpr uint32_t sp=0x300000;
  auto stack=s.allocate(4096,sp-4096);
  auto words=s.allocate(8,sp);
  auto pcr=s.allocate(4096,sp+4096),tls=s.allocate(4096,sp+8192);
  auto foreign=other.allocate(4096,sp-4096);
  {
    h::Space::Lease a(s,stack),b(s,words),c(s,pcr),d(s,tls);
    for(auto offset:{40u,32u,24u,16u,8u,496u})
      s.validate_owned_window(stack,sp-offset,offset==8||offset==496?4:8,h::Access::write,true);
    s.validate_owned_window(words,sp,8,h::Access::write,true);
    // Aligned candidate SP+16 places the save at -16 inside the image.
    static_assert((sp+16)%16==0);
    denied(h::Fault::bounds,[&]{s.validate_owned_window(stack,(sp+16)-16,8,h::Access::write);});
    denied(h::Fault::ownership,[&]{s.validate_owned_window(foreign,sp-40,8,h::Access::write);});
    denied(h::Fault::bounds,[&]{s.reserve_slice(8,0xfffffffc);});
    denied(h::Fault::ownership,[&]{s.decommit(pcr);});
    denied(h::Fault::ownership,[&]{s.release(tls);});
    s.protect(words,h::Permission::read);
    denied(h::Fault::protection,[&]{s.store<uint32_t>(sp,1);});
  }
  auto stale=s.view(sp,4,h::Access::read);
  s.decommit(words);s.commit(words);
  denied(h::Fault::stale,[&]{s.read(stale);});
  for(auto h:{tls,pcr,words,stack})s.release(h);
  other.release(foreign);
}
int main(){
  geometry();
  for(int fail=0;fail<=6;++fail){
    Slot slot{};
    if(fail==6)denied(h::Fault::protection,[&]{prepare(slot,fail,0);});
    else check(!prepare(slot,fail,0));
    check(!std::atomic_load(&slot) && !rw::Region::registrations() && h::Space::totals()==std::pair<size_t,size_t>{});
  }
  Slot slot{};
  std::thread reader([&]{
    auto seen=std::atomic_load_explicit(&slot,std::memory_order_acquire);
    while(!seen){std::this_thread::yield();seen=std::atomic_load_explicit(&slot,std::memory_order_acquire);}
    check(*seen==result);
  });
  check(prepare(slot,-1,0));reader.join();
  auto first=std::atomic_load(&slot);
  check(!prepare(slot,-1,255) && std::atomic_load(&slot)==first);
  check(!rw::Region::registrations() && h::Space::totals()==std::pair<size_t,size_t>{});
  std::puts("private aborts=7 publication=1 conflict=1 allocations=0 leases=0");
}
