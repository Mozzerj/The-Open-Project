// MissionScript embeds QuickJS-NG for the game and headless tests. No shell or OS modules.
// Only the package compiler can resolve files. The VM sees an in-memory module table.
#include "mission_script.hpp"
#include <quickjs.h>
#include <chrono>
#include <stdexcept>
#include <string_view>

namespace top::range {
namespace {
// Keep scheduling on the simulation clock. Startup handlers can register more
// timers without mutating the set being dispatched during the current tick.
constexpr char bootstrap[]=R"JS(
(() => {
  "use strict";
  for (const key of ["Date","performance","SharedArrayBuffer","Atomics","WeakRef","FinalizationRegistry"])
    delete globalThis[key];
  delete Math.random;
  const events = [], timers = [];
  let tick=0, flags=0, objective="", changed=false, lastVehicle=0, lastScore=0;
  function add(list, event) {
    if (typeof event.fn !== "function" || events.length + timers.length >= 1024)
      throw Error("Expected a callback within the 1024 handler limit");
    list.push(event);
  }
  function timer(seconds, repeat, fn) {
    if (!Number.isFinite(seconds) || seconds <= 0 || seconds > 31536000)
      throw RangeError("Invalid timer in seconds");
    const ticks = Math.max(1,Math.round(seconds*100));
    add(timers, {due:tick+ticks, period:repeat?ticks:0, fn});
  }
  function set(bit,value) {
    if (typeof value !== "boolean") throw TypeError("Expected true or false");
    flags = (flags & ~(3 << bit)) | ((value?2:1) << bit);
  }
  const api = Object.freeze({
    onStart(fn) { add(events,{type:"start",fn}); },
    onScore(fn) { add(events,{type:"score",fn}); },
    onVehicleChange(fn) { add(events,{type:"vehicle",fn}); },
    onEnter(x,z,radius,fn) {
      if (![x,z,radius].every(Number.isFinite) || radius<=0) throw RangeError("Invalid zone");
      add(events,{type:"zone",x,z,radius,inside:false,fn});
    },
    every(seconds,fn) { timer(seconds,true,fn); },
    after(seconds,fn) { timer(seconds,false,fn); },
    setInfantry(value) { set(0,value); },
    setFrozen(value) { set(2,value); },
    objective(text) {
      if (typeof text !== "string" || text.length>64) throw TypeError("Expected up to 64 characters");
      objective=text;
      changed=true;
    }
  });
  Object.defineProperty(globalThis,"mission",{value:api});
  return (now,x,y,z,score,vehicle) => {
    tick=now;
    const state=Object.freeze({seconds:now/100,x,y,z,score,vehicle});
    for(let i=0,n=events.length;i<n;i++) {
      const e=events[i];
      if(e.type==="zone") {
        const inside=(x-e.x)**2+(z-e.z)**2 <= e.radius**2;
        if(inside && !e.inside) e.fn(state);
        e.inside=inside;
      } else if((e.type==="start" && !now) || (e.type==="score" && score!==lastScore) ||
                (e.type==="vehicle" && vehicle!==lastVehicle)) e.fn(state);
    }
    lastScore=score;
    lastVehicle=vehicle;
    for(let i=0,n=timers.length;i<n;i++) {
      const timer=timers[i];
      if(timer.due>tick) continue;
      if(timer.period) timer.due+=timer.period;
      else { timers.splice(i--,1); n--; }
      timer.fn(state);
    }
    const result=[flags,changed?objective:null];
    flags=0; changed=false;
    return result;
  };
})()
)JS";
using Clock=std::chrono::steady_clock;
struct Value {
    JSContext* ctx;
    JSValue v;
    ~Value(){ JS_FreeValue(ctx,v); }
};
JSModuleDef* loadModule(JSContext* ctx,const char* name,void* data) {
    auto& program=*static_cast<const MissionProgram*>(data);
    auto it=program.modules.find(name);
    if(it==program.modules.end()) {
        JS_ThrowReferenceError(ctx,"Undeclared mission module '%s'",name);
        return nullptr;
    }
    Value mod{ctx,JS_Eval(ctx,it->second.c_str(),it->second.size(),name,JS_EVAL_TYPE_MODULE|JS_EVAL_FLAG_COMPILE_ONLY)};
    return JS_IsException(mod.v) ? nullptr : static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod.v));
}
}
struct MissionScript::Engine {
    JSRuntime* rt=JS_NewRuntime();
    JSContext* ctx{};
    JSValue dispatch=JS_UNDEFINED;
    Clock::time_point deadline{};
    bool stopped=false;
    ~Engine() {
        if(ctx) { JS_FreeValue(ctx,dispatch); JS_FreeContext(ctx); }
        if(rt) JS_FreeRuntime(rt);
    }
    [[noreturn]] void fail(const MissionProgram& program) {
        Value error{ctx,JS_GetException(ctx)};
        std::string message=program.name+" - ";
        if(stopped) message+="script budget exceeded";
        else if(auto text=JS_ToCString(ctx,error.v)) {
            message+=std::string_view(text).substr(0,512);
            JS_FreeCString(ctx,text);
        } else message+="mission script failed";
        throw std::runtime_error(message);
    }
    void start(const MissionProgram& program) {
        if(!rt) throw std::bad_alloc{};
        JS_SetMemoryLimit(rt,16*1024*1024);
        JS_SetMaxStackSize(rt,256*1024);
        JS_SetCanBlock(rt,false);
        JS_SetModuleLoaderFunc(rt,nullptr,loadModule,const_cast<MissionProgram*>(&program));
        deadline=Clock::now()+std::chrono::milliseconds(250);
        JS_SetInterruptHandler(rt,[](JSContext*,void* data){
            auto& vm=*static_cast<Engine*>(data);
            vm.stopped=Clock::now()>vm.deadline;
            return int(vm.stopped);
        },this);
        ctx=JS_NewContext(rt);
        if(!ctx) throw std::bad_alloc{};
        dispatch=JS_Eval(ctx,bootstrap,sizeof(bootstrap)-1,"mission-api.js",JS_EVAL_TYPE_GLOBAL);
        if(JS_IsException(dispatch)) fail(program);
        Value module{ctx,JS_Eval(ctx,program.source.c_str(),program.source.size(),"main.js",JS_EVAL_TYPE_MODULE)};
        if(JS_IsException(module.v)) fail(program);
        if(JS_PromiseState(ctx,module.v)==JS_PROMISE_REJECTED) {
            JS_Throw(ctx,JS_PromiseResult(ctx,module.v));
            fail(program);
        }
        if(JS_PromiseState(ctx,module.v)==JS_PROMISE_PENDING || JS_IsJobPending(rt))
            throw std::runtime_error(program.name+" - use synchronous mission callbacks");
    }
};
MissionScript::MissionScript()=default;
MissionScript::~MissionScript()=default;
MissionScript::MissionScript(MissionScript&&) noexcept=default;
MissionScript& MissionScript::operator=(MissionScript&&) noexcept=default;
void MissionScript::advance(const MissionProgram& program,MissionInput in) {
    if(!engine) {
        engine=std::make_unique<Engine>();
        engine->start(program);
    }
    auto& vm=*engine;
    auto ctx=vm.ctx;
    vm.deadline=Clock::now()+std::chrono::milliseconds(10);
    JSValue args[]={JS_NewFloat64(ctx,in.tick),JS_NewFloat64(ctx,in.x),JS_NewFloat64(ctx,in.y),
                    JS_NewFloat64(ctx,in.z),JS_NewInt32(ctx,in.score),JS_NewInt32(ctx,in.vehicle)};
    Value result{ctx,JS_Call(ctx,vm.dispatch,JS_UNDEFINED,6,args)};
    if(JS_IsException(result.v)) vm.fail(program);
    if(JS_IsJobPending(vm.rt)) throw std::runtime_error(program.name+" - unsupported asynchronous callback");
    Value bits{ctx,JS_GetPropertyUint32(ctx,result.v,0)};
    Value label{ctx,JS_GetPropertyUint32(ctx,result.v,1)};
    int32_t flags{};
    if(JS_ToInt32(ctx,&flags,bits.v)<0 || flags<0 || flags>15 || JS_IsException(label.v)) vm.fail(program);
    if(JS_IsString(label.v)) {
        size_t len{};
        auto text=JS_ToCStringLen(ctx,&len,label.v);
        if(!text) vm.fail(program);
        objective.assign(text,len);
        JS_FreeCString(ctx,text);
    }
    commands=flags;
}
}
