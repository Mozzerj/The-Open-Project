// benchmark.hpp and replay.hpp use this file to advance authoritative gameplay and publish contacts in tick order.
// It uses projectiles.hpp to advance shots and report their earliest contacts.
#pragma once
#include "projectiles.hpp"
#include "object_physics.hpp"
#include "rifle.hpp"
#include "ground_items.hpp"
#include "contacts.hpp"
#include "score.hpp"
#include "rescue.hpp"
#include "crew.hpp"
#include "mission_orders.hpp"

namespace top::range {
// All player rifles share the handling cooldown. No occupied flight slot can be reused before expiry.
static_assert(Projectiles{}.rounds.size()*Rifle::minimumInterval>=Projectiles::lifetime);
struct RangeState {
    MissionScript script;
    bool scriptReady=false;
    MissionInput scriptInput() const {
        auto p=player.feet;
        return {double(contacts.tick),p.x,p.y,p.z,score.total,player.aboard()?player.vehicleHost:0};
    }
    // Local preview stages a complete replacement VM before publishing a new generation.
    void reloadPreview(World& scene,std::shared_ptr<const MissionProgram> replacement) {
        if(!scene.preview || !replacement || !scene.script ||
           scene.script->name!=replacement->name || scene.script->version!=replacement->version)
            throw std::runtime_error("Preview requires a compatible local mission");
        MissionScript candidate;
        candidate.snapshot=script.snapshot;
        candidate.advance(*replacement,scriptInput());
        validateRoutes(candidate,actors,scene);
        script=std::move(candidate);
        scene.script=std::move(replacement);
        scriptReady=true;
    }
    Soil soil;
    VehiclePhysics vehicles;
    Rescues rescues;
    Objects objects;
    Player player;
    Rifle weapon;
    Inventory inventory;
    Result lastTransfer{};
    Hit interactionHit(const World& world,const Sight& geometry) const {
        return Queries{world,geometry,actors.view(),objects,vehicles.enabled ? &vehicles.truck : nullptr,&soil,vehicles.others}.trace(player.camera(),player.gaze(),2.15f);
    }
    bool crateInReach(const World& world,const Sight& geometry) const {
        auto hit=interactionHit(world,geometry);
        return hit.distance>=0 && hit.surface==Surface::crate && (hit.object<0 || !objects[hit.object].owner);
    }
    void focus(const World& world,const Sight& geometry,Nearby& nearby) const {
        focus(world,interactionHit(world,geometry),nearby);
    }
    void focus(const World& world,const Hit& hit,Nearby& nearby) const {
        if(!hit.body) return;
        auto view=actors.view();
        for(auto& body:view.bodies) if(body.handle==hit.body.target) {
            auto permission=world.equipment(body.subject);
            if(permission==Access::full) nearby.soldier=body.host;
            if(permission==Access::backpack) nearby.sharedPack=body.kit.bag;
            return;
        }
    }
    bool touchesSoldier(Transfer t) const {
        return inventory.parent(t.from).host<Store::supply || inventory.parent(t.to).host<Store::supply;
    }
    GroundAccess accessFor(const World& world,const Sight& geometry,Transfer t) const {
        auto access=loose(world,geometry).access(t);
        if(touchesSoldier(t))
            focus(world,geometry,access.nearby);
        return access;
    }
    GroundItems loose(const World& world,const Sight& geometry) const {
        return {player,inventory,{world,geometry,actors.view(),objects,vehicles.enabled ? &vehicles.truck : nullptr,&soil,vehicles.others}};
    }
    Projectiles flight;
    infantry::Actors actors;
    Care care;
    Options options(const World& world,const Sight& geometry) const {
        return options(world,interactionHit(world,geometry).body);
    }
    Options options(const World& world,const infantry::Contact& hit) const {
        Options out;
        if(!world.basicCare || inventory.work.active() || weapon.loading || !player.grounded) return out;
        auto view=actors.view();
        if(!hit) return out;
        auto site=infantry::siteOf(hit.region,hit.side);
        if(hit.part==infantry::Part::helmet) site=Site::head;
        if(hit.part==infantry::Part::vest || hit.part==infantry::Part::pack) site=Site::torso;
        if(site==Site::none) return out;
        for(auto& body:view.bodies) if(body.handle==hit.target) {
            auto& p=actors.medical()[body.handle.slot].patient;
            return careOptions(p,inventory,body.host,site,health.vitals);
        }
        return out;
    }
    infantry::Patient health;
    unsigned drillStep{};
    Options selfOptions(const World& world,Site site) const {
        if(!world.basicCare || player.occupied() || inventory.work.active() || weapon.loading || !player.grounded) return {};
        return careOptions(health,inventory,Store::player,site,health.vitals);
    }
    // Resolve a swept incoming segment against the current player, with
    // scenery and other bodies taking precedence at equal or nearer range.
    bool incoming(const World& world,const Sight& geometry,Vec start,Vec velocity,float distance) {
        auto dir=infantry::unit(velocity);
        auto block=Queries{world,geometry,actors.view(),objects}.trace(start,dir,distance);
        return interceptPlayer(world,start,velocity,dir,block.distance<0 ? distance : block.distance);
    }
    bool interceptPlayer(const World& world,Vec start,Vec velocity,Vec dir,float limit,bool report=false) {
        if(limit<=0) return false;
        auto body=rescues.localBody(player,world,inventory,float(weapon.loading)/weapon.duration);
        float entry=limit;
        infantry::Contact hit;
        body.trace(start,dir,0,entry,hit);
        if(!hit || entry>=limit) return false;
        if(report) contacts.add(start+dir*entry,Surface::ordinary,0,velocity);
        if(health.vitals.life==infantry::Life::dead) return true;
        auto previous=health.wounds.size();
        body.strike(health,start+dir*entry,dir,infantry::length(velocity),contacts.tick,limit-entry);
        if(health.wounds.size()!=previous) care={};
        return true;
    }
    void drill(const World& world,const Sight& geometry) {
        auto pose=playerBody(player,world,inventory).joints;
        auto& limb=drillStep%3==0 ? pose.forearm[1] : drillStep%3==1 ? pose.shin[0] : pose.forearm[0];
        if(incoming(world,geometry,limb.point({0,-.16f,.11f}),limb.z*(-340),.22f)) ++drillStep;
    }
    void advanceCare(const World& world,const Sight& geometry,const Input& in,bool interrupt) {
        if(interrupt || in.cancelWork || in.transfer.id!=-1 || in.observing || (in.keys&(sprint|jump))) {
            care={};
            return;
        }
        if(care.reportTicks && !--care.reportTicks) care={};
        if(!care.active() && in.use.action==Action::none) return;
        Use use=care.active() ? care.current : in.use;
        bool self=use.target.host==Store::player;
        auto available=self ? selfOptions(world,use.target.site) : options(world,geometry);
        auto* patient=self ? &health : actors.patient(use.target.host);
        if(!patient || use.revision!=inventory.revision || use.target!=available.target ||
           available.index(use.action)<0) { care={}; return; }
        if(!care.active()) { care.begin(use,*patient,inventory); return; }
        if(--care.remaining) return;
        if(care.supply>=0) {
            if(self) {
                if(health.candidate(use.target.site,use.action)==care.wound && inventory.consume(care.supply,care.origin))
                    health.apply(use.target.site,use.action,care.wound);
            } else actors.treat(use,care.wound,inventory,care.supply,care.origin);
            care={};
        } else {
            care.result=inspect(*patient,use.target.site,use.action);
            care.reportTicks=180;
        }
    }
    Scratch<infantry::MotionOrder> routeScratch;
    Score score;
    Contacts contacts;
    size_t nextOrder{};
    void initialise(const World& w) {
        BindingScope scope(w.definitions());
        if(w.initialProgress) script.snapshot=*w.initialProgress;
        objects=w.initial;
        soil.start(w.soilArea);
        actors.active=w.rangeActors;
        player.feet=w.start;
        player.yaw=w.heading;
        vehicles.enabled=w.vehicles;
        vehicles.truck=w.initialVehicle;
        if(w.spawns) vehicles.others=*w.spawns;
        actors.bindOwners(vehicles.size(),objects.size(),inventory.count());
        vehicles.prepare(w);
    }
    explicit RangeState(Batch* workers=nullptr,bool casualty=false) : inventory(casualty),actors(workers,casualty,inventory) {}
    bool operator==(const RangeState&) const = default;

    // All controllers run the same treatment, transfer and handling checks.
    void handleEquipment(const World& world,const Sight& geometry,Input& in,bool guest=false) {
        const auto& limits=player.physical;
        player.supported=limits.instability(false)>0 && world.rifleRest(player);
        if(player.pulling()) {
            in.fire=in.reload=in.observing=false;
            player.observing=false;
            in.cancelWork=true;
        }
        bool interrupt=in.fire || in.reload || in.selectRifle || in.selectOptics;
        advanceCare(world,geometry,in,interrupt);
        auto permitted=[&](const Transfer& t) {
            return limits.manipulate(t.target>=0 || weaponSlot(t.from) || weaponSlot(t.to),player.supported);
        };
        if(inventory.work.active() && !permitted(inventory.work.transfer)) {
            inventory.work={};
            lastTransfer=Result::busy;
        }
        if(in.cancelWork || interrupt) {
            inventory.work={};
            lastTransfer=Result::ok;
        } else if(inventory.work.active()) {
            const auto& t=inventory.work.transfer;
            bool crate=inventory.parent(t.from)==Store::crate || inventory.parent(t.to)==Store::crate;
            GroundAccess access;
            // A moving soldier or a box left behind can become inaccessible
            // between two rounds. Recheck both endpoints while in use.
            bool monitor=touchesSoldier(t) || t.target>=0;
            bool checkNow=monitor || inventory.work.ticks==1;
            if(checkNow) access=accessFor(world,geometry,t);
            bool reachable=crate && checkNow && crateInReach(world,geometry);
            auto status=monitor ? inventory.check(t,reachable,access.nearby) : Result::ok;
            if(status!=Result::ok) {
                lastTransfer=status;
                inventory.work={};
            } else lastTransfer=inventory.advance(reachable,access);
        }
        if(in.transfer.id!=-1 && !in.cancelWork) {
            bool busy=weapon.loading || interrupt;
            auto t=in.transfer;
            if(busy || inventory.work.active() || !permitted(t)) lastTransfer=Result::busy;
            else if(!inventory.current(t)) lastTransfer=Result::stale;
            else if(t.to==Store::well && t.target==Inventory::none) {
                bool valid=inventory.magazine(t.id) && inventory.where(t.id)==t.from;
                if(valid && limits.canReload(player.supported) && weapon.startReload(inventory,t.id)) {
                    player.armed=true;
                    player.observing=false;
                    lastTransfer=Result::ok;
                    in.reload=false;
                } else lastTransfer=Result::incompatible;
            } else {
                lastTransfer=inventory.move(t,crateInReach(world,geometry),accessFor(world,geometry,t));
                if(!guest && lastTransfer==Result::ok && (t.from.host<Store::supply || t.to.host<Store::supply))
                    actors.refresh(inventory);
                if(lastTransfer==Result::ok && t.to==Store::primary) {
                    player.armed=true;
                    player.observing=false;
                }
            }
        }
        if(!inventory.hasRifle()) player.armed=false;
        if(!inventory.hasFinder()) player.observing=false;
    }
    void fireStep(const World& world,const Sight& geometry,Input in) {
        discharge(world,geometry,in,RoundSource::player);
        advanceRounds(world,geometry,flight,0);
    }
    void discharge(const World& world,const Sight& geometry,Input in,RoundSource source) {
        Queries queries{world,geometry,actors.view(),objects};
        std::optional<Vec> drop;
        if(weapon.discard && weapon.loading==weapon.removal()+1)
            drop=loose(world,geometry).place(inventory.seated());
        if(auto shot=weapon.tick(player,in,inventory,queries,drop,care.active() || player.occupied() || player.pulling() || player.crossing.active() || player.stumble))
            flight.launch(shot->position,shot->velocity,shot->ammo,source);
    }
    void advanceRounds(const World& world,const Sight& geometry,Projectiles& shots,int shooter) {
        Queries queries{world,geometry,actors.view(),objects};
        shots.tick(queries,[&](const Hit& hit,Vec point,Vec velocity,Vec dir) {
            PersistentId soldierId=0;
            if(hit.vehiclePart>=0) {
                auto& target=hit.vehicleHost==vehicles.truck.host ? vehicles.truck :
                    vehicles.others.at(std::size_t(hit.vehicleHost-Truck::id-1));
                auto& part=target.condition.at(hit.vehiclePart);
                part=saturate(part-infantry::length(velocity)*(hit.vehiclePart==0 ? target.spec().hullDamage : target.spec().moduleDamage));
            }
            if(hit.body) {
                float cover=geometry.trace(point,dir,2.f);
                for(auto& o:objects) {
                    float d=o.trace(point,dir,2.f);
                    if(d>=0 && (cover<0 || d<cover)) cover=d;
                }
                soldierId=actors.record(hit.body,point,velocity,contacts.tick,dir,cover<0 ? 2.f : cover);
                if(!soldierId) throw std::logic_error("Invalid contact during flight step");
            }
            if(hit.surface==Surface::panel) score.record(point);
            contacts.add(point,hit.surface,soldierId,velocity);
        },[&](Vec start,Vec velocity,Vec dir,float limit) {
            return interceptPlayer(world,start,velocity,dir,limit,shooter!=0);
        },shooter);
    }
    bool tick(const World& scene,const Sight& geometry,Input in,
              std::span<const infantry::MotionOrder> orders={}) {
        BindingScope scope(scene.definitions());
        if(in.keys&~validKeys) return false;
        if(in.keys&reset) { nextOrder=0; script={}; scriptReady=false; }
        else if(scene.script) {
            if(!scriptReady) script.advance(*scene.script,scriptInput());
            scriptReady=false;
            int flags=script.commands;
            if(flags&3) in.toggleInfantry=actors.active!=bool(flags&2);
            if(flags&12) in.toggleFreeze=actors.frozen!=bool(flags&8);
        }
        // Explicit timeline overrides win over a preset's start callback.
        if(!(in.keys&reset) && scene.timeline) {
            while(nextOrder<scene.timeline->size() && scene.timeline->at(nextOrder).tick<=contacts.tick) {
                const auto& order=scene.timeline->at(nextOrder++);
                if(order.target==World::Order::infantry) in.toggleInfantry=actors.active!=order.enabled;
                else in.toggleFreeze=actors.frozen==order.enabled;
            }
        }
        if(objects.empty() || (in.keys&reset)) objects=scene.initial;
        std::optional<World> live;
        if(in.keys&reset) { vehicles={}; soil={}; vehicles.truck=scene.initialVehicle;
            if(scene.spawns) vehicles.others=*scene.spawns;
        }
        if(!soil.area.enabled()) soil.start(scene.soilArea);
        vehicles.enabled=scene.vehicles;
        if(vehicles.enabled || !objects.empty() || soil.area.enabled()) {
            live.emplace(scene);
            live->dynamic=objects;
            if(soil.area.enabled()) live->terrain.soil=&soil;
            if(vehicles.enabled) { live->truck=&vehicles.truck; live->otherVehicles=vehicles.others; }
        }
        const World& world=live ? *live : scene;
        if(!inventory.hasRifle()) in.selectRifle=false;
        if(!inventory.hasFinder()) {
            in.selectOptics=false;
            if(!player.armed && !in.selectRifle) in.observing=false;
        }
        if(in.keys&reset) {
            inventory.resetStock(world.casualty);
            actors.bindOwners(vehicles.size(),objects.size(),inventory.count());
            rescues={};
            health={};
            drillStep=0;
        } else {
            if(in.testInjury && world.injuryDrill && health.vitals.awake()) drill(world,geometry);
            bool frozen=actors.frozen!=in.toggleFreeze;
            if((!health.wounds.empty() || health.vitals.exertion>0) && !frozen) {
                float speed=std::sqrt(length2(player.velocity.x,player.velocity.z));
                health.vitals.tick(saturate(speed/(player.eye<1 ? .85f : 6.4f)));
            }
            const auto& v=health.vitals;
            player.physical=v.capabilities();
            player.packed=inventory.first(Store::ruck)>=0;
            if(!player.physical.conscious) {
                bool toggle=in.toggleFreeze;
                in={};
                in.toggleFreeze=toggle;
                in.keys=prone;
                in.cancelWork=true;
                player.armed=false;
            }
            if(!player.physical.athletic()) in.keys&=~(jump|sprint);
            if(!player.physical.hands()) {
                if(in.transfer.id!=-1 || inventory.work.active()) lastTransfer=Result::busy;
                inventory.work={};
                in.transfer={};
                in.fire=in.reload=in.selectRifle=in.selectOptics=in.observing=false;
                player.armed=false;
            }
        }
        if(in.rescueDrill && world.injuryDrill && rescues.pairs.empty() && !(in.keys&reset))
            actors.rescueDrill(world,player);
        auto& merged=routeScratch.beginUse();
        if(!script.routes.empty()) {
            if(script.changedRoutes) validateRoutes(script,actors,world);
            merged.assign(orders.begin(),orders.end());
            steer(script,actors,merged);
            orders=merged;
        }
        RescueStep rescue{rescues,player,health,actors,inventory,world,geometry,orders,in};
        bool paused=actors.frozen!=in.toggleFreeze;
        if(!(in.keys&reset)) {
            if(!paused && rescues.recovery.active())
                rescues.recovery.tick(world,player.physical.stand() && world.clear(player.feet,1.82f),player.packed);
            if(rescues.recovery.active()) {
                in.keys=prone;
                in.vDown=in.vReleased=in.fire=in.reload=in.selectRifle=in.selectOptics=in.traverse=false;
                in.transfer={};
                in.use={};
                in.cancelWork=true;
            }
            if(!paused || in.emergency || in.toggleInfantry)
                rescue.prepare(care.active() || inventory.work.active() || weapon.loading || in.transfer.id!=-1);
            else if(player.rescuing || player.riding) { in.keys=0; in.mx=in.my=0; RescueStep::restrictInput(in,player); }
        }
        if(vehicles.enabled && !(in.keys&reset)) {
            if(!paused) CrewStep{vehicles,world,geometry,player,health,actors,inventory,objects}.tick(
                in,orders,care.active() || inventory.work.active() || weapon.loading);
            for(auto& b:actors.view().bodies)
                if(actors.motion(b.host).aboard()) in.toggleInfantry=false;
            for(int h:vehicles.truck.occupants) if(h && h!=Store::player) in.toggleInfantry=false;
        }
        Queries view{world,geometry,actors.view(),objects};
        Manipulation handling{objects,inventory,view};
        if(!(in.keys&reset) && !player.rescuing && !player.riding && !player.aboard()) {
            handling.control(player,Store::player,in,care.active() || weapon.loading || inventory.work.active());
            ObjectPhysics::leanOn(objects,player,in);
        }
        player.movementKeys(in);
        if(player.occupied()) {
            in.keys&=~jump;
            in.traverse=false;
            if(in.transfer.id!=-1) lastTransfer=Result::busy;
            in.transfer={};
            in.use={};
        }
        bool crossing=player.crossing.active();
        if(care.active() || inventory.work.active() || weapon.loading || in.transfer.id!=-1 || in.use.action!=Action::none)
            in.traverse=false;
        bool onSoil=soil.area.contains(player.feet.x,player.feet.z) || soil.area.column(player.feet.x,player.feet.z);
        float mass=(in.keys&jump) || in.traverse || !player.grounded || onSoil ? inventory.load(true)*.001f : 0;
        auto command=[&](CharacterMotion& m,int host,Input& intent) {
            if(m.aboard()) { intent={}; return; }
            if(m.rescuing || m.riding) { RescueStep::restrictInput(intent,m); return; }
            handling.control(m,host,intent);
            ObjectPhysics::leanOn(objects,m,intent);
        };
        if(!actors.tick(world,player,in,mass,&inventory,orders,command)) return false;
        if(!(in.keys&reset) && (!paused || in.emergency || in.toggleInfantry)) rescue.finish();
        if(!(in.keys&reset))
            ObjectPhysics{objects,world,player,actors.view()}.advance(handling,actors.frozen);
        if(!paused && !player.aboard() && player.grounded && soil.profile(player.feet).depth>0)
            health.vitals.exertion=saturate(health.vitals.exertion+.009f*soil.profile(player.feet).drag*
                std::sqrt(length2(player.velocity.x,player.velocity.z)));
        health.landing(player.impact,player.stride);
        if(crossing || player.crossing.active() || player.stumble) {
            in.fire=in.reload=in.observing=in.selectRifle=in.selectOptics=false;
            in.cancelWork=true;
            player.observing=false;
        }
        if(in.keys&reset) {
            care={};
            weapon={};
            lastTransfer={};
            flight={};
            score={};
            contacts.reset();
        } else {
            handleEquipment(world,geometry,in);
            ++contacts.tick;
            fireStep(world,geometry,in);
            soil.advanceWeather(contacts.tick);
            soil.commit();
        }
        return true;
    }
};
} // namespace top::range
