// LAN peers exchange explicit little-endian fields. Only the authority ticks
// gameplay. Guest snapshots rebuild the local camera and visible roster.
#pragma once
#include "simulation.hpp"
#include <bit>
#include <cstring>

namespace top::range::lan {
struct Invalid {};
struct Packet {
    std::vector<uint32_t> words;
    size_t cursor{};
    bool reading=false;
    Packet()=default;
    Packet(const void* data,int bytes) : reading(true) {
        if(bytes<4 || bytes%4 || bytes>512*1024) throw Invalid{};
        words.resize(bytes/4);
        std::memcpy(words.data(),data,bytes);
    }
    void finish() const { if(cursor!=words.size()) throw Invalid{}; }
    template<class T> void field(T& v) {
        static_assert(sizeof(T)==4 && std::endian::native==std::endian::little);
        if(reading) {
            if(cursor==words.size()) throw Invalid{};
            v=std::bit_cast<T>(words[cursor++]);
            if constexpr(std::is_floating_point_v<T>)
                if(!std::isfinite(v) || std::abs(v)>1e7f) throw Invalid{};
        } else words.push_back(std::bit_cast<uint32_t>(v));
    }
    void field(bool& v) { int i=v; field(i); v=i!=0; }
    void field(Vec& v) { fields(v.x,v.y,v.z); }
    void field(infantry::Frame& f) { fields(f.o,f.x,f.y,f.z); }
    template<class... T> void fields(T&... values) { (field(values),...); }
    void expect(int value) { int n=value; field(n); if(n!=value) throw Invalid{}; }
    void field(uint64_t& value) {
        unsigned lo=unsigned(value),hi=unsigned(value>>32);
        fields(lo,hi);
        if(reading) value=lo|(uint64_t(hi)<<32);
    }
    void field(int64_t& value) {
        auto bits=uint64_t(value);
        field(bits);
        if(reading) value=int64_t(bits);
    }
    template<class E> void enumeration(E& value,E last) {
        int i=int(value);
        field(i);
        if(i<0 || i>int(last)) throw Invalid{};
        value=E(i);
    }
    void field(Store& store) {
        enumeration(store.slot,Store::well);
        field(store.host);
        if(store.host<-65536 || store.host>1000000) throw Invalid{};
    }
    void field(Transfer& t) { fields(t.id,t.from,t.to,t.target,t.single,t.expected); }
    void field(Use& use) {
        fields(use.target.host,use.target.mount,use.revision);
        enumeration(use.target.site,Site::rightLeg);
        enumeration(use.action,Action::takeDrive);
    }
    void intent(Input& in) {
        auto& d=in.drive;
        fields(in.driveGeneration,in.fire,in.reload,in.observing,in.selectRifle,in.selectOptics,
               in.transfer,in.cancelWork,in.use,in.emergency);
        fields(in.keys,in.mx,in.my,in.freeLook,in.vDown,in.vReleased,in.stanceSteps,in.spaceHeld,in.traverse,in.fine,
               d.throttle,d.steer,d.brake,
               d.ignition,d.range,d.lock,d.pressure,d.shift,d.parking,d.camera,d.handbrake,d.reverse);
        if(!reading) return;
        in.remoteDrive=true;
        in.keys&=validKeys&~reset;
        in.mx=std::clamp(in.mx,-1000,1000);
        in.my=std::clamp(in.my,-1000,1000);
        in.stanceSteps=std::clamp(in.stanceSteps,-1,1);
        in.fine=std::clamp(in.fine,-1,1);
        if(in.transfer.id!=-1 && (!in.transfer.expected || in.transfer.id<0 || in.transfer.target< -1))
            throw Invalid{};
        d.throttle=std::clamp(d.throttle,-1.f,1.f);
        d.steer=std::clamp(d.steer,-1.f,1.f);
        d.brake=saturate(d.brake);
    }
    void motion(Player& m) {
        fields(m.feet,m.velocity,m.yaw,m.pitch,m.eye,m.lean,m.stride,m.gait,m.headYaw,m.headPitch,
               m.grounded,m.seated,m.cabin,m.vehicleHost,m.deck,m.passengerEye,m.seatLook,m.armed,m.packed,
               m.aim,m.kick,m.lowered,m.supported,m.stance,m.observing,m.holdTicks,m.stepOffset,m.stumble,
               m.rescuing,m.riding,m.lowCarry,m.passenger,m.rescueSpeed,m.gripPoints[0],m.gripPoints[1]);
        auto& g=m.grasp;
        fields(g.id,g.ticks,g.hands,g.load,g.yaw,g.side,g.point[0],g.point[1]);
        enumeration(g.action,Action::takeDrive);
        auto& boarding=m.boarding;
        fields(boarding.portal,boarding.ticks,boarding.leaving,boarding.outside,boarding.inside,boarding.step);
        if(boarding.portal<-1 || boarding.portal>=4) throw Invalid{};
        auto& c=m.crossing;
        enumeration(c.kind,Crossing::descend);
        if(c.active()) fields(c.start,c.edge,c.end,c.direction,c.tick,c.duration,c.hands,c.eye,c.initialEye);
        if(c.active() && (c.duration<=0 || c.tick<0 || c.tick>=c.duration)) throw Invalid{};
        if(m.stance<0 || m.stance>=int(Player::heights.size())) throw Invalid{};
    }
    // The package defines the immutable pool. Replicate only its mutable
    // contents when the authority's revision changes, including cartridge IDs.
    void stock(Inventory& kit,int host) {
        field(kit.revision);
        expect(kit.count());
        for(int i=0;i<kit.count();++i) {
            auto& slot=kit.location[i];
            field(slot);
            if(slot.host>=kit.count() || slot.host< -int(kit.hosts.size())) throw Invalid{};
            if(slot==Store::ground) field(kit.ground[i]);
            else if(reading) kit.ground[i]={};
        }
        for(auto& mag:kit.ammunition) {
            field(mag.count);
            if(mag.count<0 || mag.count>int(mag.order.size())) throw Invalid{};
            for(int i=0;i<mag.count;++i) field(mag.order[i]);
        }
        for(auto& gun:kit.weapons) field(gun.chamber);
        if(reading) {
            for(int i=0;i<kit.count();++i) if(kit.wouldNest(i,kit.location[i])) throw Invalid{};
            kit.rebaseSnapshot(host);
        }
    }
    void hands(Rifle& gun,InventoryAction& work,Result& result) {
        fields(gun.duration,gun.spacing,gun.fetching,gun.incoming,gun.removals,gun.insertions,
               gun.discard,gun.halfStep,gun.blocked,gun.emptyClicks,gun.cooldown,gun.loading,gun.shots,
               work.transfer,work.ticks,work.duration);
        enumeration(result,Result::blocked);
        if(gun.duration<1 || work.duration<0) throw Invalid{};
    }
    void effects(RangeState& state,size_t& sent) {
        auto& log=state.contacts;
        // Preserve the original ordinal for deterministic particles after a gap.
        uint64_t first=std::max<uint64_t>(sent,log.first);
        if(!reading && first>log.total()) throw Invalid{};
        int n=reading?0:int(std::min<uint64_t>(log.total()-first,256));
        fields(first,n);
        if(reading && first!=log.total()) {
            log.reset();
            log.first=first;
        }
        sent=size_t(first);
        if(n<0 || n>256) throw Invalid{};
        for(int i=0;i<n;++i) {
            Impact hit=reading ? Impact{} : log.entries[sent-log.first];
            fields(hit.point,hit.soldierId,hit.born,hit.incident);
            enumeration(hit.surface,Surface::crate);
            if(reading) log.append(hit);
            ++sent;
        }
    }
    void field(infantry::Fracture& bend) { fields(bend.proximal,bend.distal,bend.tip); }
    void patient(infantry::Patient& p) {
        auto& v=p.vitals;
        enumeration(v.life,infantry::Life::dead);
        fields(v.blood,v.breathing,v.circulation,v.oxygen,v.pulse,v.pain,v.trauma,v.oxygenDebt,
               v.cardiac,v.bleeding,v.exertion,v.breathPhase,v.winded,v.stableTicks);
        for(int i=0;i<2;++i)
            fields(v.lung[i],v.arm[i],v.leg[i],v.armBend[i],v.legBend[i],v.armBrace[i],
                   v.legBrace[i],v.armBlocked[i],v.legBlocked[i]);
        for(auto& mark:p.applied) field(mark);
        int n=int(p.wounds.size());
        field(n);
        if(n<0 || n>int(words.size()/14)) throw Invalid{};
        if(reading) p.wounds.resize(n);
        for(auto& wound:p.wounds) {
            enumeration(wound.part,infantry::Part::weapon);
            fields(wound.side,wound.entry,wound.end,wound.structures,wound.severity,wound.loss,wound.tick,
                   wound.dressed,wound.compressed,wound.splinted,wound.sealed,wound.constricted);
            if(wound.side< -1 || wound.side>1) throw Invalid{};
        }
    }
    void treatment(Care& c) {
        fields(c.current,c.supply,c.wound,c.remaining,c.duration,c.reportTicks,c.origin);
        enumeration(c.result,Finding::regular);
    }
    void pose(infantry::Pose& p) {
        fields(p.pelvis,p.chest,p.head,p.weapon);
        for(int i=0;i<2;++i) fields(p.thigh[i],p.shin[i],p.boot[i],p.sleeve[i],p.forearm[i],p.hand[i]);
    }
    void conditions(Weather& weather) {
        if(!weather.layout) throw Invalid{};
        if(reading) {
            if(!weather.restore(std::span(words).subspan(cursor))) throw Invalid{};
            cursor=words.size();
        } else {
            auto packet=weather.snapshot();
            words.insert(words.end(),packet.begin(),packet.end());
        }
    }
    // Each patch belongs to one 80 × 80 contact tile. Baselines omit untouched nodes,
    // while subsequent patches include cleared nodes inside the dirty bounds.
    void terrain(Soil& soil,int tile=0,Soil::Dirty bounds={},bool initial=false) {
        constexpr int side=Soil::side;
        field(tile);
        if(tile<0 || tile>=soil.tileCount()) throw Invalid{};
        if(!reading) {
            for(int z=bounds.z0;z<=bounds.z1 && z<side;++z)
                for(int x=bounds.x0;x<=bounds.x1 && x<side;++x) {
                    auto n=soil.entry(tile,z*side+x);
                    if(initial && n==SoilNode{}) continue;
                    int index=z*side+x;
                    unsigned value=unsigned(n.depth+110)|(unsigned(n.packing)<<10)|(unsigned(n.churn)<<20);
                    fields(index,value);
                    if(soil.weather.layout) field(n.snow);
                }
            return;
        }
        unsigned stride=soil.weather.layout ? 3 : 2;
        if((words.size()-cursor)%stride || words.size()-cursor>stride*side*side) throw Invalid{};
        while(cursor<words.size()) {
            int index{};
            unsigned value{};
            fields(index,value);
            if(index<0 || index>=side*side) throw Invalid{};
            SoilNode node{int(value&1023)-110,int((value>>10)&1023),int(value>>20)};
            if(soil.weather.layout) field(node.snow);
            if(node.snow< -4000 || node.snow>4000) throw Invalid{};
            if(node.packing>1000 || node.churn>1000 || node.depth>910) throw Invalid{};
            soil.record(tile,index,node);
        }
        soil.publish();
    }
    // The guest's local seat and patient use the same wearer mapping.
    static int wearer(int id,int host) {
        return id==host ? Store::player : id==Store::player ? host : id;
    }
    void rescues(Rescues& active,int host) {
        int count=int(active.pairs.size());
        field(count);
        if(count<0 || count>128) throw Invalid{};
        if(reading) active.pairs.resize(count);
        for(auto& r:active.pairs) {
            fields(r.helper,r.patient,r.tick,r.lower,r.offer,r.urgent);
            enumeration(r.mode,Action::liftPerson);
            if(r.mode!=Action::dragPerson && r.mode!=Action::liftPerson) throw Invalid{};
            pose(r.pose);
            if(reading) {
                r.helper=wearer(r.helper,host);
                r.patient=wearer(r.patient,host);
            }
        }
    }
    void snapshot(RangeState& state,const World& world,int slot,Participant& participant) {
        fields(state.contacts.tick,state.actors.frozen,state.actors.active);
        treatment(reading?state.care:participant.care);
        if(reading) hands(state.weapon,state.inventory.work,state.lastTransfer);
        else hands(participant.weapon,participant.work,participant.result);
        auto& score=state.score;
        field(score.count);
        if(score.count<0 || score.count>int(score.hits.size())) throw Invalid{};
        for(int i=0;i<score.count;++i) field(score.hits[i]);
        for(auto& v:score.counts) field(v);
        for(auto& v:score.scores) field(v);
        field(score.total);
        auto& roster=state.actors;
        expect(int(roster.size()));
        int host=roster.get(slot).host;
        if(reading) {
            Input relative;
            relative.use=state.care.current;
            relative.transfer=state.inventory.work.transfer;
            Participant::perspective(relative,host);
            state.care.current=relative.use;
            state.inventory.work.transfer=relative.transfer;
        }
        auto viewer=roster.placement(size_t(Store::supply-1-host)).subject;
        rescues(state.rescues,host);
        Player primary=state.player;
        motion(primary);
        if(reading) primary.passenger=wearer(primary.passenger,host);
        auto primaryHealth=reading ? infantry::Patient{} : state.health;
        patient(primaryHealth);
        primary.physical=primaryHealth.vitals.capabilities();
        for(size_t i=0;i<roster.size();++i) {
            auto id=roster.at(i).host;
            Player m=reading ? Player{} : roster.motion(id);
            motion(m);
            if(reading) m.passenger=wearer(m.passenger,host);
            auto health=reading ? infantry::Patient{} : roster.medical()[roster.handle(roster.placement(i).id).slot].patient;
            patient(health);
            m.physical=health.vitals.capabilities();
            // Preserve the actual contact pose for downed targets and treatments.
            bool fallen=!reading && roster.active && (m.riding || !health.vitals.awake() || !m.physical.stand());
            field(fallen);
            infantry::Pose joints{};
            if(fallen) {
                if(!reading) joints=roster.view().bodies[roster.handle(roster.placement(i).id).slot].joints;
                pose(joints);
            }
            if(reading) {
                if(id==host) {
                    state.player=m;
                    state.health=std::move(health);
                    roster.replicatePatient(id,std::move(primaryHealth),viewer);
                    auto pair=state.rescues.find(id);
                    roster.relocate(id,primary,world,pair && pair->patient==id && !pair->offer ? &pair->pose : nullptr);
                } else {
                    roster.replicatePatient(id,std::move(health),infantry::Actors::relation(viewer,roster.placement(i).subject));
                    roster.relocate(id,m,world,fallen ? &joints : nullptr);
                }
            }
        }
        auto& cars=state.vehicles;
        expect(int(cars.size()));
        for(size_t i=0;i<cars.size();++i) {
            auto& v=cars.at(i);
            fields(v.driving.owner,v.driving.generation,v.requestedBy,v.requestTicks,v.operatorIncapacitated);
            if(reading) {
                v.driving.owner=wearer(v.driving.owner,host);
                v.requestedBy=wearer(v.requestedBy,host);
            }
            fields(v.body.pose,v.body.velocity,v.running,v.rpm,v.park,v.external,v.turretYaw);
            for(auto& p:v.panels) fields(p.amount,p.opened);
            for(int j=0;j<v.spec().count;++j) field(v.wheels[j].pose);
            for(auto& occupant:v.occupants) {
                field(occupant);
                if(reading) occupant=wearer(occupant,host);
            }
        }
        expect(int(state.objects.size()));
        for(auto& o:state.objects) {
            fields(o.center,o.yaw,o.owner,o.revision,o.latched,o.locked,o.driving,o.lowering,o.secured);
            if(reading) o.owner=wearer(o.owner,host);
        }
        if(state.player.grasp.id< -1 || state.player.grasp.id>=int(state.objects.size())) throw Invalid{};
        auto& text=state.script.objective;
        int n=int(text.size());
        field(n);
        if(n<0 || n>4096) throw Invalid{};
        if(reading) text.resize(n);
        for(auto& ch:text) { int c=ch; field(c); ch=char(c); }
    }
};
}
