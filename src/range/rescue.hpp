// simulation.hpp uses this file to coordinate casualty attachment, movement and safe release.
// It uses player_health.hpp to apply the common treatment and hit rules to the local character.
#pragma once
#include "player_health.hpp"
#include "queries.hpp"

namespace top::range {
// References the existing patients and stock by host. No copy of their
// equipment, wounds, or treatment state is made during either hand-off.
struct Rescue {
    int helper{},patient{};
    Action mode{};
    int tick{},lower{},offer{};
    bool urgent{};
    infantry::Pose start{},pose{},landing{};
    CharacterMotion before{};
    bool operator==(const Rescue&) const = default;
    bool drag() const { return mode==Action::dragPerson; }
    int duration() const { return drag() ? 140 : 460; }
    bool involves(int host) const { return helper==host || patient==host; }
};
struct Rescues {
    std::vector<Rescue> pairs;
    std::vector<Care> assistance;
    infantry::Collapse recovery{};
    bool operator==(const Rescues&) const = default;
    const Rescue* find(int host) const {
        for(auto& r:pairs) if(r.involves(host)) return &r;
        return nullptr;
    }
    static bool gripSite(const infantry::Contact& hit) {
        using infantry::Part;
        return hit.region==infantry::Region::torso || hit.part==Part::vest || hit.part==Part::pack ||
               hit.part==Part::upperArm || hit.part==Part::weapon;
    }
    static bool capable(const CharacterMotion& m,bool drag) {
        return m.grounded && !m.gripping() && !m.crossing.active() && !m.stumble &&
               m.physical.stand() && m.physical.hands()==2 &&
               (drag || (!m.physical.winded && m.physical.support()>.5f &&
                         std::min(m.physical.arm[0],m.physical.arm[1])>.48f));
    }
    void offer(Options& options,const CharacterMotion& m,int helper,int host,
               const infantry::Patient& patient,Site site) const {
        if(site!=Site::torso || helper==host || find(helper) || find(host) ||
           (patient.vitals.awake() && patient.wounds.empty())) return;
        if(!options.target.host) options.target={host,site};
        if(capable(m,true)) options.add(Action::dragPerson);
        if(capable(m,false)) options.add(Action::liftPerson);
    }
    infantry::Body localBody(const Player& p,const World& w,const Inventory& kit,float reload=0) const {
        auto b=playerBody(p,w,kit,reload);
        auto pair=find(Store::player);
        if(pair && pair->patient==Store::player && !pair->offer) b.joints=pair->pose;
        else if(recovery.active()) b.joints=recovery.pose(b.joints);
        b.hull=infantry::Collapse{}.hull(b.joints);
        return b;
    }
};

struct RescueStep {
    Rescues& state;
    Player& player;
    infantry::Patient& health;
    infantry::Actors& actors;
    Inventory& kit;
    const World& world;
    const Sight& sight;
    std::span<const infantry::MotionOrder> orders;
    Input& input;
    static constexpr int local=Store::player;
    const infantry::Patient& patient(int host) const {
        return host==local ? health : actors.medical()[actors.byHost(host)->slot].patient;
    }
    CharacterMotion motion(int host) const {
        auto m=host==local ? player : actors.motion(host);
        m.physical=patient(host).vitals.capabilities();
        return m;
    }
    void write(int host,const CharacterMotion& m,const infantry::Pose* pose=nullptr,bool release=false) {
        if(host!=local) { actors.relocate(host,m,world,pose,release); return; }
        player=m;
        if(pose) {
            state.recovery={};
            if(release) {
                state.recovery.start(*pose,{});
                state.recovery.age=2;
                state.recovery.ground=m.feet.y;
                state.recovery.towardsFeet=infantry::unit(pose->boot[0].o-pose->pelvis.o);
            }
        }
    }
    Input command(int host) const {
        if(host==local) return input;
        for(auto& order:orders) if(order.target==actors.byHost(host)) return order.intent;
        return {};
    }
    // The same ray gate applies to soldier orders and the local selector.
    bool acquire(Rescue& r) const {
        auto m=motion(r.helper);
        auto target=motion(r.patient);
        if(!Rescues::capable(m,r.drag()) || target.gripping() || target.crossing.active()) return false;
        auto eye=m.camera(),dir=m.gaze();
        auto q=Queries{world,sight,actors.view(),world.dynamic};
        auto hit=q.trace(eye,dir,2.15f,0,r.helper);
        auto contact=hit.body;
        if(r.helper!=local) {
            auto b=state.localBody(player,world,kit);
            float limit=hit.distance<0 ? 2.15f : hit.distance;
            infantry::Contact test;
            b.trace(eye,dir,0,limit,test);
            if(test) {
                if(r.patient!=local) return false;
                contact=test;
            } else if(r.patient==local) return false;
        }
        if(!contact || (r.patient!=local && contact.target!=actors.byHost(r.patient))) return false;
        if(!Rescues::gripSite(contact)) return false;
        r.start=r.pose=r.patient==local ? state.localBody(player,world,kit).joints :
                       actors.view().bodies[contact.target.slot].joints;
        return true;
    }
    void request(int helper,Use use) {
        if(use.action!=Action::dragPerson && use.action!=Action::liftPerson) return;
        int host=use.target.host;
        if(use.revision!=kit.revision || (host!=local && !actors.byHost(host)) || host==helper ||
           !actors.active || actors.frozen || state.find(host) || state.find(helper)) return;
        if(motion(helper).aboard() || motion(host).aboard()) return;
        Options options;
        state.offer(options,motion(helper),helper,host,patient(host),Site::torso);
        if(options.index(use.action)<0) return;
        Rescue r;
        r.helper=helper; r.patient=host; r.mode=use.action;
        if(!acquire(r)) return;
        if(patient(host).vitals.awake()) r.offer=500;
        state.pairs.push_back(r);
    }
    static void restrictInput(Input& in,const CharacterMotion& m) {
        if(!m.riding && !m.rescuing) return;
        in.keys&=m.riding ? 0u : unsigned(forward|back|left|right);
        if(m.riding || m.rescueSpeed==0) in.keys=0;
        in.mx=std::clamp(in.mx,-24,24);
        in.my=std::clamp(in.my,-24,24);
        if(m.riding) in.mx=in.my=0;
        in.stanceSteps=0;
        in.use={}; in.transfer={};
        in.traverse=in.vDown=in.vReleased=in.fire=in.reload=in.selectRifle=in.selectOptics=in.observing=false;
        in.cancelWork=true;
    }
    static void clear(CharacterMotion& m) {
        m.riding=m.rescuing=m.lowCarry=false;
        m.passenger=0;
        m.passengerEye={};
        m.rescueSpeed=0;
        m.gripPoints[0]=m.gripPoints[1]={};
    }
    float load(const Rescue& r) const {
        return 78.f+.001f*(kit.load(false,r.patient)+kit.load(false,r.helper));
    }
    void prepare(bool busy) {
        if(!busy && !state.recovery.active()) request(local,input.use);
        if(actors.active) {
            for(auto& order:orders) for(auto& body:actors.view().bodies)
                if(order.target==body.handle && !(busy && order.intent.use.target.host==local))
                    request(body.host,order.intent.use);
        }
        for(auto& r:state.pairs) {
            auto a=command(r.helper),b=command(r.patient);
            if(r.offer) {
                auto answer=b.use;
                bool addressed=answer.target.host==r.helper && answer.revision==kit.revision;
                if(--r.offer==0 || a.emergency || b.emergency || (busy && r.involves(local)) || input.toggleInfantry ||
                   (addressed && answer.action==Action::refuseHelp) || !acquire(r)) {
                    r.helper=0; continue;
                }
                bool cooperate=r.patient!=local && actors.view().bodies[actors.byHost(r.patient)->slot].subject==Subject::friendly;
                if(patient(r.patient).vitals.awake() && !cooperate && !(addressed && answer.action==Action::acceptHelp)) continue;
                r.offer=0;
            }
            auto m=motion(r.helper);
            r.before=m;
            if(a.emergency || input.toggleInfantry || !Rescues::capable(m,true)) r.urgent=true;
            if((b.emergency && patient(r.patient).vitals.awake()) ||
               (a.use.action==Action::setDown && a.use.target.host==r.patient && a.use.revision==kit.revision))
                r.lower=std::max(1,r.lower);
            m.rescuing=true;
            m.passenger=r.patient;
            m.lowCarry=r.drag() || r.tick<r.duration()*2/3 || r.lower>0;
            float pace=std::clamp(112.f/load(r),.58f,1.18f);
            m.rescueSpeed=r.tick<r.duration() || r.lower || r.urgent ? 0.f : pace*(r.drag() ? .99f : 2.24f);
            if(!m.rescueSpeed) m.velocity={};
            m.observing=false;
            write(r.helper,m);
            auto t=motion(r.patient);
            t.passengerEye=r.pose.head.o;
            t.riding=true;
            t.velocity={};
            t.observing=false;
            write(r.patient,t,&r.pose);
        }
        std::erase_if(state.pairs,[](auto& r){return !r.helper;});
        restrictInput(input,player);
        if(input.use.action>=Action::dragPerson && input.use.action<=Action::refuseHelp) input.use={};
    }
    float ground(Vec at,float feet) const {
        return world.support(at,feet+.24f);
    }
    // Use the existing anatomical rig as a constrained pose builder.
    // No Verlet integration is run during the attachment.
    infantry::Pose poseFor(const CharacterMotion& m,bool shoulder,bool resting=false,float angle=0) const {
        using namespace infantry;
        Vec f=m.ahead()*std::cos(angle)+m.lateral()*std::sin(angle);
        Vec side=m.lateral()*std::cos(angle)-m.ahead()*std::sin(angle);
        Vec up{0,1,0};
        Collapse rig;
        rig.age=100;
        rig.ground=m.feet.y;
        auto& nodes=rig.points;
        float sway=std::sin(2*pi*m.stride)*.036f;
        if(shoulder) {
            // Across the back of the shoulders. The legs and arms hang on
            // opposite sides, leaving the carrier's eyes unobstructed.
            rig.lateral=f;
            Vec neck=m.feet+up*(m.eye-.075f+sway)-f*.19f;
            nodes[Collapse::hip]=neck+side*.29f;
            nodes[Collapse::shoulder]=neck-side*.24f-up*.03f;
            for(int i:{0,1}) {
                float s=i ? 1.f : -1.f;
                nodes[Collapse::leftFoot+i]=neck+side*.61f+f*(s*.125f+sway)-up*.74f;
                nodes[Collapse::leftHand+i]=neck-side*.48f+f*(s*.17f-sway)-up*.61f;
            }
        } else {
            rig.lateral=side;
            Vec hip=m.feet+f*(resting ? 1.4f : 1.04f);
            Vec shoulders=hip-f*(resting ? .52f : .357f);
            hip.y=ground(hip,m.feet.y)+.18f;
            shoulders.y=resting ? ground(shoulders,m.feet.y)+.27f : hip.y+.376f+sway*.42f;
            nodes[Collapse::hip]=hip;
            nodes[Collapse::shoulder]=shoulders;
            for(int i:{0,1}) {
                float s=i ? 1.f : -1.f;
                Vec boot=hip+f*.85f+side*(s*.16f);
                Vec hand=hip+side*(s*.32f)+f*.04f;
                boot.y=ground(boot,m.feet.y)+.115f;
                hand.y=ground(hand,m.feet.y)+.09f;
                nodes[Collapse::leftFoot+i]=boot;
                nodes[Collapse::leftHand+i]=hand;
            }
        }
        auto result=rig.pose({});
        if(!shoulder) result.head.o.y=std::max(result.head.o.y,ground(result.head.o,m.feet.y)+.16f);
        return result;
    }
    static infantry::Pose transition(const infantry::Pose& a,const infantry::Pose& b,float t) {
        using namespace infantry;
        if(t<=0) return a;
        if(t>=1) return b;
        Collapse rig;
        rig.age=100;
        rig.ground=std::min(a.pelvis.o.y,b.pelvis.o.y)-.17f;
        rig.lateral=unit(blend(a.pelvis.x,b.pelvis.x,t));
        if(length(rig.lateral)<.1f) rig.lateral=a.pelvis.z;
        auto& p=rig.points;
        p[Collapse::hip]=blend(a.pelvis.o,b.pelvis.o,t);
        p[Collapse::shoulder]=blend(a.chest.point({0,.443f,0}),b.chest.point({0,.443f,0}),t);
        for(int i:{0,1}) {
            p[Collapse::leftFoot+i]=blend(a.boot[i].o,b.boot[i].o,t);
            p[Collapse::leftHand+i]=blend(a.hand[i].o,b.hand[i].o,t);
        }
        return rig.pose({});
    }
    bool fits(const Rescue& r,const infantry::Pose& pose) const {
        auto free=[&](Vec p,float pad) {
            if(!std::isfinite(p.x+p.y+p.z) || std::max(std::abs(p.x),std::abs(p.z))>world.terrain.limit ||
               p.y<world.terrain.ground(p.x,p.z)-.015f) return false;
            auto touches=[&](Box box) {
                return p.x+pad>box.lo.x && p.x-pad<box.hi.x && p.z+pad>box.lo.z && p.z-pad<box.hi.z &&
                       p.y+pad>box.lo.y && p.y-pad<box.hi.y-.003f;
            };
            for(auto& box:world.solids) if(touches(box)) return false;
            for(auto& o:world.dynamic) if(o.touches(p-Vec{0,pad,0},pad*2,pad)) return false;
            for(auto& body:actors.view().bodies) if(!r.involves(body.host) && touches(body.hull)) return false;
            if(!r.involves(local) && touches({player.feet-Vec{.32f,0,.32f},
                                              player.feet+Vec{.32f,player.eye+.14f,.32f}})) return false;
            return true;
        };
        if(!free(pose.head.o,.14f) || !free(pose.pelvis.o,.145f) ||
           !free(pose.chest.point({0,.28f,0}),.17f)) return false;
        for(int i:{0,1}) {
            if(!free(pose.boot[i].o,.09f) || !free(pose.hand[i].o,.064f) ||
               !free(pose.shin[i].o,.095f) || !free(pose.forearm[i].o,.075f)) return false;
        }
        return true;
    }
    bool landing(Rescue& r,const CharacterMotion& m) const {
        for(float angle:{0.f,.65f,-.65f,1.57f,-1.57f,2.35f,-2.35f,3.14f}) {
            auto down=poseFor(m,false,true,angle);
            if(!fits(r,down) || std::abs(down.pelvis.o.y-m.feet.y-.18f)>.25f) continue;
            Vec delta=down.pelvis.o-m.feet;
            delta.y=0;
            bool clear=true;
            for(int j=1;j<=5;++j)
                if(!world.clear(m.feet+delta*(j*.2f),.42f)) clear=false;
            if(clear) { r.landing=down; return true; }
        }
        return false;
    }
    void detach(Rescue& r,CharacterMotion m,const infantry::Pose& pose) {
        auto t=motion(r.patient);
        clear(t); clear(m);
        t.feet=pose.pelvis.o;
        t.feet.y=ground(t.feet,m.feet.y);
        t.eye=.42f;
        t.velocity={}; t.crossing={}; t.recovering=true;
        write(r.patient,t,&pose,true);
        write(r.helper,m);
        r.helper=0;
    }
    // An ordered third character can treat an exposed wound. Check the
    // actual posed limb every step and consume supplies only on completion.
    void assist() {
        state.assistance.resize(actors.size());
        for(auto& b:actors.view().bodies) {
            auto& task=state.assistance[b.handle.slot];
            auto intent=command(b.host);
            Use use=task.active() ? task.current : intent.use;
            auto pair=state.find(use.target.host);
            if(!pair || pair->offer || pair->patient!=use.target.host || state.find(b.host) ||
               use.action<Action::dress || use.action>Action::seal || use.revision!=kit.revision ||
               intent.cancelWork || intent.fire || intent.reload || intent.transfer.id!=-1) { task={}; continue; }
            auto m=motion(b.host);
            auto& p=patient(pair->patient);
            if(m.occupied() || m.crossing.active() || !m.grounded || !m.physical.hands() ||
               p.vitals.life==infantry::Life::dead) { task={}; continue; }
            auto hit=Queries{world,sight,actors.view(),world.dynamic}.trace(m.camera(),m.gaze(),2.15f,0,b.host);
            float limit=hit.distance<0 ? 2.15f : hit.distance;
            infantry::Contact localHit;
            state.localBody(player,world,kit).trace(m.camera(),m.gaze(),0,limit,localHit);
            auto contact=localHit ? localHit : hit.body;
            if(!contact || (localHit ? pair->patient!=local : contact.target!=actors.byHost(pair->patient)) ||
               infantry::siteOf(contact.region,contact.side)!=use.target.site) { task={}; continue; }
            int wound=p.candidate(use.target.site,use.action);
            if(wound<0 || (task.active() && task.wound!=wound)) { task={}; continue; }
            if(!task.active()) {
                for(auto proc:procedures) if(proc.action==use.action &&
                    supplyFor(kit,pair->patient,proc.supply,b.host)>=0) task.begin(use,p,kit,b.host);
                continue;
            }
            if(--task.remaining) continue;
            if(pair->patient!=local) actors.treat(use,wound,kit,task.supply,task.origin);
            else if(kit.consume(task.supply,task.origin)) health.apply(use.target.site,use.action,wound);
            task={};
        }
    }
    void finish() {
        for(auto& r:state.pairs) {
            if(r.offer) continue;
            auto m=motion(r.helper);
            auto& v=m.physical;
            if(!v.stand() || v.hands()<2 || m.stumble) r.urgent=true;
            if(r.urgent) {
                // The normal lowering path takes time. In an emergency keep
                // the actual pose and fall when the landing arc is obstructed.
                auto down=r.pose;
                if(r.tick>=20 && landing(r,m)) {
                    bool clear=true;
                    for(int i=1;i<12;++i)
                        if(!fits(r,transition(r.pose,r.landing,i/12.f))) clear=false;
                    if(clear) down=r.landing;
                }
                detach(r,m,down);
                continue;
            }
            auto goal=poseFor(m,!r.drag());
            float progress=infantry::ease(float(r.tick+1)/r.duration());
            auto next=transition(r.start,goal,progress);
            if(r.lower) {
                if(r.lower==1) {
                    if(!landing(r,m)) { r.lower=0; continue; }
                    r.start=r.pose;
                }
                int duration=r.drag() ? 60 : 145;
                next=transition(r.start,r.landing,infantry::ease(float(r.lower)/duration));
                if(r.lower>=duration && fits(r,next)) { detach(r,m,next); continue; }
            }
            // Reject the whole step, including yaw and grip, at a blocked corner.
            if(!fits(r,next) || (!r.lower && !landing(r,m))) {
                if(r.tick<r.duration() || r.lower) {
                    detach(r,r.before,r.pose);
                } else {
                    m=r.before;
                    m.velocity={};
                    write(r.helper,m);
                }
                continue;
            }
            if(r.lower) ++r.lower;
            else if(r.tick<r.duration()) ++r.tick;
            r.pose=next;
            for(int i:{0,1}) {
                float s=i ? 1.f : -1.f;
                Vec grip=r.pose.chest.point({s*.19f,.401f,0});
                if(!r.drag()) grip=infantry::blend(grip,i ? r.pose.forearm[1].o : r.pose.shin[0].o,progress);
                m.gripPoints[i]=grip;
            }
            auto t=motion(r.patient);
            t.passengerEye=r.pose.head.o;
            t.feet=r.pose.pelvis.o;
            t.feet.y=ground(t.feet,m.feet.y);
            t.eye=std::max(.2f,r.pose.head.o.y-t.feet.y);
            float speed=std::sqrt(length2(m.velocity.x,m.velocity.z));
            float strain=(.0011f+.00075f*speed)*load(r)/112.f;
            if(r.helper==local) health.vitals.exertion=saturate(health.vitals.exertion+strain);
            else actors.exert(r.helper,strain);
            write(r.patient,t,&r.pose);
            write(r.helper,m);
        }
        std::erase_if(state.pairs,[](auto& r){return !r.helper;});
        if(state.pairs.empty() || !world.basicCare) state.assistance={};
        else assist();
    }
};
} // namespace top::range
