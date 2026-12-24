#pragma once
#include "actors.hpp"
#include "object_physics.hpp"

namespace top::range {
inline Options vehicleOptions(const Truck& v,ObjectView objects,const CharacterMotion& m,const Hit& hit) {
    Options options;
    options.target.host=Truck::id;
    if(v.speed()>.6f || !m.physical.conscious) return options;
    if(m.seated) { options.add(Action::leave); return options; }
    if(m.occupied() || !m.grounded || m.crossing.active() || m.stumble || !m.physical.hands()) return options;
    if(hit.vehiclePart<0 && (hit.object<0 || hit.object!=v.cargo)) return options;
    auto f=v.body.pose;
    Vec d=m.feet-f.o;
    float side=infantry::dot(d,f.x),along=infantry::dot(d,f.z);
    if(along<-1.25f && v.type==VehicleType::utility4x4) {
        if(v.cargo>=0) options.add(Action::unloadCase);
        else for(auto& o:objects) if(o.has(storage) && !o.owner && o.sleeping &&
            infantry::length(o.center-f.point({0,-.48f,-3}))<1.65f) {
            options.add(Action::loadCase);
            break;
        }
    }
    if(std::abs(along)<=v.spec().halfLength-.57f && std::abs(side)>1 && std::abs(side)<2.6f) {
        if(side>0 && !v.occupants[0]) options.add(Action::drive);
        if(!v.occupants[side>0 ? 2 : 1] || (side<0 && !v.occupants[3])) options.add(Action::ride);
    }
    return options;
}
struct CrewStep {
    VehiclePhysics& physics;
    const World& world;
    const Sight& sight;
    Player& player;
    infantry::Patient& health;
    infantry::Actors& actors;
    Inventory& kit;
    Objects& objects;
    DriveInput pedals{};
    Truck& v=physics.truck;
    bool vacant(Vec p,int host) const {
        if(!world.clear(p,1.82f)) return false;
        if(host!=Store::player && !player.seated && infantry::length(player.feet-p)<.75f) return false;
        for(auto& b:actors.view().bodies) if(b.host!=host && World::overlaps(p,b.hull)) return false;
        return true;
    }
    void freight(Action a) {
        auto f=v.body.pose;
        if(a==Action::loadCase) {
            for(int i=0;i<int(objects.size());++i) {
                auto& o=objects[i];
                if(!o.has(storage) || o.owner || !o.sleeping || infantry::length(o.center-f.point({0,-.48f,-3}))>=1.65f) continue;
                o.secured=true;
                ++o.revision;
                v.cargo=i;
                return;
            }
        } else if(a==Action::unloadCase) {
            auto& o=objects[v.cargo];
            for(float x:{0.f,1.2f,-1.2f}) {
                Vec p=f.point({x,0,-3.25f});
                p.y=world.terrain.ground(p.x,p.z);
                auto candidate=o;
                candidate.center=p+Vec{0,o.half.y,0};
                if(!vacant(p,0) || ObjectPhysics{objects,world,player,actors.view()}.blocked(candidate,o)) continue;
                o.center=candidate.center;
                o.secured=false;
                o.sleeping=false;
                o.velocity={};
                ++o.revision;
                v.cargo=-1;
                return;
            }
        }
    }
    void command(CharacterMotion& m,int host,const Input& input,bool busy) {
        auto f=v.body.pose;
        auto use=input.use;
        int seat=v.seat(host);
        if(!busy && use.target.host==Truck::id && use.revision==kit.revision) {
            auto hit=Queries{world,sight,actors.view(),objects}.trace(m.camera(),m.gaze(),2.15f,0,host);
            if(vehicleOptions(v,objects,m,hit).index(use.action)>=0) {
                if(use.action==Action::drive || use.action==Action::ride) {
                    bool leftSide=infantry::dot(m.feet-f.o,f.x)>0;
                    seat=use.action==Action::drive ? 0 : leftSide ? 2 : v.occupants[1] ? 3 : 1;
                    v.occupants[seat]=host;
                    if(!seat) {
                        v.running=v.fuel>0 && v.condition[0]>0 && v.condition[1]>0;
                        v.direction=1;
                        v.park=false;
                    }
                    m.seated=true;
                    m.pitch=-.14f;
                    m.seatLook=m.headYaw=m.headPitch=m.lean=m.impact=m.aim=0;
                    m.observing=false;
                } else if(use.action==Action::leave && seat>=0) {
                    float side=seat%2 ? -1.f : 1.f;
                    for(float offset:{0.f,-.65f,.65f}) {
                        Vec p=f.point({side*(v.spec().halfWidth+.75f),0,v.spec().seats[seat].z+offset});
                        p.y=world.support(p,m.feet.y+.5f);
                        if(std::abs(p.y-f.o.y)>1.55f || !vacant(p,host)) continue;
                        Vec sill=f.point({side*(v.spec().halfWidth+.33f),0,v.spec().seats[seat].z});
                        sill.y=p.y;
                        bool clear=true;
                        for(int j=0;j<5;++j) clear&=vacant(sill+(p-sill)*(j*.2f),host);
                        if(!clear) continue;
                        v.occupants[seat]=0;
                        if(!seat) { v.park=true; v.external=false; }
                        m.feet=p;
                        m.velocity={};
                        m.seated=false;
                        m.eye=1.68f;
                        m.stance=7;
                        return;
                    }
                } else freight(use.action);
            }
        }
        if(seat<0 || !m.physical.conscious) return;
        m.seatLook=std::clamp(m.seatLook+.0022f*input.mx,-1.86f,1.86f);
        m.pitch=std::clamp(m.pitch-.0022f*input.my,-1.2f,.85f);
        if(seat || !m.physical.hands()) return;
        pedals=input.drive;
        if(input.keys&forward) pedals.throttle=1;
        if(input.keys&back) pedals.reverse=true;
        if(input.keys&sprint) pedals.handbrake=true;
        if(input.keys&(right|left)) pedals.steer=float(bool(input.keys&right))-float(bool(input.keys&left));
    }
    void attach(CharacterMotion& m,int i) const {
        auto f=v.body.pose;
        m.passengerEye=f.point(v.spec().seats[i]);
        m.feet=m.passengerEye-f.y*.78f;
        m.velocity=v.body.velocity;
        m.yaw=std::atan2(f.z.x,-f.z.z)+m.seatLook;
        m.eye=.78f;
        m.grounded=true;
    }
    void tick(Input& in,std::span<const infantry::MotionOrder> orders,bool busy) {
        command(player,Store::player,in,busy);
        if(in.use.target.host==Truck::id) in.use={};
        if(player.seated) {
            in.keys=0;
            in.traverse=in.vDown=in.vReleased=in.fire=in.reload=in.observing=in.selectRifle=in.selectOptics=false;
            in.transfer={};
            in.use={};
            in.cancelWork=true;
        }
        for(auto& body:actors.view().bodies) {
            int host=body.host;
            auto it=std::find_if(orders.begin(),orders.end(),[&](auto& o){return o.target==body.handle;});
            if(it==orders.end() && v.seat(host)<0) continue;
            auto m=actors.motion(host);
            m.physical=actors.patient(host)->vitals.capabilities();
            command(m,host,it==orders.end() ? Input{} : it->intent,false);
            if(m!=actors.motion(host)) actors.relocate(host,m,world);
        }
        std::array<float,4> riders{};
        for(int i=0;i<4;++i) if(int host=v.occupants[i]) riders[i]=79+kit.load(false,host)*.001f;
        v.weigh(riders,v.cargo<0 ? 0 : objectMass(objects[v.cargo],kit));
        std::vector<Box> obstacles;
        if(!player.seated) obstacles.push_back({player.feet-Vec{.31f,0,.31f},player.feet+Vec{.31f,player.eye+.12f,.31f}});
        for(auto& b:actors.view().bodies) if(v.seat(b.host)<0) obstacles.push_back(b.hull);
        physics.step(world,pedals,obstacles);
        if(v.cargo>=0) {
            auto& o=objects[v.cargo];
            o.center=v.body.pose.point({0,.525f+o.half.y,-1.55f});
            o.yaw=std::atan2(v.body.pose.z.x,v.body.pose.z.z);
        }
        float severity=saturate((v.shock-4)*.09f);
        v.condition[0]=saturate(v.condition[0]-severity*.55f);
        for(int i=0;i<4;++i) if(int host=v.occupants[i]) {
            if(host==Store::player) {
                attach(player,i);
                health.landing(severity,0);
            } else {
                auto m=actors.motion(host);
                attach(m,i);
                auto pose=infantry::worldPose(m,world);
                actors.relocate(host,m,world,&pose);
                if(severity>0) actors.crash(host,severity);
            }
        }
    }
};
}
