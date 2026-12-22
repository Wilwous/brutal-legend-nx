// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#include "runtime/horizon/native_image_binding.h"
#include <cstdio>
#include <thread>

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
enum class Case {ok,raw,peek,alias,batch,edit,worker,foreign_context,adjacent,width,mode,payload,foreign,skip,repeat,bad_target,bad_return,
                 indirect,early,missing_ret,repeat_effect,context,revoked,stop,wrong_base,wrong_view,wrong_sp,overflow};
Case scenario;
constexpr uint32_t dest=root+4096+64;
h::Space* memory{};
h::Space::Handle data_handle{};
unsigned sp_case{};
void sp_helper(PPCContext& ctx,uint8_t*){
  if(sp_case==7)ctx.lr+=4;
  h::Scope::current(ctx).point(helper);
}
void sp_entry(PPCContext& ctx,uint8_t*){
  using S=h::Scope;
  auto& s=S::current(ctx);
  uint32_t old=uint32_t(ctx.r1.u64);
  s.point(root);S::store<uint64_t>(ctx,old-8,0x0102030405060708ull);
  s.point(root+4);
  if(sp_case==1)ctx.r1.u64=old-32;
  if(sp_case==2)S::store<uint64_t>(ctx,old-32,old);
  if(sp_case==3)pending_stop->request();
  S::store_update_sp<uint64_t>(ctx,old-32,sp_case==4?old+16:old);
  if(sp_case==5)ctx.r1.u64=old;
  if(sp_case==6)S::store_update_sp<uint64_t>(ctx,old-32,old);
  s.point(root+8);ctx.lr=root+12;S::direct(&sp_helper,ctx,nullptr);
  ctx.lr=exit_pc;s.point(root+12);
  S::store<uint32_t>(ctx,sp_case==8?old-16:uint32_t(ctx.r1.u64)-16,0xabcdef01);
  s.point(root+16);
  check(S::load<uint64_t>(ctx,uint32_t(ctx.r1.u64))==old,"backchain");
  s.point(root+20);
}
void exact_helper(PPCContext& ctx,uint8_t*){
  auto& s=h::Scope::current(ctx);
  if(scenario==Case::bad_return)ctx.lr+=4;
  s.point(helper);
}
void exact_entry(PPCContext& ctx,uint8_t*){
  using S=h::Scope;
  auto& s=S::current(ctx);
  if(scenario==Case::early)return;
  if(scenario==Case::foreign)s.point(helper);
  if(scenario!=Case::skip)s.point(root);
  if(scenario==Case::repeat)s.point(root);
  s.point(root+4);
  if(scenario==Case::raw)memory->store<uint32_t>(dest+4,42);
  if(scenario==Case::peek)(void)memory->load<uint32_t>(dest+4);
  if(scenario==Case::batch){
    h::Space::WordWrite w[]={{data_handle,dest+4,42}};
    memory->write_words(w);
  }
  if(scenario==Case::edit){
    auto r=memory->view(dest+4,4,h::Access::read);
    auto w=memory->view(dest+4,4,h::Access::write);
    memory->update(r,w,[](auto){check(false,"update callback");});
  }
  if(scenario==Case::worker){
    auto probe=[]{
      auto r=memory->view(dest+4,4,h::Access::read);
      check(refuses([&]{(void)memory->read(r);}),"retained read");
    };
#ifdef __SWITCH__
    probe();
#else
    std::thread t(probe);t.join();
#endif
  }
  if(scenario==Case::alias){
    auto v=memory->view(dest+4,4,h::Access::write);
    std::array<std::byte,4> b{std::byte{1}};
    check(refuses([&]{memory->write(v,b);}),"view denied");
  }
  if(scenario==Case::context)ctx.r1.u64-=16;
  if(scenario==Case::revoked){
#ifdef __SWITCH__
    memory->protect(data_handle,h::Permission::read);
#else
    std::thread revoke([]{memory->protect(data_handle,h::Permission::read);});
    revoke.join();
#endif
  }
  if(scenario==Case::stop)pending_stop->request();
  if(scenario==Case::foreign_context){
    PPCContext other{};
    check(refuses([&]{S::store<uint32_t>(other,dest,0x12345678);}),"wrong context");
    // Even catching the denial cannot authorize the subsequent correct store.
  }
  if(scenario==Case::mode)(void)S::load<uint32_t>(ctx,dest);
  if(scenario==Case::width)S::store<uint64_t>(ctx,dest,0x12345678);
  S::store<uint32_t>(ctx,dest+(scenario==Case::adjacent?4:0),scenario==Case::payload?0:0x12345678);
  if(scenario==Case::repeat_effect)S::store<uint32_t>(ctx,dest,0x12345678);
  s.point(root+8);ctx.lr=root+12;
  if(scenario==Case::indirect)S::indirect(ctx,nullptr,helper);
  if(scenario==Case::bad_target)S::direct(&exact_entry,ctx,nullptr);
  S::direct(&exact_helper,ctx,nullptr);
  ctx.lr=exit_pc;
  s.point(root+12);
  S::store<uint64_t>(ctx,uint32_t(ctx.r1.u64)-16,0x0102030405060708ull);
  s.point(root+16);
  check(S::load<uint32_t>(ctx,dest)==0x12345678,"scalar read");
  if(scenario!=Case::missing_ret)s.point(root+20);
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
    {
      using K=h::SiteKind;using E=h::ExactStep;using B=E::Base;
      h::Function fx[]={{root,exact_entry,"exact_entry",true},{helper,exact_helper,"exact_helper",true}};
      n::Boundary ranges[]={{root,24},{helper,4}};
      h::Site seq[]={{root,root,K::branch,0,0},{root+4,root,K::write,4,0},
        {root+8,root,K::direct,0,helper},{helper,helper,K::ret,0,0},
        {root+12,root,K::write,8,0},{root+16,root,K::read,4,0},{root+20,root,K::ret,0,0}};
      h::ControlPlan route{seq,roots,exit_pc};
      auto code=id;code.contracts=n::contract_identity(ranges,route);
      n::Binding exact(image,space,module,code,code,fx,ranges,route,fx,n::ImportPolicy::no_function_imports);
      memory=&space;data_handle=image.handles()[1];
      uint32_t sp=uint32_t(guest.context.r1.u64);
      {
        h::Scope observed_scope(guest,fx,7,nullptr,[](uint32_t){++observed;},&route);
        E start[]={{root}};
        check(refuses([&]{exact.lend_exact(observed_scope,sp,start);})&&
              refuses([&]{observed_scope.invoke(root);})&&!observed_scope.calls,"no observer fallback");
      }
      auto stale=space.view(extra.address,4,h::Access::write);
      space.decommit(extra);space.commit(extra);
      check(refuses([&]{space.validate_exact(stale,extra,extra.address,4,h::Access::write);}),"recommitted epoch");
      for(auto c:{Case::ok,Case::raw,Case::peek,Case::alias,Case::batch,Case::edit,Case::worker,Case::foreign_context,Case::adjacent,Case::width,Case::mode,Case::payload,Case::foreign,
                  Case::skip,Case::repeat,Case::bad_target,Case::bad_return,Case::indirect,Case::early,
                  Case::missing_ret,Case::repeat_effect,Case::context,Case::revoked,Case::stop,
                  Case::wrong_base,Case::wrong_view,Case::wrong_sp,Case::overflow}){
        scenario=c;guest.context.lr=exit_pc;guest.context.r1.u64=sp;
        space.store<uint64_t>(dest,0);space.store<uint64_t>(sp-16,0);
        brutal::synthetic::CooperativeStop stop;
        pending_stop=&stop;
        h::Scope scope(guest,fx,7,&stop,{},&route);
        E steps[]={{root},{root+4,B::fixed,dest,space.view(dest,4,h::Access::write),0x12345678},
          {root+8},{helper},{root+12,B::entry_sp,-16,space.view(sp-16,8,h::Access::write),0x0102030405060708ull},
          {root+16,B::fixed,dest,space.view(dest,4,h::Access::read)},{root+20}};
        if(c==Case::wrong_base)steps[4].base=B::r2;
        if(c==Case::wrong_view)steps[1].view=space.view(extra.address,4,h::Access::write);
        if(c==Case::overflow)steps[1].offset+=0x100000000ll;
        bool denied=false,stopped=false,bound=false;
        try{
          exact.lend_exact(scope,sp+(c==Case::wrong_sp?16:0),steps);bound=true;
          steps[1].offset+=4;
          exact.invoke(scope,root);
        }catch(const h::Error&){denied=true;}
         catch(const h::Scope::Stopped& e){stopped=e.owner==&scope;}
        if(c==Case::revoked)space.protect(data_handle,h::Permission::read_write);
        const bool ok=c==Case::ok,stack=ok||c==Case::missing_ret;
        const bool first=stack||c==Case::bad_target||c==Case::bad_return||c==Case::indirect||c==Case::repeat_effect;
        check(stopped==(c==Case::stop)&&denied==(!ok&&!stopped)&&scope.route_complete()==ok,"route outcome");
        check(bound==(c!=Case::wrong_sp&&c!=Case::wrong_base&&c!=Case::overflow&&c!=Case::wrong_view),"preflight");
        auto count=scope.completed_steps();
        size_t expected_cursor=ok?7:c==Case::missing_ret?6:c==Case::bad_return?3:first?2:
          !bound||c==Case::early||c==Case::foreign||c==Case::skip?0:1;
        check(count==expected_cursor,"cursor after refusal");
        check(refuses([&]{scope.invoke(root);})&&count==scope.completed_steps(),"sticky abort or terminal");
        check(scope.writes==unsigned(first)+unsigned(stack)&&scope.reads==unsigned(stack),"prefix effects");
        // Literal octets, independent of production scalar conversion.
        auto a=space.read(dest,8),b=space.read(sp-16,8);
        const unsigned expected[]={18,52,86,120,0,0,0,0};
        for(unsigned i=0;i<8;i++){
          check(std::to_integer<unsigned>(a[i])==(first?expected[i]:0),"image bytes");
          check(std::to_integer<unsigned>(b[i])==(stack?i+1:0),"stack bytes");
        }
        pending_stop=nullptr;
      }
      std::puts("exact cases=28");
    }
    {
      using E=h::ExactStep;using B=E::Base;using K=h::SiteKind;
      h::Function fx[]={{root,sp_entry,"sp_entry",true},{helper,sp_helper,"sp_helper",true}};
      n::Boundary ranges[]={{root,24},{helper,4}};
      h::Site seq[]={{root,root,K::write,8,0},{root+4,root,K::write,8,0},
        {root+8,root,K::direct,0,helper},{helper,helper,K::ret,0,0},
        {root+12,root,K::write,4,0},{root+16,root,K::read,8,0},{root+20,root,K::ret,0,0}};
      h::ControlPlan route{seq,roots,exit_pc};auto code=id;
      code.contracts=n::contract_identity(ranges,route);
      n::Binding exact(image,space,module,code,code,fx,ranges,route,fx,n::ImportPolicy::no_function_imports);
      uint32_t sp=uint32_t(guest.context.r1.u64);
      for(sp_case=0;sp_case<10;++sp_case){
        guest.context.r1.u64=sp;guest.context.lr=exit_pc;
        space.write(sp-64,std::array<std::byte,64>{});
        brutal::synthetic::CooperativeStop stop;pending_stop=&stop;
        h::Scope scope(guest,fx,7,&stop,{},&route);
        E steps[]={{root,B::entry_sp,-8,space.view(sp-8,8,h::Access::write),0x0102030405060708ull},
          {root+4,B::current_sp,-32,space.view(sp-32,8,h::Access::write),sp,true},
          {root+8},{helper},{root+12,B::current_sp,-16,space.view(sp-48,4,h::Access::write),0xabcdef01},
          {root+16,B::current_sp,0,space.view(sp-32,8,h::Access::read)},{root+20}};
        if(sp_case==9)steps[1].offset=16; // retained view does not match planned EA
        bool rejected=false,stopped=false,bound=false;
        try{exact.lend_exact(scope,sp,steps);bound=true;exact.invoke(scope,root);}
        catch(const h::Error&){rejected=true;}
        catch(const h::Scope::Stopped& e){stopped=e.owner==&scope;}
        bool ok=sp_case==0,first=sp_case!=9,updated=ok||(sp_case>=5&&sp_case<=8);
        check(bound==first&&rejected==(!ok&&sp_case!=3)&&stopped==(sp_case==3),"SP outcome");
        check(scope.route_complete()==ok,"SP complete");
        check(scope.writes==unsigned(first)+unsigned(updated)+unsigned(ok),"SP writes");
        check(space.load<uint64_t>(sp-8)==(first?0x0102030405060708ull:0),"pre-update bytes");
        check(space.load<uint64_t>(sp-32)==(updated?sp:0),"update backchain bytes");
        check(space.load<uint32_t>(sp-48)==(ok?0xabcdef01:0),"post-update bytes");
        check(space.load<uint32_t>(sp-16)==0,"old SP destination unchanged");
        if(sp_case!=1&&sp_case!=5)check(guest.context.r1.u64==(updated?sp-32:sp),"SP mutation");
        auto cursor=scope.completed_steps();
        check(refuses([&]{scope.invoke(root);})&&cursor==scope.completed_steps(),"SP terminal or refusal sticky");
      }
      pending_stop=nullptr;
      guest.context.r1.u64=sp;guest.context.lr=exit_pc;
      std::puts("SP cases=10");
    }
    space.release(extra);
  }
  slots.release(token);
  check(module.close() && !space.live() && !space.leases(),"cleanup");
  std::printf("failures=%u\n",failed);
  return failed?1:0;
}
