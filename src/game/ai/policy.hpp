// Content loading and mod validation resolve all links before simulation.
// A policy is selected once per character, most specific override wins.
#pragma once
#include "senses.hpp"
#include <sstream>
#include "../../content/catalog.hpp"
namespace top::range::ai {
inline Policy compilePolicy(const content::Catalog& c,const content::Record& profile){
    using namespace content;
    Policy p;
    p.id=profile.id;
    int stage=0;
    for(auto name:{"vision","hearing","sensors","recognition","memory","communication"}){
        auto& r=c.link(profile,name,"sense");
        check(r.require("stage")==name,r.id+" wrong sense stage");
        auto curve=r.get("response","linear");
        check(curve=="linear" || curve=="soft" || curve=="strict",r.id+" invalid response");
        p.curves[stage]=curve=="soft"?Policy::soft:curve=="strict"?Policy::strict:Policy::linear;
        if(r.values.contains("curve")){
            std::istringstream points(r.require("curve"));
            auto& table=p.functions[stage];
            for(float v;points>>v;){
                check(v>=0 && v<=1 && table.size()<256,r.id+" invalid curve sample");
                table.push_back(v);
            }
            check(points.eof() && table.size()>=2 && table.front()==0,r.id+" expected response curve starting at zero");
        }
        auto f=[&](std::string field,float& value,float low=0,float high=1){
            if(r.values.contains(field))value=float(r.number(field,low,high));
        };
        auto n=[&](std::string field,int& value,int low=1,int high=1000){
            if(r.values.contains(field))value=r.integer(field,low,high);
        };
        switch(stage++){
        case 0:
            f("range_m",p.range,1,10000);f("fov_deg",p.cone,1,360);f("peripheral",p.edge);
            f("night",p.night);f("motion",p.motion,0,5);f("prone",p.prone);
            f("camouflage",p.camouflage,0,3);f("foliage",p.foliage);
            n("routine_ticks",p.routine);n("alert_ticks",p.alert);n("track_ticks",p.tracking);
            n("candidates",p.burst,1,4096);n("priority",p.reserve,0,4095);break;
        case 1:
            f("engine_mask",p.engineMask);f("ambient_mask",p.ambientMask);
            f("hearing",p.hearing,0,5);f("wall",p.wall);f("mask",p.mask);f("error",p.error);
            for(size_t i=0;i<p.reach.size();++i)f(std::string(sounds[i])+"_m",p.reach[i],0,10000);
            break;
        case 2:f("optics",p.optics,1,32);f("injury",p.injury);break;
        case 3:
            f("acquisition_s",p.acquisition,.01f,60);f("notice",p.notice);f("detect",p.detect);
            f("recognise",p.recognise);f("identify",p.identify);
            check(p.notice>0 && p.notice<p.detect && p.detect<p.recognise && p.recognise<p.identify,r.id+" unordered recognition thresholds");break;
        case 4:
            f("decay",p.decay,.00001f,10);f("uncertainty",p.uncertainty,0,100);n("contacts",p.capacity,1,4096);break;
        case 5:
            f("quality",p.reportQuality);f("voice_m",p.voice,0,500);f("gesture_m",p.gesture,0,200);
            f("radio_m",p.radio,0,100000);n("delay_ticks",p.delay,1,6000);break;
        }
    }
    return p;
}
template<class Cast> Plan compilePlan(const content::Catalog& c,const content::Record& mission,const Cast& roster){
    Plan plan;
    if(mission.get("provider.perception","disabled")=="disabled")return plan;
    plan.enabled=true;
    auto option=[&](std::string key){
        auto v=mission.get(key,"false");
        content::check(v=="true" || v=="false",mission.id+" invalid "+key);
        return v=="true";
    };
    plan.inspect=option("inspect_perception");
    plan.script=option("script_perception");
    if(mission.values.contains("sense_cell_m"))plan.cell=float(mission.number("sense_cell_m",8,1024));
    auto select=[&](std::string key){
        auto& profile=c.link(mission,key,"perception");
        for(size_t i=0;i<plan.presets.size();++i)if(plan.presets[i].id==profile.id)return int(i);
        plan.presets.push_back(compilePolicy(c,profile));
        return int(plan.presets.size()-1);
    };
    select("provider.perception");
    for(auto& [k,v]:mission.values)if(k.starts_with("perception."))select(k);
    for(auto& actor:roster){
        auto id=std::to_string(actor.id);
        int team=int(actor.subject)+1;
        auto groupKey="group."+id;
        int group=mission.values.contains(groupKey)?mission.integer(groupKey,0,1000000):team;
        std::string role=int(actor.role)==0?"patrol":int(actor.role)==1?"guard":"casualty";
        int index=0;
        for(auto key:{"perception.role."+role,"perception.group."+std::to_string(group),"perception.actor."+id})
            if(mission.values.contains(key))index=select(key);
        plan.ids.push_back(int(actor.id));
        plan.assignment.push_back(index);plan.teams.push_back(team);plan.groups.push_back(group);
    }
    return plan;
}
}
