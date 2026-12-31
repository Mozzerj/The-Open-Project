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
                   const std::vector<Route>& agents,size_t index,bool elevated=false){
    cmd={};
    auto pos=m.feet;
    if((r.active>=0 && r.active<now-1) || r.status==Status::idle || distance(goal,r.goal)>.35f || elevated!=r.elevated ||
       (elevated && std::abs(goal.y-r.goal.y)>.1f)){
        auto spare=std::move(r.corners);spare.clear();
        r={};r.corners=std::move(spare);r.elevated=elevated;r.goal=goal;r.last=pos;r.progress=now;r.status=Status::moving;
    }
    r.active=now;
    if(distance(pos,goal)<.4f && (!elevated || std::abs(goal.y-pos.y)<.15f)){r.status=Status::reached;return;}
    if(r.status==Status::failed)return;
    if(distance(pos,r.last)>.32f){r.last=pos;r.progress=now;}
    if(r.status!=Status::queued && now-r.progress>p.timeout){r.status=Status::failed;r.claimed=0;return;}
    if(now<r.next)return;
    while(r.cursor<int(r.corners.size()) && distance(pos,r.corners[r.cursor])<.32f && std::abs(pos.y-r.corners[r.cursor].y)<p.step+.05f)++r.cursor;
    bool repair=false;
    if(r.cursor<int(r.corners.size()) && now>=r.checked){
        float cost;
        repair=!straight(w,pos,r.corners[r.cursor],p,cost);
        r.checked=now+std::min(15,p.refresh);
    }
    if(r.status==Status::queued || repair || r.cursor>=int(r.corners.size()) || (now-r.progress>=p.retry*2 && (now-r.progress)%p.retry==0)){
        if(r.status!=Status::queued && (repair || r.status==Status::blocked || now-r.progress>p.retry*2)){
            ++r.repairs;r.validUntil=0;r.corners.clear();r.cursor=0;
        }
        if(!cache.admit(r,index,now,r.repairs?3:r.claimed>now?2:0))return;
        bool search=r.complex;
        r.complex=false;
        auto& plan=assets().perception;
        bool ok=cache.plan(w,pos,goal,p,r,now,plan.groups[index],plan.teams[index],search);
        if(r.complex){
            r.status=Status::queued;r.requested=now;return;
        }
        ++r.revision;
        if(!ok){
            r.status=Status::blocked;r.validUntil=0;r.next=now+p.retry;r.corners.clear();r.cursor=0;return;
        }
        r.checked=now+10;
    }
    auto corner=r.corners[r.cursor];
    int gate=-1;
    auto v=corner-pos;
    if(p.doors && distance(corner,pos)>.01f)for(size_t j=0;j<w.dynamic.size();++j){
        auto& o=w.dynamic[j];
        if(!o.has(hinged) || distance(pos,o.pivot)>2.5f)continue;
        auto delta=(j<w.initial.size()?w.initial[j].center:o.center)-pos;
        if(v.x*delta.x+v.z*delta.z>0 && std::abs(delta.y)<p.height){gate=int(j);break;}
    }
    // Consult only announced intentions of the same group. A stalled
    // controller loses its claim and yields to the next waiting actor.
    bool yield=false;
    cache.neighbours(pos,gate>=0?5.f:std::max(p.avoid,p.spacing),[&](size_t k){
        if(index==k || !shared(index,k))return false;
        auto& other=agents[k];
        if(std::abs(pos.y-other.last.y)>p.height)return false;
        if(gate>=0 && other.portal==gate && other.reserved>now)return yield=true;
        if(k<index && other.status==Status::moving && distance(pos,other.last)<std::max(p.avoid,p.spacing) &&
           distance(other.last,corner)<distance(pos,corner) && distance(pos,corner)>.5f)return yield=true;
        return false;
    });
    if(yield){
        r.status=Status::waiting;r.next=now+10;++r.wait;
        if(r.wait%3==0){
            Vec side=pos+Vec{-v.z,0,v.x}*(p.spacing/std::max(.01f,distance(pos,corner)));
            float price;
            if(straight(w,pos,side,p,price) && std::abs(face(cmd,v,p,m))<.23f)cmd.keys=right|walkPace;
        }
        return;
    }
    r.portal=gate;
    if(gate>=0 && now-r.progress<assets().perception.navigation.lease)
        r.reserved=now+assets().perception.navigation.lease;
    if(doorway(w,p,m,corner,cmd)){r.status=Status::door;return;}
    r.status=Status::moving;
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
        if(!screen && w.terrain.landmarks)
            w.terrain.landmarks->fixedSolids(eye,std::min(range,3.f),[&](const Box& box){
                if(!screen && boxEntry(box,eye,dir,std::min(range,3.f))>=0)screen=true;
            });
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
        candidate({b.lo.x-pad,pos.y,closestPoint.z});candidate({b.hi.x+pad,pos.y,closestPoint.z});
        candidate({closestPoint.x,pos.y,b.lo.z-pad});candidate({closestPoint.x,pos.y,b.hi.z+pad});
    };
    for(auto& b:w.solids)around(b);
    for(auto& o:w.dynamic)around({o.center-o.half,o.center+o.half});
    if(w.terrain.landmarks)w.terrain.landmarks->fixedSolids(pos,score,[&](const Box& box){
        // Sills, wall panels and fence sections can shelter a crouched
        // character. Skip distant roofs before testing routes to them.
        if(box.lo.y<pos.y+p.height+score*p.grade && box.hi.y>pos.y-score*p.grade)
            around(box);
    });
    return found;
}
}
