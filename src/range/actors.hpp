#pragma once
#include "world.hpp"
#include "soldier.hpp"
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

class Actors {
    using Store=Entities<Soldier>;
    Store store{roster.size()};
    std::array<Body,roster.size()> published{},scratch{};
    std::uint64_t revision{};
    // A supplied pool belongs to the host and must outlive this session.
    // The normal two-character scene runs inline.
    Batch* workers;
    std::size_t count;

    void publish() {
        if(store.dirty().empty()) return;
        auto derive=[](const Store::Row& row,Body& body) {
            const auto& s=row.value;
            body={row.handle,s.role,s.kit,s.pose(),s.hull(),s.host,s.subject};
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
        // Remove the whole cast in reverse order, then rebuild in placement order.
        while(!store.rows().empty()) store.erase(store.rows().back().handle);
        for(std::size_t i=0;i<count;++i) {
            auto placement=roster[i];
            if(i==2) publish(); // the mobile pair fits the existing two-task pool
            int host=RangeStock::host(int(i));
            if(!store.create(placement.id,Soldier{placement.role,Kit::read(inventory,host),host,placement.subject}))
                throw std::runtime_error("Invalid actor placement");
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
    int footPhase() const { return active ? get(patrolId).phase : -1; }
    BodyView view() const {
        if(!active) return {};
        return {std::span<const Body>(published).first(count),published.front().handle.world,revision};
    }
    ActorSnapshot snapshot() const {
        ActorSnapshot result{{},active,frozen,pending};
        for(std::size_t i=0;i<count;++i) result.soldiers[i]=get(roster[i].id);
        return result;
    }
    bool operator==(const Actors& other) const { return snapshot()==other.snapshot(); }

    // Validate the generation before applying a hit. Publish before the next
    // projectile can query this body, even within the same simulation tick.
    PersistentId record(Contact hit,Vec point,Vec velocity) {
        auto row=store.get(hit.target);
        if(!active || !hit || !row) return 0;
        auto id=row->id;
        if(row->value.subject==Subject::dead) return id;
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
            if(!next.waiting) next.phase=phase;
            if(next!=current) store.set(body.handle,next);
        }
        publish();
        return true;
    }
};
} // namespace top::range::infantry
