#pragma once
#include "world.hpp"
#include "soldier.hpp"
#include "collapse.hpp"
#include "../changes.hpp"

namespace top::range::infantry {
// Scenario identities are persistent across resets and diagnostic runs.
// Handles and derived pose revisions are local to one live world.
constexpr PersistentId patrolId=1, guardId=2, casualtyId=3;
struct Placement {
    PersistentId id;
    Role role;
    Subject subject;
};
constexpr std::array roster{Placement{patrolId,Role::patrol,Subject::friendly},
    Placement{guardId,Role::guard,Subject::hostile},Placement{casualtyId,Role::casualty,Subject::dead}};

struct ActorSnapshot {
    std::array<Soldier,roster.size()> soldiers{};
    bool active{},frozen{},pending{};
    bool operator==(const ActorSnapshot&) const = default;
};

// Sparse history stays out of the packed, trivially copyable movement rows.
struct Medical {
    Patient patient;
    Collapse fall;
    float stride{};
    int onset{};
    bool canStand() const {
        return patient.vitals.leg[0]+patient.vitals.leg[1]>.75f;
    }
    bool advanceStride(int phase) {
        if(patient.wounds.empty()) return true;
        const auto& v=patient.vitals;
        float support=v.leg[(phase/strideTicks)%2];
        stride+=std::max(.15f,.35f+.65f*support-.12f*v.pain);
        if(stride<1) return false;
        stride-=1;
        return true;
    }
    Pose pose(const Soldier& s) const {
        Pose p=s.pose();
        // Contact changes physiology immediately. Motion starts on the next
        // time step, so a second contact at this instant sees the same pose.
        if(!onset) return p;
        float response=ease(onset/12.f);
        const auto& v=patient.vitals;
        float support=v.leg[(s.phase/strideTicks)%2];
        float dip=response*(1-support)*.084f*std::sin(pi*float(s.phase%strideTicks)/strideTicks);
        for(auto* f:{&p.pelvis,&p.chest,&p.head,&p.weapon}) f->o.y-=dip;
        float weakness=1-std::min(v.arm[0],v.arm[1]);
        p.weapon=p.weapon.pitch(response*(weakness*.5f+v.pain*.09f));
        for(int i:{0,1}) {
            float side=i ? 1.f : -1.f;
            if(dip>0) solveLeg(p,i,p.pelvis.point({side*.105f,0,0}),p.pelvis.z+p.pelvis.x*(side*.14f),p.pelvis.x);
            Vec shoulder=p.chest.point({side*.202f,.443f,0});
            p.hand[i]=p.weapon.at(i ? Vec{.024f,-.099f,.456f} : Vec{-.012f,-.145f,.204f});
            if(v.arm[i]<.25f || s.kit.rifle<0)
                p.hand[i].o=blend(p.hand[i].o,p.chest.point({side*.29f,-.19f,.08f}),response);
            solveArm(p,i,shoulder,p.hand[i].o,p.chest.x*side-p.chest.y,p.chest.x);
        }
        return fall.active() ? fall.pose(p) : p;
    }
    Subject access(Subject normal) const {
        if(patient.vitals.life==Life::dead) return Subject::dead;
        return patient.vitals.awake() ? normal : Subject::unconscious;
    }
    bool operator==(const Medical&) const = default;
};
using MedicalRoster=std::array<Medical,roster.size()>;

class Actors {
    using Store=Entities<Soldier>;
    Store store{roster.size()};
    std::array<Body,roster.size()> published{},scratch{};
    std::uint64_t revision{};
    MedicalRoster conditions{};
    // A supplied pool belongs to the host and must outlive this session.
    // The normal two-character scene runs inline.
    Batch* workers;
    std::size_t count;

    void publish() {
        if(store.dirty().empty()) return;
        auto derive=[this](const Store::Row& row,Body& body) {
            const auto& s=row.value;
            const auto& state=conditions[row.handle.slot];
            Pose pose=state.pose(s);
            Box hull=state.fall.active() ? state.fall.hull(pose) : s.hull();
            body={row.handle,s.role,s.kit,pose,hull,s.host,state.access(s.subject),state.patient.applied};
            return true;
        };
        auto commit=[&](const Store::Row& row,const Body& body) noexcept {
            published[row.handle.slot]=body;
        };
        if(!publish_changes(store,std::span<Body>(scratch),derive,commit,workers).success)
            throw std::runtime_error("Actor pose stage failed");
        ++revision;
    }
    static bool overlaps(Box b,const Player& p) {
        return (p.feet.y<b.hi.y && p.feet.y+p.eye+.14f>b.lo.y && World::overlaps(p.feet,b))
            || World::overlaps(p.camera(),b);
    }
public:
    bool active=true,frozen=false,pending=false;
    explicit Actors(Batch* pool=nullptr) : Actors(pool,false,Inventory{}) {}
    Actors(Batch* pool,bool casualty,const Inventory& inventory)
        : workers(pool),count(casualty ? roster.size() : roster.size()-1) { restart(inventory); }

    void restart(const Inventory& inventory=Inventory{}) {
        conditions={};
        // Remove the whole cast in reverse order, then rebuild in placement order.
        while(!store.rows().empty()) store.erase(store.rows().back().handle);
        for(std::size_t i=0;i<count;++i) {
            auto placement=roster[i];
            if(i==2) publish(); // the mobile pair fits the existing two-task pool
            int host=RangeStock::host(int(i));
            if(!store.create(placement.id,Soldier{placement.role,Kit::read(inventory,host),host,placement.subject}))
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
            auto h=handle(roster[i].id);
            Soldier s=store.get(h)->value;
            s.kit=Kit::read(inventory,s.host);
            if(s!=store.get(h)->value) store.set(h,s);
            if(i==1) publish();
        }
        publish();
    }
    Handle handle(PersistentId id) const { return store.resolve(id).value(); }
    const Soldier& get(PersistentId id) const { return store.get(handle(id))->value; }
    const Patient* patient(int host) const {
        for(auto& body:view().bodies) if(body.host==host) return &conditions[body.handle.slot].patient;
        return nullptr;
    }
    bool treat(Use use,int wound,Inventory& inventory,int supply,range::Store origin) {
        for(auto& body:view().bodies) if(body.host==use.target.host) {
            auto& p=conditions[body.handle.slot].patient;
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
    const MedicalRoster& medical() const { return conditions; }
    const Medical& condition(PersistentId id) const { return conditions[handle(id).slot]; }
    int footPhase() const { return active && !condition(patrolId).fall.active() ? get(patrolId).phase : -1; }
    BodyView view() const {
        if(!active) return {};
        return {std::span<const Body>(published).first(count),published.front().handle.world,revision};
    }
    ActorSnapshot snapshot() const {
        ActorSnapshot result{{},active,frozen,pending};
        for(std::size_t i=0;i<count;++i) result.soldiers[i]=get(roster[i].id);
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
        if((!state.patient.vitals.awake() || !state.canStand()) && !state.fall.active())
            state.fall.start(body.joints,direction);
        Soldier changed=row->value;
        changed.record(hit,point,velocity,published[hit.target.slot].joints.chest);
        store.set(hit.target,changed);
        publish();
        return id;
    }
    bool tick(const World& world,Player& p,Input in,float loadKg=0,const Inventory* resetStock=nullptr) {
        if(in.keys&~validKeys) return false;
        if(in.keys&reset) {
            if(resetStock) restart(*resetStock);
            else restart();
            return world.tick(p,in,{},loadKg);
        }
        if(in.toggleFreeze) frozen=!frozen;
        if(in.toggleInfantry) {
            pending=!active && !pending;
            active=false;
        }
        if(pending && std::none_of(published.begin(),published.begin()+count,
                                  [&](const Body& b){return overlaps(b.hull,p);})) {
            active=true;
            pending=false;
        }
        if(!active) return world.tick(p,in,{},loadKg);
        std::array<Box,roster.size()> bodies;
        for(std::size_t i=0;i<count;++i) bodies[i]=published[i].hull;
        if(!world.tick(p,in,std::span<const Box>(bodies).first(count),loadKg)) return false;
        if(frozen) return true;

        // Every movement decision sees the same pre-step hulls.
        for(const auto& body:view().bodies) {
            const auto current=store.get(body.handle)->value;
            if(current.role==Role::casualty) continue;
            Soldier next=current;
            if(next.reaction.remaining) --next.reaction.remaining;
            auto& state=conditions[body.handle.slot];
            auto& patient=state.patient;
            if(!patient.wounds.empty()) {
                patient.vitals.tick();
                if(state.onset<12) ++state.onset;
            }
            if(!patient.vitals.awake() && !state.fall.active()) state.fall.start(body.joints,{});
            if(state.fall.active()) {
                bool recover=patient.vitals.awake() && state.canStand() &&
                             world.clear(next.feet(),1.86f) && !overlaps(next.hull(),p);
                bool moved=state.fall.tick(world,recover,next.kit.bag>=0);
                if(moved || next!=current || state.access(next.subject)!=body.subject)
                    store.set(body.handle,next);
                continue;
            }
            auto blocked=[&](int phase) {
                Vec feet=anchor(next.role,phase);
                Soldier candidate=next;
                candidate.phase=phase;
                if(overlaps(candidate.hull(),p) || !world.clear(feet,1.86f)) return true;
                for(const auto& other:view().bodies)
                    if(other.handle!=body.handle && World::overlaps(feet,other.hull)) return true;
                return false;
            };
            int phase=(next.phase+1)%cycleTicks;
            if(next.role==Role::patrol) {
                next.waiting=blocked(phase);
                if(!next.waiting && next.phase%strideTicks==0)
                    next.waiting=blocked((next.phase+strideTicks)%cycleTicks);
            }
            if(!next.waiting && (next.role!=Role::patrol || state.advanceStride(current.phase))) next.phase=phase;
            if(next!=current) store.set(body.handle,next);
        }
        publish();
        return true;
    }
};
} // namespace top::range::infantry
