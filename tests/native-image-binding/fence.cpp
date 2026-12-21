// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#include "runtime/horizon/native_image_binding.h"
#include <cstdio>

namespace h=brutal::horizon;
namespace n=h::native_image;
namespace {
constexpr uint32_t root=0x44000000, helper=root+24, exit_pc=root+32;
unsigned observed{},entered{},failed{};
brutal::synthetic::CooperativeStop* pending_stop{};
void check(bool ok,const char* name){
  if(!ok){std::printf("FAIL %s\n",name);++failed;}
}
bool refuses(auto f){
  try{f();}catch(const h::Error&){return true;}
  return false;
}
void target(PPCContext&,uint8_t*){++entered;}
void entry(PPCContext& ctx,uint8_t*){
  auto& scope=h::Scope::current(ctx);
  if(pending_stop){
    scope.point(root+4);
    pending_stop->request();
    h::Scope::store<uint32_t>(ctx,root+4096,0xdeadbeef);
    return;
  }
  check(refuses([&]{scope.point(root+12);}) && observed==0,"unknown site leaked");
  check(refuses([&]{scope.point(helper);}) && observed==0,"foreign site leaked");
  ctx.last_indirect_target=17;
  check(refuses([&]{h::Scope::indirect(ctx,nullptr,helper);}) &&
        ctx.last_indirect_target==17 && !entered,"denied indirect changed context");
  scope.point(root);
  check(observed==1,"admitted branch");
  scope.point(root+16);
  ctx.lr=root+20;
  h::Scope::indirect(ctx,nullptr,helper);
  check(ctx.last_indirect_target==helper && entered==1,"admitted indirect");
  ctx.lr=exit_pc;
}
}
int main(){
  h::Space space;
  h::ModuleLife module(7);
  h::Slots slots;
  auto token=slots.allocate();
  std::array<uint8_t,32> bytes{};
  auto digest=n::digest(bytes);
  n::Plan plan;
  plan.provenance=n::Provenance::original_synthetic;
  plan.module=7;plan.lifetime=1;plan.base=root;plan.entry=root;
  plan.limit=root+8192;plan.tls_address=root+4096;plan.tls_total_size=32;plan.tls_slots=64;
  plan.source=plan.code=plan.sdk=plan.runtime=digest;
  plan.regions={{1,root,4096,0,32,4064,4096,n::Rights::read_execute,n::Init::file_then_authored_zero,true,true},
                {2,root+4096,4096,0,0,4096,4096,n::Rights::read_write,n::Init::file_then_authored_zero,true,true}};
  h::Function functions[]={{root,entry,"entry",true},{helper,target,"helper",true}};
  n::Boundary bounds[]={{root,20},{helper,4}};
  h::Site sites[]={{root,root,h::SiteKind::branch,0,0},{root+4,root,h::SiteKind::write,4,0},
                   {root+16,root,h::SiteKind::indirect,0,helper},{helper,helper,h::SiteKind::ret,0,0}};
  uint32_t roots[]={root};
  h::ControlPlan control{sites,roots,exit_pc};
  n::CodeIdentity id{digest,digest,digest,digest,digest,n::contract_identity(bounds,control),
                     n::identity(plan),root,plan.tls_address};
  {
    n::Image image(space,plan,bytes,id.plan);
    n::Binding binding(image,space,module,id,id,functions,bounds,control,functions,n::ImportPolicy::no_function_imports);
    h::GuestThread guest(space,module,slots,token);
    guest.context.lr=exit_pc;
    auto extra=space.allocate(4096);
    {
      h::Scope scope(guest,functions,7,nullptr,{},&control);
      scope.lend(extra);
      check(refuses([&]{binding.lend(scope);}),"preexisting foreign grant");
    }
    {
      h::Scope scope(guest,functions,7,nullptr,[](uint32_t){++observed;},&control);
      binding.lend(scope);
      auto pins=space.leases();
      check(refuses([&]{scope.lend(extra);}) && space.leases()==pins,"late foreign grant");
      binding.invoke(scope,root);
    }
    {
      brutal::synthetic::CooperativeStop stop;
      h::Scope scope(guest,functions,7,&stop,[](uint32_t){++observed;},&control);
      binding.lend(scope);observed=0;
      stop.request();
      bool stopped=false;
      try{binding.invoke(scope,root);}catch(const h::Scope::Stopped& s){stopped=s.owner==&scope;}
      check(stopped && !observed && !scope.calls,"stop before dispatch");
    }
    {
      brutal::synthetic::CooperativeStop stop;
      h::Scope scope(guest,functions,7,&stop,{},&control);
      binding.lend(scope);
      pending_stop=&stop;
      bool stopped=false;
      try{binding.invoke(scope,root);}catch(const h::Scope::Stopped& s){stopped=s.owner==&scope;}
      pending_stop=nullptr;
      check(stopped && !scope.writes && !space.load<uint32_t>(root+4096),"stop between site and store");
    }
    {
      h::Scope scope(guest,functions,7,nullptr,{},&control);
      auto pins=space.leases();
      h::Space::Handle duplicate[]{extra,extra};
      check(refuses([&]{binding.lend(scope,duplicate);}) && space.leases()==pins,"rollback grants");
      binding.lend(scope,std::span(duplicate).first(1));
      scope.admit_range(extra.address,4);
      check(refuses([&]{scope.lend(extra);}),"supplemental grant set frozen");
    }
    space.release(extra);
  }
  slots.release(token);
  check(module.close() && !space.live() && !space.leases(),"cleanup");
  std::printf("failures=%u\n",failed);
  return failed?1:0;
}
