// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "native_image_plan.h"
#include "ppc_prefix.h"
namespace brutal::horizon::native_image {
struct CodeIdentity {Digest source,ppc,generated,sdk,runtime,contracts,plan;uint32_t entry,tls;bool operator==(const CodeIdentity&)const=default;};
struct Boundary {uint32_t pc,size;};
enum class ImportPolicy {compare_leaf,no_function_imports};
inline Digest contract_identity(std::span<const Boundary>bounds,const ControlPlan&control){
 std::vector<uint8_t>bytes;auto n=[&](uint64_t v){for(int i=7;i>=0;--i)bytes.push_back(uint8_t(v>>(8*i)));};
 n(bounds.size());for(auto b:bounds){n(b.pc);n(b.size);}n(control.sites.size());for(auto s:control.sites){n(s.pc);n(s.owner);n(uint32_t(s.kind));n(s.width);n(s.target);}n(control.roots.size());for(auto root:control.roots)n(root);n(control.exit);return digest(bytes);
}
// Independently supplied expectations for the isolated prefix only.
// An image owner is a Plan region identity. Stack writes use the thread id.
// No descriptor can turn a title image into an admitted synthetic plan.
struct PrefixAuthority {
  struct Write {
    uint32_t pc,address,width;
    uint64_t owner,before,after;
    Space::Handle allocation;
  };
  uint64_t thread,module_instance,lifetime;
  Space::Handle stack,pcr,tls;
  uint32_t stack_low,stack_limit;
  std::array<uint64_t,32> gpr;
  std::array<uint32_t,8> cr;
  std::array<uint8_t,3> xer;
  std::vector<std::byte> tls_bytes;
  std::span<const PrefixState> order;
  std::span<const Write> writes;
};
class Binding {
 // The caller's spans may change or expire. Keep dispatch metadata alive
 // through the last scope loan, including its non-owning function names.
 struct Map {
  std::vector<Function> functions;
  std::vector<std::string> names;
  std::vector<Site> sites;
  std::vector<uint32_t> roots;
  ControlPlan control;
  Map(std::span<const Function> f,const ControlPlan& c)
    :functions(f.begin(),f.end()),sites(c.sites.begin(),c.sites.end()),
     roots(c.roots.begin(),c.roots.end()),control{sites,roots,c.exit}{
   names.reserve(f.size());
   for(auto& fn:functions){names.emplace_back(fn.name);fn.name=names.back();}
  }
 };
 Image& image_;Space& space_;ModuleLife& module_;
 std::shared_ptr<const Map> map_;
 static bool same(Function a,Function b){
  return a.address==b.address&&a.implementation==b.implementation&&a.name==b.name&&
         a.strict==b.strict&&a.finite_fpr==b.finite_fpr;
 }
 void validate_image()const{
  require(image_.admitted()&&&image_.space_==&space_,"closed/foreign image");
  for(auto& view:image_.initialized_)space_.validate_readable(view);
 }
 void check_layout(GuestThread& guest)const{
  const auto& p=image_.plan();
  require(guest.tls_extent_==p.tls_total_size,"thread TLS layout");
  if(guest.template_view_){
   require(guest.template_pin_.has_value(),"retired module thread");
   space_.validate_readable(*guest.template_view_);
  }else require(p.tls_total_size==GuestThread::static_tls_size,"missing module TLS source");
 }
 public:
 Binding(Image&i,Space&s,ModuleLife&m,CodeIdentity actual,const CodeIdentity&trusted,std::span<const Function>functions,std::span<const Boundary>bounds,const ControlPlan&control,std::span<const Function>trusted_functions,ImportPolicy imports=ImportPolicy::compare_leaf):image_(i),space_(s),module_(m){
  validate_image();
  auto&p=i.plan();require(i.admitted()&&m.identity==p.module&&actual==trusted,"native binding identity");
  require(actual.plan==i.fingerprint(),"exact admitted plan identity");
  require(actual.source==p.source&&actual.generated==p.code&&actual.sdk==p.sdk&&actual.runtime==p.runtime&&actual.entry==p.entry&&actual.tls==p.tls_address,"plan/code/startup mismatch");
  require(contract_identity(bounds,control)==actual.contracts,"control/boundary identity");
  require(actual.ppc!=Digest{}&&actual.contracts!=Digest{}&&functions.size()==bounds.size()&&functions.size()<=32,"function/contract extent");
  require(functions.size()==trusted_functions.size(),"trusted map extent");
  bool entry=false;for(size_t n=0;n<functions.size();++n){auto f=functions[n];auto b=bounds[n];auto trusted_function=trusted_functions[n];require(same(f,trusted_function),"trusted generated function map");require(f.address==b.pc&&b.size&&f.implementation&&f.strict,"function identity/boundary");
   bool owned=false;for(auto&r:p.regions)if(b.pc>=r.address&&uint64_t(b.pc)+b.size<=uint64_t(r.address)+r.file_size&&(r.rights==Rights::read_execute||(imports==ImportPolicy::compare_leaf&&b.pc==0x82030004)))owned=true;require(owned,"unbacked function");
   if(f.address==p.entry)entry=true;
   for(size_t j=0;j<n;++j)require(f.address!=functions[j].address&&f.name!=functions[j].name&&f.implementation!=functions[j].implementation,"duplicate binding");
  }require(entry,"missing bound entry");
  for(auto site:control.sites){bool owned=false;for(auto b:bounds)if(site.owner==b.pc&&site.pc>=b.pc&&uint64_t(site.pc)+4<=uint64_t(b.pc)+b.size)owned=true;require(owned,"site/function mismatch");}
  require(imports==ImportPolicy::compare_leaf||imports==ImportPolicy::no_function_imports,"unknown native import policy");
  require(p.imports==(imports==ImportPolicy::compare_leaf?std::vector<Import>{{0x11b,1}}:std::vector<Import>{}),"selected native import manifest");
  map_=std::make_shared<const Map>(functions,control);
 }
 // The thread retains the exact image mapping through TLS teardown.
 std::unique_ptr<GuestThread> prepare_thread(Slots& slots,Slots::Token token,uint32_t stack_size){
  validate_image();
  const auto& p=image_.plan();
  require(p.tls_file_size==28&&p.tls_total_size==28,"module entry TLS profile");
  for(auto h:image_.handles()){
   if(p.tls_address<h.address||uint64_t(p.tls_address)+p.tls_file_size>uint64_t(h.address)+h.size)continue;
   Space::Lease pin(space_,h);
   validate_image();
   auto view=space_.view(p.tls_address,p.tls_file_size,Access::read);
   auto bytes=space_.read(view);
   auto thread=std::make_unique<GuestThread>(space_,module_,slots,token,0,bytes,diagnostic::current_trace(),stack_size,p.tls_total_size);
   thread->template_pin_.emplace(std::move(pin));
   thread->template_view_=view;
   return thread;
  }
  throw Error(Fault::ownership,"module TLS source");
 }
 // Only the trusted host assembling a fixture can select supplemental
 // allocations. No late additions once the dispatch map is installed.
 void lend(Scope& scope,std::span<const Space::Handle> supplemental={}){
  require(scope.belongs_to(module_,space_)&&!scope.image_guard_&&!scope.calls&&scope.plan_,
          "foreign or already used native scope");
  check_layout(scope.guest_);
  // Constructor loans are the guest stack, PCR and TLS. No foreign window
  // may ride along when this scope becomes an image-bound dispatcher.
  require(scope.loans_.size()==3 && scope.pins_.size()==3,"unexpected pre-bound loan");
  auto& plan=*scope.plan_;
  require(std::equal(scope.functions_.begin(),scope.functions_.end(),map_->functions.begin(),map_->functions.end(),same)
          &&plan.exit==map_->control.exit&&std::equal(plan.roots.begin(),plan.roots.end(),map_->roots.begin(),map_->roots.end())
          &&std::equal(plan.sites.begin(),plan.sites.end(),map_->sites.begin(),map_->sites.end(),
            [](Site a,Site b){return a.pc==b.pc&&a.owner==b.owner&&a.kind==b.kind&&a.width==b.width&&a.target==b.target;}),
          "scope dispatch contract mismatch");
  validate_image();
  const auto first=scope.loans_.size();
  try{
   for(auto h:image_.handles())scope.lend(h);
   for(auto h:supplemental)scope.lend(h);
   // All registrations are pinned now. Recheck the exact initialized
   // generations after acquiring leases and permissions again at dispatch.
   std::vector<Space::Handle> writable;
   for(size_t i=0;i<image_.handles_.size();++i)
    if(image_.plan_.regions[i].rights==Rights::read_write)writable.push_back(image_.handles_[i]);
   auto guard=[map=map_,views=image_.initialized_,rw=std::move(writable),&space=space_,
               &guest=scope.guest_,entry=image_.plan_.entry,tls=image_.plan_.tls_address,
               bytes=image_.plan_.tls_file_size](uint32_t root){
    (void)map;
    for(auto& v:views)space.validate_readable(v);
    if(root==entry&&bytes)guest.validate_static_tls(space.checked_read(tls,bytes,true));
    for(auto h:rw)require(space.info(h).permission==Permission::read_write,"native entry RW revoked");
   };
   validate_image();
   scope.image_guard_=std::move(guard);
  }catch(...){
   while(scope.loans_.size()>first){scope.pins_.pop_back();scope.loans_.pop_back();}
   throw;
  }
  scope.functions_=map_->functions;
  scope.plan_=&map_->control;
 }
 void startup(GuestThread&guest){
  validate_image();
  require(guest.belongs_to(module_)&&&guest.space()==&space_,"startup module/space");
  check_layout(guest);
  auto bytes=image_.plan().tls_file_size;
  if(bytes)guest.validate_static_tls(space_.read(image_.plan().tls_address,bytes));
  else guest.validate_static_tls({});
 }
 // Host-selected straight-line profile with at most one matched direct call.
 // The route is a trusted input. Site metadata comes from the frozen map.
 void lend_exact(Scope& s,uint32_t sp,std::span<const ExactStep> steps){
  bind_steps(s,sp,steps,0,0);
 }
 template<uint32_t Base,size_t Split,auto Words>
 void lend_prefix(Scope& s,uint32_t sp,std::span<const ExactStep> steps,PpcPrefix<Base,Split,Words>,const PrefixAuthority& auth){
  using P=PpcPrefix<Base,Split,Words>;
  try{
   require(map_->functions.size()==2&&map_->sites.size()==P::count&&steps.size()==P::count&&
           image_.plan().entry==Base,"prefix extent");
   for(auto f:map_->functions)
    require((f.address==Base&&f.implementation==&P::entry)||
            (f.address==P::helper_pc&&f.implementation==&P::helper),"prefix implementation");
   validate_image();
   for(size_t i=0;i<P::count;++i){
    const auto pc=P::pc(i);
    require(space_.load<uint32_t>(pc)==Words[i],"prefix source word");
    const auto op=Words[i]>>26;
    auto kind=op==18?SiteKind::direct:op==19?SiteKind::ret:
              (op==36||op==37||op==62)?SiteKind::write:SiteKind::branch;
    auto site=std::find_if(map_->sites.begin(),map_->sites.end(),[&](Site a){return a.pc==pc;});
    require(site!=map_->sites.end()&&site->kind==kind&&site->owner==(i<Split?Base:P::helper_pc)&&
            site->width==(kind==SiteKind::write?(op==62?8:4):0)&&
            site->target==(op==18?P::helper_pc:0),"prefix site");
    auto step=std::find_if(steps.begin(),steps.end(),[&](const ExactStep& e){return e.pc==pc;});
    require(step!=steps.end()&&step->update_sp==(op==37),"prefix update");
    if(kind==SiteKind::write)
     require((((Words[i]>>16)&31)==1)==(step->base==ExactStep::Base::current_sp),"prefix base");
   }
   require(auth.order.size()==steps.size()&&auth.writes.size()==8,"prefix evidence extent");
   bind_steps(s,sp,steps,P::stop_pc,P::link);
   qualify_prefix<P>(s,auth);
  }catch(...){s.aborted_=true;throw;}
 }
 private:
 static bool same_handle(Space::Handle a,Space::Handle b){
  return a.owner==b.owner&&a.id==b.id&&a.address==b.address&&a.size==b.size;
 }
 template<class P> void qualify_prefix(Scope& s,const PrefixAuthority& a){
  auto& g=s.guest_;
  auto& plan=image_.plan();
  require(a.thread&&a.thread==g.identity&&a.module_instance==g.module_instance()&&
          a.lifetime==plan.lifetime&&same_handle(a.stack,g.stack)&&same_handle(a.pcr,g.pcr)&&
          same_handle(a.tls,g.tls),"prefix context owner");
  g.validate_prefix_stack(s.entry_sp_);
  require(a.tls_bytes.size()==a.tls.size,"prefix TLS receipt extent");
  require(a.stack_low>=a.stack.address&&a.stack_low<a.stack_limit&&
          uint64_t(a.stack_limit)<=uint64_t(a.stack.address)+a.stack.size&&
          a.gpr[1]==s.entry_sp_&&a.stack_limit<=a.gpr[1],"prefix stack grant");
  // Validate the supplied before-state for each *dynamic* site, including
  // helper entry, return to the caller, and the post-backchain SP version.
  // Direct SDK dispatch leaves LR zero. The control exit still fences the route.
  uint32_t sp=s.entry_sp_,lr=g.template_view_?0:map_->control.exit;
  size_t writes=0,updates=0;
  for(size_t i=0;i<s.route_.size();++i){
   const auto& e=s.route_[i];
   require(a.order[i]==PrefixState{e.pc,sp,lr},"prefix order");
   if(e.pc==P::link-4)lr=P::link;
   if(!e.view)continue;
   require(writes<a.writes.size(),"prefix missing write");
   const auto& w=a.writes[writes];
   auto ea=s.resolve(e,sp);
   const uint64_t end=uint64_t(ea)+w.width;
   require(w.owner&&w.pc==e.pc&&w.address==ea&&w.after==e.value&&
           (w.width==4||w.width==8),"prefix write descriptor");
   space_.validate_exact(*e.view,w.allocation,ea,w.width,Access::write);
   for(size_t k=0;k<writes;++k){
    auto& prev=a.writes[k];
    require(end<=prev.address||uint64_t(prev.address)+prev.width<=ea,"prefix overlapping grants");
   }
   if(writes<6){
    require(e.base==ExactStep::Base::current_sp&&w.owner==a.thread&&
            same_handle(w.allocation,a.stack)&&ea>=a.stack_low&&end<=a.stack_limit,
            "prefix stack ownership");
    if(e.update_sp){
     require(writes==5&&w.width==4&&w.after==sp&&ea<sp,"prefix backchain");
     ++updates;sp=ea;
    }
   }else{
    require(e.base==ExactStep::Base::fixed&&w.width==4&&i+(8-writes)==s.route_.size(),
            "prefix terminal pair");
    bool owned=false;
    for(size_t j=0;j<plan.regions.size();++j){
     auto& r=plan.regions[j];
     if(r.rights==Rights::read_write&&r.owner==w.owner&&same_handle(w.allocation,image_.handles_[j]))
      owned=true;
    }
    require(owned&&(end<=plan.tls_address||ea>=uint64_t(plan.tls_address)+plan.tls_total_size),
            "prefix data owner or TLS overlap");
   }
   ++writes;
  }
  require(writes==8&&updates==1,"prefix write footprint");
  s.prefix_order_.assign(a.order.begin(),a.order.end());
  // Copy every expectation. Recheck inside the root execution window, before
  // the first dispatch, so post-bind register or preimage drift is refused.
  auto guard=[&g,&space=space_,regs=a.gpr,cr=a.cr,xer=a.xer,lr0=a.order.front().lr,
              tls=a.tls,expected_tls=a.tls_bytes,grants=std::vector<PrefixAuthority::Write>(a.writes.begin(),a.writes.end())](bool locked){
   auto& c=g.context;
   for(unsigned i=0;i<32;++i)require(P::reg(c,i).u64==regs[i],"prefix GPR drift");
   require(c.lr==lr0&&cr==std::array<uint32_t,8>{c.cr0.raw(),c.cr1.raw(),c.cr2.raw(),c.cr3.raw(),
           c.cr4.raw(),c.cr5.raw(),c.cr6.raw(),c.cr7.raw()}&&
           xer==std::array<uint8_t,3>{c.xer.so,c.xer.ov,c.xer.ca},"prefix status drift");
   auto bytes=space.checked_read(tls.address,tls.size,locked);
   require(std::equal(bytes.begin(),bytes.end(),expected_tls.begin(),expected_tls.end()),"prefix TLS drift");
   for(const auto& w:grants){
    auto initial=w.width==4?uint64_t(space.scalar<uint32_t>(w.address,locked)):
                            space.scalar<uint64_t>(w.address,locked);
    require(initial==w.before,"prefix initial bytes");
   }
  };
  guard(false);
  s.prefix_entry_=[guard=std::move(guard)]{guard(true);};
 }
 void bind_steps(Scope& s,uint32_t sp,std::span<const ExactStep> steps,uint32_t terminal,uint32_t lr){
  require(Scope::current_==&s&&!s.aborted_&&!s.finished_,"inactive exact scope");
  // A refused opt-in must not silently leave the weaker legacy path usable.
  struct Preflight {
   bool& aborted;bool ok{};
   ~Preflight(){if(!ok)aborted=true;}
  } preflight{s.aborted_};
  using B=ExactStep::Base;
  require(!steps.empty()&&steps.size()<=64&&!s.observer_&&!s.image_guard_&&
          !s.calls&&s.active_.empty()&&!s.pending_&&s.belongs_to(module_,space_),"exact scope");
  s.execution_.validate_entry();
  require(sp==s.guest_.context.r1.u64,"entry SP snapshot");
  s.entry_sp_=s.expected_sp_=sp;
  uint32_t version_sp=sp;
  auto& plan=image_.plan();
  require(plan.imports.empty()&&map_->roots.size()==1&&map_->roots[0]==plan.entry,"exact root");
  std::vector<ExactStep> route(steps.begin(),steps.end());
  uint32_t owner=plan.entry,next=owner,link=0;
  bool called=false;
  for(size_t i=0;i<route.size();++i){
   const auto& e=route[i];
   require(e.pc==next&&!(next&3)&&next<=UINT32_MAX-4&&next!=map_->control.exit,"exact successor");
   for(size_t k=0;k<i;++k)require(route[k].pc!=next,"repeated exact site");
   const Site* site=nullptr;
   for(auto& a:map_->sites)if(a.pc==next){require(!site,"ambiguous site");site=&a;}
   require(site&&site->owner==owner,"exact site owner");
   const bool last=i+1==route.size();
   next+=4;
   if(site->kind==SiteKind::read||site->kind==SiteKind::write){
    const auto w=site->width;
    require((!last||(terminal&&owner==plan.entry&&!link&&e.pc==terminal&&
                     site->kind==SiteKind::write&&e.base==B::fixed))&&e.view&&(w==4||w==8)&&!site->target,"scalar site");
    auto ea=s.resolve(e,version_sp);
    require(ea%w==0&&uint64_t(ea)+w<=0x100000000ull,"exact native range");
    const auto mode=site->kind==SiteKind::read?Access::read:Access::write;
    require((mode==Access::write||!e.value)&&(w==8||e.value<=UINT32_MAX),"scalar payload");
    if(e.base==B::entry_sp||e.base==B::current_sp)space_.validate_exact(*e.view,s.guest_.stack,ea,w,mode);
    else{
     bool found=false;
     for(size_t j=0;j<plan.regions.size();++j){
      auto h=image_.handles_[j];
      if(plan.regions[j].rights==Rights::read_write&&ea>=h.address&&uint64_t(ea)+w<=uint64_t(h.address)+h.size){
       space_.validate_exact(*e.view,h,ea,w,mode);found=true;break;
      }
     }
     require(found,"exact image ownership");
    }
    if(e.update_sp){
     require(mode==Access::write&&e.base==B::current_sp&&e.offset&&!(ea&15),"SP update store");
     s.execution_.validate_stack_transition(ea);version_sp=ea;
    }
    continue;
   }
   require(!e.update_sp&&!e.view&&e.base==B::none&&!e.offset&&!e.value&&!site->width,"control-only operand");
   if(site->kind==SiteKind::direct){
    require(!called&&!last&&site->target&&site->target!=owner,"direct helper");
    called=true;link=next;next=owner=site->target;
   }else if(site->kind==SiteKind::ret){
    require(!site->target&&last==(!link),"terminal mismatch");
    if(link){owner=plan.entry;next=link;link=0;}
   }else require(!last&&site->kind==SiteKind::branch&&!site->target,"unsupported exact transfer");
  }
  require(!terminal||route.back().pc==terminal,"prefix stop");
  lend(s);
  s.terminal_store_=terminal;s.terminal_link_=lr;
  s.route_=std::move(route);preflight.ok=true;
 }
 public:
 void invoke(Scope&scope,uint32_t entry){
  Scope::Attempt attempt(scope);
  require(image_.admitted()&&scope.belongs_to(module_,space_)&&entry==image_.plan().entry
          &&scope.plan_==&map_->control&&scope.functions_.data()==map_->functions.data(),"native entry admission");
  // Dispatch checks the selected guest and template again after the prologue observer.
  scope.invoke(entry);
 }
 const ControlPlan&control()const{return map_->control;}
};
}
