// care.hpp and crew.hpp use this file to publish character poses, health and access after each tick.
// It uses Soldier for live state and publish_changes for synchronised pose updates.
#pragma once
#include "world.hpp"
#include "soldier.hpp"
#include "collapse.hpp"
#include "player_pose.hpp"
#include "../changes.hpp"
#include "../engine/public/queries.hpp"

namespace top::range { struct StateArchive; }
namespace top::range::infantry {
// Scenario identities are persistent across resets and diagnostic runs.
// Handles and derived pose revisions are local to one live world.
constexpr PersistentId patrolId=1, guardId=2, casualtyId=3;
struct Placement {
    PersistentId id;
    Role role=Role::patrol;
    Subject subject;
    Path path=defaultPath(role);
    int issue=0;
};
inline const std::array roster{Placement{patrolId,Role::patrol,Subject::friendly},
    Placement{guardId,Role::guard,Subject::hostile},Placement{casualtyId,Role::casualty,Subject::dead}};

struct ActorSnapshot {
    std::vector<Soldier> soldiers;
    bool active{},frozen{},pending{};
    bool operator==(const ActorSnapshot&) const = default;
};

struct MotionOrder { Handle target; Input intent; };
// The slot is only an index. Check the complete handle, including world and
// generation, before dispatch. Leave zero/one-command ticks allocation-free.
struct OrderIndex {
    Scratch<size_t> rows;
    void build(std::span<const MotionOrder> orders,std::span<const Body> actors) {
        auto& indices=rows.beginUse();
        if(orders.size()<2) return;
        indices.assign(actors.size(),orders.size());
        for(size_t n=orders.size();n--;) {
            const auto h=orders[n].target;
            if(h.slot<actors.size() && actors[h.slot].handle==h) indices[h.slot]=n;
        }
    }
    const Input* find(std::span<const MotionOrder> orders,Handle h) const {
        if(orders.empty()) return nullptr;
        const auto& indices=rows.values;
        size_t i=orders.size()==1 ? 0 : h.slot<indices.size()?indices[h.slot]:orders.size();
        return i<orders.size() && orders[i].target==h ? &orders[i].intent : nullptr;
    }
};
// Sparse history and pose cache stay out of the packed movement rows.
struct Medical {
    std::optional<Pose> driven{},attached{};
    Patient patient;
    Collapse fall;
    float stride{};
    int onset{};
    bool canStand() const {
        return patient.vitals.capabilities().stand();
    }
    bool advanceStride(int phase) {
        if(patient.wounds.empty()) return true;
        const auto& v=patient.vitals;
        stride+=v.capabilities().pace((phase/strideTicks())%2);
        if(stride<1) return false;
        stride-=1;
        return true;
    }
    // Keep the downed patrol on its existing route. Translate both Verlet
    // samples together so a later collapse inherits no artificial impulse.
    bool pull(Soldier& s,const World& world,Box hull,BodyView view,Handle self,const Player& player) {
        if(s.motion || s.role!=Role::patrol || !fall.settled || fall.rising) return false;
        float speed=patient.vitals.capabilities().crawlSpeed();
        if(!speed) return false;
        stride+=speed/(person().stride*100/strideTicks());
        if(stride<1) return false;
        stride-=1;
        int phase=(s.phase+1)%cycleTicks();
        Vec delta=anchor(s.role,phase,s.path)-s.feet();
        Box dest{hull.lo+delta,hull.hi+delta};
        auto touches=[&](const Box& b) {
            return dest.lo.x<b.hi.x && dest.hi.x>b.lo.x && dest.lo.z<b.hi.z &&
                   dest.hi.z>b.lo.z && dest.lo.y<b.hi.y && dest.hi.y>b.lo.y;
        };
        if(World::overlaps(player.feet,dest)) return false;
        if(view.anyHull([&](Box b,size_t i){return touches(b) && view.bodies[i].handle!=self;})) return false;
        for(auto& box:world.solids) if(touches(box)) return false;
        for(auto& object:world.dynamic) if(object.intersects(dest)) return false;
        auto hip=fall.points[Collapse::hip]+delta;
        delta.y=world.terrain.ground(hip.x,hip.z)-fall.ground;
        if(std::abs(delta.y)>.08f) return false;
        fall.ground+=delta.y;
        for(auto* sample:{&fall.points,&fall.previous})
            for(auto& node:*sample) node=node+delta;
        s.phase=phase;
        return true;
    }
    Pose pose(const Soldier& s) const {
        if(attached) return *attached;
        if(driven) return fall.active() ? fall.pose(*driven) : *driven;
        Pose p=s.pose();
        // Contact changes physiology immediately. Motion starts on the next
        // time step, so a second contact at this instant sees the same pose.
        if(!onset) return p;
        float response=ease(onset/12.f);
        const auto& v=patient.vitals;
        auto limits=v.capabilities();
        float support=limits.leg[(s.phase/strideTicks())%2];
        float dip=response*(1-support)*.084f*std::sin(pi*float(s.phase%strideTicks())/strideTicks());
        for(auto* f:{&p.pelvis,&p.chest,&p.head,&p.weapon}) f->o.y-=dip;
        float weakness=limits.instability(false);
        if(limits.trigger()==1) p.weapon.o=p.weapon.o+p.chest.x*(response*.22f);
        if(!limits.hands()) p.weapon=p.chest.at({-.185f,.31f,-.23f}).pitch(1.52f);
        p.weapon=p.weapon.pitch(response*(weakness*.28f+limits.sway(false)));
        for(int i:{0,1}) {
            float side=i ? 1.f : -1.f;
            if(dip>0) solveLeg(p,i,p.pelvis.point({side*.105f,0,0}),p.pelvis.z+p.pelvis.x*(side*.14f),p.pelvis.x);
            Vec shoulder=p.chest.point({side*.202f,.443f,0});
            p.hand[i]=p.weapon.at(i==limits.trigger() ? Vec{side*.012f,-.145f,.204f} : Vec{.024f,-.099f,.456f});
            if(!limits.grip(i) || s.kit.rifle<0)
                p.hand[i].o=blend(p.hand[i].o,p.chest.point({side*.29f,-.19f,.08f}),response);
            solveArm(p,i,shoulder,p.hand[i].o,p.chest.x*side-p.chest.y,p.chest.x);
        }
        if(fall.active()) {
            p=fall.pose(p);
            if(fall.settled && !fall.rising && !canStand() && limits.crawl() && s.role==Role::patrol) {
                for(int i:{0,1}) if(limits.grip(i)) {
                    float side=i ? 1.f : -1.f;
                    float stroke=side*std::sin(pi*s.phase/strideTicks());
                    Vec shoulder=p.chest.point({side*.202f,.443f,0});
                    Vec target=shoulder+p.chest.x*(side*.22f)+p.chest.y*(.28f*stroke);
                    target.y=fall.ground+.09f+.06f*std::max(0.f,stroke);
                    p.hand[i].o=target;
                    solveArm(p,i,shoulder,target,p.chest.x*side+Vec{0,.3f,0},p.chest.x);
                }
            }
        }
        fracturePose(p,limits,false,response);
        return p;
    }
    Subject access(Subject normal) const {
        if(patient.vitals.life==Life::dead) return Subject::dead;
        return patient.vitals.awake() ? normal : Subject::unconscious;
    }
    bool operator==(const Medical&) const = default;
};
using MedicalRoster=std::vector<Medical>;

class Actors {
    friend struct top::range::StateArchive;
    using Store=Entities<Soldier>;
    std::vector<Placement> cast;
    Store store;
    std::vector<Handle> external;
    std::vector<Body> published,scratch;
    std::vector<Box> bodies,obstacles,envelopes;
    std::uint64_t revision{};
    MedicalRoster conditions{};
    // A supplied pool belongs to the host and must outlive this session.
    // The normal two-character scene runs inline.
    Batch* workers;
    std::size_t count;

    void publish() {
        if(store.dirty().empty()) return;
        auto derive=[this,&snapshot=installed](const Store::Row& row,Body& body) {
            BindingScope scope(snapshot);
            const auto& s=row.value;
            const auto& state=conditions[row.handle.slot];
            Pose pose=state.pose(s);
            Box hull=state.attached || state.fall.active() ? state.fall.hull(pose) : s.hull();
            body={row.handle,s.role,s.kit,pose,hull,s.host,state.access(s.subject),state.patient.applied};
            return true;
        };
        auto commit=[&](const Store::Row& row,const Body& body) noexcept {
            const auto i=row.handle.slot;
            published[i]=body;
            bodies[i]=body.hull;
            envelopes[i]=body.envelope();
        };
        if(!publish_changes(store,std::span<Body>(scratch),derive,commit,workers && store.dirty().size()<=workers->capacity()?workers:nullptr).success)
            throw std::runtime_error("Actor pose stage failed");
        ++revision;
    }
    static bool overlaps(Box b,const Player& p) {
        return (p.feet.y<b.hi.y && p.feet.y+p.eye+.14f>b.lo.y && World::overlaps(p.feet,b))
            || World::overlaps(p.camera(),b);
    }
public:
    // Guest-only hint. The authority discloses no diagnostic fields until
    // the existing examination action finishes at close range.
    int examinationHost{};
    bool active=true,frozen=false,pending=false;
    explicit Actors(Batch* pool=nullptr) : Actors(pool,false,Inventory{}) {}
    Actors(Batch* pool,bool casualty,const Inventory& inventory)
        : store(inventory.actorCount(casualty)),workers(pool),count(inventory.actorCount(casualty)) {
        if(auto members=inventory.members()) cast=*members;
        else cast.assign(roster.begin(),roster.end());
        if(count>cast.size()) throw std::logic_error("Roster and issue plan disagree");
        cast.resize(count);
        published.resize(count); scratch.resize(count);
        bodies.resize(count); obstacles.resize(count); envelopes.resize(count);
        restart(inventory);
    }
    // All domains share one generation check. Their compact typed records
    // stay with their owners and need no Soldier or Medical storage.
    void extendEquipment(size_t first,size_t end){
        if(first==end)return;
        store.reserveIdentities(count+external.size()+end-first);
        for(size_t i=first;i<end;++i)
            external.push_back(store.bind(componentKey(Domain::equipment,std::uint32_t(i))).value());
    }
    void bindOwners(size_t vehicles,size_t objects,size_t equipment) {
        const auto total=1+vehicles+objects+equipment;
        if(vehicles>UINT32_MAX || objects>UINT32_MAX || equipment>UINT32_MAX)
            throw std::length_error("Session owner indices exhausted");
        external.reserve(total);
        store.reserveIdentities(count+total);
        for(auto it=external.rbegin();it!=external.rend();++it) store.erase(*it);
        external.clear();
        auto bind=[&](Domain domain,size_t size) {
            for(size_t i=0;i<size;++i)
                external.push_back(store.bind(componentKey(domain,std::uint32_t(i))).value());
        };
        bind(Domain::player,1);
        bind(Domain::vehicle,vehicles);
        bind(Domain::object,objects);
        bind(Domain::equipment,equipment);
    }
    std::optional<Handle> resolve(PersistentId id) const {return store.resolve(id);}
    template<class Filter>
    Page query(Cursor& cursor,std::span<EntityTarget> out,std::uint64_t grant,const Filter& visible) const {
        if(!active) return {Admission::disabled};
        return readTargets(published,store.world(),revision,grant,cursor,out,visible);
    }
    Admission admit(EntityTarget target,const Input& input,bool permitted) const {
        if(!active) return Admission::disabled;
        if(input.keys&~validKeys) return Admission::invalidInput;
        return target.check(store,revision,permitted);
    }
    const Placement& placement(size_t i) const { return cast.at(i); }
    const Soldier& at(size_t i) const { return get(placement(i).id); }

    // A roster identity survives replacement. Old handles and old orders
    // must fail the same generation check as any removed world entity.
    void replaceLife(size_t i,Vec feet,const Inventory& inventory){
        auto& entry=cast.at(i);
        auto old=handle(entry.id);
        int host=RangeStock::host(int(i));
        Soldier fresh{entry.role,Kit::read(inventory,host),host,entry.subject};
        fresh.path=entry.path;
        fresh.motion.emplace();
        fresh.motion->feet=feet;fresh.motion->yaw=entry.path.yaw;
        fresh.motion->armed=fresh.kit.rifle>=0;
        conditions.at(i)={};
        if(!store.erase(old))throw std::logic_error("Replacement lost roster identity");
        auto next=store.create(entry.id,fresh);
        if(!next || next->slot!=i)throw std::logic_error("Replacement lost roster slot");
        publish();
    }
    void restart(const Inventory& inventory=Inventory{}) {
        conditions.assign(count,Medical{});
        // Individual removals can reorder dense rows. Reverse placement
        // order restores the slot-to-roster mapping on a full reset.
        if(!store.rows().empty())
            for(auto it=cast.rbegin();it!=cast.rend();++it)store.erase(handle(it->id));
        for(std::size_t i=0;i<count;++i) {
            auto placement=cast[i];

            int host=RangeStock::host(int(i));
            Soldier actor{placement.role,Kit::read(inventory,host),host,placement.subject};
            actor.path=placement.path;
            if(!store.create(placement.id,actor))
                throw std::runtime_error("Invalid actor placement");
            if(placement.subject==Subject::dead)
                conditions[handle(placement.id).slot].patient.vitals.die();
        }
        active=true;
        frozen=pending=false;
        publish();
    }
    void refresh(const Inventory& inventory) {
        for(std::size_t i=0;i<count;++i) {
            auto h=handle(cast[i].id);
            Soldier s=store.get(h)->value;
            s.kit=Kit::read(inventory,s.host);
            if(s!=store.get(h)->value) store.set(h,s);
        }
        publish();
    }
    std::size_t size() const { return count; }
    PersistentId identity(Handle h) const {
        return store.identity(h);
    }
    Handle handle(PersistentId id) const { return store.resolve(id).value(); }
    const Soldier& get(PersistentId id) const { return store.get(handle(id))->value; }
    const Patient* patient(int host) const {
        if(active) if(auto h=byHost(host)) return &conditions[h->slot].patient;
        return nullptr;
    }
    void crash(int host,float severity) {
        if(auto h=byHost(host)) conditions[h->slot].patient.landing(severity,0);
    }
    bool treat(Use use,int wound,Inventory& inventory,int supply,range::Store origin) {
        if(auto h=byHost(use.target.host);active && h) {
            auto& body=published[h->slot];
            auto& p=conditions[h->slot].patient;
            if(wound<0 || p.vitals.life==Life::dead || p.candidate(use.target.site,use.action)!=wound ||
               !inventory.consume(supply,origin)) return false;
            p.apply(use.target.site,use.action,wound);
            Soldier changed=store.get(body.handle)->value;
            store.set(body.handle,changed);
            publish();
            return true;
        }
        return false;
    }
    // RangeStock issues descending host IDs in placement order. Recheck
    // the stored owner and generation before returning the live handle.
    std::optional<Handle> byHost(int host) const {
        auto index=std::int64_t(RangeStock::host(0))-host;
        if(index<0 || std::size_t(index)>=count) return {};
        const auto& body=published[std::size_t(index)];
        if(body.host!=host || !store.get(body.handle)) return {};
        return body.handle;
    }
    void rescueDrill(const World& world,const Player& player) {
        if(!active || frozen) return;
        auto guard=std::find_if(cast.begin(),cast.end(),[](const auto& entry){return entry.role==Role::guard;});
        if(guard==cast.end()) return;
        auto h=handle(guard->id);
        auto& state=conditions[h.slot];
        if(!state.patient.wounds.empty() || state.attached) return;
        CharacterMotion m;
        m.feet={-4,0,15};
        m.packed=true;
        if(!world.clear(m.feet,1.85f) || World::overlaps(player.feet,{m.feet-Vec{1,0,1},m.feet+Vec{1,2,1}})) return;
        Wound wound{};
        wound.part=Part::thigh;
        wound.side=1;
        wound.severity=.38f;
        wound.loss=.001f;
        state.patient.add(wound);
        state.patient.vitals.trauma=.98f;
        state.patient.vitals.life=Life::unconscious;
        m.physical=state.patient.vitals.capabilities();
        relocate(get(guard->id).host,m,world);
        state.fall.start(*state.driven,{});
    }
    void exert(int host,float amount) {
        auto& v=conditions[byHost(host)->slot].patient.vitals;
        v.exertion=saturate(v.exertion+amount);
    }
    int aboardVehicle(Handle handle) const {
        const auto& m=store.get(handle)->value.motion;
        return m && m->aboard() ? (m->vehicleHost ? m->vehicleHost : Truck::id) : 0;
    }
    CharacterMotion motion(int host) const {
        auto& s=store.get(byHost(host).value())->value;
        if(s.motion) return *s.motion;
        CharacterMotion m;
        m.feet=s.feet();
        m.yaw=s.role==Role::guard ? s.path.yaw : s.path.yaw+(s.phase<cycleTicks()/2 ? pi : 0.f);
        m.physical=conditions[byHost(host)->slot].patient.vitals.capabilities();
        return m;
    }
    void relocate(int host,const CharacterMotion& m,const World& world,
                  const Pose* attached=nullptr,bool release=false,const Inventory* stock=nullptr) {
        auto h=byHost(host).value();
        auto s=store.get(h)->value;
        auto& med=conditions[h.slot];
        s.motion=m;
        med.driven=worldPose(m,world,m.reloadPose,stock && stock->valid(s.kit.rifle) ? stock->fittings(s.kit.rifle) : Fittings{});
        if(attached && !release) med.attached=*attached;
        else med.attached.reset();
        if(attached) {
            med.fall={};
            if(release) {
                med.fall.start(*attached,{});
                med.fall.age=2;
                med.fall.ground=m.feet.y;
                med.fall.towardsFeet=unit(attached->boot[0].o-attached->pelvis.o);
            }
        }
        store.set(h,s);
        publish();
    }
    // During a synchronous controller action the local character occupies
    // the controller's query slot. No movement or projectile simulation runs here.
    static Subject relation(Subject viewer,Subject target) {
        if(viewer!=Subject::hostile) return target;
        if(target==Subject::friendly) return Subject::hostile;
        if(target==Subject::hostile) return Subject::friendly;
        return target;
    }
    Patient& actionPatient(int host) {
        return conditions[byHost(host).value().slot].patient;
    }
    void replicatePatient(int host,Patient patient,std::optional<Subject> relation={}) {
        auto h=byHost(host).value();
        conditions[h.slot].patient=std::move(patient);
        if(relation && store.get(h)->value.subject!=*relation) {
            auto soldier=store.get(h)->value;
            soldier.subject=*relation;
            store.set(h,soldier);
        }
    }
    const MedicalRoster& medical() const { return conditions; }
    const Medical& condition(PersistentId id) const { return conditions[handle(id).slot]; }
    int footPhase(size_t i=0) const {
        if(!active || i>=count || cast[i].role!=Role::patrol) return -1;
        if(condition(cast[i].id).fall.active()) return -1;
        const auto& actor=at(i);
        if(!actor.motion) return actor.phase;
        const auto& m=*actor.motion;
        // Negative tags distinguish the two live support feet from legacy route time.
        return m.grounded && !m.occupied() && length2(m.velocity.x,m.velocity.z)>.01f ?
            (m.stride<.5f ? -2 : -3) : -1;
    }
    BodyView view() const {
        if(!active || !count) return {};
        return {std::span<const Body>(published).first(count),published.front().handle.world,revision,nullptr,envelopes,bodies};
    }
    ActorSnapshot snapshot() const {
        ActorSnapshot result{{},active,frozen,pending};
        for(std::size_t i=0;i<count;++i) result.soldiers.push_back(at(i));
        return result;
    }
    bool operator==(const Actors& other) const { return snapshot()==other.snapshot() && conditions==other.conditions; }

    // Validate the generation before applying a hit. Publish before the next
    // projectile can query this body, even within the same simulation tick.
    PersistentId record(Contact hit,Vec point,Vec velocity,std::int64_t tick=0,
                        Vec direction={},float limit=2.f) {
        auto row=store.get(hit.target);
        if(!active || !hit || !row) return 0;
        auto id=row->id;
        auto& state=conditions[hit.target.slot];
        if(state.patient.vitals.life==Life::dead) return id;
        const auto& body=published[hit.target.slot];
        if(direction==Vec{}) direction=unit(velocity);
        body.strike(state.patient,point,direction,length(velocity),tick,limit);
        if(!state.attached && (!state.patient.vitals.awake() || !state.canStand()) && !state.fall.active())
            state.fall.start(body.joints,direction);
        Soldier changed=row->value;
        changed.record(hit,point,velocity,published[hit.target.slot].joints.chest);
        store.set(hit.target,changed);
        publish();
        return id;
    }
    OrderIndex lookup;
    template<class Control=std::nullptr_t>
    bool tick(const World& world,Player& p,Input in,float loadKg=0,const Inventory* resetStock=nullptr,
              std::span<const MotionOrder> orders={},Control control=nullptr,bool indexed=false,bool localPlayer=true) {
        if(in.keys&~validKeys) return false;
        if(in.keys&reset) {
            if(resetStock) restart(*resetStock);
            else restart();
            active=world.rangeActors;
            return world.tick(p,in,{},loadKg);
        }
        if(world.rangeActors && in.toggleInfantry) ++revision;
        if(in.toggleFreeze) frozen=!frozen;
        if(world.rangeActors && in.toggleInfantry) {
            pending=!active && !pending;
            active=false;
        }
        if(pending && std::none_of(published.begin(),published.begin()+count,
                                  [&](const Body& b){return overlaps(b.hull,p);})) {
            active=true;
            pending=false;
        }
        if(!active) return !localPlayer || world.tick(p,in,{},loadKg);

        if(!indexed) lookup.build(orders,view().bodies);
        auto& localObstacles=obstacles;
        localObstacles=bodies;
        for(std::size_t i=0;i<count;++i) if(published[i].host==p.passenger)
            localObstacles[i]={{0,-100,0},{0,-99,0}};
        if(localPlayer && !p.riding && !world.tick(p,in,std::span<const Box>(localObstacles).first(count),loadKg)) return false;
        if(frozen) return true;

        // Every movement decision sees the same pre-step hulls.
        for(const auto& body:view().bodies) {
            const auto current=store.get(body.handle)->value;
            if(current.role==Role::casualty && !conditions[body.handle.slot].fall.active()) continue;
            Soldier next=current;
            if(next.reaction.remaining) --next.reaction.remaining;
            auto& state=conditions[body.handle.slot];
            auto& patient=state.patient;
            if(!patient.wounds.empty() || patient.vitals.exertion>0) {
                float activity=0;
                if(current.role==Role::patrol && !current.waiting)
                    activity=state.fall.active() ? (state.fall.settled ? patient.vitals.capabilities().crawlSpeed()/.85f : 0)
                                                 : 1.18f/6.4f;
                patient.vitals.tick(activity);
                if(!patient.wounds.empty() && state.onset<12) ++state.onset;
            }
            if(state.attached) {
                if(state.access(next.subject)!=body.subject || next!=current) store.set(body.handle,next);
                continue;
            }
            if(!state.canStand() && !state.fall.active()) state.fall.start(body.joints,{});
            if(state.fall.active()) {
                if(next.motion) { next.motion->crossing={}; next.motion->grasp={}; }
                bool recover=patient.vitals.awake() && state.canStand() &&
                             world.clear(next.feet(),1.86f) && !overlaps(next.hull(),p);
                bool moved=state.fall.tick(world,recover,next.kit.bag>=0);
                if(!moved && !state.canStand())
                    moved=state.pull(next,world,body.hull,view(),body.handle,p);
                if(moved || next!=current || state.access(next.subject)!=body.subject)
                    store.set(body.handle,next);
                continue;
            }
            // A controller can submit the same intent as a local client.
            // Only the uncommanded range fixture uses the authored route.
            auto command=lookup.find(orders,body.handle);
            auto drive=[&](Input intent,bool probe) {
                auto& m=next.motion.emplace(current.motion.value_or(CharacterMotion{}));
                if(!current.motion) {
                    m.feet=current.feet();
                    m.yaw=current.role==Role::guard ? current.path.yaw : current.path.yaw+(current.phase<cycleTicks()/2 ? pi : 0.f);
                }
                m.physical=patient.vitals.capabilities();
                m.packed=next.kit.bag>=0;
                m.armed=next.kit.rifle>=0 && m.physical.hands();
                if constexpr(!std::is_same_v<Control,std::nullptr_t>)
                    if(!probe) control(m,next.host,intent);
                m.movementKeys(intent);
                if(m.gripping()) { intent.keys&=~jump; intent.traverse=false; }
                intent.keys&=validKeys&~reset;
                intent.selectOptics=false;
                // Reuse the player obstacle list. Undo just the self replacement
                // unless a rescue changed an additional passenger slot.
                const bool paired=m.rescuing;
                if(p.passenger || paired) obstacles=bodies;
                obstacles[body.handle.slot]=localPlayer?Box{p.feet-Vec{.32f,0,.32f},p.feet+Vec{.32f,p.eye+.14f,.32f}}:Box{{0,-100000,0},{0,-99999,0}};
                if(m.rescuing) for(std::size_t i=0;i<count;++i) {
                    int host=i==body.handle.slot ? range::Store::player : published[i].host;
                    if(host==m.passenger) obstacles[i]={{0,-100,0},{0,-99,0}};
                }
                float mass=resetStock ? resetStock->load(true,next.host)*.001f : 0;
                world.tick(m,intent,std::span<const Box>(obstacles).first(count),mass);
                if(paired) obstacles=bodies;
                else obstacles[body.handle.slot]=bodies[body.handle.slot];
                if(probe && !m.crossing.active()) { next.motion.reset(); return false; }
                if(world.terrain.soil && m.grounded && !m.seated && world.terrain.soil->profile(m.feet).depth>0)
                    patient.vitals.exertion=saturate(patient.vitals.exertion+.009f*world.terrain.soil->profile(m.feet).drag*
                        std::sqrt(length2(m.velocity.x,m.velocity.z)));
                patient.landing(m.impact,m.stride);
                state.driven=worldPose(m,world,m.reloadPose,resetStock && resetStock->valid(next.kit.rifle) ?
                    resetStock->fittings(next.kit.rifle) : Fittings{});
                next.waiting=false;
                return true;
            };
            const bool patrol=person().gait.patrolControls && current.role==Role::patrol;
            if(command || current.motion || patrol) {
                Input intent;
                if(command) intent=*command;
                else if(patrol && (!current.motion || (!current.motion->occupied() && !current.motion->crossing.active()))) {
                    // Follow the authored line through the same acceleration, slope and collision code as a player.
                    auto start=current.path.origin;
                    auto end=route(person().steps,current.path).pos;
                    auto delta=(current.phase<cycleTicks()/2 ? end : start)-current.feet();
                    if(length2(delta.x,delta.z)<.09f) {
                        next.phase=current.phase<cycleTicks()/2 ? cycleTicks()/2 : 0;
                    } else {
                        float yaw=current.motion ? current.motion->yaw : current.path.yaw+(current.phase<cycleTicks()/2 ? pi : 0.f);
                        float turn=std::remainder(std::atan2(delta.x,-delta.z)-yaw,2*pi);
                        intent.mx=int(std::clamp(turn/.0022f,-26.f,26.f));
                        if(std::abs(turn)<.45f) {
                            intent.keys=forward|walkPace;
                            intent.traverse=current.waiting;
                        }
                    }
                }
                else if(!patrol && current.role==Role::patrol && !current.motion->rescuing && !current.motion->crossing.active()) {
                    auto& m=*current.motion;
                    if((m.ahead().z>0 && m.feet.z>=13.55f) || (m.ahead().z<0 && m.feet.z<=6.7f))
                        intent.mx=1428;
                    else {
                        intent.keys=forward;
                        intent.traverse=m.velocity.z==0;
                    }
                }
                drive(intent,false);
                if(patrol && !command && (intent.keys&forward) && next.motion && !next.motion->crossing.active())
                    next.waiting=length2(next.motion->velocity.x,next.motion->velocity.z)<.0001f;
                store.set(body.handle,next);
                continue;
            }
            auto blocked=[&](int phase) {
                Vec feet=anchor(next.role,phase,next.path);
                Soldier candidate=next;
                candidate.phase=phase;
                if((localPlayer && overlaps(candidate.hull(),p)) || !world.clear(feet,1.86f)) return true;
                for(const auto& other:view().bodies)
                    if(other.handle!=body.handle && World::overlaps(feet,other.hull)) return true;
                return false;
            };
            int phase=(next.phase+1)%cycleTicks();
            if(next.role==Role::patrol) {
                next.waiting=blocked(phase);
                if(!next.waiting && next.phase%strideTicks()==0)
                    next.waiting=blocked((next.phase+strideTicks())%cycleTicks());
            }
            if(next.waiting && next.role==Role::patrol && next.phase%strideTicks()==0 &&
               !world.clear(anchor(next.role,(next.phase+strideTicks())%cycleTicks(),next.path),1.86f)) {
                Input attempt;
                attempt.traverse=true;
                if(drive(attempt,true)) { store.set(body.handle,next); continue; }
            }
            if(!next.waiting && (next.role!=Role::patrol || state.advanceStride(current.phase))) next.phase=phase;
            if(next!=current) store.set(body.handle,next);
        }
        publish();
        return true;
    }
};
} // namespace top::range::infantry
