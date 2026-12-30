// Resolve permissions before ranking actions. No access to target entities,
// renderer, controller state or the world. Inputs are C09 estimates and self.
#pragma once
#include "senses.hpp"
namespace top::range::ai {
struct Self {
    Vec eye;
    int id,team;
    bool armed,loaded,spare,loading,ordered;
    float injury;
};
inline bool permitted(const Behaviour& b,const Choice& d,int64_t tick){
    switch(b.engagement){
    case Permission::never:return false;
    case Permission::identified:return true;
    case Permission::retaliate:return d.danger>=0 && tick-d.danger<=b.deadline;
    default:return d.release;
    }
}
inline void choose(Choice& d,const Behaviour& b,const Mind& m,const Policy& p,const Self& s,int64_t now,int replacement=-1){
    const bool first=d.last<0;
    if(first)d.anchor=s.eye;
    float dt=first?0:float(now-d.last)*.01f;
    d.last=now;
    d.stress=std::max(0.f,d.stress-dt*b.settle*(.5f+b.composure));
    Contact best{};
    float rank=0;
    for(auto& raw:m.contacts){
        auto c=Knowledge::aged(raw,p,now);
        if(!c.stage || c.belief<=0)continue;
        if(c.source==Source::noise && c.seen>d.stimulus &&
           (c.cue==int(Cue::crack) || c.cue==int(Cue::blast) || c.cue==int(Cue::impact))){
            d.stress=saturate(d.stress+c.belief*b.disturb*(1.5f-b.composure));
            if(c.cue==int(Cue::crack))d.danger=c.seen;
        }
        if(c.team==s.team || c.team>2)continue;
        Vec v=c.position-s.eye;
        float distance=std::sqrt(length2(v.x,v.z)+v.y*v.y);
        bool fresh=c.source==Source::sight && now-c.seen<=b.fresh;
        float priority=c.belief*(fresh?1:.55f)/(1+distance*.01f)+
            (c.team && fresh && distance<=b.reach?1.f:0.f);
        if(c.key && c.key==d.focus)priority+=b.margin;
        if(priority>rank){best=c;rank=priority;}
    }
    d.stimulus=now;
    bool visual=rank && best.source==Source::sight && now-best.seen<=b.fresh;
    bool known=visual && best.team && best.stage==4;
    if(known && (best.key!=d.focus || d.seen<0 || best.seen-d.seen>b.fresh)){
        float jitter=float((unsigned(s.id)*2654435761u+unsigned(now)*977u)%101)*.002f;
        d.ready=now+std::max(1,int(b.reaction*(1.25f+jitter+d.stress+s.injury*.5f-.3f*b.experience-.3f*b.awareness)));
    }
    d.focus=known?best.key:0;
    d.point=best.position;d.seen=rank?best.seen:-1;
    Vec delta=d.point-s.eye;
    float dist=length2(delta.x,delta.z);
    bool inRange=dist+delta.y*delta.y<=b.reach*b.reach;
    bool engage=known && inRange && s.armed && s.loaded && !s.loading && permitted(b,d,now);
    bool move=!s.ordered && b.control!=Mode::strict && b.leash>0;
    bool travel=move && rank && dist>4 && (visual?b.pursue: b.investigate) &&
        length2(d.point.x-d.anchor.x,d.point.z-d.anchor.z)<=b.leash*b.leash;
    d.reason=!rank?Why::routine:!visual?Why::stale:!known?Why::unknown:
        !s.loaded?Why::empty:!engage?Why::restricted:now<d.ready?Why::waiting:Why::tracking;
    d.scores.fill(-1);
    int request=d.requested>=0?d.requested:replacement;
    Task chosen=Task::duty;
    if(request>=0 || b.control==Mode::scripted){
        const bool allowed[]={true,rank>0,travel,b.protect && d.stress>0,
            s.armed && (s.loading || (!s.loaded && s.spare)),engage && now>=d.ready};
        if(request>=0 && request<actions && allowed[request] && b.weights[request]){
            chosen=Task(request);d.reason=Why::script;d.scores[request]=1;
        }else d.reason=Why::restricted;
    }else{
        auto score=[&](Task action,bool valid,float value){
            int k=int(action);
            if(!valid || !b.weights[k])return;
            d.scores[k]=std::max(0.f,b.weights[k]*value+d.bias[k]);
        };
        score(Task::duty,true,.5f+b.discipline*.5f);
        score(Task::observe,rank>0,.55f+.45f*best.belief);
        score(Task::investigate,travel,.5f+b.initiative*.6f);
        score(Task::protect,b.protect && d.stress>0,d.stress*(1+b.caution-.5f*b.confidence));
        score(Task::reload,s.armed && (s.loading || (!s.loaded && s.spare)),1);
        score(Task::engage,engage && now>=d.ready,.7f+.3f*b.confidence);
        float high=-1;
        for(int k=0;k<actions;++k){
            if(d.scores[k]<0)continue;
            float value=d.scores[k]+(d.task==Task(k)?b.margin:0);
            if(value>high){high=value;chosen=Task(k);}
        }
    }
    if(d.paused || b.control==Mode::passive || (s.ordered && (!b.interrupt || b.control==Mode::strict))){
        chosen=Task::duty;d.reason=Why::restricted;
    }
    if(d.task!=chosen){d.progress=now;d.distance=dist;++d.revision;}
    d.task=chosen;
    int period=engage?b.combat:rank||d.stress>0?b.alert:s.ordered?b.routine:b.idle;
    d.next=now+period;
    if(first && !rank)d.next=now+1+s.id%period;
    if(known)d.next=std::min(d.next,now+std::min(b.combat,b.fresh));
    if(engage && now<d.ready)d.next=std::min(d.next,d.ready);
}
}
