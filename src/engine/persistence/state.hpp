// Local campaign records use explicit fields. Simulation owns live objects,
// packages own definitions and restore creates fresh handles and scratch buffers.
#pragma once
#include "../../range/simulation.hpp"
#include "../world/coordinates.hpp"
#include <cstring>
namespace top::range {
using Bytes=std::vector<std::uint8_t>;
inline void requireSave(bool ok,const char* message="Invalid campaign state") {
    if(!ok) throw std::runtime_error(message);
}
// A single field list serves both directions. No addresses, padding or C++
// container layouts enter the save. V1 requires little-endian x64 builds.
struct StateArchive {
    static_assert(std::endian::native==std::endian::little && sizeof(size_t)==8);
    Bytes& bytes;
    bool reading;
    size_t pos{};
    template<class... T> void fields(T&... values) { (field(values),...); }
    template<class T> requires (std::is_arithmetic_v<T> || std::is_enum_v<T>)
    void field(T& v) {
        if(reading) {
            requireSave(sizeof(T)<=bytes.size()-pos);
            if constexpr(std::is_same_v<T,bool>) requireSave(bytes[pos]<=1);
            std::memcpy(&v,bytes.data()+pos,sizeof(T));
            pos+=sizeof(T);
        } else {
            auto n=bytes.size();
            bytes.resize(n+sizeof(T));
            std::memcpy(bytes.data()+n,&v,sizeof(T));
        }
        if constexpr(std::is_floating_point_v<T>) requireSave(std::isfinite(v));
    }
    template<class T> void same(T expected) {
        auto actual=expected;
        field(actual);
        requireSave(actual==expected,"Campaign definition or identity mismatch");
    }
    template<class T,size_t N> void field(std::array<T,N>& a) {for(auto& v:a) field(v);}
    template<class T,size_t N> void field(T (&a)[N]) {for(auto& v:a) field(v);}
    template<class T> void field(std::optional<T>& v) {
        bool present=v.has_value();
        field(present);
        if(reading) {v.reset(); if(present) v.emplace();}
        if(present) field(*v);
    }
    template<class T> void fixed(std::vector<T>& a) {
        same(a.size());
        for(auto& v:a) field(v);
    }
    void field(std::vector<int>& a) {fixed(a);}
    void field(std::vector<float>& a) {fixed(a);}
    template<class T> void list(std::vector<T>& a,size_t limit) {
        size_t n=a.size();
        field(n);
        requireSave(n<=limit && (!reading || n<=bytes.size()-pos));
        if(reading) a.resize(n);
        for(auto& v:a) field(v);
    }
    void field(std::string& v) {
        size_t n=v.size();
        field(n);
        requireSave(n<=maxProgressBytes);
        if(reading) {
            requireSave(n<=bytes.size()-pos);
            v.assign(reinterpret_cast<const char*>(bytes.data()+pos),n);
            pos+=n;
        } else bytes.insert(bytes.end(),v.begin(),v.end());
    }
    void field(Vec& v) {
        fields(v.x, v.y, v.z);
    }
    void field(infantry::Frame& v) {
        fields(v.o, v.x, v.y, v.z);
    }
    void field(infantry::Pose& v) {
        fields(v.pelvis, v.chest, v.head, v.weapon, v.thigh, v.shin, v.boot, v.sleeve, v.forearm,
               v.hand);
    }
    void field(infantry::Fracture& v) {
        fields(v.proximal, v.distal, v.tip);
    }
    void field(infantry::PhysicalCapabilities& v) {
        fields(v.armBend, v.legBend, v.conscious, v.arm, v.leg, v.effort, v.pain, v.breath, v.weakness,
               v.phase, v.winded);
    }
    void field(infantry::Physiology& v) {
        fields(v.life, v.blood, v.breathing, v.circulation, v.oxygen, v.pulse, v.pain, v.trauma,
               v.oxygenDebt, v.cardiac, v.lung, v.arm, v.leg, v.armBend, v.legBend, v.armBrace,
               v.legBrace, v.armBlocked, v.legBlocked, v.bleeding, v.exertion, v.breathPhase, v.winded,
               v.stableTicks);
    }
    void field(infantry::Wound& v) {
        fields(v.part, v.side, v.entry, v.end, v.structures, v.severity, v.loss, v.tick, v.dressed,
               v.compressed, v.splinted, v.sealed, v.constricted);
    }
    void field(infantry::Collapse& v) {
        fields(v.points, v.previous, v.lateral, v.towardsFeet, v.age, v.rising, v.ground, v.settled);
    }
    void field(infantry::Medical& v) {
        fields(v.driven, v.attached, v.patient, v.fall, v.stride, v.onset);
    }
    void field(infantry::Response& v) {
        fields(v.region, v.direction, v.offset, v.height, v.strength, v.side, v.remaining);
    }
    void field(infantry::Kit& v) {
        fields(v.rifle, v.shirt, v.vest, v.bag, v.eyes, v.radio, v.head, v.seated, v.helmetResistance,
               v.packResistance, v.vestResistance, v.weaponResistance);
    }
    void field(Grasp& v) {
        fields(v.id, v.ticks, v.hands, v.action, v.load, v.yaw, v.side);
    }
    void field(Traversal& v) {
        fields(v.kind, v.start, v.edge, v.end, v.direction, v.tick, v.duration, v.hands, v.eye,
               v.initialEye);
    }
    void field(CharacterMotion::Boarding& v) {
        fields(v.portal, v.ticks, v.leaving, v.outside, v.inside, v.step);
    }
    void field(CharacterMotion& v) {
        fields(v.grasp, v.seated, v.cabin, v.vehicleHost, v.deck, v.aisle, v.boarding, v.seatLook,
               v.riding, v.rescuing, v.lowCarry, v.passenger, v.rescueSpeed, v.gripPoints,
               v.passengerEye, v.feet, v.velocity, v.yaw, v.pitch, v.eye, v.grounded, v.observing,
               v.armed, v.packed, v.crossing, v.sliding, v.stumble, v.impact, v.stance, v.holdTicks,
               v.adjusting, v.ctrlHeld, v.headYaw, v.headPitch, v.aim, v.kick, v.lowered, v.supported,
               v.recovering, v.stepOffset, v.lean, v.stride, v.physical, v.gait);
    }
    void field(Store& v) {
        fields(v.slot, v.host);
    }
    void field(Transfer& v) {
        fields(v.id, v.from, v.to, v.target, v.single, v.expected);
    }
    void field(InventoryAction& v) {
        fields(v.transfer, v.ticks, v.duration);
    }
    void field(WeaponState& v) {
        fields(v.id, v.chamber);
    }
    void field(Target& v) {
        fields(v.host, v.site, v.mount);
    }
    void field(Use& v) {
        fields(v.target, v.action, v.revision);
    }
    void field(Care& v) {
        fields(v.current, v.supply, v.wound, v.remaining, v.duration, v.reportTicks, v.origin,
               v.result);
    }
    void field(Rifle& v) {
        fields(v.reloadTime, v.interval, v.removeAt, v.resumeAt, v.insertAt, v.duration, v.spacing,
               v.fetching, v.incoming, v.removals, v.insertions, v.discard, v.halfStep, v.blocked,
               v.emptyClicks, v.cooldown, v.loading, v.shots);
    }
    void field(Round& v) {
        // Keep the old four-byte ammo field. Zero high bits mean the default preset.
        unsigned packed=unsigned(v.ammo)|(v.contacts<<8)|(v.profile<<16);
        fields(v.position,v.velocity,v.ticks,packed,v.source);
        v.contacts=(packed>>8)&255;
        requireSave((packed&255)<=unsigned(Ammo::tracer) && v.contacts<=4);
        v.ammo=Ammo(packed&255);
        v.profile=packed>>16;
    }
    void field(Projectiles& v) {
        list(v.rounds,1u<<20);
        field(v.next);
        requireSave(v.next<v.rounds.size(),"Invalid projectile cursor");
    }
    void field(Participant& v) {
        fields(v.weapon, v.flight, v.work, v.care, v.result);
    }
    void field(Cloud& c) {
        fields(c.p,c.radius,c.extinction,c.age,c.kind);
        requireSave(c.kind<Medium::fire && c.age>=0 && c.age<=90 && c.extinction>=0 && c.extinction<=64 &&
            std::min({c.radius.x,c.radius.y,c.radius.z})>0 && std::max({c.radius.x,c.radius.y,c.radius.z})<=5);
    }
    void field(Burn& b) {
        fields(b.p,b.fuel,b.heat,b.age,b.generation,b.object);
        requireSave(b.fuel>=0 && b.fuel<=3600 && b.heat>=0 && b.heat<=5 && b.age>=0 &&
                    b.generation>=0 && b.generation<=8192 && b.object>=-1);
    }
    void field(Impact& v) {
        // V1 surface tags use only the low bits. Old contacts have no normal.
        auto tag=std::uint8_t(unsigned(v.surface)|(v.normal==Vec{}?0:128)|(v.face==ContactFace{}?0:64));
        fields(v.point,tag,v.soldierId,v.born,v.incident);
        requireSave((tag&63)<=unsigned(Surface::timber));
        if(reading) { v.surface=Surface(tag&63); v.normal={}; v.face={}; }
        if(tag&128) field(v.normal);
        if(tag&64) {
            auto& f=v.face;
            fields(f.skin,f.host);
            requireSave(f.skin<=Skin::vegetation);
            if(f.host) {
                fields(f.part,f.local,f.axis);
                requireSave(f.part>=0);
            }
        }
    }
    void field(Score& v) {
        fields(v.hits, v.counts, v.scores, v.count, v.total);
    }
    void field(Rescue& v) {
        fields(v.helper, v.patient, v.mode, v.tick, v.lower, v.offer, v.urgent, v.start, v.pose,
               v.landing, v.before);
    }
    void field(PhysicalObject& v) {
        fields(v.center, v.half, v.velocity, v.yaw, v.spin, v.kg, v.friction, v.flags, v.host, v.owner,
               v.support, v.pivot, v.low, v.high, v.target, v.secured, v.latched, v.locked, v.driving,
               v.sleeping, v.lowering, v.revision);
    }
    void field(RigidState& v) {
        fields(v.pose, v.velocity, v.spin);
    }
    void field(WheelState& v) {
        fields(v.pose, v.travel, v.slip, v.sideSlip, v.contact);
    }
    void field(ControlGroup& v) {
        fields(v.owner, v.generation);
    }
    void field(PanelMotion& v) {
        fields(v.amount, v.opened);
    }
    void field(infantry::Patient& p) {
        list(p.wounds,1u<<20);
        fields(p.vitals,p.applied);
    }
    void field(Inventory& kit) {
        fields(kit.work,kit.revision);
        if(reading) kit.totals.clear();
        fixed(kit.location);
        fixed(kit.ground);
        for(auto& mag:kit.ammunition) {
            same(mag.id);
            field(mag.count);
            requireSave(mag.count>=0 && size_t(mag.count)<=mag.order.size());
            fixed(mag.order);
        }
        for(auto& gun:kit.weapons) {same(gun.id);field(gun.chamber);}
        if(reading) for(int i=0;i<kit.count();++i) {
            auto place=kit.where(i);
            requireSave(place.slot<=Store::facewear && place.host>=-int(kit.hosts.size()) && !kit.wouldNest(i,place),
                        "Invalid inventory link");
        }
    }
    void field(infantry::Actors& a) {
        fields(a.active,a.frozen,a.pending);
        same(a.count);
        for(auto& p:a.cast) {
            same(p.id);
            auto h=a.handle(p.id);
            auto row=a.store.get(h)->value;
            same(row.host);
            same(row.role);
            fields(row.subject,row.phase,row.contacts,row.reaction,row.waiting,row.motion,row.kit,a.conditions[h.slot]);
            if(reading) a.store.set(h,row);
        }
        if(reading) a.publish();
    }
    void field(LooseSection& p) {
        fields(p.root,p.body,p.kg);
        requireSave(p.kg>0 && p.kg<2000000);
    }
    void field(Truck& v) {
        same(v.host);
        same(v.type);
        if(v.spec().drawbar) field(v.tow);
        fields(v.panels,v.climbing,v.turretYaw,v.body);
        // Preserve the original eight contact slots on disk for existing saves.
        for(auto& wheel:v.wheels) field(wheel);
        for(size_t i=v.wheels.size();i<8;++i) { WheelState pad{}; field(pad); }
        fields(v.occupants,v.driving,v.requestedBy,v.requestTicks,v.emergencyAllowed,v.operatorIncapacitated,v.lastOverride);
        auto& a=v.service;
        auto& p=v.spec().service;
        auto& j=a.job;
        auto& line=a.line;
        fields(a.inspected,a.reportTicks,a.observer,a.fuel,a.supply,a.charge,a.foam,a.kits,a.cargoLayout);
        fields(j.actor,j.part,j.action,j.elapsed,j.duration);
        fields(line.point,line.porter,line.target,line.socket,line.fixed,line.length,line.tension,line.reeling,line.bar,line.secured);
        requireSave(a.fuel>=0 && a.fuel<=p.fuel && a.charge>=0 && a.charge<=p.charge &&
                    a.foam>=0 && a.foam<=p.foam && a.kits>=0 && a.kits<=p.kits && a.supply>=0 && a.supply<=p.supply);
        requireSave((j.action==Action::none && !j.actor && j.part==-1) ||
                    (((j.action>=Action::patch && j.action<=Action::foam) || j.action==Action::configure) &&
                     j.part>=0 && size_t(j.part)<p.parts.size() && j.elapsed>=0 && j.duration>0 && j.elapsed<=j.duration));
        requireSave(line.point>=-1 && line.point<int(p.points.size()) && line.length>=0 && line.length<=200 &&
                    line.tension>=0 && std::isfinite(line.tension) && !(line.porter && line.target));
        same(v.sections.size());
        field(v.condition);
        for(float health:v.condition) requireSave(health>=0 && health<=1);
        field(v.suppressant);
        requireSave(v.suppressant>=0 && v.suppressant<=v.spec().damage.suppression);
        for(auto& s:v.sections) {
            fields(s.bond,s.fire,s.resource,s.dent,s.mark,s.detached,s.spent);
            requireSave(s.bond>=0 && s.bond<=1 && s.fire>=0 && s.fire<=1 &&
                        s.resource>=0 && s.dent>=0 && s.dent<=v.spec().damage.dent);
        }
        list(v.loose,v.sections.size());
        requireSave(v.validPieces(),"Invalid detached section ownership");
        fields(v.fuel,
               v.temperatureC,v.chargeAh,v.mass,v.rpm,v.steer,v.shock,v.centre,v.loads,v.freightKg,
               v.walkingKg,v.walkingCentre,v.reversing,v.gear,v.direction,v.cargo,v.running,v.low,
               v.locked,v.soft,v.park,v.external);
        auto cell=regionAt(v.body.pose.o.x,v.body.pose.o.z);
        same(cell.first);
        same(cell.second);
    }
    void field(MissionScript::Route& route) {
        auto n=route.points.size();
        field(n);
        requireSave(n<=64);
        if(reading) route.points.resize(n);
        for(auto& point:route.points) fields(point.first,point.second);
        fields(route.loop,route.next);
        requireSave(route.next<=n);
    }
    template<class K,class T> void roster(std::map<K,T>& map,const infantry::Actors& actors) {
        auto count=map.size();
        field(count);
        requireSave(count<=actors.size());
        if(reading) {
            map.clear();
            while(count--) {
                K id{};
                field(id);
                requireSave(actors.resolve(id).has_value() && !map.contains(id));
                field(map[id]);
            }
        } else for(auto& entry:map) {
            auto id=entry.first;
            fields(id,entry.second);
        }
    }
    // Restore into a newly initialised session only. The caller discards the
    // entire candidate if any check fails. Peer leases and input never survive.
    void field(ai::Contact& v){
        fields(v.key,v.stage,v.team,v.origin,v.source,v.position,v.seen,v.shared,v.belief,v.radius,v.cue);
        requireSave(v.cue>=-1 && v.cue<int(ai::Cue::count));
        requireSave(v.stage>=0 && v.stage<=4 && v.source>=ai::Source::sight && v.source<=ai::Source::sensor &&
                    v.belief>=0 && v.belief<=1 && v.radius>=0 && v.seen>=0);
    }
    void field(ai::Report& r){fields(r.sender,r.receiver,r.due,r.evidence);}
    void field(ai::Stimulus& v){
        fields(v.kind,v.estimate,v.strength,v.radius,v.time,v.signal,v.transmission,v.light,v.mask);
        requireSave(v.kind>=0 && v.kind<=int(ai::Cue::count) && v.time>=0 && v.radius>=0);
        for(float x:{v.strength,v.signal,v.transmission,v.light,v.mask})requireSave(x>=0 && x<=1);
    }
    void field(nav::Route& r){
        list(r.corners,256);
        fields(r.goal,r.last,r.cover,r.status,r.cursor,r.repairs,r.nodes,r.wait,r.revision,
               r.next,r.progress,r.checked,r.claimed,r.cost);
        requireSave(r.status>=nav::Status::idle && r.status<=nav::Status::queued &&
                    size_t(r.cursor)<=r.corners.size() && r.cost>=0);
    }
    void field(ai::Choice& d){
        fields(d.policy,d.focus,d.requested,d.release,d.paused,d.task,d.reason,d.point,d.anchor,
               d.next,d.last,d.ready,d.seen,d.danger,d.fire,d.progress,d.stimulus,
               d.stress,d.distance,d.scores,d.bias,d.revision);
        requireSave(size_t(d.policy)<assets().perception.decisions.profiles.size() &&
                    d.requested>=-1 && d.requested<ai::actions && d.task>=ai::Task::duty && d.task<ai::Task::count &&
                    d.reason>=ai::Why::routine && d.reason<=ai::Why::complete && d.stress>=0 && d.stress<=1);
        for(auto bias:d.bias)requireSave(std::abs(bias)<=10);
    }
    void field(ai::Mind& m){
        fields(m.next,m.shots,m.reloads,m.step,m.policy,m.cursor,m.lastScan,m.nextReport);
        requireSave(m.policy>=0 && size_t(m.policy)<assets().perception.presets.size() && m.cursor>=0 && m.cursor<10000000);
        list(m.contacts,assets().perception.presets[m.policy].capacity);
    }
    void state(RangeState& s,const World& w) {
        BindingScope scope(w.definitions());
        if(installed && installed->simulation && (!installed->simulation->decisions.empty() || !installed->simulation->flight.id.empty())){
            if(reading)s.startProviders();
            requireSave(s.providers && s.providers->fault.empty(),"Failed simulation provider cannot be saved");
            same(unsigned(0x50303301));
            for(auto& value:s.providers->memory){field(value);requireSave(std::abs(value)<=1e9);}
        }
        auto& c=s.contacts;
        fields(c.tick,c.first,c.resets,s.nextOrder,s.drillStep,s.score);
        list(c.entries,Contacts::limit);
        requireSave(c.tick>=0 && s.score.count>=0 && s.score.count<=Score::maxShots);
        fields(s.player,s.weapon,s.inventory,s.lastTransfer,s.flight,s.care,s.health,s.actors);
        // New worn slots are derived from inventory just as on LAN snapshots.
        // Keep the original archive layout and rebuild before showing the first frame.
        if(reading && s.actors.active) s.actors.refresh(s.inventory);
        roster(s.participants,s.actors);
        list(s.rescues.pairs,s.actors.size()+1);
        field(s.rescues.recovery);
        fixed(s.objects);
        auto& fleet=s.vehicles;
        same(fleet.enabled);
        if(fleet.enabled) {
            field(fleet.truck);
            fixed(fleet.others);
            for(size_t i=0;i<fleet.size();++i) {
                auto& car=fleet.at(i);
                auto& c=car.service.line;
                if(car.service.cargoLayout) requireSave(car.spec().service.foldSeat>=0 && car.cargo<0 &&
                    !car.occupants[car.spec().service.foldSeat]);
                if(c.target) {
                    auto* other=fleet.find(c.target);
                    requireSave(c.point>=0 && other && other!=&car);
                    requireSave(c.socket>=0 ? c.socket<int(other->spec().service.points.size()):
                        c.socket<=-2 && c.socket>=-1-int(other->sections.size()) && other->missing(-2-c.socket));
                }
            }
            auto physics=reading?std::string{}:fleet.suspensionState();
            field(physics);
            if(reading) fleet.restoreSuspension(physics);
        }
        fields(s.script.snapshot,s.script.objective,s.script.commands,s.script.changedRoutes);
        roster(s.script.routes,s.actors);
        // Optional versioned tail preserves reads of earlier V1 checkpoints.
        if(!reading || pos<bytes.size()) {
            same(unsigned(0x41495201));
            auto& air=c.air;
            list(air.clouds,AirState::limit);
            list(air.fires,AirState::fireLimit);
            list(air.scars,AirState::scarLimit);
            field(air.rejected);
            for(auto& b:air.fires) requireSave(b.object<int(s.objects.size()));
        }
        // Optional movement tail keeps the original V1 body layout readable.
        if(!reading || pos<bytes.size()) {
            same(unsigned(0x47414901));
            auto movement=[&](CharacterMotion& m) {
                fields(m.lowReady,m.turnLag,m.landing,m.stepCycle,m.reloadPose);
                requireSave(std::abs(m.turnLag)<=1.4f && m.landing>=0 && m.landing<=1 &&
                    m.stepCycle>=0 && m.stepCycle<=4 && m.reloadPose>=0 && m.reloadPose<=1);
            };
            movement(s.player);
            auto& a=s.actors;
            for(auto& entry:a.cast) {
                auto h=a.handle(entry.id);
                auto row=a.store.get(h)->value;
                if(!row.motion) continue;
                movement(*row.motion);
                if(reading) a.store.set(h,row);
            }
            for(auto& pair:s.participants) field(pair.second.settling);
            if(reading) a.publish();
        }
        // C08 selector state follows the item through handovers.
        if(!reading || pos<bytes.size()){
            same(unsigned(0x47554e01));
            for(auto& gun:s.inventory.weapons){
                auto& a=gun.selector;
                auto& m=s.inventory.info(gun.id).mechanism;
                fields(a.mode,a.zero,a.zoom,a.safe,a.backup,a.enabled);
                requireSave(a.mode>=0 && a.mode<m.count && a.zero>=0 && a.zero<=m.maxZero && a.zoom>=0 && a.zoom<=4);
            }
            auto action=[&](Rifle& r){
                fields(r.bound,r.burst,r.fraction,r.cycling,r.report,r.reportTicks,r.deployed);
                requireSave(r.burst>=0 && r.burst<=100 && r.fraction>=0 && r.fraction<6000 &&
                    r.cycling>=0 && r.cycling<=1000 && r.reportTicks>=0 && r.reportTicks<=175);
            };
            action(s.weapon);
            for(auto& pair:s.participants)action(pair.second.weapon);
            fields(s.player.weaponZoom,s.player.focusZoom);
        }
        // Keep old checkpoints readable. Never serialise derived grids or debug state.
        if(!reading || pos<bytes.size()){
            same(unsigned(0x41493001));
            auto& d=s.senses.data;
            fields(d.now,d.playerShots,d.playerReloads,d.playerStep);
            requireSave(d.now>=0 && d.now<=c.tick);
            list(d.minds,s.actors.size());
            list(d.doors,s.objects.size());
            list(d.reports,d.minds.size()*d.minds.size());
            for(auto& r:d.reports)requireSave(size_t(r.sender)<d.minds.size() && size_t(r.receiver)<d.minds.size() && r.due>=d.now);
            size_t count=d.samples.size();
            field(count);
            requireSave(!count || (assets().perception.script && count==d.minds.size()));
            d.samples.resize(count);
            for(auto& events:d.samples)list(events,64);
            if(!reading || pos<bytes.size()){
                same(unsigned(0x41493130));
                auto& rules=assets().perception.decisions;
                list(d.choices,rules.enabled()?d.minds.size():0);
                requireSave(d.choices.empty() || d.choices.size()==d.minds.size());
                field(d.roundDelay);
                if(assets().perception.navigation.enabled() && (!reading || pos<bytes.size())){
                    same(unsigned(0x4e415611));
                    list(d.routes,s.actors.size());
                    requireSave(d.routes.size()==s.actors.size());
                    if(!reading || pos<bytes.size()){
                        same(unsigned(0x4e415612));
                        for(auto& route:d.routes){
                            fields(route.requested,route.submitted,route.priority,route.via,route.validUntil,route.elevated,route.active,route.portal,route.reserved,route.complex);
                            requireSave(route.requested>=-1 && route.submitted>=-1 && route.priority>=0 && route.priority<=3);
                        }
                    }
                }
                requireSave(d.roundDelay>=0 && d.roundDelay<=rules.respawn);
            }
        }
        if(reading) {
            validateRoutes(s.script,s.actors,w);
            requireSave(pos==bytes.size());
            std::set<int> seated;
            for(size_t i=0;i<fleet.size();++i) {
                auto& v=fleet.at(i);
                requireSave(v.cargo>=-1 && v.cargo<int(s.objects.size()));
                for(int host:v.occupants) if(host) {
                    requireSave(seated.insert(host).second && (host==Store::player || s.actors.byHost(host).has_value()),
                                "Invalid campaign seat");
                    auto motion=host==Store::player?s.player:s.actors.motion(host);
                    requireSave(motion.seated && motion.vehicleHost==v.host,"Invalid campaign vehicle link");
                }
            }
        }
    }
};
}
