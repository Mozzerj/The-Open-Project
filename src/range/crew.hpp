// simulation.hpp uses this file to apply boarding, seating, cargo and control requests for players and AI.
// It uses actors.hpp to publish character poses, health and access after each tick.
#pragma once
#include "actors.hpp"
#include "mission_script.hpp"
#include "object_physics.hpp"
#include "cabin.hpp"
#include "recovery.hpp"

namespace top::range {
// Rendering and the replication authority must use the same active mount.
// Only the occupied station can authorise a vehicle viewpoint.
inline void stationView(Player& camera,const Player& listener,const Truck* truck,int host,
                        bool observing,const Sight& geometry) {
    if(truck && listener.seated && truck->seat(host)==0 && truck->external) {
        float extra=truck->spec().halfLength-utility.halfLength;
        Vec delta=listener.gaze()*(-6-3*extra)+Vec{0,2,0};
        auto direction=infantry::unit(delta);
        float limit=geometry.trace(listener.camera(),direction,infantry::length(delta));
        camera.passengerEye=listener.camera()+(limit<0 ? delta : direction*std::max(0.f,limit-.22f));
        camera.pitch-=.25f+.028f*extra;
    }
    if(truck && truck->spec().aircraft && listener.seated && !truck->external){
        auto& f=truck->body.pose;
        camera.pitch+=std::asin(std::clamp(f.z.y,-1.f,1.f));
        camera.lean=std::atan2(f.x.y,f.y.y)/.61f;
    }
    if(truck && truck->spec().walkable && listener.seated && observing &&
       !(truck->external && truck->seat(host)==0)) {
        int seat=truck->seat(host);
        if(seat>=0 && truck->spec().role(seat)!=Station::gunner) {
            auto mount=truck->spec().seats[seat];
            float side=mount.x>0 ? 1.f : -1.f;
            bool front=seat<2;
            camera.passengerEye=truck->body.pose.point(front ? Vec{side*.50f,1.26f,2.60f}
                                                              : Vec{side*1.36f,1.08f,mount.z});
            camera.yaw=vehicleYaw(*truck)-(front ? 0.f : side*infantry::pi*.5f)
                       +std::clamp(listener.seatLook,-.56f,.56f);
            camera.pitch=std::clamp(listener.pitch,-.43f,.32f);
        }
    }
}

inline Options vehicleOptions(const Truck& v,ObjectView objects,const CharacterMotion& m,const Hit& hit,Vec* anchor=nullptr,const World* world=nullptr) {
    if(!m.aboard() && hit.vehicleHost && hit.vehicleHost!=v.host) return {};
    auto engineOption=[&](Options& options){
        if(v.spec().aircraft && v.running && m.physical.hands() && v.driving.owner &&
           m.deck==v.spec().seats[0] && v.driving.owner==v.occupants[0])options.add(Action::stopEngine);
    };
    if(auto c=v.cabinLayout()){
        Options o;
        if(!m.physical.conscious || !m.physical.hands())return o;
        auto f=v.body.pose;
        auto pos=v.local(m.feet);
        bool parked=v.speed()<=.6f && (!world || f.o.y-world->support(f.o,f.o.y)<=c->clearance+.45f);
        int seat=-1;
        float best=1.2f;
        for(int i=0;i<v.spec().capacity;++i){
            auto eye=v.spec().seats[i];
            if(m.seated){if(m.deck==eye)seat=i;continue;}
            auto& d=c->doors[c->access[i]];
            float dz=std::abs(pos.z-eye.z);
            if(dz<best && pos.x*eye.x>0 && std::abs(pos.z-d.centre.z)<d.half.z){
                seat=i;best=dz;
            }
        }
        if(seat<0)return o;
        o.target.host=v.host;
        o.target.mount=seat;
        auto id=c->access[seat];
        auto& d=c->doors[id];
        auto& door=v.panels[id];
        auto handle=f.point({d.centre.x,d.centre.y,v.spec().seats[seat].z});
        if(!m.seated){
            Vec delta=handle-m.camera();
            if(m.occupied() || !m.grounded || m.crossing.active() || m.stumble || !parked ||
               infantry::length(delta)>2.15f || infantry::dot(infantry::unit(delta),m.gaze())<.72f ||
               (hit.vehiclePart<0 && hit.distance>0 && hit.distance<infantry::length(delta)-.12f))return {};
            if(anchor)*anchor=handle;
            if(door.amount>=.99f && !v.occupants[seat] && v.seatEnabled(seat))o.add(seat?Action::ride:Action::drive);
        }else{
            if(!seat && v.driving.owner && v.driving.owner==v.occupants[0] && !v.external){
                float distance=.072f;
                auto view=m;
                view.pitch+=std::asin(std::clamp(f.z.y,-1.f,1.f));
                auto ray=view.gaze();
                for(size_t i=0;i<c->switches.size();++i){
                    Vec target=f.point(c->switches[i].centre),delta=target-m.camera();
                    float depth=infantry::dot(delta,ray);
                    float error=infantry::length(delta-ray*depth);
                    if(depth<=0 || error>=distance)continue;
                    distance=error;
                    o.target.mount=v.spec().capacity+int(i);
                    if(anchor)*anchor=target;
                }
                if(o.target.mount>=v.spec().capacity){
                    constexpr const char* names[]={"","Avionics","Cabin lights","Brighter","Dimmer","Zoom in","Zoom out","Map orientation","Acknowledge","Engines","Stability","Auto pedal","Hover"};
                    o.detail=names[int(c->switches[o.target.mount-v.spec().capacity].command)];
                    o.add(Action::panelSwitch);
                }
            }
            if(parked && door.amount>=.99f)o.add(Action::leave);
        }
        if(parked)o.add(door.opened?Action::shut:Action::swing);
        if(m.seated)engineOption(o);
        return o;
    }
    if(m.seated && v.spec().alternateDriver>=0) {
        Options shared=v.spec().walkable ? cabinOptions(v,m,hit,anchor) : Options{};
        shared.target.host=v.host;
        if(!m.physical.conscious) return {};
        if(!v.spec().walkable && v.speed()<=.6f) shared.add(Action::leave);
        engineOption(shared);
        if(!m.physical.hands()) return shared;
        for(int i:{0,v.spec().alternateDriver}) {
            if(m.deck!=v.spec().seats[i] || !v.occupants[i]) continue;
            if(v.driving.owner==v.occupants[i]) {
                if(v.requestedBy) shared.add(Action::grantDrive);
            } else if(v.operatorIncapacitated && v.emergencyAllowed) shared.add(Action::takeDrive);
            else if(v.driving.owner && !v.requestedBy) shared.add(Action::requestDrive);
        }
        return shared;
    }
    if(v.spec().walkable) return cabinOptions(v,m,hit,anchor);
    Options options;
    options.target.host=v.host;
    if(!m.physical.conscious)return options;
    if(m.seated){
        if(v.speed()<=.6f)options.add(Action::leave);
        engineOption(options);
        return options;
    }
    if(v.speed()>.6f)return options;
    if(m.occupied() || !m.grounded || m.crossing.active() || m.stumble || !m.physical.hands()) return options;
    if(hit.vehiclePart<0 && (hit.object<0 || hit.object!=v.cargo)) return options;
    auto f=v.body.pose;
    Vec d=m.feet-f.o;
    float side=infantry::dot(d,f.x),along=infantry::dot(d,f.z);
    if(along<-1.25f && v.type==VehicleType::direct && v.rackEnabled() && v.function(v.spec().damage.rack)>0) {
        if(v.cargo>=0) options.add(Action::unloadCase);
        else for(auto& o:objects) if(o.has(storage) && !o.secured && !o.owner && o.sleeping &&
            infantry::length(o.center-f.point({0,-.48f,-3}))<1.65f) {
            options.add(Action::loadCase);
            break;
        }
    }
    if(std::abs(along)<=v.spec().halfLength-.57f && std::abs(side)>1 && std::abs(side)<2.6f) {
        if(side>0 && !v.occupants[0]) options.add(Action::drive);
        if(v.passenger(side>0)>=0) options.add(Action::ride);
    }
    return options;
}
// Index orders and cabin members once. Reverse insertion preserves the
// original roster order for simultaneous claims on the same seat.
struct CrewIndex {
    struct Member { int host,next; const Input* input; };
    Scratch<int> heads;
    Scratch<Member> members;
    void build(size_t size,infantry::Actors& actors,std::span<const infantry::MotionOrder> orders) {
        auto& first=heads.beginUse();
        first.assign(size,-1);
        auto& rows=members.beginUse();
        auto bodies=actors.view().bodies;
        for(size_t i=bodies.size();i--;) {
            auto& body=bodies[i];
            int aboard=actors.aboardVehicle(body.handle);
            auto* input=actors.lookup.find(orders,body.handle);
            int target=aboard ? aboard
                                      : input ? input->use.target.host : 0;
            if(target<Truck::id || size_t(target-Truck::id)>=size) continue;
            auto& head=first[target-Truck::id];
            rows.push_back({body.host,head,input});
            head=int(rows.size()-1);
        }
    }
    bool operator==(const CrewIndex&) const { return true; }
};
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
        auto view=actors.view();
        return !view.anyHull([&](Box b,size_t i){return World::overlaps(p,b) && view.bodies[i].host!=host;});
    }
    void freight(Action a) {
        auto f=v.body.pose;
        if(a==Action::loadCase) {
            for(int i=0;i<int(objects.size());++i) {
                auto& o=objects[i];
                if(!o.has(storage) || o.secured || o.owner || !o.sleeping || infantry::length(o.center-f.point({0,-.48f,-3}))>=1.65f) continue;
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
    bool room(Vec p,int host) const {
        if(!floorSpace(p,v.spec())) return false;
        auto blocks=[&](const CharacterMotion& other) {
            if(!other.cabin || other.vehicleHost!=v.host) return false;
            auto q=other.boarding.portal<0 ? other.deck : other.boarding.inside;
            return length2(p.x-q.x,p.z-q.z)<.40f*.40f;
        };
        if(host!=Store::player && blocks(player)) return false;
        for(auto& b:actors.view().bodies) if(b.host!=host && blocks(actors.motion(b.host))) return false;
        return true;
    }
    void walk(CharacterMotion& m,int host,const Input& in) {
        if(!m.physical.stand()) return;
        m.seatLook=std::remainder(m.seatLook+.0022f*in.mx,2*infantry::pi);
        m.pitch=std::clamp(m.pitch-.0022f*in.my,-1.42f,1.38f);
        float ahead=float(bool(in.keys&forward))-float(bool(in.keys&back));
        float across=float(bool(in.keys&right))-float(bool(in.keys&left));
        float stride=.009f*m.physical.pace(0)/std::max(1.f,std::hypot(ahead,across));
        float s=std::sin(m.seatLook),c=std::cos(m.seatLook);
        Vec dx{(-s*ahead-c*across)*stride,0,0},dz{0,0,(c*ahead-s*across)*stride};
        Vec last=m.deck;
        for(auto d:{dx,dz}) if(room(m.deck+d,host)) m.deck=m.deck+d;
        float movement=infantry::length(m.deck-last);
        m.gait=movement>0 ? Vec{across*.45f,0,ahead*.45f} : Vec{};
        m.stride+=movement*1.8f;
    }
    bool passageClear(int portal,Vec outside) const {
        Vec from=outside+Vec{0,.74f,0};
        auto clear=[&](Vec to) {
            Vec d=to-from;
            float distance=infantry::length(d);
            if(distance<.01f) return true;
            auto dir=d*(1/distance);
            if(sight.trace(from,dir,distance)>=0) return false;
            for(auto& object:objects) if(object.trace(from,dir,distance,0,.14f)>=0) return false;
            from=to;
            return true;
        };
        if(portal>=2) {
            auto roof=v.body.pose.point({portal%2 ? -.5f : .5f,1.97f,2.03f});
            if(!clear({from.x,roof.y,from.z}) || !clear(roof)) return false;
        }
        return clear(v.body.pose.point(landing(portal)+Vec{0,.71f,0}));
    }
    void beginClimb(CharacterMotion& m,int host,int portal,bool leaving) {
        Vec inside=leaving ? m.deck : landing(portal);
        if(!room(inside,host)) return;
        if(portal>=2) {
            Vec roof=v.body.pose.point({portal%2 ? -.5f : .5f,1.3f,2.03f});
            if(sight.trace(roof,v.body.pose.y,1.1f)>=0) return;
        }
        Vec out=m.feet;
        if(leaving) {
            out=v.body.pose.point({portal%2 ? -2.28f : 2.28f,0,landing(portal).z});
            out.y=world.support(out,v.body.pose.o.y+.2f);
            if(std::abs(v.body.pose.o.y-out.y)>1.45f || !vacant(out,host)) return;
        }
        if(!passageClear(portal,out)) return;
        v.climbing[portal]=host;
        m.boarding={portal,0,leaving,v.local(out),inside};
        m.cabin=true;
        m.seatLook=m.yaw-vehicleYaw(v);
        m.lean=m.impact=m.headYaw=m.headPitch=m.aim=0;
        m.observing=false;
    }
    void climb(CharacterMotion& m,int host,const Input& in) {
        auto& b=m.boarding;
        bool roof=b.portal>=2;
        int duration=roof ? 160 : 95;
        bool abort=in.emergency || !m.physical.stand() || !m.physical.hands() || v.speed()>1;
        if(abort) b.ticks=duration;
        else ++b.ticks;
        float t=float(b.ticks)/duration;
        if(b.leaving) t=1-t;
        t=t*t*(3-2*t);
        Vec via=landing(b.portal);
        via.x=(b.portal%2 ? -1.f : 1.f)*(roof ? .5f : 1.5f);
        via.z=roof ? 2.03f : .21f;
        via.y=roof ? 1.29f : .035f;
        auto mix=[](Vec a,Vec z,float u){ return a+(z-a)*u; };
        if(roof && t<.5f) {
            Vec edge{b.outside.x,via.y,via.z};
            m.deck=t<.28f ? mix(b.outside,edge,t/.28f) : mix(edge,via,(t-.28f)/.22f);
        } else m.deck=t<.5f ? mix(b.outside,via,t*2) : mix(via,b.inside,t*2-1);
        m.eye=.82f+(1-saturate(t*2))*.86f;
        m.stance=3;
        if(b.ticks<duration) return;
        Vec outside=v.body.pose.point(b.outside);
        outside.y=world.support(outside,outside.y+.25f);
        bool exit=(b.leaving!=abort) && vacant(outside,host) && passageClear(b.portal,outside);
        v.climbing[b.portal]=0;
        m.deck=b.inside;
        b={};
        if(exit) {
            m.cabin=false;
            m.eye=1.68f;
            m.stance=7;
            m.feet=outside;
            m.velocity=v.body.velocity+infantry::cross(v.body.spin,outside-v.body.pose.o);
        }
    }
    void cabinUse(CharacterMotion& m,int host,Use use,int& seat) {
        int i=use.target.mount;
        switch(use.action) {
        case Action::openShield: case Action::closeShield:
            v.panels[seat*panelsPerSide+visionCover].opened=use.action==Action::openShield;
            break;
        case Action::standUp: {
            Vec p=v.spec().seats[seat];
            p.y=.04f;
            bool found=room(m.aisle,host);
            if(found) m.deck=m.aisle;
            for(float x:{1.f,-1.f}) for(Vec d:{Vec{0,0,-.48f},Vec{.48f*x,0,0},Vec{0,0,.48f}}) {
                if(!found && room(p+d,host)) { m.deck=p+d; found=true; }
            }
            if(!found) return;
            if(!seat) { v.park=true; v.external=false; }
            v.occupants[seat]=0;
            seat=-1;
            m.cabin=true;
            m.seated=false;
            m.seatLook=m.yaw-vehicleYaw(v);
            break;
        }
        case Action::climbIn: case Action::climbOut:
            beginClimb(m,host,i,use.action==Action::climbOut);
            break;
        default: {
            int base=(i%2)*panelsPerSide;
            if(i>=2) v.panels[base+roofHatch].opened=use.action==Action::openHatch;
            else if(use.action==Action::lowerStep || use.action==Action::raiseStep)
                v.panels[base+lowerDoor].opened=use.action==Action::lowerStep;
            else v.panels[base].opened=use.action==Action::swing;
        }
        }
    }
    void command(CharacterMotion& m,int host,const Input& input,bool busy) {
        if(m.aboard() ? (m.vehicleHost ? m.vehicleHost!=v.host : v.host!=Truck::id) : input.use.target.host!=v.host) return;
        auto prior=v.driving.generation;
        apply(m,host,input,busy);
        v.reconcileDriver();
        if(prior!=v.driving.generation) pedals={};
        m.panelPointer=m.seated && input.panelCursor && v.driving.owner==host;
        m.vehicleHost=m.aboard() ? v.host : 0;
    }
    void apply(CharacterMotion& m,int host,const Input& input,bool busy) {
        auto f=v.body.pose;
        auto use=input.use;
        int seat=v.seat(host);
        bool current=!input.remoteDrive || input.driveGeneration==v.driving.generation;
        if(use.action>=Action::inspectVehicle && use.action<=Action::configure && use.target.host==v.host && !busy &&
           use.revision==kit.revision && !m.occupied() && m.physical.hands() && m.physical.conscious) {
            auto hit=Queries{world,sight,actors.view(),objects,&physics.truck,nullptr,physics.others}.trace(m.camera(),m.gaze(),2.15f,0,host);
            ServiceAccess access{physics,kit,v,host};
            auto point=m.camera()+m.gaze()*hit.distance;
            if(!nearService(v,m.feet,v.spec().service.reach) &&
               (use.action<Action::takeCable || use.action==Action::configure)) return;
            if(use.action>=Action::takeCable && use.action!=Action::configure) recoveryUse(physics,v,host,hit,point,use.action,sight);
            else if(hit.vehicleHost==v.host) requestWork(v,access,use.action,access.focus(hit,point));
            return;
        }
        if(!busy && (use.action<Action::requestDrive || current) && use.target.host==v.host && use.revision==kit.revision) {
            auto hit=Queries{world,sight,actors.view(),objects}.trace(m.camera(),m.gaze(),2.15f,0,host);
            auto available=vehicleOptions(v,objects,m,hit,nullptr,&world);
            if(available.target==use.target && available.index(use.action)>=0) {
                if(auto c=v.cabinLayout()){
                    if(use.action==Action::swing || use.action==Action::shut){
                        int i=m.seated?seat:use.target.mount;
                        if(i>=0)v.panels[c->access[i]].opened=use.action==Action::swing;
                        return;
                    }
                    if(use.action==Action::panelSwitch && v.driving.owner==host){
                        pedals=input.drive;
                        pedals.panel=c->switches[use.target.mount-v.spec().capacity].command;
                        return;
                    }
                }
                if(use.action==Action::stopEngine && v.driving.owner==host){
                    pedals.stopEngine=true;
                    return;
                }
                if(use.action>=Action::requestDrive && v.driverSeat(seat)) {
                    if(use.action==Action::requestDrive && host!=v.driving.owner) {
                        v.requestedBy=host;
                        v.requestTicks=1000;
                    } else if(use.action==Action::grantDrive && host==v.driving.owner) {
                        v.handover(v.requestedBy,v.driving.generation,TransferMode::consent,world.control,true,0);
                    } else if(use.action==Action::takeDrive && host!=v.driving.owner) {
                        v.handover(host,v.driving.generation,TransferMode::emergency,world.control,true,1);
                    }
                } else if(use.action==Action::drive || use.action==Action::ride ||
                   use.action==Action::commander || use.action==Action::gunner) {
                    bool leftSide=infantry::dot(m.feet-f.o,f.x)>0;
                    seat=(v.spec().walkable || v.cabinLayout()) ? use.target.mount : use.action==Action::drive ? 0 : v.passenger(leftSide);
                    if(seat<0 || seat>=v.spec().capacity || !v.seatEnabled(seat) || v.occupants[seat]) return;
                    v.occupants[seat]=host;
                    m.cabin=false;
                    m.aisle=m.deck;
                    m.deck=v.spec().seats[seat];
                    if(!seat) {
                        if(!v.spec().aircraft)v.startEngine();
                        v.direction=1;
                        v.park=false;
                    }
                    m.seated=true;
                    m.pitch=-.14f;
                    m.seatLook=m.headYaw=m.headPitch=m.lean=m.impact=m.aim=0;
                    m.observing=false;
                } else if(v.spec().walkable) {
                    cabinUse(m,host,use,seat);
                } else if(use.action==Action::leave && seat>=0) {
                    float side=v.cabinLayout()?std::copysign(1.f,v.spec().seats[seat].x):(seat%2 ? -1.f : 1.f);
                    for(float offset:{0.f,-.65f,.65f}) {
                        Vec p=f.point({side*(v.spec().halfWidth+.75f),0,v.spec().seats[seat].z+offset});
                        p.y=world.support(p,m.feet.y+.5f);
                        if(std::abs(p.y-f.o.y)>1.55f || !vacant(p,host)) continue;
                        // Allow for the upright character capsule against a
                        // banked cabin. Keep the entire outside path checked.
                        float gap=.33f+(v.cabinLayout()?std::abs(f.x.y)*1.82f:0.f);
                        Vec sill=f.point({side*(v.spec().halfWidth+gap),0,v.spec().seats[seat].z});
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
        if(m.cabin) {
            if(m.boarding.portal>=0) climb(m,host,input);
            else walk(m,host,input);
            return;
        }
        if(seat<0 || !m.physical.conscious) return;
        if(v.spec().role(seat)==Station::gunner && v.driving.owner!=host && m.physical.hands()) {
            v.turretYaw=std::remainder(v.turretYaw-.0022f*input.mx,2*infantry::pi);
            m.pitch=std::clamp(m.pitch-.0022f*input.my,-.45f,.65f);
            return;
        }
        if(v.spec().aircraft){
            m.seatLook=std::clamp(m.seatLook+.02f*input.lookHorizontal,-1.86f,1.86f);
            m.pitch=std::clamp(m.pitch+.02f*input.lookVertical,-1.2f,.85f);
            if(input.centreView){m.seatLook=0;m.pitch=-.14f;}
        }
        m.seatLook=std::clamp(m.seatLook+.0022f*input.mx,-1.86f,1.86f);
        m.pitch=std::clamp(m.pitch-.0022f*input.my,-1.2f,.85f);
        if(!current || v.driving.owner!=host || !m.physical.hands()) return;
        pedals=input.drive;
        if(v.spec().aircraft){
            pedals.pedal=std::clamp(pedals.pedal+input.stickYaw,-1.f,1.f);
            if(pedals.collective>0 && !v.running)pedals.ignition=true;
            pedals.throttle+=float(bool(input.keys&forward))-float(bool(input.keys&back));
            pedals.steer+=float(bool(input.keys&right))-float(bool(input.keys&left));
            return;
        }
        if(input.keys&forward) pedals.throttle=1;
        if(input.keys&back) pedals.reverse=true;
        if(input.keys&sprint) pedals.handbrake=true;
        if(input.keys&(right|left)) pedals.steer=float(bool(input.keys&right))-float(bool(input.keys&left));
    }
    void attach(CharacterMotion& m,int i) const {
        auto f=v.body.pose;
        if(m.cabin) {
            if(m.boarding.portal<0) { m.eye=.82f; m.stance=3; }
            if(m.boarding.portal>=0) {
                int portal=m.boarding.portal;
                float side=portal%2 ? -1.f : 1.f;
                bool roof=portal>=2;
                m.boarding.step=f.point(roof ? Vec{side*.52f,1.29f,2.03f} : Vec{side*1.58f,.15f,.21f});
                for(int i:{0,1}) {
                    float offset=i ? .28f : -.28f;
                    m.gripPoints[i]=f.point(roof ? Vec{side*.83f,1.22f,2.03f+offset} :
                                                     Vec{side*1.18f,1.04f,.21f+offset});
                }
            }
            m.feet=f.point(m.deck);
            m.passengerEye=m.feet+f.y*m.eye;
            m.velocity=v.body.velocity+infantry::cross(v.body.spin,m.feet-f.o);
            m.yaw=vehicleYaw(v)+m.seatLook;
            m.grounded=true;
            return;
        }
        m.passengerEye=f.point(v.spec().seats[i]);
        m.feet=m.passengerEye-f.y*.78f;
        m.velocity=v.body.velocity;
        m.yaw=vehicleYaw(v)+m.seatLook-v.spec().facing(i);
        if(v.spec().role(i)==Station::gunner) {
            m.yaw-=v.turretYaw;
            m.passengerEye=f.at({0,1.18f,.78f}).turn(v.turretYaw).point({.265f,.342f,.605f});
        }
        m.eye=.78f;
        m.grounded=true;
    }
    void tick(CrewIndex& index,Input& in,std::span<const infantry::MotionOrder> orders,std::vector<Box>& obstacles,bool busy,const PresentationInput* camera=nullptr,int64_t tick=0) {
        auto& controls=physics.beginInputs();
        controls.resize(physics.size());
        index.build(physics.size(),actors,orders);
        auto crew=[&](size_t i) { return CrewStep{physics,world,sight,player,health,actors,kit,objects,{},physics.at(i)}; };
        for(size_t i=0;i<controls.size();++i) {
            auto one=crew(i);
            one.prepare(in,index,busy);
            controls[i]=one.pedals;
        }
        if(camera) for(size_t i=0;i<controls.size();++i) {
            const auto& input=camera->vehicles.at(i);
            if(!input.active || physics.at(i).driving.owner) continue;
            auto& d=controls[i];
            d.ignition=d.parking=tick==0;
            d.reverse=input.throttle<0;
            d.throttle=std::max(0.f,input.throttle);
            d.steer=input.steer;
            d.brake=input.brake;
        }
        if(!camera && !player.aboard()) obstacles.push_back({player.feet-Vec{.31f,0,.31f},player.feet+Vec{.31f,player.eye+.12f,.31f}});
        for(auto& b:actors.view().bodies) if(!actors.motion(b.host).aboard()) obstacles.push_back(b.hull);
        physics.advance(world,controls,obstacles);
        for(size_t i=0;i<controls.size();++i) crew(i).finish(index);
    }
    void prepare(Input& in,const CrewIndex& index,bool busy) {
        // Test moving edges against scenery, loose objects and nearby people.
        for(int i=0;i<int(v.panels.size());++i) {
            auto& p=v.panels[i];
            if(!p.moving())continue;
            if(auto c=v.cabinLayout(); c && i<int(c->doors.size())){
                auto& d=c->doors[i];
                float next=std::clamp(p.amount+(p.opened?.01f:-.01f)*d.rate,0.f,1.f);
                auto centre=d.centre+d.slide*next;
                auto blocks=[&](const CharacterMotion& m){
                    if(m.aboard())return false;
                    auto q=v.local(m.feet)-centre;
                    return q.y<d.half.y && q.y+m.eye>-d.half.y &&
                        std::abs(q.x)<d.half.x+.3f && std::abs(q.z)<d.half.z+.3f;
                };
                bool blocked=blocks(player);
                for(auto& b:actors.view().bodies)blocked|=blocks(actors.motion(b.host));
                for(int edge:{-1,1}){
                    auto tip=v.body.pose.point(centre+Vec{0,0,d.half.z*edge});
                    for(auto& box:world.solids)blocked|=tip.y>=box.lo.y && tip.y<=box.hi.y && World::overlaps(tip,box);
                    for(auto& o:objects)blocked|=o.touches(tip,.1f,.07f);
                }
                if(!blocked)p.amount=next;
                continue;
            }
            if(!v.spec().walkable || !v.usablePanel(i)) continue;
            float next=std::clamp(p.amount+(p.opened ? .02f : -.02f),0.f,1.f);
            auto f=panelMount(v.body.pose,i,next,v.spec());
            constexpr Vec tips[]={{-.14f,.24f,-.76f},{.24f,.52f,0},{0,.03f,.68f},{0,-.39f,.38f}};
            Vec tip=f.point(tips[i%panelsPerSide]);
            bool blocked=false;
            for(auto& box:world.solids) if(tip.y>=box.lo.y && tip.y<=box.hi.y && World::overlaps(tip,box)) blocked=true;
            for(auto& o:objects) if(o.touches(tip,.10f,.07f)) blocked=true;
            auto obstructs=[&](const CharacterMotion& m) {
                return !m.aboard() && tip.y>m.feet.y && tip.y<m.feet.y+m.eye+.10f &&
                    length2(tip.x-m.feet.x,tip.z-m.feet.z)<.47f*.47f;
            };
            if(obstructs(player)) blocked=true;
            for(auto& b:actors.view().bodies) if(obstructs(actors.motion(b.host))) blocked=true;
            if(!blocked) p.amount=next;
        }
        auto& state=v.service;
        if(int porter=state.line.porter) {
            bool local=porter==Store::player;
            bool lost=local?in.emergency || in.fire || busy:!actors.patient(porter);
            if(!lost) {
                auto m=local?CharacterMotion(player):actors.motion(porter);
                auto hand=m.camera()+m.gaze()*.4f-Vec{0,.35f,0};
                lost=m.occupied() || !m.physical.hands() || !m.physical.conscious ||
                     infantry::length(hand-v.attachment(state.line.point))>v.spec().service.points[state.line.point].length;
                state.line.fixed=hand;
            }
            if(lost) state.line={};
        }
        if(state.line.point>=0 && !state.line.porter && !state.line.secured) {
            auto a=v.attachment(state.line.point),d=state.line.fixed-a;
            float distance=infantry::length(d);
            if(distance>.25f && sight.trace(a,infantry::unit(d),distance-.12f,.08f)>=0) state.line={};
        }
        if(state.reportTicks && !--state.reportTicks) state.inspected=-1;
        if(int worker=state.job.actor) {
            if(worker==Store::player) advanceWork(physics,v,kit,player,busy || in.fire || in.emergency || in.cancelWork);
            else if(auto patient=actors.patient(worker)) {
                auto m=actors.motion(worker);
                m.physical=patient->vitals.capabilities();
                bool stop=false;
                for(int k=index.heads.values[v.host-Truck::id];k>=0;k=index.members.values[k].next) {
                    const auto& member=index.members.values[k];
                    if(member.host==worker && member.input) {
                        auto& cmd=*member.input;
                        stop=cmd.cancelWork || cmd.emergency || cmd.fire || cmd.reload;
                    }
                }
                advanceWork(physics,v,kit,m,stop);
            } else state.job.actor=0;
        }
        v.reconcileDriver();
        if(v.requestTicks && !--v.requestTicks) v.clearRequest();
        auto* driver=v.driving.owner==Store::player ? &health : actors.patient(v.driving.owner);
        v.operatorIncapacitated=driver && !driver->vitals.awake();
        command(player,Store::player,in,busy);
        if(in.use.target.host==v.host) in.use={};
        if(player.aboard() && player.vehicleHost==v.host) {
            in.keys=0;
            in.traverse=in.vDown=in.vReleased=in.fire=in.reload=in.observing=in.selectRifle=in.selectOptics=false;
            in.transfer={};
            in.use={};
            in.cancelWork=true;
        }
        float walking=0;
        Vec moment{};
        auto weighWalker=[&](const CharacterMotion& m,int id) {
            if(!m.cabin || m.vehicleHost!=v.host) return;
            float kg=infantry::person().massKg+kit.load(false,id)*.001f;
            walking+=kg;
            moment=moment+(m.deck+Vec{0,.44f,0})*kg;
        };
        weighWalker(player,Store::player);
        auto& members=index.members.values;
        for(int i=index.heads.values[v.host-Truck::id];i>=0;i=members[i].next) {
            int host=members[i].host;
            auto it=members[i].input;
            auto m=actors.motion(host);
            m.physical=actors.patient(host)->vitals.capabilities();
            command(m,host,it ? *it : Input{},false);
            weighWalker(m,host);
            if(m!=actors.motion(host)) actors.relocate(host,m,world);
        }
        auto& riders=v.loads;
        for(int i=0;i<v.spec().capacity;++i) {
            int host=v.occupants[i];
            riders[i]=host ? infantry::person().massKg+kit.load(false,host)*.001f : 0;
        }
        v.weigh(riders,v.cargo<0 ? 0 : objectMass(objects[v.cargo],kit),walking,moment);
        if(std::any_of(v.climbing.begin(),v.climbing.end(),[](int h){return h!=0;})) {
            pedals.throttle=0;
            pedals.reverse=false;
            pedals.brake=1;
        }
    }
    void finish(const CrewIndex& index) {
        int rack=v.spec().damage.rack;
        if(v.cargo>=0 && rack>=0 && v.missing(rack)) {
            // Release the original inventory host, preserving every stored item.
            auto& o=objects[v.cargo];
            auto& piece=v.loose[v.sections[rack].detached];
            o.center=v.sectionFrame(rack).o+Vec{0,o.half.y+v.spec().damage.zones[rack].half.y,0};
            o.velocity=piece.body.velocity;
            o.secured=o.sleeping=false;
            ++o.revision;
            v.cargo=-1;
            v.weigh(v.loads,0,v.walkingKg,v.walkingCentre*v.walkingKg);
        }
        if(v.cargo>=0) {
            auto& o=objects[v.cargo];
            o.center=v.body.pose.point({0,.525f+o.half.y,-1.55f});
            o.yaw=std::atan2(v.body.pose.z.x,v.body.pose.z.z);
        }
        float severity=saturate((v.shock-4)*.09f);
        if(player.cabin && player.vehicleHost==v.host) { attach(player,-1); health.landing(severity,0); }
        auto& members=index.members.values;
        for(int i=index.heads.values[v.host-Truck::id];i>=0;i=members[i].next) {
            auto& b=members[i];
            auto m=actors.motion(b.host);
            if(!m.cabin || m.vehicleHost!=v.host) continue;
            attach(m,-1);
            auto pose=infantry::worldPose(m,world);
            actors.relocate(b.host,m,world,&pose);
            if(severity>0) actors.crash(b.host,severity);
        }
        for(int i=0;i<v.spec().capacity;++i) if(int host=v.occupants[i]) {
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
