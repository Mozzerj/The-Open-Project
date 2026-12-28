// Follow one validated leg using the same axis, door and movement commands
// as a participant. Destination changes come from orders or C09 observations.
#pragma once
#include "navigation.hpp"
#include "senses.hpp"
#include "../../range/object_control.hpp"
namespace top::range::nav {
inline int turn(float delta,const Profile& p,const CharacterMotion& m){
    return int(std::round(std::clamp(delta,-p.turn*.01f,p.turn*.01f)*m.viewScale()/.0022f));
}
inline float face(Input& cmd,Vec v,const Profile& p,const CharacterMotion& m){
    float angle=std::remainder(std::atan2(v.x,-v.z)-m.yaw,2*infantry::pi);
    cmd.mx=turn(angle,p,m);
    cmd.my=turn(m.pitch-std::atan2(v.y,std::sqrt(length2(v.x,v.z))),p,m);
    return angle;
}
inline bool doorway(const World& world,const Profile& p,const CharacterMotion& m,Vec goal,Input& cmd){
    if(!p.doors)return false;
    Vec delta=goal-m.feet;
    float len=infantry::length(delta);
    if(len<.1f)return false;
    for(size_t j=0;j<world.dynamic.size();++j){
        auto& o=world.dynamic[j];
        if(o.has(hinged) && o.driving && distance(m.feet,o.pivot)<2.5f){
            if(distance(m.feet,o.pivot)<2*o.half.x+p.radius+.3f)cmd.keys=back|walkPace;
            return true;
        }
        if(!o.has(hinged) || o.locked || o.yaw>1.28f ||
           o.trace(m.feet+Vec{0,.85f,0},delta*(1/len),std::min(len,1.72f),0,.12f)<0)continue;
        if(o.owner)return true;
        Vec v=o.handle(o.local(m.camera()).z>=0?1.f:-1.f)-m.camera();
        if(infantry::length(v)>2.13f)return false;
        if(std::abs(face(cmd,v,p,m))<.04f && std::abs(cmd.my)<4){
            cmd.use={{objectBase+int(j)},Action::open,o.revision};
            cmd.spaceHeld=true;
        }
        return true;
    }
    return false;
}
inline bool shared(size_t i,size_t j){
    auto& plan=assets().perception;
    return plan.teams[i]==plan.teams[j] && plan.groups[i]==plan.groups[j];
}
inline void follow(Cache& cache,const World& w,const Profile& p,Route& r,
                   const CharacterMotion& m,Vec goal,Input& cmd,int64_t now,
                   const std::vector<Route>& agents,size_t index){
    cmd={};
    auto pos=m.feet;
    if(r.status==Status::idle || distance(goal,r.goal)>.35f){
        r={};r.goal=goal;r.last=pos;r.progress=now;r.status=Status::moving;
    }
    if(distance(pos,goal)<.4f){r.status=Status::reached;return;}
    if(r.status==Status::failed)return;
    if(distance(pos,r.last)>.32f){r.last=pos;r.progress=now;}
    if(now-r.progress>p.timeout){r.status=Status::failed;r.claimed=0;return;}
    if(now<r.next)return;
    while(r.cursor<int(r.corners.size()) && distance(pos,r.corners[r.cursor])<.32f)++r.cursor;
    bool repair=false;
    if(r.cursor<int(r.corners.size()) && now>=r.checked){
        float cost;
        repair=!straight(w,pos,r.corners[r.cursor],p,cost);
        r.checked=now+std::min(15,p.refresh);
    }
    if(repair || r.cursor>=int(r.corners.size()) || (now-r.progress>=p.retry*2 && (now-r.progress)%p.retry==0)){
        ++r.revision;
        if(repair || r.status==Status::blocked || now-r.progress>p.retry*2)++r.repairs;
        if(!cache.plan(w,pos,goal,p,r,now)){
            r.status=Status::blocked;r.next=now+p.retry;r.corners.clear();return;
        }
        r.checked=now+10;
    }
    auto corner=r.corners[r.cursor];
    if(doorway(w,p,m,corner,cmd)){r.status=Status::door;return;}
    r.status=Status::moving;
    // Only planned space is reserved. Do not use hidden actor transforms.
    for(size_t k=0;k<index;++k){
        auto& other=agents[k];
        if(!shared(index,k) || other.status!=Status::moving || other.cursor>=int(other.corners.size()) ||
           distance(pos,other.last)>p.avoid || distance(pos,corner)<.5f)continue;
        if(distance(other.last,corner)<distance(pos,corner)){
            r.status=Status::waiting;r.next=now+10;++r.wait;return;
        }
    }
    auto v=corner-pos;
    if(std::abs(face(cmd,v,p,m))<.23f)cmd.keys=forward|walkPace;
}
// Reject exposed points before ranking distance and reserving the best one.
// A geometric screen is not a guarantee against penetration.
inline bool cover(const World& w,const Settings& settings,const Profile& p,Vec pos,
                  Vec threat,Vec& best,const std::vector<Route>& routes,size_t owner,int64_t now){
    float score=p.cover;
    bool found=false;
    auto candidate=[&](Vec at){
        float dist=distance(at,pos);
        if(dist>=score || !footprint(w,at,p))return;
        for(size_t j=0;j<routes.size();++j)
            if(j!=owner && shared(owner,j) && routes[j].claimed>now && distance(at,routes[j].cover)<p.avoid)return;
        Vec eye=at+Vec{0,.85f,0},dir=threat-eye;
        float range=infantry::length(dir);
        if(range<.1f)return;
        dir=dir*(1/range);
        bool screen=false;
        for(auto& b:w.solids)if(boxEntry(b,eye,dir,std::min(range,3.f))>=0){screen=true;break;}
        for(auto& o:w.dynamic)if(o.trace(eye,dir,std::min(range,3.f))>=0)screen=true;
        float price;
        if(screen && straight(w,pos,at,p,price)){
            score=dist;best=at;found=true;
        }
    };
    for(auto v:settings.cover)candidate(v);
    auto around=[&](Box b){
        auto closestPoint=Vec{std::clamp(pos.x,b.lo.x,b.hi.x),0,std::clamp(pos.z,b.lo.z,b.hi.z)};
        if(distance(closestPoint,pos)>score)return;
        float pad=p.radius+.24f;
        candidate({b.lo.x-pad,0,closestPoint.z});candidate({b.hi.x+pad,0,closestPoint.z});
        candidate({closestPoint.x,0,b.lo.z-pad});candidate({closestPoint.x,0,b.hi.z+pad});
    };
    for(auto& b:w.solids)around(b);
    for(auto& o:w.dynamic)around({o.center-o.half,o.center+o.half});
    return found;
}
}
