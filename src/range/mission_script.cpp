// MissionScript embeds QuickJS-NG for the game and headless tests. No shell or OS modules.
// Only the package compiler can resolve files. The VM sees an in-memory module table.
#include "mission_script.hpp"
#include "map_height.hpp"
#include "vehicle.hpp"
#include "optical_path.hpp"
#include <quickjs.h>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <string_view>

namespace top::range {
namespace {
// Keep scheduling on the simulation clock. Startup handlers can register more
// timers without mutating the set being dispatched during the current tick.
constexpr char bootstrap[]=R"JS(
((saved,initialTick,campaign,inspect,air,present,driveVehicle,sense,height) => {
  "use strict";
  for (const key of ["Date","performance","SharedArrayBuffer","Atomics","WeakRef","FinalizationRegistry"])
    delete globalThis[key];
  delete Math.random;
  const events = [], timers = [], handlers=Object.create(null);
  let registering=true;
  const parse=JSON.parse, stringify=JSON.stringify;
  const data=saved?parse(saved):{values:{},objective:""};
  if (!data || !data.values || typeof data.values!=="object" || Array.isArray(data.values) ||
      typeof data.objective!=="string" || data.objective.length>64)
    throw Error("Invalid mission progress");
  const values=Object.assign(Object.create(null),data.values);
  // Optional progress field keeps previous saves valid and unused streams free.
  const streams=Object.assign(Object.create(null),data.streams);
  let streamCount=Object.keys(streams).length, nextDue=Infinity;
  if(streamCount>1024 || Object.values(streams).some(v=>!Number.isInteger(v) || v<1 || v>4294967295))
    throw Error("Invalid mission random state");
  let first=true, tick=initialTick, flags=0, objective=data.objective, changed=true, lastVehicle=0, lastScore=0, lastFriendly=0, lastHostile=0;
  function add(list, event) {
    if(campaign && list===events && !registering) throw Error("Register campaign events at module load");
    if (typeof event.fn !== "function" || events.length + timers.length >= 1024)
      throw Error("Expected a callback within the 1024 handler limit");
    list.push(event);
  }
  function timer(seconds, repeat, callback, argument) {
    const name=typeof callback==="string"?callback:null;
    if(campaign && !name) throw Error("Campaign timer requires a named mission.handler");
    const fn=name?handlers[name]:callback;
    if(name && !fn) throw Error("Missing mission handler "+name);
    const payload=argument===undefined?null:parse(stringify(argument));
    if (!Number.isFinite(seconds) || seconds <= 0 || seconds > 31536000)
      throw RangeError("Invalid timer in seconds");
    const ticks = Math.max(1,Math.round(seconds*100));
    if(campaign && registering && data.resume) return;
    add(timers, {due:tick+ticks, period:repeat?ticks:0, fn,name,payload});
    if(campaign) changed=true;
    nextDue=Math.min(nextDue,tick+ticks);
  }
  function set(bit,value) {
    if (typeof value !== "boolean") throw TypeError("Expected true or false");
    flags = (flags & ~(3 << bit)) | ((value?2:1) << bit);
  }
  let routes=[];
  function order(group,points,loop){
    if (!Array.isArray(group)) group=[group];
    if (!Array.isArray(points) || points.length>64 || (loop && points.length<2) ||
        !group.length || routes.length+group.length>256) throw RangeError("Invalid route or group");
    const coords=[];
    for(const point of points){
      if(!Array.isArray(point) || point.length!==2 || !point.every(Number.isFinite))
        throw TypeError("Expected [x,z] waypoints");
      coords.push(point[0],point[1]);
    }
    for(const id of group) {
      if(!Number.isInteger(id) || id<1 || id>2147483647) throw RangeError("Expected a roster ID");
      routes.push([id,Number(loop),...coords]);
    }
  }
  const api = Object.freeze({
    random(system,subject=0) {
      if(typeof system!=="string" || !system.length || system.length>64 ||
         !Number.isSafeInteger(subject) || subject<0) throw Error("Invalid random stream");
      const key=subject+":"+system;
      let x=streams[key];
      if(x===undefined) {
        if(streamCount>=1024) throw RangeError("Mission random stream limit");
        streamCount++;
        x=2166136261;
        for(let i=0;i<key.length;i++) x=Math.imul(x^key.charCodeAt(i),16777619);
        if(!x) x=1;
      }
      x^=x<<13; x^=x>>>17; x^=x<<5;
      streams[key]=x>>>0;
      changed=true;
      return streams[key]/4294967296;
    },
    move(group,points) { order(group,points,false); },
    patrol(group,points) { order(group,points,true); },
    hold(group) { order(group,[],false); },
    restored:!!saved,
    get(key,fallback=null) {
      return Object.hasOwn(values,key) ? parse(stringify(values[key])) : fallback;
    },
    set(key,value) {
      if(typeof key!=="string" || !key.length || key.length>96) throw Error("Invalid mission variable");
      const copy=stringify(value,(_,v)=>{
        if(typeof v==="function" || typeof v==="symbol" || v===undefined ||
           (typeof v==="number" && !Number.isFinite(v))) throw Error("Expected a JSON value");
        return v;
      });
      values[key]=parse(copy);
      changed=true;
    },
    seat(actor,vehicle,seat) { return present(actor,vehicle,seat,0); },
    vehicleRoute(actor,points,speed,leader=0,gap=4) {
      if (!Array.isArray(points) || !points.length || points.length>64 ||
          !points.every(p=>Array.isArray(p) && p.length===2)) throw RangeError("Expected 1-64 [x,z] waypoints");
      return present(actor,speed,leader,gap,...points.flat());
    },
    flightControls(actor,power,steering,elevator,aileron,rudder,gearUp) {
      if(typeof gearUp!=="boolean") throw TypeError("Expected landing gear switch");
      return present(actor,power,steering,elevator,aileron,rudder,Number(gearUp));
    },
    separatePart(placement,name) {
      if(!Number.isSafeInteger(placement) || placement<0 || placement>63 ||
         typeof name!=="string" || !name || name.length>128)
        throw TypeError("Expected a placement and part name");
      return present(placement,name);
    },
    finishObservation() { return present(); },
    camera(x,y,z,yaw,pitch) { return present(x,y,z,yaw,pitch); },
    drive(pedal,steer,brake,vehicle=0) { return driveVehicle(pedal,steer,brake,vehicle); },
    onStart(fn) { add(events,{type:"start",fn}); },
    onScore(fn) { add(events,{type:"score",fn}); },
    emitSmoke(x,y,z,type="smoke") {
      const k=["smoke","dust","soot"].indexOf(type);
      if(k<0) throw TypeError("Unknown airborne material");
      return air(k,x,y,z);
    },
    ignite(x,y,z) {return air(3,x,y,z);},
    extinguish(x,y,z,radius=2) {return air(4,x,y,z,radius);},
    smokeDensity(x,y,z) {return air(5,x,y,z);},
    heatAt(x,y,z) {return air(6,x,y,z);},
    transmission(x,y,z,u,v,w,sensor="visible") {
      const k=["visible","infrared","laser"].indexOf(sensor);
      if(k<0) throw TypeError("Unknown sensor");
      return air(7+k,x,y,z,u,v,w);
    },
    navigation(id) {return sense(id,7);},
    navigationRooms(id) {return sense(id,9);},
    navigationEntrances(id) {return sense(id,10);},
    replan(id) {return sense(id,8);},
    contacts(id) { return sense(id,0); },
    stimuli(id) { return sense(id,1); },
    decision(id) {return sense(id,3);},
    selectDecisions(id,profile) {return sense(id,4,profile);},
    commandAI(id,task) {return sense(id,5,task);},
    scoreAI(id,action,fn) {
      if(typeof fn!=="function")throw TypeError("Expected a scoring function");
      return sense(id,6,action,fn(sense(id,3)));
    },
    selectPerception(id,profile) { return sense(id,2,profile); },
    mapHeight(x,z,halfSize=0) {return height(x,z,halfSize);},
    vehicleMotion(placement, wheel=0) {
      if(!Number.isSafeInteger(placement) || placement<0 || placement>63 ||
         !Number.isSafeInteger(wheel) || wheel<0 || wheel>255)
        throw TypeError("Expected a placement and wheel index");
      return Object.freeze(inspect(placement,wheel,true));
    },
    vehicleService(host) {
      if(!Number.isSafeInteger(host) || host<1 || host>2147483647)
        throw TypeError("Expected vehicle host");
      return Object.freeze(inspect(host));
    },
    vehiclePart(host,name) {
      if(!Number.isSafeInteger(host) || host<1 || host>2147483647 || typeof name!=="string" || !name)
        throw TypeError("Expected vehicle host and part name");
      return Object.freeze(inspect(host,name));
    },
    onVehicleChange(fn) { add(events,{type:"vehicle",fn}); },
    onEnter(x,z,radius,fn) {
      if (![x,z,radius].every(Number.isFinite) || radius<=0) throw RangeError("Invalid zone");
      add(events,{type:"zone",x,z,radius,inside:false,fn});
    },
    handler(name,fn) {
      if(!registering || typeof name!=="string" || !name.length || name.length>96 ||
         typeof fn!=="function" || Object.hasOwn(handlers,name)) throw Error("Invalid or duplicate mission handler");
      handlers[name]=fn;
    },
    every(seconds,fn,arg) { timer(seconds,true,fn,arg); },
    after(seconds,fn,arg) { timer(seconds,false,fn,arg); },
    setInfantry(value) { set(0,value); },
    setFrozen(value) { set(2,value); },
    objective(text) {
      if (typeof text !== "string" || text.length>64) throw TypeError("Expected up to 64 characters");
      objective=text;
      changed=true;
    }
  });
  Object.defineProperty(globalThis,"mission",{value:api});
  return (now,x,y,z,score,vehicle,friendlyScore,hostileScore) => {
    if(registering && campaign && data.resume) {
      const r=data.resume;
      if(events.length!==r.inside.length) throw Error("Campaign event definitions changed");
      events.forEach((e,i)=>{if(e.type==="zone") e.inside=r.inside[i];});
      first=false; lastScore=r.score; lastVehicle=r.vehicle;
      for(const t of r.timers) {
        if(!Number.isSafeInteger(t.due) || !Number.isSafeInteger(t.period) || t.period<0 ||
           !handlers[t.name]) throw Error("Invalid or missing saved timer "+t.name);
        add(timers,{...t,fn:handlers[t.name]});
        nextDue=Math.min(nextDue,t.due);
      }
    }
    registering=false;
    tick=now;
    if(campaign && (score!==lastScore || vehicle!==lastVehicle)) changed=true;
    const state=Object.freeze({seconds:now/100,x,y,z,score,vehicle,friendlyScore,hostileScore});
    for(let i=0,n=events.length;i<n;i++) {
      const e=events[i];
      if(e.type==="zone") {
        const inside=(x-e.x)**2+(z-e.z)**2 <= e.radius**2;
        if(inside && !e.inside) e.fn(state);
        if(campaign && e.inside!==inside) changed=true;
        e.inside=inside;
      } else if((e.type==="start" && first) || (e.type==="score" && (score!==lastScore || friendlyScore!==lastFriendly || hostileScore!==lastHostile)) ||
                (e.type==="vehicle" && vehicle!==lastVehicle)) e.fn(state);
    }
    first=false;
    lastScore=score; lastFriendly=friendlyScore; lastHostile=hostileScore;
    lastVehicle=vehicle;
    // Keep registration order on ties and defer timers created inside callbacks.
    if(tick>=nextDue) {
      nextDue=Infinity;
      for(let i=0,n=timers.length;i<n;i++) {
        const timer=timers[i];
        if(timer.due>tick) {nextDue=Math.min(nextDue,timer.due);continue;}
        if(timer.period) {
          timer.due+=timer.period;
          nextDue=Math.min(nextDue,timer.due);
        } else { timers.splice(i--,1); n--; }
        if(campaign) changed=true;
        timer.fn(state,parse(stringify(timer.payload)));
      }
    }
    let snapshot=null;
    if(changed) {
      const out=streamCount?{values,objective,streams}:{values,objective};
      if(campaign) out.resume={score,vehicle,inside:events.map(e=>!!e.inside),
        timers:timers.map(({name,due,period,payload})=>({name,due,period,payload}))};
      snapshot=stringify(out);
    }
    const result=[flags,changed?objective:null,snapshot,routes];
    routes=[];
    flags=0; changed=false;
    return result;
  };
})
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
    const VehiclePhysics* fleet{};
    OpticalScene optics{};
    const MissionInput* input{};
    int mapQueries{};
    static JSValue height(JSContext* ctx,JSValueConst,int argc,JSValueConst* argv) {
        auto& vm=*static_cast<Engine*>(JS_GetContextOpaque(ctx));
        if(!vm.input || !vm.input->map) return JS_ThrowTypeError(ctx,"No mission map");
        if(++vm.mapQueries>8) return JS_ThrowRangeError(ctx,"At most 8 map queries per tick");
        double p[3]{};
        for(int i=0;i<3;++i)
            if(i>=argc || !JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,&p[i],argv[i])<0 ||
               !std::isfinite(p[i])) return JS_ThrowTypeError(ctx,"Expected finite map coordinates and half size");
        auto& scene=*vm.input->map;
        const auto& map=scene.terrain;
        if(p[2]<0 || p[2]>24 || std::max(std::abs(p[0]+map.originX),std::abs(p[1]+map.originZ))+p[2]>map.limit)
            return JS_ThrowRangeError(ctx,"Map query outside terrain or half size outside 0..24 m");
        return JS_NewFloat64(ctx,mapHeight(scene,vm.input->ground,float(p[0]),float(p[1]),float(p[2])));
    }
    ai::Knowledge* knowledge{};
    const nav::Topology* topology{};
    // Arrays contain copies. Sound events omit identity, object handles and
    // exact origin. Only explicitly enabled authority scripts can query.
    static JSValue sense(JSContext* ctx,JSValueConst,int argc,JSValueConst* argv){
        auto vm=static_cast<Engine*>(JS_GetContextOpaque(ctx));
        auto& plan=assets().perception;
        double id=0;int op=0;
        if(!vm->knowledge)return JS_ThrowTypeError(ctx,"Missing simulation authority");
        if(argc<2 || !JS_IsNumber(argv[0]) || JS_ToFloat64(ctx,&id,argv[0])<0 ||
            id<1 || id>2147483647 || id!=std::floor(id) || JS_ToInt32(ctx,&op,argv[1])<0)
            return JS_ThrowRangeError(ctx,"Invalid perception request");
        auto actor=std::find(plan.ids.begin(),plan.ids.end(),int(id));
        if(actor==plan.ids.end())return JS_ThrowRangeError(ctx,"Unknown observer");
        size_t i=actor-plan.ids.begin();
        auto& data=*vm->knowledge;
        if(op>=7 && op<=10){
            if(!plan.navigation.script || i>=data.routes.size())return JS_ThrowTypeError(ctx,"Mission lacks active script_navigation");
            auto& r=data.routes[i];
            if(op==8){r={};return JS_TRUE;}
            if(op>=9){
                if(!vm->topology)return JS_ThrowTypeError(ctx,"Missing navigation topology");
                auto& list=op==9?vm->topology->rooms:vm->topology->entrances;
                auto result=JS_NewArray(ctx);
                unsigned n=0;
                for(auto v:list){
                    auto item=JS_NewArray(ctx);
                    JS_SetPropertyUint32(ctx,item,0,JS_NewFloat64(ctx,v.x));
                    JS_SetPropertyUint32(ctx,item,1,JS_NewFloat64(ctx,v.y));
                    JS_SetPropertyUint32(ctx,item,2,JS_NewFloat64(ctx,v.z));
                    JS_SetPropertyUint32(ctx,result,n++,item);
                }
                return result;
            }
            auto row=JS_NewObject(ctx);
            auto set=[&](const char* key,JSValue value){JS_SetPropertyStr(ctx,row,key,value);};
            set("status",JS_NewString(ctx,nav::names[int(r.status)]));
            set("cost",JS_NewFloat64(ctx,r.cost));
            set("revision",JS_NewInt32(ctx,r.revision));
            set("repairs",JS_NewInt32(ctx,r.repairs));
            set("waits",JS_NewInt32(ctx,r.wait));
            set("priority",JS_NewInt32(ctx,r.priority));
            set("portal",JS_NewInt32(ctx,r.portal));
            set("nodes",JS_NewInt32(ctx,r.nodes));
            auto points=JS_NewArray(ctx);
            unsigned count=0;
            for(size_t j=r.cursor;j<r.corners.size();++j){
                auto point=JS_NewArray(ctx);
                JS_SetPropertyUint32(ctx,point,0,JS_NewFloat64(ctx,r.corners[j].x));
                JS_SetPropertyUint32(ctx,point,1,JS_NewFloat64(ctx,r.corners[j].z));
                JS_SetPropertyUint32(ctx,points,count++,point);
            }
            set("corners",points);
            return row;
        }
        if(op>=3){
            if(!plan.decisions.script)return JS_ThrowTypeError(ctx,"Mission lacks script_decisions");
            if(i>=data.choices.size())return JS_ThrowTypeError(ctx,"Controller inactive");
            auto& d=data.choices[i];
            if(op==3){
                auto row=JS_NewObject(ctx);
                auto set=[&](const char* key,JSValue value){JS_SetPropertyStr(ctx,row,key,value);};
                set("task",JS_NewString(ctx,ai::tasks[int(d.task)]));
                set("reason",JS_NewString(ctx,ai::reasons[int(d.reason)]));
                set("revision",JS_NewUint32(ctx,d.revision));
                set("stress",JS_NewFloat64(ctx,d.stress));
                set("profile",JS_NewString(ctx,plan.decisions.profiles[d.policy].id.c_str()));
                auto scores=JS_NewObject(ctx);
                for(int k=0;k<ai::actions;++k)JS_SetPropertyStr(ctx,scores,ai::tasks[k],JS_NewFloat64(ctx,d.scores[k]));
                set("scores",scores);
                return row;
            }
            if(argc<3 || !JS_IsString(argv[2]))return JS_ThrowTypeError(ctx,"Expected decision command");
            const char* key=JS_ToCString(ctx,argv[2]);
            if(!key)return JS_EXCEPTION;
            std::string name(key);JS_FreeCString(ctx,key);
            int k=0;while(k<ai::actions && name!=ai::tasks[k])++k;
            if(op==4){
                auto& list=plan.decisions.profiles;
                auto found=std::find_if(list.begin(),list.end(),[&](auto& p){return p.id==name;});
                if(found==list.end())return JS_ThrowRangeError(ctx,"Undeclared decision profile");
                d.policy=int(found-list.begin());d.release=false;d.requested=-1;d.bias={};
            }else if(op==6){
                double bias;
                if(k==ai::actions || argc!=4 || !JS_IsNumber(argv[3]) ||
                    JS_ToFloat64(ctx,&bias,argv[3])<0 || !std::isfinite(bias) || std::abs(bias)>10)
                    return JS_ThrowRangeError(ctx,"Expected action and finite score adjustment in [-10,10]");
                d.bias[k]=float(bias);
            }else if(name=="pause")d.paused=true;
            else if(name=="resume")d.paused=false;
            else if(name=="cancel"){d.requested=-1;d.paused=false;d.release=false;}
            else if(name=="authorise")d.release=true;
            else if(name=="withhold")d.release=false;
            else if(k<ai::actions)d.requested=k;
            else return JS_ThrowRangeError(ctx,"Unknown AI command");
            ++d.revision;d.next=0;
            return JS_TRUE;
        }
        if(!plan.script)return JS_ThrowTypeError(ctx,"Mission lacks script_perception");
        if(op==2){
            if(argc!=3 || !JS_IsString(argv[2]))return JS_ThrowTypeError(ctx,"Expected policy ID");
            auto key=JS_ToCString(ctx,argv[2]);
            if(!key)return JS_EXCEPTION;
            auto it=std::find_if(plan.presets.begin(),plan.presets.end(),[&](auto& p){return p.id==key;});
            JS_FreeCString(ctx,key);
            if(it==plan.presets.end())return JS_ThrowRangeError(ctx,"Policy not selected by this mission");
            if(i>=data.minds.size())return JS_ThrowTypeError(ctx,"Observer not active");
            auto& observer=data.minds[i];
            observer.policy=int(it-plan.presets.begin());
            if(observer.contacts.size()>size_t(it->capacity))observer.contacts.resize(it->capacity);
            return JS_TRUE;
        }
        JSValue result=JS_NewArray(ctx);
        if(i>=data.minds.size())return result;
        auto& mind=data.minds[i];auto& p=plan.presets[mind.policy];
        unsigned n=0;
        auto add=[&](Vec v,float belief,float error,int64_t tick,int stage,int source,int team,int cue,const ai::Stimulus* sample){
            auto row=JS_NewObject(ctx);
            auto set=[&](const char* k,double value){JS_SetPropertyStr(ctx,row,k,JS_NewFloat64(ctx,value));};
            set("x",v.x);set("y",v.y);set("z",v.z);set("confidence",belief);set("radius",error);
            set("tick",double(tick));set("stage",stage);set("source",source);set("team",team);
            if(sample){
                set("signal",sample->signal);set("transmission",sample->transmission);
                set("light",sample->light);set("mask",sample->mask);
            }
            if(cue>=0)JS_SetPropertyStr(ctx,row,"cue",JS_NewString(ctx,ai::sounds[cue]));
            JS_SetPropertyUint32(ctx,result,n++,row);
        };
        if(op==1 && i<data.samples.size()){
            for(auto& v:data.samples[i])if(data.now-v.time<=100)add(v.estimate,v.strength,v.radius,v.time,0,v.kind,0,v.kind-1,&v);
        }else if(!op)for(auto& c:mind.contacts){
            auto v=ai::Knowledge::aged(c,p,data.now);
            if(v.stage && v.belief>0)add(v.position,v.belief,v.radius,v.seen,v.stage,int(v.source),v.team,v.cue,nullptr);
        }
        return result;
    }
    std::vector<AirCommand>* pending{};
    PresentationInput* presentation{};
    // A local spectator may direct the view, never supply vehicle pedals.
    PresentationInput observer;
    bool ended=false;
    MissionScript* orders{};
    // Direct controls are scoped to the local presentation host. Never let
    // the slot index select an out-of-range vehicle or bypass crew priority.
    static JSValue driveVehicle(JSContext* ctx,JSValueConst,int argc,JSValueConst* argv) {
        auto p=static_cast<Engine*>(JS_GetContextOpaque(ctx))->presentation;
        if(!p || argc!=4) return JS_ThrowTypeError(ctx,"Requires a background mission update");
        double v[4]{};
        for(int i=0;i<4;++i)
            if(!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,v+i,argv[i])<0 || !std::isfinite(v[i]))
                return JS_ThrowRangeError(ctx,"Expected numeric drive controls");
        if(v[3]<0 || v[3]>=p->vehicles.size() || std::floor(v[3])!=v[3])
            return JS_ThrowRangeError(ctx,"Unknown background vehicle placement");
        if((v[0]<0 && v[0]!=-1) || v[0]>1 || std::abs(v[1])>1 || v[2]<0 || v[2]>1)
            return JS_ThrowRangeError(ctx,"Invalid pedal, steering or brake");
        p->vehicles[size_t(v[3])]={float(v[0]),float(v[1]),float(v[2]),true};
        return JS_TRUE;
    }
    static JSValue present(JSContext* ctx,JSValueConst,int argc,JSValueConst* argv) {
        auto vm=static_cast<Engine*>(JS_GetContextOpaque(ctx));
        if(argc==0 && vm->presentation==&vm->observer) {
            vm->ended=true;
            return JS_UNDEFINED;
        }
        if(argc==2) {
            // This authoring event is restricted to the existing local,
            // non-persistent observer. Never expose it to players or LAN.
            if(!vm->orders || !vm->fleet || vm->presentation!=&vm->observer ||
               !vm->fleet->enabled || vm->ended)
                return JS_ThrowTypeError(ctx,"Part separation requires a live local observer");
            int32_t index{};
            if(JS_ToInt32(ctx,&index,argv[0])<0 || index<0 || size_t(index)>=vm->fleet->size())
                return JS_ThrowRangeError(ctx,"Unknown observation placement");
            auto& v=vm->fleet->at(index);
            auto& damage=v.spec().damage;
            if(damage.mode!=DamageMode::components)
                return JS_ThrowTypeError(ctx,"Component damage is disabled");
            size_t size{};
            auto name=JS_ToCStringLen(ctx,&size,argv[1]);
            if(!name) return JS_EXCEPTION;
            int id=damage.index(std::string_view(name,size));
            JS_FreeCString(ctx,name);
            if(id<0 || size_t(id)>=v.sections.size() || damage.zones[id].strength<=0)
                return JS_ThrowRangeError(ctx,"Expected a breakable component");
            if(v.missing(id)) return JS_ThrowRangeError(ctx,"Part already detached");
            if(vm->orders->separateVehicle>=0)
                return JS_ThrowRangeError(ctx,"One separation per tick");
            vm->orders->separateVehicle=index;
            vm->orders->separateSection=id;
            return JS_UNDEFINED;
        }
        if(vm->orders && argc==7) {
            double a[7]{};
            for(int i=0;i<7;++i)
                if(!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,a+i,argv[i])<0 ||
                   !std::isfinite(a[i]) || std::abs(a[i])>(i?1:2147483647))
                    return JS_ThrowRangeError(ctx,"Invalid pilot control");
            auto& drivers=vm->orders->drivers;
            int id=int(a[0]);
            if(id<=0 || a[0]!=id || (drivers.size()>=256 && !drivers.contains(id)))
                return JS_ThrowRangeError(ctx,"Invalid pilot ID");
            auto [it,added]=drivers.try_emplace(id);
            // Check a new roster target once. Axis samples for the same
            // pilot do not require revalidating every route in the world.
            vm->orders->changedRoutes|=added;
            auto& o=it->second;
            o.path.points.clear();
            o.leader=0;
            o.power=float(a[1]); o.steering=float(a[2]); o.elevator=float(a[3]);
            o.aileron=float(a[4]); o.rudder=float(a[5]); o.gearUp=a[6]!=0;
            return JS_UNDEFINED;
        }
        if(vm->orders && argc>=4 && argc<=132 && argc%2==0) {
            double a[132];
            for(int i=0;i<argc;++i)
                if(!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,a+i,argv[i])<0 || !std::isfinite(a[i]) || std::abs(a[i])>2147483647)
                    return JS_ThrowRangeError(ctx,"Invalid crew or route value");
            auto integer=[&](int i){return a[i]>=0 && a[i]==int(a[i]);};
            if(!integer(0) || !a[0] || !integer(2)) return JS_ThrowRangeError(ctx,"Invalid roster ID or seat");
            if(argc==4) {
                if(!integer(1) || vm->orders->seats.size()>=256) return JS_ThrowRangeError(ctx,"Invalid vehicle placement");
                vm->orders->seats.push_back({int(a[0]),int(a[1]),int(a[2])});
            } else {
                auto& drivers=vm->orders->drivers;
                if(a[1]==0 || std::abs(a[1])>100 || a[2]==a[0] || a[3]<0 || a[3]>500 ||
                   (drivers.size()>=256 && !drivers.contains(int(a[0])))) return JS_ThrowRangeError(ctx,"Invalid convoy order");
                VehicleOrder order{int(a[2]),float(a[1]),float(a[3]),{}};
                for(int i=4;i<argc;i+=2) order.path.points.emplace_back(float(a[i]),float(a[i+1]));
                drivers[int(a[0])]=std::move(order);
                vm->orders->changedRoutes=true;
            }
            return JS_UNDEFINED;
        }
        auto p=vm->presentation;
        if(!p || argc!=5) return JS_ThrowTypeError(ctx,"Requires a background mission update");
        double v[5]{};
        for(int i=0;i<argc;++i)
            if(!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,v+i,argv[i])<0 || !std::isfinite(v[i]) || std::abs(v[i])>100000)
                return JS_ThrowRangeError(ctx,"Expected finite presentation controls");
        if(std::abs(v[4])>1.55) return JS_ThrowRangeError(ctx,"Invalid camera pitch");
        p->x=float(v[0]); p->y=float(v[1]); p->z=float(v[2]);
        p->yaw=float(v[3]); p->pitch=float(v[4]); p->cameraChanged=true;
        return JS_TRUE;
    }
    static JSValue air(JSContext* ctx,JSValueConst,int argc,JSValueConst* argv) {
        auto& vm=*static_cast<Engine*>(JS_GetContextOpaque(ctx));
        auto& r=assets().emitters.air;
        int32_t op{};
        if(!argc || JS_ToInt32(ctx,&op,argv[0])<0 || op<0 || op>9 || argc!=(op>=7?7:op==4?5:4))
            return JS_ThrowTypeError(ctx,"Invalid atmosphere command");
        bool local=r.enabled && vm.optics.parcels;
        if(!vm.pending || (!local && !(op>=7 && assets().volume.enabled)))
            return JS_ThrowTypeError(ctx,"Atmosphere unavailable outside an enabled mission update");
        float v[6]{};
        for(int i=1;i<argc;++i) {
            double value;
            if(!JS_IsNumber(argv[i]) || JS_ToFloat64(ctx,&value,argv[i])<0 || !std::isfinite(value) || std::abs(value)>100000)
                return JS_ThrowRangeError(ctx,"Expected finite world coordinates");
            v[i-1]=float(value);
        }
        Vec p{v[0],v[1],v[2]};
        if(op==5) return JS_NewFloat64(ctx,vm.optics.parcels->concentration(p));
        if(op==6) return JS_NewFloat64(ctx,vm.optics.parcels->warmth(p,vm.fleet));
        if(op>=7) return JS_NewFloat64(ctx,vm.optics.from(p).transmission({v[3],v[4],v[5]},
            op==7?r.visible:op==8?r.infrared:r.laser));
        if(op==4 && (v[3]<=0 || v[3]>50)) return JS_ThrowRangeError(ctx,"Suppression radius outside (0,50]");
        if(vm.pending->size()>=32) return JS_ThrowRangeError(ctx,"Too many atmosphere commands this tick");
        vm.pending->push_back({op,p.x,p.y,p.z,v[3]});
        return JS_TRUE;
    }
    // Only the authoritative mission dispatcher has access, for one call.
    static JSValue inspect(JSContext* ctx,JSValueConst,int argc,JSValueConst* argv) {
        auto* vm=static_cast<Engine*>(JS_GetContextOpaque(ctx));
        int32_t host{};
        if(argc==3 && vm->fleet && vm->presentation==&vm->observer) {
            int32_t index{},leg{};
            if(JS_ToInt32(ctx,&index,argv[0])<0 || index<0 || size_t(index)>=vm->fleet->size())
                return JS_ThrowRangeError(ctx,"Unknown observation placement");
            auto& v=index ? vm->fleet->others[index-1] : vm->fleet->truck;
            if(JS_ToInt32(ctx,&leg,argv[1])<0 || leg<0 || size_t(leg)>=v.wheels.size())
                return JS_ThrowRangeError(ctx,"Unknown observation wheel");
            auto result=JS_NewObjectProto(ctx,JS_NULL);
            if(JS_IsException(result)) return result;
            auto number=[&](const char* key,float f){JS_SetPropertyStr(ctx,result,key,JS_NewFloat64(ctx,f));};
            auto& frame=v.body.pose;
            number("x",frame.o.x); number("y",frame.o.y); number("z",frame.o.z);
            number("forwardX",frame.z.x); number("forwardZ",frame.z.z);
            number("pitch",std::asin(std::clamp(frame.z.y,-1.f,1.f)));
            number("speed",infantry::dot(frame.z,v.body.velocity));
            number("leg",v.wheels[leg].travel);
            JS_SetPropertyStr(ctx,result,"host",JS_NewInt32(ctx,v.host));
            if(v.spec().wing) {
                number("halfWidth",v.spec().halfWidth); number("halfLength",v.spec().halfLength);
                number("airspeed",v.flight.airspeed); number("alpha",v.flight.alpha);
                number("climb",v.body.velocity.y);
                number("bank",std::atan2(frame.x.y,frame.y.y));
                number("pitchRate",-infantry::dot(frame.x,v.body.spin));
                number("rollRate",infantry::dot(frame.z,v.body.spin));
                number("yawRate",-infantry::dot(frame.y,v.body.spin));
                number("gear",v.flight.retraction);
                int contacts=0;
                for(auto& wheel:v.wheels) contacts+=wheel.contact;
                number("contacts",float(contacts));
            }
            JS_SetPropertyStr(ctx,result,"contact",JS_NewBool(ctx,v.wheels[leg].contact));
            JS_SetPropertyStr(ctx,result,"crewed",JS_NewBool(ctx,v.driving.owner!=0));
            return result;
        }
        if(!vm->fleet || (argc!=1 && argc!=2) || JS_ToInt32(ctx,&host,argv[0])<0)
            return JS_ThrowTypeError(ctx,"Vehicle query outside mission update");
        auto v=vm->fleet->find(host);
        if(!v) return JS_ThrowRangeError(ctx,"Unknown vehicle host");
        if(argc==1) {
            auto& a=v->service;
            auto result=JS_NewObjectProto(ctx,JS_NULL);
            if(JS_IsException(result)) return result;
            JS_SetPropertyStr(ctx,result,"enabled",JS_NewBool(ctx,v->spec().service.enabled));
            JS_SetPropertyStr(ctx,result,"working",JS_NewBool(ctx,a.job.actor!=0));
            JS_SetPropertyStr(ctx,result,"progress",JS_NewFloat64(ctx,a.job.duration>0?a.job.elapsed/a.job.duration:0));
            JS_SetPropertyStr(ctx,result,"connected",JS_NewBool(ctx,a.line.point>=0 && !a.line.porter));
            JS_SetPropertyStr(ctx,result,"target",JS_NewInt32(ctx,a.line.target));
            JS_SetPropertyStr(ctx,result,"tensionN",JS_NewFloat64(ctx,a.line.tension));
            JS_SetPropertyStr(ctx,result,"materials",JS_NewInt32(ctx,a.kits));
            JS_SetPropertyStr(ctx,result,"fuelStock",JS_NewFloat64(ctx,a.fuel));
            JS_SetPropertyStr(ctx,result,"cargoLayout",JS_NewBool(ctx,a.cargoLayout));
            return result;
        }
        size_t size{};
        auto name=JS_ToCStringLen(ctx,&size,argv[1]);
        if(!name) return JS_EXCEPTION;
        int i=v->spec().damage.index(std::string_view(name,size));
        JS_FreeCString(ctx,name);
        if(i<0) return JS_ThrowRangeError(ctx,"Unknown vehicle part");
        auto& s=v->sections[i];
        auto result=JS_NewObjectProto(ctx,JS_NULL);
        if(JS_IsException(result)) return result;
        JS_SetPropertyStr(ctx,result,"condition",JS_NewFloat64(ctx,v->condition[i]));
        JS_SetPropertyStr(ctx,result,"integrity",JS_NewFloat64(ctx,s.bond));
        JS_SetPropertyStr(ctx,result,"detached",JS_NewBool(ctx,s.detached>=0));
        JS_SetPropertyStr(ctx,result,"fire",JS_NewFloat64(ctx,s.fire));
        return result;
    }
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
    void start(const MissionProgram& program,const std::string& saved,double tick) {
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
        Value factory{ctx,JS_Eval(ctx,bootstrap,sizeof(bootstrap)-1,"mission-api.js",JS_EVAL_TYPE_GLOBAL)};
        if(JS_IsException(factory.v)) fail(program);
        Value data{ctx,JS_NewStringLen(ctx,saved.data(),saved.size())};
        if(JS_IsException(data.v)) fail(program);
        JS_SetContextOpaque(ctx,this);
        Value heightFn{ctx,JS_NewCFunction(ctx,height,"mapHeight",3)};
        Value sensesFn{ctx,JS_NewCFunction(ctx,sense,"sense",3)};
        Value inspectFn{ctx,JS_NewCFunction(ctx,inspect,"vehiclePart",2)};
        Value airFn{ctx,JS_NewCFunction(ctx,air,"atmosphere",4)};
        Value presentFn{ctx,JS_NewCFunction(ctx,present,"presentation",5)};
        Value driveFn{ctx,JS_NewCFunction(ctx,driveVehicle,"drive",4)};
        JSValue args[]={data.v,JS_NewFloat64(ctx,tick),JS_NewBool(ctx,program.campaign),inspectFn.v,airFn.v,presentFn.v,driveFn.v,sensesFn.v,heightFn.v};
        dispatch=JS_Call(ctx,factory.v,JS_UNDEFINED,9,args);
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
bool MissionScript::observationEnded() const { return engine && engine->ended; }
const PresentationInput* MissionScript::view() const {
    return engine && engine->observer.cameraChanged ? &engine->observer : nullptr;
}
MissionScript::MissionScript()=default;
MissionScript::~MissionScript()=default;
MissionScript::MissionScript(MissionScript&&) noexcept=default;
MissionScript& MissionScript::operator=(MissionScript&&) noexcept=default;
void MissionScript::advance(const MissionProgram& program,MissionInput in) {
    if(!engine) {
        engine=std::make_unique<Engine>();
        engine->start(program,snapshot,in.tick);
    }
    auto& vm=*engine;
    // A loader can start the VM before the menu takes exclusive ownership.
    // Bind the existing stack budget to the thread actually entering QuickJS.
    JS_UpdateStackTop(vm.rt);
    auto ctx=vm.ctx;
    vm.deadline=Clock::now()+std::chrono::milliseconds(10);
    JSValue args[]={JS_NewFloat64(ctx,in.tick),JS_NewFloat64(ctx,in.x),JS_NewFloat64(ctx,in.y),
                    JS_NewFloat64(ctx,in.z),JS_NewInt32(ctx,in.score),JS_NewInt32(ctx,in.vehicle),
                    JS_NewFloat64(ctx,in.friendlyScore),JS_NewFloat64(ctx,in.hostileScore)};
    separateVehicle=separateSection=-1;
    changedRoutes=false; vm.orders=this; vm.fleet=in.fleet;
    vm.knowledge=in.senses;vm.topology=in.topology;
    vm.presentation=program.observer ? &vm.observer : in.presentation;
    pendingAir.clear();
    vm.optics={assets().emitters.air.enabled?in.air:nullptr,in.weather,in.environmentTick}; vm.pending=&pendingAir;
    vm.input=&in; vm.mapQueries=0;
    Value result{ctx,JS_Call(ctx,vm.dispatch,JS_UNDEFINED,8,args)};
    vm.input=nullptr;
    vm.knowledge=nullptr;vm.topology=nullptr;vm.orders=nullptr; vm.fleet=nullptr;
    vm.presentation=nullptr;
    vm.optics={}; vm.pending=nullptr;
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
    Value data{ctx,JS_GetPropertyUint32(ctx,result.v,2)};
    if(JS_IsString(data.v)) {
        size_t len{};
        auto text=JS_ToCStringLen(ctx,&len,data.v);
        if(!text) vm.fail(program);
        if(len<=maxProgressBytes) snapshot.assign(text,len);
        JS_FreeCString(ctx,text);
        if(len>maxProgressBytes) throw std::runtime_error(program.name+" - mission progress exceeds 256 KiB");
    } else if(!JS_IsNull(data.v)) vm.fail(program);
    Value batches{ctx,JS_GetPropertyUint32(ctx,result.v,3)};
    int64_t count{};
    if(!JS_IsArray(batches.v) || JS_GetLength(ctx,batches.v,&count)<0 || count<0 || count>256)
        throw std::runtime_error("Invalid mission orders");
    changedRoutes|=count>0;
    for(int64_t i=0;i<count;++i) {
        Value row{ctx,JS_GetPropertyUint32(ctx,batches.v,uint32_t(i))};
        int64_t n{};
        if(!JS_IsArray(row.v) || JS_GetLength(ctx,row.v,&n)<0 || n<2 || n>130 || n%2)
            throw std::runtime_error("Invalid waypoint row");
        auto number=[&](uint32_t index) {
            Value value{ctx,JS_GetPropertyUint32(ctx,row.v,index)};
            double x{};
            if(!JS_IsNumber(value.v) || JS_ToFloat64(ctx,&x,value.v)<0 || !std::isfinite(x) || std::abs(x)>2147483647)
                throw std::runtime_error("Invalid waypoint value");
            return x;
        };
        double id=number(0);
        if(id<=0 || std::floor(id)!=id) throw std::runtime_error("Invalid roster ID");
        Route route;
        route.loop=number(1)!=0;
        for(uint32_t j=2;j<n;j+=2) route.points.emplace_back(float(number(j)),float(number(j+1)));
        routes[uint32_t(id)]=std::move(route);
    }
    commands=flags;
}
}

#include "../engine/public/simulation_runtime.inc"
