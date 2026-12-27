// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 Wilwous
#pragma once
#include "guest.h"
#include "probe_control.h"
#include "runtime/cooperative_stop.h"
#include <string_view>
#include <concepts>
#include <cmath>
#include <exception>
#include <optional>
namespace brutal::horizon {
struct Function {uint32_t address;PPCFunc* implementation;std::string_view name;bool strict{},finite_fpr{};};
enum class SiteKind {read,write,direct,indirect,ret,branch};
struct Site {uint32_t pc,owner;SiteKind kind;uint32_t width,target;};
struct ControlPlan {std::span<const Site> sites;std::span<const uint32_t> roots;uint32_t exit;};
namespace native_image {class Binding;}
// Trusted host operands in execution order. No raw guest-provided base.
struct ExactStep {
  enum class Base {none,fixed,entry_sp,r2,current_sp};
  uint32_t pc;Base base{Base::none};int64_t offset{};
  std::optional<Space::View> view{};uint64_t value{};bool update_sp{};
};
struct PrefixState {
  uint32_t pc;uint64_t sp,lr;
  bool operator==(const PrefixState&)const=default;
};
class Scope {
  friend class native_image::Binding;
  std::function<void(uint32_t)> image_guard_;
 public:
  struct Stopped {const Scope* owner;};
 private:
  GuestThread& guest_;diagnostic::Binding trace_binding_;diagnostic::PhaseBinding entry_phase_{4};GuestThread::Execution execution_;
  std::span<const Function> functions_;std::vector<Space::Handle> loans_;std::vector<Space::Lease> pins_;
  synthetic::CooperativeStop* stop_{};std::function<void(uint32_t)> observer_;
  inline static thread_local Scope* current_{};
  const ControlPlan* plan_{};const Site* pending_{};
  std::vector<uint32_t> returns_,active_;
  uint32_t host_csr_{PPCFPSCRRegister::Platform::getcsr()};
  std::vector<ExactStep> route_;
  size_t cursor_{};bool aborted_{},finished_{};
  std::function<void()> prefix_entry_;
  std::vector<PrefixState> prefix_order_;
  uint32_t terminal_store_{},terminal_link_{};
  uint32_t entry_sp_{},expected_sp_{};
  bool exact()const{return !route_.empty();}
  static void demand(bool ok){if(!ok)throw Error(Fault::unsupported,"exact route mismatch");}
  struct Attempt {
    Scope& s;int depth=std::uncaught_exceptions();
    explicit Attempt(Scope& scope):s(scope){
      demand(current_==&scope);
      demand(!s.aborted_&&!s.finished_);
    }
    ~Attempt(){if(s.exact()&&std::uncaught_exceptions()>depth)s.aborted_=true;}
  };
  uint32_t resolve(const ExactStep& e,uint32_t sp)const{
    using B=ExactStep::Base;
    if(e.base==B::fixed){demand(e.offset>=0&&e.offset<=UINT32_MAX);return uint32_t(e.offset);}
    demand((e.base==B::entry_sp||e.base==B::current_sp||e.base==B::r2)&&e.offset>=INT16_MIN&&e.offset<=INT16_MAX);
    // PPC low-word wrapping isn't admitted by this native profile.
    int64_t ea=int64_t(e.base==B::entry_sp?entry_sp_:e.base==B::current_sp?sp:guest_.context.r2.u64)+e.offset;
    demand(ea>=0&&ea<=UINT32_MAX);return uint32_t(ea);
  }
  void verify_live(){
    execution_.validate_inflight();
    demand(guest_.context.r1.u64==expected_sp_);
    image_guard_(0);
  }
  void memory_site(Access access,uint32_t width,uint32_t address,uint64_t value=0,bool update=false){
    if(!plan_)return;
    const Site* site=std::exchange(pending_,nullptr);
    if(!site||site->width!=width||site->kind!=(access==Access::read?SiteKind::read:SiteKind::write))
      throw Error(Fault::unsupported,"unadmitted generated memory site");
    if(exact()){
      verify_live();
      demand(cursor_<route_.size());
      auto& e=route_[cursor_];
      demand(e.update_sp==update&&e.pc==site->pc&&resolve(e,expected_sp_)==address&&e.view&&(access==Access::read||value==e.value));
    }
    checkpoint(site->pc);
  }
  void dispatch(Function f,bool indirect=false){
    Attempt attempt(*this);
    if(exact()){
      demand(!indirect&&!f.name.starts_with("__imp__"));
      verify_live();
      if(active_.empty())demand(!cursor_&&route_.front().pc==f.address);
      else demand(pending_&&cursor_+1<route_.size()&&route_[cursor_+1].pc==f.address);
    }
    checkpoint(f.address);
    execution_.validate_entry();
    if(image_guard_)image_guard_(active_.empty()?f.address:0);
    diagnostic::PhaseBinding execution_phase{5};
    if(f.finite_fpr&&(!std::isfinite(guest_.context.f1.f64)||!std::isfinite(guest_.context.f2.f64)))throw Error(Fault::unsupported,"unadmitted nonfinite FPR arguments");
    if(!plan_){if(indirect)guest_.context.last_indirect_target=f.address;++calls;diagnostic::emit(diagnostic::Kind::function_enter,f.address);f.implementation(guest_.context,nullptr);return;}
    // A terminal-store root saves its qualified incoming LR without returning.
    uint32_t expected=plan_->exit;
    if(active_.empty()){
      if(terminal_store_){demand(!prefix_order_.empty());expected=uint32_t(prefix_order_.front().lr);}
      if(pending_||std::find(plan_->roots.begin(),plan_->roots.end(),f.address)==plan_->roots.end())throw Error(Fault::unsupported,"unadmitted root");
    }else{
      const Site* site=std::exchange(pending_,nullptr);
      if(!site||site->kind!=(indirect?SiteKind::indirect:SiteKind::direct)||site->target!=f.address)throw Error(Fault::unsupported,"unadmitted call edge");
      expected=site->pc+4;
    }
    if(guest_.context.lr!=expected||returns_.size()>=32)throw Error(Fault::unsupported,"call LR/depth admission");
    Space::Window window(exact()&&active_.empty()?&guest_.space():nullptr);
    // The Space window excludes unmediated changes after the last check.
    if(prefix_entry_&&active_.empty())prefix_entry_();
    if(exact()&&!active_.empty())++cursor_;
    returns_.push_back(expected);active_.push_back(f.address);if(indirect)guest_.context.last_indirect_target=f.address;++calls;diagnostic::emit(f.name.starts_with("__imp__")?diagnostic::Kind::import_admitted:diagnostic::Kind::function_enter,f.address);
    try{f.implementation(guest_.context,nullptr);
      if(terminal_store_&&active_.size()==1){
        // Only the statically bounded root ends on a store. A helper still
        // owes a matched return. The guest LR remains the helper link.
        demand(!aborted_&&!pending_&&cursor_==route_.size()&&
               route_.back().pc==terminal_store_&&guest_.context.lr==terminal_link_);
        verify_live();window.finish();finished_=true;
      }else if(exact()){
        demand(!aborted_&&pending_&&pending_->kind==SiteKind::ret&&guest_.context.lr==expected);
        verify_live();checkpoint(pending_->pc);
        demand(active_.size()==1?cursor_+1==route_.size():cursor_+1<route_.size());
        window.finish();pending_=nullptr;++cursor_;finished_=cursor_==route_.size();
      }
      if(pending_||(!(terminal_store_&&finished_)&&guest_.context.lr!=expected))throw Error(Fault::unsupported,"return target admission");
    }catch(...){pending_=nullptr;returns_.pop_back();active_.pop_back();throw;}
    diagnostic::emit(diagnostic::Kind::function_exit,f.address);returns_.pop_back();active_.pop_back();
  }
  void permitted(uint32_t address,uint32_t size){
    for(auto h:loans_)if(address>=h.address&&uint64_t(address)+size<=uint64_t(h.address)+h.size)return;
    throw Error(Fault::ownership,"generated guest range has no retained capability");
  }
 public:
  inline static std::atomic<uint64_t> guest_entries{};
  uint64_t reads{},writes{},calls{},polls{};
  bool belongs_to(const ModuleLife& module,const Space& space)const{return guest_.belongs_to(module)&&&guest_.space()==&space;}
  void validate_context(){execution_.validate_entry();}
  void validate_inflight_context(){execution_.validate_inflight();}
  Scope(GuestThread& guest,std::span<const Function> functions,uint64_t module_identity,
        synthetic::CooperativeStop* stop=nullptr,std::function<void(uint32_t)> observer={},const ControlPlan* plan=nullptr,const GuestThread::StackContract* stack=nullptr)
    :guest_(guest),trace_binding_(guest.trace(),guest.module_instance(),guest.identity),execution_(guest,stack),functions_(functions),stop_(stop),observer_(std::move(observer)),plan_(plan){
    if(plan_){if(plan_->sites.empty()||plan_->roots.empty()||!plan_->exit)throw Error(Fault::argument,"empty control plan");returns_.reserve(32);active_.reserve(32);}
    if(current_||guest.module_identity()!=module_identity||functions.empty()||functions.size()>32)throw Error(Fault::argument,"scope/module admission");
    for(size_t i=0;i<functions.size();++i){auto f=functions[i];if(f.strict&&!plan_)throw Error(Fault::unsupported,"strict generated function requires control plan");if(!f.address||(f.address&3)||!f.implementation||f.name.empty())throw Error(Fault::argument,"function identity");
      for(size_t j=0;j<i;++j)if(functions[j].address==f.address||functions[j].implementation==f.implementation||functions[j].name==f.name)throw Error(Fault::argument,"duplicate function identity");}
    loans_.reserve(64);pins_.reserve(64);lend(guest.stack);lend(guest.pcr);lend(guest.tls);current_=this;
  }
  Scope(const Scope&)=delete;
  ~Scope(){if(current_!=this)std::terminate();current_=nullptr;PPCFPSCRRegister::Platform::setcsr(host_csr_);}
  void lend(Space::Handle h){
    if(image_guard_||aborted_)throw Error(Fault::ownership,"bound image grants are closed");
    if(loans_.size()>=64)throw Error(Fault::exhausted,"scope capability limit");
    for(auto old:loans_)if(h.address<uint64_t(old.address)+old.size&&old.address<uint64_t(h.address)+h.size)throw Error(Fault::ownership,"overlapping scope capability");
    Space::Lease lease(guest_.space(),h);loans_.push_back(h);pins_.push_back(std::move(lease));
  }
  void admit_range(uint32_t address,uint32_t size){Attempt attempt(*this);demand(!exact());permitted(address,size);}
  void import_target(uint32_t address){Attempt attempt(*this);demand(!exact());if(plan_&&(active_.empty()||active_.back()!=address))throw Error(Fault::unsupported,"import bypassed admitted call edge");}
  static void deny_exception(PPCContext& ctx){auto&s=current(ctx);Attempt attempt(s);diagnostic::emit(diagnostic::Kind::exceptional_rejected);throw Error(Fault::unsupported,"guest exceptional transfer denied");}
  static void deny_instruction(PPCContext& ctx){auto&s=current(ctx);Attempt attempt(s);diagnostic::emit(diagnostic::Kind::instruction_rejected);throw Error(Fault::unsupported,"unsupported guest instruction denied");}
  static Scope& current(PPCContext& context){
    if(!current_||&current_->guest_.context!=&context){
      if(current_&&current_->exact())current_->aborted_=true;
      throw Error(Fault::no_thread,"missing or foreign generated thread context");
    }
    return *current_;
  }
 private:
  void checkpoint(uint32_t address){
    ProbeControl::poll();
    if(!stop_)return;
    auto state=stop_->state();
    if(state==synthetic::CooperativeStop::State::requested){if(!stop_->safe_boundary())throw Error(Fault::unsupported,"stop transition race");diagnostic::emit(diagnostic::Kind::stop_observed,address);throw Stopped{this};}
    if(state!=synthetic::CooperativeStop::State::running)throw Error(Fault::unsupported,"execution after stop");
  }
  void poll(uint32_t address){
    checkpoint(address);
    diagnostic::site(address);++polls;
    if(observer_){observer_(address);checkpoint(address);}
  }
 public:
  bool prefix_active()const{return terminal_store_&&exact()&&!aborted_&&!finished_&&!active_.empty();}
  size_t completed_steps()const{return cursor_;}
  bool route_complete()const{return finished_&&!aborted_;}
  void point(uint32_t pc){
    Attempt attempt(*this);
    if(exact())demand(cursor_<route_.size()&&route_[cursor_].pc==pc);
    if(terminal_store_){
      auto& c=guest_.context;
      demand(cursor_<prefix_order_.size()&&prefix_order_[cursor_]==PrefixState{pc,c.r1.u64,c.lr});
    }
    if(!plan_){poll(pc);return;}
    if(pending_||active_.empty())throw Error(Fault::unsupported,"orphan or unconsumed site");
    for(const auto&site:plan_->sites)if(site.pc==pc){
      if(site.owner!=active_.back())throw Error(Fault::unsupported,"site/function ownership");
      if(site.kind==SiteKind::ret && guest_.context.lr!=returns_.back())
        throw Error(Fault::unsupported,"invalid return before observation");
      if(exact()){
        verify_live();checkpoint(pc);
        if(site.kind==SiteKind::branch)++cursor_;
        else pending_=&site;
        return;
      }
      poll(pc);
      if(site.kind==SiteKind::ret){if(guest_.context.lr!=returns_.back()){diagnostic::emit(diagnostic::Kind::branch_rejected,1);throw Error(Fault::unsupported,"generated return target rejected");}}
      else if(site.kind!=SiteKind::branch)pending_=&site;
      return;
    }
    throw Error(Fault::unsupported,"unknown instruction site");
  }
  static void prologue(PPCContext& context,uint8_t* base,std::string_view name){
    auto&s=current(context);Attempt attempt(s);if(base)throw Error(Fault::argument,"raw base context admission");
    if(name.starts_with("__imp__"))name.remove_prefix(7);
    for(auto f:s.functions_)if(f.name==name){if(s.plan_&&(s.active_.empty()||s.active_.back()!=f.address))throw Error(Fault::unsupported,"prologue without admitted dispatch");if(s.exact())s.checkpoint(f.address);else s.poll(f.address);s.execution_.validate_entry();
      if(s.image_guard_)s.image_guard_(s.active_.size()==1?f.address:0);
      ++guest_entries;return;}
    throw Error(Fault::unsupported,"unadmitted generated function prologue");
  }
  template<class T>static T load(PPCContext& context,uint32_t address){
    auto&s=current(context);Attempt attempt(s);
    s.memory_site(Access::read,sizeof(T),address);s.permitted(address,sizeof(T));
    T v{};
    if(s.exact()){
      demand(std::unsigned_integral<T> && !std::same_as<T,bool>);
      for(auto b:s.guest_.space().checked_read(*s.route_[s.cursor_].view,true))v=T((v<<8)|std::to_integer<unsigned>(b));
      ++s.cursor_;
    }else v=s.guest_.space().load<T>(address);
    ++s.reads;return v;
  }
  template<class T>static void store(PPCContext& context,uint32_t address,T value){
    store_impl(context,address,value,false);
  }
  template<class T>static void store_update_sp(PPCContext& context,uint32_t address,T value){
    store_impl(context,address,value,true);
  }
 private:
  template<class T>static void store_impl(PPCContext& context,uint32_t address,T value,bool update){

    auto&s=current(context);Attempt attempt(s);
    demand(!update||s.exact());
    s.memory_site(Access::write,sizeof(T),address,uint64_t(value),update);s.permitted(address,sizeof(T));
    if(s.exact()){
      demand(std::unsigned_integral<T> && !std::same_as<T,bool>);
      std::array<std::byte,sizeof(T)> bytes{};
      for(auto i=bytes.size();i;i--){bytes[i-1]=std::byte(value&255);value=T(value>>8);}
      if(update)s.execution_.validate_stack_transition(address);
      s.guest_.space().checked_write(*s.route_[s.cursor_].view,bytes,true);
      if(update){context.r1.u64=address;s.expected_sp_=address;}
      ++s.cursor_;
    }else s.guest_.space().store<T>(address,value);
    ++s.writes;
  }
 public:
  static void load_vector(PPCContext& context,PPCVRegister& value,uint32_t address){
    auto&s=current(context);Attempt attempt(s);s.memory_site(Access::read,16,address);s.permitted(address,16);
    if(address&15)throw Error(Fault::argument,"vector adapter requires rounded block address");
    auto bytes=s.guest_.space().read(address,16);for(unsigned i=0;i<16;++i)value.u8[15-i]=std::to_integer<uint8_t>(bytes[i]);++s.reads;
  }
  static void store_vector(PPCContext& context,uint32_t address,const PPCVRegister& value){
    auto&s=current(context);Attempt attempt(s);s.memory_site(Access::write,16,address);s.permitted(address,16);
    if(address&15)throw Error(Fault::argument,"vector adapter requires rounded block address");
    std::array<std::byte,16> bytes;for(unsigned i=0;i<16;++i)bytes[i]=std::byte(value.u8[15-i]);s.guest_.space().write(address,bytes);++s.writes;
  }
  void invoke(uint32_t address){Attempt attempt(*this);if(exact())demand(active_.empty());for(auto f:functions_)if(f.address==address){dispatch(f);return;}diagnostic::emit(diagnostic::Kind::branch_rejected,2);throw Error(Fault::unsupported,"unknown generated target");}
  template<class F>requires std::same_as<F,PPCFunc*>
  static void direct(F function,PPCContext& context,uint8_t* base){
    auto&s=current(context);Attempt attempt(s);if(base)throw Error(Fault::argument,"raw direct-call base");
    if(s.exact())demand(!s.active_.empty());
    for(auto f:s.functions_)if(f.implementation==function){s.dispatch(f);return;}
    throw Error(Fault::unsupported,"unadmitted direct call");
  }
  static void indirect(PPCContext& context,uint8_t* base,uint32_t address){auto&s=current(context);Attempt attempt(s);if(base)throw Error(Fault::argument,"raw indirect-call base");for(auto f:s.functions_)if(f.address==address){s.dispatch(f,true);return;}diagnostic::emit(diagnostic::Kind::branch_rejected,3);throw Error(Fault::unsupported,"unadmitted indirect target");}
};
}
