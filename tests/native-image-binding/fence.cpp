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
// Independent PPC input. r3 supplies a verified body size. Compute the
// framed size and a second constant, then stop directly at the final STW.
constexpr std::array<uint32_t,19> play_words{
  0x7d4802a6,0x39230004,0x48000079,0x9141ffd0, // mflr, addi, bl, stw
  0x9421ff80,0x3d609400,0x396b1048,0x7d284b78, // stwu, lis, addi, mr
  0x60000000,0x38e0ffff,0x38e7002b,0x60000000, // nop, li, addi, nop
  0x910bfff8,0x90ebfffc,                       // two BE32 publications
  0xfa81fff8,0xfaa1fff0,0xfac1ffe8,0xfae1ffe0, // helper saves r20-r23
  0x4e800020};
using Play=h::PpcPrefix<0x94000000,14,play_words>;
enum class Trial {normal,word,order,width,shorter,legacy,stop,payload,update,wrong_register,overflow,
  thread,instance,lifetime,stack_owner,stack_bounds,stack_payload,lr_order,sp_order,
  foreign_word,missing_owner,swap_words,wrong_bytes,wrong_cr,wrong_xer,late_gpr,
  late_word,late_stack,late_lr,late_cr,late_xer,late_tls,tls_word,overlap,short_order,short_grants,
  altered_receipt,late_payload,rex_entry,shifted_entry,recommitted,module_entry,pcr_drift,template_drift,exit_as_lr};
void play(uint32_t body,Trial trial){
  using K=h::SiteKind;using E=h::ExactStep;using B=E::Base;
  h::Space space;h::ModuleLife module(7);h::Slots slots;auto token=slots.allocate();
  constexpr uint32_t root=0x94000000,sub=root+128,end=root+160,dest=root+4160;
  const bool bound_tls=trial>=Trial::module_entry;
  const bool rex=trial==Trial::rex_entry||bound_tls;
  std::vector<uint8_t> source(bound_tls?176:148);
  for(unsigned i=148;i<source.size();++i)source[i]=uint8_t(i);
  for(size_t i=0;i<play_words.size();++i)
    for(unsigned j=0;j<4;++j)source[(i<14?4*i:128+4*(i-14))+j]=uint8_t(play_words[i]>>(24-8*j));
  if(trial==Trial::word)source[7]^=1;
  auto digest=n::digest(source);
  n::Plan plan;
  plan.provenance=n::Provenance::original_synthetic;
  plan.module=7;plan.lifetime=1;plan.base=root;plan.entry=root;
  plan.limit=root+8192;plan.tls_address=root+4096;plan.tls_total_size=32;plan.tls_slots=64;
  plan.source=plan.code=plan.sdk=plan.runtime=digest;
  plan.regions={{1,root,4096,0,148,3948,4096,n::Rights::read_execute,n::Init::file_then_authored_zero,true,true},
                {2,root+4096,4096,0,0,4096,4096,n::Rights::read_write,n::Init::file_then_authored_zero,true,true}};
  if(bound_tls){
    plan.tls_file_size=plan.tls_total_size=28;
    plan.regions[1].source_offset=148;plan.regions[1].file_size=28;plan.regions[1].zero_size-=28;
  }
  h::Function functions[]={{root,Play::entry,"play",true},{sub,Play::helper,"save",true}};
  n::Boundary bounds[]={{root,56},{sub,20}};
  h::Site sites[]={{root,root,K::branch,0,0},{root+4,root,K::branch,0,0},
    {root+8,root,K::direct,0,sub},{root+12,root,K::write,4,0},{root+16,root,K::write,4,0},
    {root+20,root,K::branch,0,0},{root+24,root,K::branch,0,0},{root+28,root,K::branch,0,0},
    {root+32,root,K::branch,0,0},{root+36,root,K::branch,0,0},{root+40,root,K::branch,0,0},
    {root+44,root,K::branch,0,0},{root+48,root,K::write,4,0},{root+52,root,K::write,4,0},
    {sub,sub,K::write,8,0},{sub+4,sub,K::write,8,0},{sub+8,sub,K::write,8,0},
    {sub+12,sub,K::write,8,0},{sub+16,sub,K::ret,0,0}};
  if(trial==Trial::width)sites[13].width=8;
  uint32_t roots[]={root};h::ControlPlan route{sites,roots,end};
  n::CodeIdentity id{digest,digest,digest,digest,digest,n::contract_identity(bounds,route),
                     n::identity(plan),root,plan.tls_address};
  {
    n::Image image(space,plan,source,id.plan);
    n::Binding binding(image,space,module,id,id,functions,bounds,route,functions,n::ImportPolicy::no_function_imports);
    auto prepare=[&](uint32_t size){
      if(bound_tls)return binding.prepare_thread(slots,token,size);
      return std::make_unique<h::GuestThread>(space,module,slots,token,7,std::span<const std::byte>{},nullptr,
                                             rex?std::optional<uint32_t>(size):std::nullopt);
    };
    auto worker=rex?prepare(128*1024):nullptr;
    auto main_thread=prepare(65537);
    auto& guest=*main_thread;
    if(bound_tls){
      binding.startup(guest);
      check(guest.tls.size==284&&!guest.get_tls()&&guest.context.r2.u64==0&&guest.context.lr==0,"module seed");
      worker->set_tls(11);
      check(space.load<uint32_t>(worker->tls.address+28)==11&&!guest.get_tls(),"module TLS isolation");
      check(refuses([&]{image.unload();}),"module lease before scope");
    }
    if(rex){
      check(worker->identity!=guest.identity&&worker->stack.address==0x70010000&&
            worker->context.r1.u64==0x70030000&&guest.stack.address==0x70050000&&guest.stack.size==131072&&
            guest.context.r1.u64==0x70070000,"rounded main stack and direct SP");
      for(auto guard:{0x70000000u,0x70030000u,0x70040000u,0x70070000u})
        check(refuses([&]{space.read(guard,1);})&&refuses([&]{space.allocate(4096,guard);}),"reserved stack guard");
    }
    // Regenerate every grant and view after the substitution.
    if(trial==Trial::shifted_entry)guest.context.r1.u64-=16;
    if(trial==Trial::recommitted){space.decommit(guest.stack);space.commit(guest.stack);}
    auto& c=guest.context;auto sp=uint32_t(c.r1.u64);
    const auto incoming=bound_tls&&trial!=Trial::exit_as_lr?0u:end;
    c.lr=incoming;
    c.r3.u64=body+(trial==Trial::wrong_register);
    c.r20.u64=0x100000002ull;c.r21.u64=3;c.r22.u64=4;c.r23.u64=5;
    if(!rex)space.write(sp-128,std::array<std::byte,128>{});
    auto save=[&](uint32_t pc,int delta,uint32_t width,uint64_t value){
      return E{pc,B::current_sp,delta,space.view(sp+delta,width,h::Access::write),value};
    };
    E steps[]={{root},{root+4},{root+8},save(sub,-8,8,0x100000002ull),save(sub+4,-16,8,3),
      save(sub+8,-24,8,4),save(sub+12,-32,8,5),{sub+16},save(root+12,-48,4,incoming),
      save(root+16,-128,4,sp),{root+20},{root+24},{root+28},{root+32},{root+36},{root+40},{root+44},
      {root+48,B::fixed,dest,space.view(dest,4,h::Access::write),uint32_t(body+4)},
      {root+52,B::fixed,dest+4,space.view(dest+4,4,h::Access::write),42}};
    steps[9].update_sp=trial!=Trial::update;
    if(trial==Trial::order)std::swap(steps[3],steps[4]);
    if(trial==Trial::payload||trial==Trial::late_payload)steps[18].value=43;
    if(trial==Trial::overflow)steps[18].offset=0x100000000ll;
    // Independent fixture expectations, in dynamic order. No values are
    // inferred from a trace of the function under test.
    using W=n::PrefixAuthority::Write;
    const auto tid=guest.identity;
    auto data=image.handles()[1];
    W grants[]={{sub,sp-8,8,tid,0,0x100000002ull,guest.stack},
      {sub+4,sp-16,8,tid,0,3,guest.stack},{sub+8,sp-24,8,tid,0,4,guest.stack},
      {sub+12,sp-32,8,tid,0,5,guest.stack},{root+12,sp-48,4,tid,0,incoming,guest.stack},
      {root+16,sp-128,4,tid,0,sp,guest.stack},
      {root+48,dest,4,2,0,uint32_t(body+4),data},{root+52,dest+4,4,2,0,42,data}};
    if(rex)for(unsigned i=0;i<6;++i)grants[i].before=i<4?0xbebebebebebebebeull:0xbebebebeu;
    const auto next=sp-128,link=root+12;
    h::PrefixState order[]={{root,sp,incoming},{root+4,sp,incoming},{root+8,sp,incoming},
      {sub,sp,link},{sub+4,sp,link},{sub+8,sp,link},{sub+12,sp,link},{sub+16,sp,link},
      {root+12,sp,link},{root+16,sp,link},{root+20,next,link},{root+24,next,link},
      {root+28,next,link},{root+32,next,link},{root+36,next,link},{root+40,next,link},
      {root+44,next,link},{root+48,next,link},{root+52,next,link}};
    n::PrefixAuthority auth{tid,module.instance,1,guest.stack,guest.pcr,guest.tls,sp-128,sp,
                            {},{},{},{},order,grants};
    auth.tls_bytes.resize(guest.tls.size);
    if(bound_tls)for(unsigned i=0;i<28;++i)auth.tls_bytes[i]=std::byte(148+i);
    else auth.tls_bytes[h::GuestThread::static_tls_size+3]=std::byte{7};
    auth.gpr[1]=sp;auth.gpr[2]=rex?0:0x82020000;auth.gpr[3]=body;auth.gpr[13]=guest.pcr.address;
    auth.gpr[20]=0x100000002ull;auth.gpr[21]=3;auth.gpr[22]=4;auth.gpr[23]=5;
    if(trial==Trial::thread)auth.thread++;
    if(trial==Trial::instance)auth.module_instance++;
    if(trial==Trial::lifetime)auth.lifetime++;
    if(trial==Trial::stack_owner)grants[2].owner++;
    if(trial==Trial::stack_bounds)auth.stack_low++;
    if(trial==Trial::stack_payload)grants[5].after=steps[9].value=sp+16;
    if(trial==Trial::lr_order)order[3].lr=end;
    if(trial==Trial::sp_order)order[9].sp=next;
    if(trial==Trial::foreign_word)grants[6].allocation=guest.stack;
    if(trial==Trial::missing_owner)grants[7].owner=0;
    if(trial==Trial::swap_words)std::swap(grants[6],grants[7]);
    if(trial==Trial::wrong_bytes)grants[0].before=1;
    if(trial==Trial::wrong_cr)auth.cr[1]=1;
    if(trial==Trial::wrong_xer)auth.xer[2]=1;
    if(trial==Trial::short_order)auth.order=auth.order.first(18);
    if(trial==Trial::short_grants)auth.writes=auth.writes.first(7);
    if(trial==Trial::late_payload)grants[7].after=43;
    if(trial==Trial::tls_word||trial==Trial::overlap){
      auto bad=trial==Trial::tls_word?plan.tls_address:dest;
      grants[7].address=bad;steps[18].offset=bad;steps[18].view=space.view(bad,4,h::Access::write);
    }
    brutal::synthetic::CooperativeStop stop;
    if(trial==Trial::stop)stop.request();
    h::Scope scope(guest,functions,7,&stop,{},&route);
    bool bound=false,rejected=false,stopped=false;
    try{
      if(trial==Trial::legacy)binding.lend_exact(scope,sp,steps);
      else binding.lend_prefix(scope,sp,std::span(steps).first(trial==Trial::shorter?18:19),Play{},auth);
      if(trial==Trial::pcr_drift)space.store<uint32_t>(guest.pcr.address+0x74,worker->stack.address);
      if(trial==Trial::template_drift)space.store<uint32_t>(plan.tls_address,0);
      if(trial==Trial::late_gpr)c.r20.u64++;
      if(trial==Trial::late_word)space.store<uint32_t>(dest+4,99);
      if(trial==Trial::late_stack)space.store<uint64_t>(sp-8,99);
      if(trial==Trial::late_lr)c.lr+=4;
      if(trial==Trial::late_cr)c.cr7.set_raw(1);
      if(trial==Trial::late_xer)c.xer.ca=1;
      if(trial==Trial::late_tls)space.store<uint32_t>(guest.tls.address+32,8);
      if(trial==Trial::altered_receipt){auth.gpr.fill(1);order[3].lr=0;grants[7].before=1;}
      bound=true;binding.invoke(scope,root);
    }catch(const h::Error&){rejected=true;}
    catch(const h::Scope::Stopped& signal){stopped=signal.owner==&scope;}
    const bool ok=trial==Trial::rex_entry||trial==Trial::module_entry||trial==Trial::normal||trial==Trial::altered_receipt;
    const bool stack=ok||trial==Trial::late_payload;
    const bool late=(trial>=Trial::late_gpr&&trial<=Trial::late_tls)||trial==Trial::pcr_drift||trial==Trial::template_drift;
    check(bound==(stack||late||trial==Trial::stop)&&stopped==(trial==Trial::stop)&&rejected==(!ok&&!stopped),"prefix decision");
    check(scope.route_complete()==ok&&scope.completed_steps()==(ok?19:stack?18:0),"prefix cutoff");
    check(scope.calls==(stack?2:0)&&scope.writes==(stack?7u+ok:0u)&&!scope.reads,"prefix operations");
    check(space.load<uint32_t>(dest)==(stack?body+4:0)&&space.load<uint32_t>(dest+4)==(ok?42:trial==Trial::late_word?99:0),"prefix output");
    check(!space.load<uint32_t>(dest-4)&&!space.load<uint32_t>(dest+8),"prefix neighbours");
    check(c.r1.u64==(stack?sp-128:sp)&&c.lr==(stack?root+12:trial==Trial::late_lr?end+4:incoming),"prefix ABI");
    if(!stack){
      auto untouched=space.read(sp-128,128);
      if(trial==Trial::late_stack){check(untouched[127]==std::byte{99},"preserve drift");untouched[127]={};}
      check(std::all_of(untouched.begin(),untouched.end(),[rex](auto b){return b==std::byte(rex?0xbe:0);}),"no stack effect");
    }
    if(stack){
      check(space.load<uint64_t>(sp-8)==0x100000002ull&&space.load<uint64_t>(sp-16)==3&&
            space.load<uint64_t>(sp-24)==4&&space.load<uint64_t>(sp-32)==5,"prefix saves");
      check(space.load<uint32_t>(sp-48)==incoming&&space.load<uint32_t>(sp-128)==sp,"prefix backchain");
      check(c.r7.u64==42&&c.r10.u64==incoming&&c.r11.u64==0xffffffff94001048ull,"prefix registers");
    }
    check(refuses([&]{scope.invoke(root);}),"prefix single use");
  }
  slots.release(token);
  check(module.close()&&!space.live()&&!space.leases(),"prefix retirement");
}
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
  for(auto trial:{Trial::normal,Trial::word,Trial::order,Trial::width,Trial::shorter,Trial::legacy,
                  Trial::stop,Trial::payload,Trial::update,Trial::wrong_register,Trial::overflow})
    play(123,trial);
  std::puts("PLAY-01 trials=11");
  for(int i=int(Trial::thread);i<=int(Trial::late_payload);++i)play(123,Trial(i));
  std::printf("PLAY-02 trials=%d\n",int(Trial::late_payload)-int(Trial::thread)+1);
  for(auto trial:{Trial::rex_entry,Trial::shifted_entry,Trial::recommitted})play(123,trial);
  {
    h::Space isolated(3*65536);h::ModuleLife owner(8);h::Slots pool;auto slot=pool.allocate();
    auto before=h::Space::totals();
    check(refuses([&]{h::GuestThread t(isolated,owner,pool,slot,7,{},nullptr,1);})&&
          h::Space::totals()==before,"upper guard capacity rollback");
    check(refuses([&]{h::GuestThread t(isolated,owner,pool,slot,7,{},nullptr,UINT32_MAX);}),"stack round overflow");
    pool.release(slot);
  }
  std::puts("PLAY-03 trials=5");
  for(auto trial:{Trial::module_entry,Trial::pcr_drift,Trial::template_drift,Trial::exit_as_lr})play(123,trial);
  std::puts("PLAY-04 trials=4");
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
