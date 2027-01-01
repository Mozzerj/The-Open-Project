// benchmark.hpp and replay.hpp use this file to advance authoritative gameplay and publish contacts in tick order.
// It uses projectiles.hpp to advance shots and report their earliest contacts.
#pragma once
#include "projectiles.hpp"
#include "object_physics.hpp"
#include "rifle.hpp"
#include "ground_items.hpp"
#include "contacts.hpp"
#include "combustion.hpp"
#include "score.hpp"
#include "rescue.hpp"
#include "crew.hpp"
#include "mission_orders.hpp"
#include "response.hpp"
#include "participant.hpp"
#include "reinforcements.hpp"
#include "../game/ai/observe.hpp"
#include "../game/ai/execution.hpp"
#include "../game/characters/actions.hpp"
#include <map>

namespace top::range {
// All player rifles share the handling cooldown. No occupied flight slot can be reused before expiry.
static_assert(Projectiles{}.rounds.size()*Rifle::minimumInterval>=Projectiles::lifetime);
// Stack-bound actor references let local, AI and remote actions use one
// implementation. No actor or equipment root is moved during execution.
template<bool ReadOnly> struct ActorActions {
    template<class T> using Ref=std::conditional_t<ReadOnly,const T,T>&;
    Ref<Player> player;
    Ref<Rifle> weapon;
    Ref<Inventory> inventory;
    Ref<InventoryAction> work;
    Ref<Result> lastTransfer;
    Ref<Care> care;
    Ref<infantry::Patient> health;
    Ref<infantry::Patient> primaryHealth;
    Ref<Projectiles> flight;
    Ref<infantry::Actors> actors;
    const Objects& objects;
    const VehiclePhysics& vehicles;
    const Soil& soil;
    infantry::BodyView bodies;
    Subject viewer=Subject::friendly;
    Hit interactionHit(const World& world,const Sight& geometry) const {
        return Queries{world,geometry,bodies,objects,vehicles.enabled ? &vehicles.truck : nullptr,&soil,vehicles.others}.trace(player.camera(),player.gaze(),2.15f);
    }
    bool crateInReach(const World& world,const Sight& geometry) const {
        auto hit=interactionHit(world,geometry);
        return hit.distance>=0 && hit.surface==Surface::crate && (hit.object<0 || !objects[hit.object].owner);
    }
    void focus(const World& world,const Sight& geometry,Nearby& nearby) const {
        if(!inventory.remains.empty())loose(world,geometry).remains(nearby);
        focus(world,interactionHit(world,geometry),nearby);
    }
    void focus(const World& world,const Hit& hit,Nearby& nearby) const {
        if(!hit.body) return;
        auto view=bodies;
        for(auto& body:view.bodies) if(body.handle==hit.body.target) {
            auto permission=world.equipment(infantry::Actors::relation(viewer,view.visible(body).subject));
            if(permission==Access::full) nearby.soldier=view.visible(body).host;
            if(permission==Access::backpack) nearby.sharedPack=view.visible(body).kit.bag;
            return;
        }
    }
    bool touchesSoldier(Transfer t) const {
        auto other=[&](int h){return h<0 && h!=Store::supply && h!=inventory.wearer;};
        return other(inventory.parent(t.from).host) || other(inventory.parent(t.to).host);
    }
    GroundAccess accessFor(const World& world,const Sight& geometry,Transfer t) const {
        auto access=loose(world,geometry).access(t);
        if(touchesSoldier(t))
            focus(world,geometry,access.nearby);
        return access;
    }
    GroundItems loose(const World& world,const Sight& geometry) const {
        return {player,inventory,{world,geometry,bodies,objects,vehicles.enabled ? &vehicles.truck : nullptr,&soil,vehicles.others}};
    }
    Options options(const World& world,const Sight& geometry) const {
        return options(world,interactionHit(world,geometry).body);
    }
    Options options(const World& world,const infantry::Contact& hit) const {
        Options out;
        if(!world.basicCare || work.active() || weapon.loading || !player.grounded) return out;
        auto view=bodies;
        if(!hit) return out;
        auto site=infantry::siteOf(hit.region,hit.side);
        if(hit.part==infantry::Part::helmet) site=Site::head;
        if(hit.part==infantry::Part::vest || hit.part==infantry::Part::pack) site=Site::torso;
        if(site==Site::none) return out;
        for(auto& body:view.bodies) if(body.handle==hit.target) {
            int host=view.visible(body).host;
            if(host==actors.examinationHost && host) {
                out.target={host,site};
                out.add(Action::examine);
                return out;
            }
            auto& p=host==Store::player ? primaryHealth : actors.medical()[body.handle.slot].patient;
            return careOptions(p,inventory,host,site,health.vitals,inventory.wearer);
        }
        return out;
    }
    Options selfOptions(const World& world,Site site) const {
        if(!world.basicCare || player.occupied() || work.active() || weapon.loading || !player.grounded) return {};
        return careOptions(health,inventory,inventory.wearer,site,health.vitals,inventory.wearer);
    }
    void advanceCare(const World& world,const Sight& geometry,const Input& in,bool interrupt) {
        if(interrupt || in.cancelWork || in.transfer.id!=-1 || in.observing || (in.keys&(sprint|jump))) {
            care={};
            return;
        }
        if(care.reportTicks && !--care.reportTicks) care={};
        if(!care.active() && in.use.action==Action::none) return;
        Use use=care.active() ? care.current : in.use;
        bool self=use.target.host==inventory.wearer;
        auto available=self ? selfOptions(world,use.target.site) : options(world,geometry);
        const auto* patient=self ? &health : use.target.host==Store::player ? &primaryHealth : actors.patient(use.target.host);
        if(!patient || (!care.active() && use.revision!=inventory.revision) ||
           (care.supply>=0 && (inventory.where(care.supply)!=care.origin ||
             (inventory.parent(care.origin).host!=inventory.wearer &&
              inventory.parent(care.origin).host!=use.target.host))) || use.target!=available.target ||
           available.index(use.action)<0) { care={}; return; }
        if(!care.active()) { care.begin(use,*patient,inventory,inventory.wearer); return; }
        if(--care.remaining) return;
        if(care.supply>=0) {
            if(self || use.target.host==Store::player) {
                auto& target=self ? health : primaryHealth;
                if(target.candidate(use.target.site,use.action)==care.wound && inventory.consume(care.supply,care.origin))
                    target.apply(use.target.site,use.action,care.wound);
            } else actors.treat(use,care.wound,inventory,care.supply,care.origin);
            care={};
        } else {
            care.result=inspect(*patient,use.target.site,use.action);
            care.reportTicks=180;
        }
    }
    // Preflight candidates before resolving ties. Recheck the winning
    // request at the physical step because movement can change reach.
    void submit(Reservations& pool,const World& world,const Sight& geometry,Input& cmd) {
        int host=inventory.wearer;
        auto& t=cmd.transfer;
        auto& u=cmd.use;
        Resources needs{host};
        if(t.id>=0) {
            if(!inventory.current(t) || !inventory.valid(t.id)) return;
            if(t.to.slot!=Store::well && inventory.check(t,crateInReach(world,geometry),
                accessFor(world,geometry,t).nearby)!=Result::ok) return;
            needs.item=t.id;
            needs.container=t.target>=0 ? t.to.host : inventory.preferred(t.id,t.to).host;
            needs.other=t.target>=0 ? t.target : inventory.limit(t.to) || t.to==Store::ground ? -1 : inventory.first(t.to);
        } else if(cmd.reload) {
            needs.item=inventory.replacement();
            needs.other=inventory.seated();
        } else if(u.action>=Action::dress && u.action<=Action::seal) {
            if(u.revision!=inventory.revision) return;
            auto optionsNow=u.target.host==host ? selfOptions(world,u.target.site) : options(world,geometry);
            if(optionsNow.target!=u.target || optionsNow.index(u.action)<0) return;
            auto patient=u.target.host==Store::player ? &primaryHealth : actors.patient(u.target.host);
            if(!patient) return;
            needs.patient=u.target.host;
            needs.wound=patient->candidate(u.target.site,u.action);
            for(auto proc:treatments()) if(proc.action==u.action)
                needs.item=supplyFor(inventory,needs.patient,proc.supply,host);
        } else if(u.action==Action::drive || u.action==Action::ride ||
                  u.action==Action::commander || u.action==Action::gunner) {
            auto* truck=vehicles.find(u.target.host);
            if(!truck || u.revision!=inventory.revision) return;
            auto hit=interactionHit(world,geometry);
            auto offer=vehicleOptions(*truck,objects,player,hit,nullptr,&world);
            if(offer.target!=u.target || offer.index(u.action)<0) return;
            needs.vehicle=truck->host;
            needs.seat=(truck->spec().walkable || truck->cabinLayout()) ? u.target.mount :
                u.action==Action::drive ? 0 : truck->passenger(truck->local(player.feet).x>0);
        } else return;
        pool.fresh.values.push_back({needs,&cmd,&lastTransfer});
    }
    // All controllers run the same treatment, transfer and handling checks.
    void handleEquipment(const World& world,const Sight& geometry,Input& in,bool guest=false) {
        const auto& limits=player.physical;
        player.supported=(limits.instability(false)>0 || weapon.deployed || (in.keys&restWeapon)) && world.rifleRest(player);
        if((in.selectRifle || (in.keys&selectSide)) && !player.occupied() && !player.pulling() && limits.hands() &&
           !weapon.loading && !work.active() && !care.active() && inventory.draw(bool(in.keys&selectSide)))player.armed=true;
        if(player.pulling()) {
            in.fire=in.reload=in.observing=false;
            player.observing=false;
            in.cancelWork=true;
        }
        bool interrupt=in.fire || (in.keys&(triggerHeld|selectSide)) || in.reload || in.selectRifle || in.selectOptics;
        advanceCare(world,geometry,in,interrupt);
        auto permitted=[&](const Transfer& t) {
            return limits.manipulate(t.target>=0 || weaponSlot(t.from) || weaponSlot(t.to),player.supported);
        };
        if(work.active() && !permitted(work.transfer)) {
            work={};
            lastTransfer=Result::busy;
        }
        if(in.cancelWork || interrupt) {
            // Entering the cabin suppresses equipment. It must not overwrite
            // a seat conflict that was resolved earlier in this tick.
            if(work.active() || interrupt) lastTransfer=Result::ok;
            work={};
        } else if(work.active()) {
            const auto& t=work.transfer;
            bool crate=inventory.parent(t.from)==Store::crate || inventory.parent(t.to)==Store::crate;
            GroundAccess access;
            // A moving soldier or a box left behind can become inaccessible
            // between two rounds. Recheck both endpoints while in use.
            bool monitor=touchesSoldier(t) || t.target>=0;
            bool checkNow=monitor || work.ticks==1;
            if(checkNow) access=accessFor(world,geometry,t);
            bool reachable=crate && checkNow && crateInReach(world,geometry);
            auto status=monitor ? inventory.check(t,reachable,access.nearby) : Result::ok;
            if(status!=Result::ok) {
                lastTransfer=status;
                work={};
            } else lastTransfer=inventory.advanceFor(work,reachable,access);
        }
        if(in.transfer.id!=-1 && !in.cancelWork) {
            bool busy=weapon.loading || interrupt;
            auto t=in.transfer;
            if(busy || work.active() || !permitted(t)) lastTransfer=Result::busy;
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
                lastTransfer=inventory.moveFor(work,t,crateInReach(world,geometry),accessFor(world,geometry,t));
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
    void discharge(const World& world,const Sight& geometry,Input in,RoundSource source) {
        Queries queries{world,geometry,bodies,objects};
        std::optional<Vec> drop;
        if(weapon.discard && weapon.loading==weapon.removal(inventory)+1)
            drop=loose(world,geometry).place(inventory.seated());
        if(auto shot=weapon.tick(player,in,inventory,queries,drop,care.active() || player.occupied() || player.pulling() || player.crossing.active() || player.stumble))
        {
            auto q=inventory.profile(shot->profile<<16);
            int count=q?q->pellets:1;
            for(int i=0;i<count;++i){
                auto v=shot->velocity;
                if(count>1){
                    float a=(i+weapon.shots)*2.399963f;
                    auto lateral=player.viewRight()*std::cos(a)+player.viewUp()*std::sin(a);
                    v=v+lateral*(q->speed*q->cone*std::sqrt((i+.5f)/count));
                    v=v*(q->speed/infantry::length(v));
                }
                flight.launch(shot->position,v,shot->ammo,source,shot->profile);
            }
        }
    }
};
struct RangeState {
    std::unique_ptr<sim::SimulationBatches> providers;
    void startProviders(){
        providers.reset();
        if(installed && installed->simulation){
            auto& plan=*installed->simulation;
            if(!plan.decisions.empty() || !plan.flight.id.empty())
                providers=std::make_unique<sim::SimulationBatches>(plan,assets().perception.ids);
        }
    }
    // Only actors which have used equipment need this cold state. Walking
    // and mission routes use the roster directly.
    std::map<PersistentId,Participant> participants;
    Reservations reservations;
    CrewIndex crewIndex;
    Scratch<Box> vehicleObstacles;
    Scratch<infantry::MotionOrder> requestScratch;
    static bool wants(const Input& cmd) {
        return cmd.transfer.id>=0 || cmd.reload || (cmd.use.action>=Action::dress && cmd.use.action<=Action::seal) ||
            cmd.use.action==Action::drive || cmd.use.action==Action::ride ||
            cmd.use.action==Action::commander || cmd.use.action==Action::gunner;
    }
    void reserve(const World& world,const Sight& geometry,Input& in,std::span<const infantry::MotionOrder>& orders) {
        if(!actors.active || (orders.empty() && participants.empty())) return;
        if(!wants(in) && std::none_of(orders.begin(),orders.end(),[](auto& o){return wants(o.intent);})) return;
        reservations.begin();
        auto keep=[&](int host,const Care& c,const InventoryAction& w,const Rifle& gun) {
            auto& held=reservations.held.values;
            if(c.active()) held.push_back({host,c.supply,-1,c.current.target.host,c.wound});
            if(w.active()) {
                held.push_back({host,w.transfer.id,w.transfer.target});
                held.back().container=w.transfer.to.host;
            }
            if(gun.loading) held.push_back({host,gun.incoming,inventory.seated(inventory.first({Store::primary,host}))});
        };
        keep(Store::player,care,inventory.work,weapon);
        for(auto& [id,a]:participants) keep(actors.get(id).host,a.care,a.work,a.weapon);
        if(wants(in)) actions().submit(reservations,world,geometry,in);
        auto& staged=requestScratch.beginUse();
        staged.assign(orders.begin(),orders.end());
        orders=staged;
        for(auto& order:staged) {
            if(!wants(order.intent)) continue;
            auto id=actors.identity(order.target);
            if(!id || !actors.resolve(id) || actors.handle(id)!=order.target) continue;
            auto& actor=participants[id];
            int host=actors.get(id).host;
            auto motion=actors.motion(host);
            auto body=rescues.localBody(player,world,inventory,float(weapon.loading)/weapon.duration);
            body.handle=order.target;
            body.host=Store::player;
            body.subject=health.vitals.life==infantry::Life::dead ? Subject::dead :
                         health.vitals.awake() ? Subject::friendly : Subject::unconscious;
            auto view=actors.view();
            view.primary=&body;
            auto& patient=actors.actionPatient(host);
            motion.physical=patient.vitals.capabilities();
            Inventory::Scope scope(inventory,host);
            ActorActions<false> action{motion,actor.weapon,inventory,actor.work,actor.result,actor.care,patient,
                health,actor.flight,actors,objects,vehicles,soil,view,actors.get(id).subject};
            action.submit(reservations,world,geometry,order.intent);
        }
        reservations.settle(contacts.tick,&inventory);
    }
    RescueDispatch response;
    MissionScript script;
    bool scriptReady=false;
    std::optional<PresentationInput> cameraHost;
    MissionInput scriptInput(const World* map=nullptr) {
        if((assets().perception.script || assets().perception.decisions.script || assets().perception.navigation.script) && senses.data.minds.empty() && actors.active)
            senses.begin(assets().perception,contacts.tick,actors.size());
        auto p=player.feet;
        return {double(contacts.tick),p.x,p.y,p.z,score.total,player.aboard()?player.vehicleHost:0,&vehicles,&contacts.air,cameraHost?&*cameraHost:nullptr,&senses.data,navigation.topology.get(),
                double(match.score[0]),double(match.score[1]),&soil.weather,contacts.tick+soil.environmentTicks,map,&soil};
    }
    // Local preview stages a complete replacement VM before publishing a new generation.
    void reloadPreview(World& scene,std::shared_ptr<const MissionProgram> replacement) {
        if(!scene.preview || !replacement || !scene.script ||
           scene.script->name!=replacement->name || scene.script->version!=replacement->version)
            throw std::runtime_error("Preview requires a compatible local mission");
        MissionScript candidate;
        candidate.snapshot=script.snapshot;
        auto input=scriptInput(&scene);
        auto staged=senses.data;
        input.senses=&staged;
        candidate.advance(*replacement,input);
        validateRoutes(candidate,actors,scene);
        senses.data=std::move(staged);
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
    Projectiles flight;
    infantry::Actors actors;
    Care care;
    infantry::Patient health;
    unsigned drillStep{};
    ActorActions<true> inspectActions() const {return {player,weapon,inventory,inventory.work,lastTransfer,care,health,health,flight,actors,objects,vehicles,soil,actors.view()};}
    ActorActions<false> actions() {return {player,weapon,inventory,inventory.work,lastTransfer,care,health,health,flight,actors,objects,vehicles,soil,actors.view()};}
    Hit interactionHit(const World& world,const Sight& geometry) const { return inspectActions().interactionHit(world,geometry); }
    bool crateInReach(const World& world,const Sight& geometry) const { return inspectActions().crateInReach(world,geometry); }
    void focus(const World& world,const Sight& geometry,Nearby& nearby) const { return inspectActions().focus(world,geometry,nearby); }
    void focus(const World& world,const Hit& hit,Nearby& nearby) const { return inspectActions().focus(world,hit,nearby); }
    bool touchesSoldier(Transfer t) const { return inspectActions().touchesSoldier(t); }
    GroundAccess accessFor(const World& world,const Sight& geometry,Transfer t) const { return inspectActions().accessFor(world,geometry,t); }
    GroundItems loose(const World& world,const Sight& geometry) const { return inspectActions().loose(world,geometry); }
    Options options(const World& world,const Sight& geometry) const { return inspectActions().options(world,geometry); }
    Options options(const World& world,const infantry::Contact& hit) const { return inspectActions().options(world,hit); }
    Options selfOptions(const World& world,Site site) const { return inspectActions().selfOptions(world,site); }
    // Resolve a swept incoming segment against the current player, with
    // scenery and other bodies taking precedence at equal or nearer range.
    bool incoming(const World& world,const Sight& geometry,Vec start,Vec velocity,float distance) {
        auto dir=infantry::unit(velocity);
        auto block=Queries{world,geometry,actors.view(),objects}.trace(start,dir,distance);
        return interceptPlayer(world,start,velocity,dir,block.distance<0 ? distance : block.distance);
    }
    bool interceptPlayer(const World& world,Vec start,Vec velocity,Vec dir,float limit,bool report=false) {
        if(cameraHost) return false;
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
    Scratch<infantry::MotionOrder> routeScratch;
    Score score;
    Match match;
    Contacts contacts;
    // The client and scripted benchmarks read the same local presentation data.
    // The caller owns scratch buffers so drawing never changes saved state.
    std::span<const Streak> participantStreaks(std::vector<Streak>& out) const {
        out.clear();
        for(const auto& [id,p]:participants)
            p.flight.streaks([&](Streak s){out.push_back(s);});
        return out;
    }
    float solarHour(const World& world,std::int64_t elapsed) const {
        return world.daylight.sample(soil.weather.layout ? contacts.tick+soil.environmentTicks : elapsed);
    }
    ai::Perception senses;
    nav::Cache navigation;
    void startRoutes(const World& world){
        auto& plan=assets().perception;
        if(!plan.navigation.enabled())return;
        navigation.topology=world.navigation;
        senses.data.routes.resize(plan.ids.size());
        if(world.navigation && !world.navigation->pages.empty()){
            auto initial=world;
            initial.dynamic=initial.initial;
            for(auto& page:world.navigation->pages)for(auto& profile:plan.navigation.profiles)
                if(page.profile==profile.id){
                    float half=nav::width*profile.cell*.5f;
                    navigation.get(initial,page.origin+Vec{half,0,half},profile,0);
                }
        }
        for(size_t i=0;i<plan.ids.size();++i){
            auto& points=plan.navigation.patrol[i];
            if(points.empty())continue;
            auto& route=script.routes[plan.ids[i]];
            route.loop=points.size()>1;
            for(auto v:points)route.points.emplace_back(v.x,v.z);
        }
        validateRoutes(script,actors,world);
    }
    size_t nextOrder{};
    void initialise(const World& w) {
        BindingScope scope(w.definitions());
        startProviders();
        if(w.initialProgress) script.snapshot=*w.initialProgress;
        objects=w.initial;
        soil.start(w.soilArea);
        actors.active=w.rangeActors;
        if(w.replacements)match.start(actors,inventory);
        startRoutes(w);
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

    void fireStep(const World& world,const Sight& geometry,Input in) {
        actions().discharge(world,geometry,in,RoundSource::player);
        advanceRounds(world,geometry,flight,0);
    }
    void advanceRounds(const World& world,const Sight& geometry,Projectiles& shots,int shooter) {
        Queries queries{world,geometry,actors.view(),objects};
        shots.tick(queries,[&](const Hit& hit,Vec point,Vec velocity,Vec dir) {
            PersistentId soldierId=0;
            auto material=hit.surface;
            auto normal=hit.normal;
            ContactFace face;
            if(hit.object>=0) {
                const auto& o=objects[hit.object];
                auto q=o.local(point);
                float x=std::abs(std::abs(q.x)-o.half.x),y=std::abs(std::abs(q.y)-o.half.y),z=std::abs(std::abs(q.z)-o.half.z);
                auto f=o.frame();
                normal=x<=y && x<=z?f.x:y<=z?f.y:f.z;
                if(infantry::dot(normal,dir)>0) normal=normal*(-1);
                face.skin=o.skin==Skin::automatic ? Skin::wood : o.skin;
                face.attach(-1-hit.object,0,f,point,normal);
            } else if(!hit.body && hit.vehiclePart==-1 && material==Surface::ordinary) {
                const auto& t=world.terrain;
                if(normal==Vec{} || std::abs(t.ground(point.x,point.z)-point.y)<.012f) {
                    auto g=t.gradient(point);
                    normal=infantry::unit({-g.x,1,-g.z});
                    face.skin=t.soil && t.soil->area.contains(point.x,point.z)
                        ? t.soil->impactSkin(point,assets().emitters.impacts) : Skin::soil;
                } else face.skin=Skin::concrete;
            }
            if(hit.vehiclePart!=-1) {
                auto& target=hit.vehicleHost==vehicles.truck.host ? vehicles.truck :
                    vehicles.others.at(std::size_t(hit.vehicleHost-Truck::id-1));
                int part=hit.vehiclePart<0 ? -2-hit.vehiclePart : hit.vehiclePart;
                if(vehicleContact(face,target,part,point,normal)) material=Surface::steel;
                auto loss=hit.vehiclePart<0?0.f:target.strike(hit.vehiclePart,infantry::length(velocity));
                if(loss>0 && !target.sections.empty()) {
                    auto& profile=target.spec().damage;
                    int slot=profile.mode==DamageMode::threshold ? 0 : hit.vehiclePart;
                    target.sections[slot].mark=target.local(point);
                    // Only bodies aboard this vehicle are exposed behind this hit zone.
                    float residual=profile.zones[slot].exposure*saturate(loss);
                    if(residual>0) {
                        auto view=actors.view();
                        float limit=2*target.spec().halfWidth;
                        infantry::Contact crew;
                        for(auto& body:view.bodies) {
                            if(body.host==shooter) continue;
                            auto m=actors.motion(body.host);
                            if(m.aboard() && m.vehicleHost==target.host)
                                body.trace(point,dir,0,limit,crew);
                        }
                        bool primary=shooter!=0 && player.aboard() && player.vehicleHost==target.host;
                        if(!(primary && interceptPlayer(world,point,velocity*residual,dir,limit)) && crew)
                            soldierId=actors.record(crew,point+dir*crew.distance,velocity*residual,contacts.tick,dir,.5f);
                    }
                }
            }
            if(hit.body) {
                float cover=geometry.trace(point,dir,2.f);
                for(auto& o:objects) {
                    float d=o.trace(point,dir,2.f);
                    if(d>=0 && (cover<0 || d<cover)) cover=d;
                }
                int victim=actors.view().bodies[hit.body.target.slot].host;
                auto before=actors.patient(victim)->wounds.size();
                soldierId=actors.record(hit.body,point,velocity,contacts.tick,dir,cover<0 ? 2.f : cover);
                if(world.replacements && actors.patient(victim)->wounds.size()>before)
                    match.hit(victim,shooter,contacts.tick);
                if(!soldierId) throw std::logic_error("Invalid contact during flight step");
            }
            if(hit.surface==Surface::panel) score.record(point);
            contacts.add(point,material,soldierId,velocity,normal,face);
        },[&](Vec start,Vec velocity,Vec dir,float limit) {
            auto before=health.wounds.size();
            bool stopped=interceptPlayer(world,start,velocity,dir,limit,shooter!=0);
            if(world.replacements && health.wounds.size()>before)match.hit(Store::player,shooter,contacts.tick);
            return stopped;
        },shooter,providers.get());
    }
    bool tick(const World& scene,const Sight& geometry,Input in,
              std::span<const infantry::MotionOrder> orders={}) {
        BindingScope scope(scene.definitions());
        if(in.keys&~validKeys) return false;
        if(providers && !providers->fault.empty())throw std::runtime_error(providers->fault);
        // A completed local observation holds the measured state for review.
        // Restart stays available. No input or camera controls the result.
        if(scene.script && scene.script->observer && script.observationEnded() && !(in.keys&reset)) return true;
        if(in.keys&reset) { startProviders();nextOrder=0; script={}; scriptReady=false; }
        else if(scene.script) {
            if(!scriptReady) script.advance(*scene.script,scriptInput(&scene));
            scriptReady=false;
            if(script.separateVehicle>=0) {
                auto& vehicle=vehicles.at(script.separateVehicle);
                int part=script.separateSection;
                vehicle.sections.at(part).bond=0;
                vehicle.condition.at(part)=0;
                vehicle.separate(part);
                script.separateVehicle=script.separateSection=-1;
            }
            for(auto& c:script.pendingAir) {
                Vec point{c.x,c.y,c.z};
                auto& rules=assets().emitters.air;
                if(c.action==4) {
                    suppress(contacts.air,point,c.radius);
                    for(size_t j=0;j<vehicles.size();++j) {
                        auto& v=vehicles.at(j);
                        for(int i=0;i<int(v.sections.size());++i)
                            if(v.sections[i].fire && infantry::length(v.impactFrame(i).o-point)<=c.radius)
                                v.sections[i].fire=0;
                    }
                }
                else if(c.action==3) ignite(contacts.air,point,rules);
                else contacts.air.emit(point,Medium(c.action),rules);
            }
            script.pendingAir.clear();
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
        if(scene.replacements){in.toggleInfantry=false;in.toggleFreeze=false;in.testInjury=false;}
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
            participants.clear();
            inventory.resetStock(world.casualty);
            actors.bindOwners(vehicles.size(),objects.size(),inventory.count());
            rescues={};
            health={};
            drillStep=0;
        } else {
            if(world.replacements && in.giveUp && world.replacements->surrender && !health.vitals.awake() && !actors.frozen)
                health.vitals.die();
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
        if(!script.seats.empty()) {
            if(contacts.tick || !actors.active) throw std::runtime_error("seat requires active roster at mission start");
            startCrew(script,actors,vehicles,world);
        }
        if(assets().perception.navigation.enabled())
            navigation.begin(assets().perception.navigation,senses.data.routes,contacts.tick);
        bool deciding=assets().perception.decisions.enabled() && !(in.keys&reset) && !in.toggleFreeze && !in.toggleInfantry;
        if(deciding || !script.routes.empty() || !script.drivers.empty()) {
            if(script.changedRoutes) validateRoutes(script,actors,world);
            merged.assign(orders.begin(),orders.end());
            steer(script,actors,merged,world,navigation,senses.data,contacts.tick,participants);
            if(!script.drivers.empty()) driveRoutes(script,actors,vehicles,geometry,objects,cameraHost?nullptr:&player,merged);
            if(deciding)ai::execute(*this,world,geometry,merged,orders.size());
            orders=merged;
        }
        if(world.response){
            in.toggleInfantry=false;
            if(in.keys&reset)response={};
            else if(actors.frozen==in.toggleFreeze){
                if(orders.data()!=merged.data())merged.assign(orders.begin(),orders.end());
                response.tick(world,vehicles,actors,inventory,soil,contacts.tick,navigation,senses.data,merged);
                orders=merged;
            }
        }
        if(!(in.keys&reset)) reserve(world,geometry,in,orders);
        actors.lookup.build(orders,actors.view().bodies);
        if(!orders.empty() && actors.active) {
            for(auto& order:orders) {
                auto id=actors.identity(order.target);
                if(!id || !actors.resolve(id) || actors.handle(id)!=order.target || actors.lookup.find(orders,order.target)!=&order.intent) continue;
                auto& cmd=order.intent;
                if((cmd.keys&(toggleReady|weaponEdges|triggerHeld)) || cmd.selectRifle || cmd.observing || cmd.fire || cmd.reload || cmd.transfer.id!=-1 || cmd.cancelWork ||
                   (cmd.use.action>=Action::examine && cmd.use.action<=Action::seal)) {
                    participants.try_emplace(id);
                }
                auto it=participants.find(id);
                if(it!=participants.end()) it->second.intent=cmd;
            }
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
                crewIndex,in,orders,vehicleObstacles.beginUse(),care.active() || inventory.work.active() || weapon.loading,cameraHost?&*cameraHost:nullptr,contacts.tick);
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
        if(!actors.tick(world,player,in,mass,&inventory,orders,command,true,!cameraHost)) return false;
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
            senses={};navigation={};startRoutes(world);
            if(world.replacements)match.start(actors,inventory);
        } else {
            actions().handleEquipment(world,geometry,in);
            ++contacts.tick;
            fireStep(world,geometry,in);
            if(!paused) for(auto& [id,actor]:participants) {
                if(actor.connected || actor.pending() || actor.intent.discrete() || (actor.intent.keys&triggerHeld) || actor.intent.observing || actor.settling)
                    actor.act(*this,world,geometry,int(id),actor.intent,true);
                actor.intent={};
            }
            soil.advanceWeather(contacts.tick);
            environment(contacts,Queries{world,geometry,{},objects,vehicles.enabled?&vehicles.truck:nullptr,
                                         &soil,vehicles.others},vehicles,soil);
            soil.commit();
            if(contacts.tick%10==0 && (!contacts.air.clouds.empty() || !contacts.air.fires.empty() || !contacts.hotParts.empty())) {
                auto expose=[&](Vec p,infantry::Patient& patient) {
                    auto& v=patient.vitals;
                    if(v.life==infantry::Life::dead) return;
                    auto& r=assets().emitters.air;
                    float heat=contacts.air.warmth(p);
                    for(auto& source:contacts.hotParts) {
                        auto d=source.p-p;
                        heat+=source.intensity/(1+infantry::dot(d,d));
                    }
                    heat*=r.injury*.1f;
                    v.oxygen=saturate(v.oxygen-contacts.air.concentration(p)*r.inhalation*.1f);
                    v.pain=saturate(v.pain+heat);
                    v.trauma=saturate(v.trauma+heat*.6f);
                };
                expose(player.camera(),health);
                if(actors.active) for(size_t i=0;i<actors.size();++i) {
                    int host=actors.at(i).host;
                    expose(actors.motion(host).camera(),actors.actionPatient(host));
                }
            }
            if(world.replacements && !paused)match.tick(*this,world,geometry);
            ai::observe(*this,world,geometry);
            auto delay=assets().perception.decisions.respawn;
            if(delay && !paused && actors.active){
                auto& timer=senses.data.roundDelay;
                if(timer>1)--timer;
                else if(!timer){
                    bool down=!health.vitals.awake();
                    for(size_t i=0;i<actors.size();++i)
                        if(actors.placement(i).role!=infantry::Role::casualty && !actors.patient(actors.at(i).host)->vitals.awake())down=true;
                    if(down)timer=delay;
                }
            }
        }
        return true;
    }
};
inline void Participant::act(RangeState& s,const World& world,const Sight& geometry,int id,Input input,bool present) {
        auto& roster=s.actors;
        auto& soldier=roster.get(id);
        int host=soldier.host;
        if(present && roster.active) {
            auto motion=roster.motion(host);
            auto body=s.rescues.localBody(s.player,world,s.inventory,float(s.weapon.loading)/s.weapon.duration);
            body.handle=roster.handle(id);
            body.host=Store::player;
            body.subject=s.health.vitals.life==infantry::Life::dead ? Subject::dead :
                         s.health.vitals.awake() ? Subject::friendly : Subject::unconscious;
            auto view=roster.view();
            view.primary=&body;
            auto revision=s.inventory.revision;
            auto& patient=roster.actionPatient(host);
            motion.physical=patient.vitals.capabilities();
            if(!motion.physical.hands() || !motion.physical.conscious || motion.occupied() || motion.crossing.active() || motion.stumble) {
                input={};
                input.cancelWork=true;
                motion.armed=false;
            }
            {
                Inventory::Scope scope(s.inventory,host);
                ActorActions<false> actions{motion,weapon,s.inventory,work,result,care,patient,s.health,flight,
                    roster,s.objects,s.vehicles,s.soil,view,soldier.subject};
                actions.handleEquipment(world,geometry,input,true);
                actions.discharge(world,geometry,input,RoundSource::incoming);
            }
            settling=motion.aim>0 || motion.kick>0 || (motion.lowered>0 && motion.lowered<1);
            if(revision!=s.inventory.revision) roster.refresh(s.inventory);
            if(!motion.riding && !motion.rescuing && motion!=roster.motion(host)) roster.relocate(host,motion,world,nullptr,false,&s.inventory);
        } else {
            interrupt();
            if(weapon.cooldown) --weapon.cooldown;
        }
        s.advanceRounds(world,geometry,flight,host);
    }
} // namespace top::range
