#pragma once
#include "player.hpp"
#include <cstdint>
#include <optional>

namespace top::range {
struct Discharge { Vec position,velocity; Ammo ammo; };

struct Rifle {
    static constexpr int reloadTime=150, interval=12;
    // Remaining ticks at the two hand-offs in the existing low reload.
    static constexpr int removeAt=111, resumeAt=75, insertAt=39;
    std::uint8_t chambered=20;
    int fetching{},incoming=Inventory::none;
    int removals{},insertions{};
    bool discard{};
    bool startReload(const Inventory& kit,int id,bool drop=false) {
        if(loading || !kit.hasRifle() || id<0 || id>=int(kit.rounds.size()) ||
           !kit.stowed(kit.location[id]) || !kit.rounds[id]) return false;
        if(!drop && kit.seated()!=Inventory::none && kit.returnSlot()==Store::none) return false;
        discard=drop && kit.seated()!=Inventory::none;
        incoming=id;
        fetching=Inventory::access(kit.location[id]);
        loading=kit.seated()==Inventory::none ? resumeAt : reloadTime;
        return true;
    }
    int ammo(const Inventory& kit) const { return kit.loaded()+int(chambered!=0); }
    bool blocked{};
    int emptyClicks{};
    int cooldown{},loading{},shots{};
    bool operator==(const Rifle&) const = default;

    template<class Clearance>
    std::optional<Discharge> tick(Player& p,Input input,Inventory& kit,const Clearance& queries,std::optional<Vec> dropPoint={}) {
        if (cooldown) --cooldown;
        if (!p.armed || !kit.hasRifle()) {
            discard=false;
            loading=fetching=0;
            incoming=Inventory::none;
        } else if (loading==resumeAt && fetching) --fetching;
        else if (loading) {
            --loading;
            if (loading==removeAt) {
                int old=kit.seated();
                if(discard && dropPoint) {
                    kit.location[old]=Store::ground;
                    kit.ground[old]=*dropPoint;
                } else {
                    auto slot=kit.returnSlot();
                    if(slot==Store::none) {
                        loading=fetching=0;
                        incoming=Inventory::none;
                        discard=false;
                        return std::nullopt;
                    }
                    kit.location[old]=slot;
                }
                discard=false;
                ++removals;
            }
            if (loading==insertAt) {
                kit.location[incoming]=Store::well;
                incoming=Inventory::none;
                if (!chambered) chambered=kit.feed();
                ++insertions;
            }
        } else if(input.reload) startReload(kit,kit.replacement(),(input.keys&sprint)!=0);
        bool sprinting=(input.keys&sprint) && length2(p.velocity.x,p.velocity.z)>16;
        bool ready=p.armed && kit.hasRifle() && !loading && !sprinting;
        float target=ready && input.observing ? 1.f : 0.f;
        p.aim=p.armed ? std::clamp(p.aim+std::clamp(target-p.aim,-.06f,.06f),0.f,1.f) : 0;
        p.kick*=.89f;
        if (p.kick<.00001f) p.kick=0;
        Vec dir=p.look(),eye=p.camera(),rightAxis=p.viewRight();
        Vec up=p.viewUp();
        auto parts=kit.fittings();
        Vec offset=dir*parts.muzzle()+rightAxis*(.16f*(1-p.aim))-up*(.07f+.10f*(1-p.aim));
        // A little extra clearance on release prevents boundary chatter.
        blocked=p.armed && queries.obstructed(eye,dir,offset,blocked ? .08f : .02f);
        float low=blocked || sprinting ? 1.f : 0.f;
        p.lowered=p.armed ? p.lowered+std::clamp(low-p.lowered,-.07f,.12f) : 0;
        bool trigger=ready && !blocked && p.lowered==0 && input.fire && !cooldown;
        if (trigger && !chambered) ++emptyClicks;
        if (trigger && chambered) {
            p.kick+=(.024f-.010f*p.aim)*(parts.brake ? .78f : 1.f)*(parts.grip ? .88f : 1.f);
            auto ammo=ammoType(chambered);
            ++shots;
            chambered=kit.feed();
            cooldown=interval;
            return Discharge{eye+offset,dir*420.f,ammo};
        }
        return std::nullopt;
    }
};
} // namespace top::range
