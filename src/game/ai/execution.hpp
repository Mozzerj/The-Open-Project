// Convert choices to ordinary roster commands. Human orders always win.
// Contact keys associate past samples only. Never fetch a target pose by key.
#pragma once
#include "decisions.hpp"
#include "../../range/optical_path.hpp"
namespace top::range::ai {
inline bool clearShot(const Queries& q,const OpticalScene& scene,Vec eye,Vec point,int host,int focus){
    Vec d=point-eye;
    float r=infantry::length(d);
    if(r<.1f)return false;
    auto hit=q.trace(eye,d*(1/r),r,0,host);
    if(hit.distance>=0 && (!hit.body || q.actors.bodies[hit.body.target.slot].host!=focus))return false;
    auto& air=assets().emitters.air;
    return scene.from(eye).transmission(point,air.visible)>=air.cutoff;
}
inline void aim(Input& out,const CharacterMotion& m,const Behaviour& b,const Choice& d,
                int id,int64_t tick,float injury){
    auto v=d.point-m.camera();
    float drift=(1-b.accuracy)*.045f+injury*.04f+d.stress*.035f;
    float phase=float(tick%100000)*.037f+float(id%257);
    float yaw=std::remainder(std::atan2(v.x,-v.z)-m.yaw+drift*std::sin(phase),2*infantry::pi);
    float pitch=std::atan2(v.y,std::sqrt(length2(v.x,v.z)))-m.pitch+drift*std::cos(phase*.7f);
    float turn=b.turn*.01f*(1-.5f*injury);
    auto units=[&](float angle){return int(std::round(std::clamp(angle,-turn,turn)*m.viewScale()/.0022f));};
    out.mx=units(yaw);out.my=units(-pitch);
    out.observing=d.task==Task::engage;
    if(out.observing && m.aim>=.9f && tick>=d.fire && tick>=d.ready &&
       tick-d.seen<=b.fresh && std::abs(yaw)<b.tolerance && std::abs(pitch)<b.tolerance)
        out.fire=true;
}
template<class State> void execute(State& state,const World& world,const Sight& geometry,
        std::vector<infantry::MotionOrder>& merged,size_t external){
    auto& roster=state.actors;
    auto& plan=assets().perception;
    auto& data=state.senses.data;
    if(!roster.active || roster.frozen || data.choices.size()!=roster.size())return;
    auto now=data.now;
    auto view=roster.view();
    Queries q{world,geometry,view,state.objects};
    OpticalScene optics{&state.contacts.air,&state.soil.weather,state.contacts.tick+state.soil.environmentTicks};
    const size_t previous=merged.size();
    merged.reserve(previous+roster.size());
    roster.lookup.build(merged,view.bodies);
    auto index=[&](size_t i){return previous<2?size_t(0):roster.lookup.rows.values[i];};
    // Gather only due, capable AI. Resolve every batch before writing choices.
    auto* providers=state.providers && !state.providers->batches.empty()?state.providers.get():nullptr;
    if(providers){
        providers->clear();
        for(size_t i=0;i<roster.size();++i){
            auto& d=data.choices[i];
            if(!providers->assignment[i] || d.next>now || d.paused || d.requested>=0)continue;
            auto& policy=plan.decisions.profiles[d.policy];
            if(policy.control==Mode::passive)continue;
            auto& body=view.bodies[i];
            auto it=state.participants.find(plan.ids[i]);
            if(it!=state.participants.end() && it->second.connected)continue;
            auto order=roster.lookup.find(std::span<const infantry::MotionOrder>(merged).first(previous),body.handle);
            if(order && (index(body.handle.slot)<external || policy.control==Mode::strict || !policy.interrupt))continue;
            auto motion=roster.motion(body.host);
            if(motion.aboard() || motion.occupied() || motion.crossing.active() || motion.rescuing || motion.riding)continue;
            auto& vitals=roster.patient(body.host)->vitals;
            if(!vitals.awake() || roster.placement(i).role==infantry::Role::casualty)continue;
            const auto& mind=data.minds[i];
            float belief=0;
            int known=0;
            for(auto& raw:mind.contacts){
                auto c=Knowledge::aged(raw,plan.presets[mind.policy],now);
                if(c.stage && c.belief>0 && c.team!=plan.teams[i] && c.team<=2){
                    ++known;belief=std::max(belief,c.belief);
                }
            }
            Inventory::Scope wearer(state.inventory,body.host);
            bool loaded=body.kit.rifle>=0 && state.inventory.hasRifle() && state.inventory.chamber();
            providers->push(i,{double(plan.ids[i]),double(now),double(known),belief,d.stress,
                double(loaded),0,-1});
        }
        providers->run();
    }
    for(size_t i=0;i<roster.size();++i){
        auto& d=data.choices[i];
        auto& b=plan.decisions.profiles[d.policy];
        auto& body=view.bodies[i];
        auto id=plan.ids[i];
        auto it=state.participants.find(id);
        auto actor=it==state.participants.end()?nullptr:&it->second;
        auto incoming=roster.lookup.find(std::span<const infantry::MotionOrder>(merged).first(previous),body.handle);
        if((actor && actor->connected) || (incoming && index(body.handle.slot)<external)){
            d.reason=Why::human;d.task=Task::duty;d.focus=0;d.next=0;continue;
        }
        auto& vitals=roster.patient(body.host)->vitals;
        if(!vitals.awake() || roster.placement(i).role==infantry::Role::casualty){
            d.reason=Why::incapable;d.task=Task::duty;d.focus=0;d.next=0;continue;
        }
        if(incoming && (b.control==Mode::strict || !b.interrupt))d.next=now;
        if(d.next>now && d.task==Task::duty && !d.paused && b.control!=Mode::passive && b.control!=Mode::scripted)continue;
        auto m=roster.motion(body.host);
        if(m.aboard() || m.occupied() || m.crossing.active() || m.rescuing || m.riding)continue;
        auto& mind=data.minds[i];
        auto& kit=state.inventory;
        Inventory::Scope wearer(kit,body.host);
        float injury=saturate(vitals.trauma+vitals.pain*.5f);
        if(d.next<=now){
            bool armed=body.kit.rifle>=0 && vitals.capabilities().hands() && kit.hasRifle();
            bool loaded=armed && kit.chamber();
            bool loading=actor && (actor->weapon.loading || actor->weapon.cycling);
            Self self{m.camera(),id,plan.teams[i],armed,loaded,
                armed && !loaded && (kit.loaded() || kit.replacement()>=0),loading,bool(incoming),injury};
            choose(d,b,mind,plan.presets[mind.policy],self,now,providers?providers->result[i]:-1);
        }
        Input cmd;
        if(d.task==Task::duty){
            if(!d.paused && (incoming || (b.control!=Mode::passive && b.control!=Mode::scripted)))continue;
        }else if(d.task==Task::reload){
            if(!actor || (!actor->weapon.loading && !actor->weapon.cycling))cmd.reload=true;
        }else{
            if(d.seen>=0)aim(cmd,m,b,d,id,now,injury);
            if(d.task==Task::engage){
                if(!kit.hasRifle() || !kit.chamber()){cmd.fire=false;d.next=now+1;}
                else if(kit.selection(kit.primary()).safe){cmd.keys|=changeSafety;cmd.fire=false;}
                if(cmd.fire){
                    if(!permitted(b,d,now) || !clearShot(q,optics,m.camera(),d.point,body.host,d.focus)){
                        cmd.fire=false;d.reason=Why::covered;
                    }else if(!actor || !actor->weapon.cooldown)d.fire=now+b.interval;
                }
            }else if(d.task==Task::protect){
                cmd.keys|=crouch;
                // A short sidestep is allowed only when adjacent cover exists.
                if(plan.navigation.enabled() && !incoming && d.seen>=0 && b.control!=Mode::strict && b.leash>0){
                    auto& settings=plan.navigation;
                    auto& p=settings.profiles[settings.assignment[i]];
                    auto& r=data.routes[i];
                    if(r.claimed<=now && now==d.last){
                        Vec point;
                        if(nav::cover(world,settings,p,m.feet,d.point,point,data.routes,i,now) &&
                            nav::distance(point,d.anchor)<=b.leash){
                            r={};r.cover=point;r.goal=point;r.status=nav::Status::moving;
                            r.progress=now;r.last=m.feet;r.claimed=now+p.refresh;
                        }
                    }
                    if(r.claimed>now && nav::distance(m.feet,r.cover)>.4f)
                        nav::follow(state.navigation,world,p,r,m,r.cover,cmd,state.contacts.tick,data.routes,i);
                }else if(d.seen>=0 && !incoming && b.control!=Mode::strict && b.leash>0 && now==d.last){
                    for(int sign:{-1,1}){
                        auto side=m.camera()+m.viewRight()*float(sign);
                        auto v=d.point-side;float r=infantry::length(v);
                        if(r>1 && length2(side.x-d.anchor.x,side.z-d.anchor.z)<=b.leash*b.leash &&
                           q.scenery(side,v*(1/r),std::min(3.f,r))>=0){
                            cmd.keys|=sign<0?left:right;break;
                        }
                    }
                }
            }else if(d.task==Task::investigate && !incoming){
                float r=length2(d.point.x-m.feet.x,d.point.z-m.feet.z);
                if(r+.25f<d.distance){d.progress=now;d.distance=r;}
                if(r<=4){d.reason=Why::complete;d.next=now+1;}
                else if(now-d.progress>b.deadline){d.reason=Why::blocked;}
                else if(plan.navigation.enabled()){
                    auto& p=plan.navigation.profiles[plan.navigation.assignment[i]];
                    nav::follow(state.navigation,world,p,data.routes[i],m,d.point,cmd,state.contacts.tick,data.routes,i);
                }else if(std::abs(cmd.mx)<12)cmd.keys|=forward|walkPace;
            }
        }
        if(m.lowReady && (d.task==Task::engage || d.task==Task::investigate))
            cmd.keys|=toggleReady;
        if(roster.admit({body.handle,view.revision},cmd,true)!=Admission::accepted){d.reason=Why::blocked;continue;}
        if(incoming){
            merged[index(body.handle.slot)].intent=cmd;
        }else merged.push_back({body.handle,cmd});
    }
}
}
