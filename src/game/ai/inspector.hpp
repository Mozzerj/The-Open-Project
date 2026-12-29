// Local Creator preview only. Draw on the existing meter canvas, never send
// diagnostics through gameplay replication or allocate history when disabled.
#pragma once
#include "../../range/panel_canvas.hpp"
#include "perception.hpp"
namespace top::range::ai {
struct Inspector : Meter {
    int64_t refreshed=-1;
    void show(Perception& ai,const Plan& plan){
        int i=ai.inspect;
        auto& d=ai.data;
        if(i<0 || i>=int(d.minds.size()) || i>=int(ai.subjects.size())){
            if(refreshed!=-2)update({"Perception","Waiting for active roster"});
            refreshed=-2;return;
        }
        if(refreshed>=0 && d.now>=refreshed && d.now-refreshed<10)return;
        refreshed=d.now;
        auto& m=d.minds[i];auto& p=plan.presets[m.policy];auto& s=ai.subjects[i];
        constexpr const char* reason[]={"pending","visible","out of range","outside cone","cover","obscured","dark","inactive","deferred"};
        constexpr const char* sources[]={"sight","sound","voice","gesture","radio","intercom","sensor"};
        using std::to_string;
        std::vector<std::string> lines{
            "AI "+to_string(plan.ids[i])+"   "+p.id,
            "Queries "+to_string(ai.cost.rays)+"   queued "+to_string(ai.cost.deferred),
            "Last test   "+std::string(reason[int(ai.traces.empty()?Reason::idle:ai.traces.back().reason)])};
        if(size_t(i)<d.choices.size()){
            auto& c=d.choices[i];
            lines[1]=std::string(tasks[int(c.task)])+" / "+reasons[int(c.reason)];
            lines[2]="Stress "+to_string(int(c.stress*100))+"%  "+
                "Aim "+to_string(int(100*c.scores[int(Task::engage)]))+
                "  Cover "+to_string(int(100*c.scores[int(Task::protect)]));
        }
        const auto* route=size_t(i)<d.routes.size()?&d.routes[i]:nullptr;
        if(route){
            lines.push_back(std::string("Route ")+nav::names[int(route->status)]+"   Cost "+to_string(int(route->cost)));
            if(route->requested>=0)lines.push_back("Queued ticks "+to_string(d.now-route->requested)+"   Priority "+to_string(route->priority));
            if(route->wait)lines.push_back("Yields "+to_string(route->wait)+"   Portal "+to_string(route->portal));
            lines.push_back("Nodes "+to_string(route->nodes)+"   Repairs "+to_string(route->repairs));
        }
        for(auto& raw:m.contacts){
            auto c=Knowledge::aged(raw,p,d.now);
            if(c.belief>0 && lines.size()<6)lines.push_back(std::string(c.cue<0?sources[int(c.source)]:sounds[c.cue])+"  "+
                to_string(int(c.belief*100))+"%  L"+to_string(c.stage)+" +/- "+to_string(int(c.radius))+"m   "+to_string((d.now-c.seen)/100)+"s");
        }
        update(lines);
        int x=366-margin,y=74;
        float scale=64/std::max(1.f,p.range*s.zoom);
        if(route){
            scale=3;
            int u=x,v=y;
            for(size_t k=route->cursor;k<route->corners.size();++k){
                auto delta=(route->corners[k]-s.eye)*scale;
                int a=x+int(std::clamp(delta.x,-60.f,60.f)),b=y+int(std::clamp(delta.z,-60.f,60.f));
                line(u,v,a,b,2,0x79e4dc);u=a;v=b;
            }
        }
        float heading=std::atan2(s.axis.x,-s.axis.z);
        for(int sign:{-1,1}){
            float a=heading+sign*p.cone*.00872664626f/s.zoom;
            line(x,y,x+int(64*std::sin(a)),y-int(64*std::cos(a)),1,0x85b4af);
        }
        box(x-2,y-2,4,4,0xffffff);
        for(auto& raw:m.contacts){
            auto c=Knowledge::aged(raw,p,d.now);
            auto pos=(c.position-s.eye)*scale;
            if(c.belief<=0 || length2(pos.x,pos.z)>64*64)continue;
            int r=std::clamp(int(c.radius*scale),2,12);
            box(x+int(pos.x)-r,y+int(pos.z)-r,r*2,r*2,
                c.seen==d.now?0x90ecca:0xffba69,220);
        }
    }
};
}
