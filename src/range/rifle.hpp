// content.hpp and simulation.hpp use this file to sequence magazine handoffs, clearance checks and discharge.
// It uses player.hpp to collect character commands and equipment-dependent movement state.
#pragma once
#include "player.hpp"
#include <cstdint>
#include <optional>

namespace top::range {
struct Discharge { Vec position,velocity; Ammo ammo; unsigned profile{}; };

struct Rifle {
    static constexpr int minimumInterval=12;
    int reloadTime=installed ? itemDefaults()[int(Item::rifle)].reload : 150;
    int interval=installed ? itemDefaults()[int(Item::rifle)].interval : minimumInterval;
    // Remaining ticks at the two hand-offs in the existing low reload.
    int removeAt=reloadTime*74/100, resumeAt=reloadTime/2, insertAt=reloadTime*26/100;
    int duration=reloadTime,spacing=interval;
    int removal() const {return duration*74/100;}
    int fetching{},incoming=Inventory::none;
    int removals{},insertions{};
    bool discard{},halfStep{};
    bool startReload(const Inventory& kit,int id,bool drop=false) {
        if(loading || !kit.hasRifle() || !kit.compatible(id) ||
           !kit.stowed(kit.where(id)) || !kit.rounds(id)) return false;
        if(!drop && kit.seated()!=Inventory::none && kit.returnSlot()==Store::none) return false;
        halfStep=false;
        discard=drop && kit.seated()!=Inventory::none;
        incoming=id;
        fetching=kit.access(kit.where(id));
        duration=kit.info(kit.primary()).reload;
        loading=kit.seated()==Inventory::none ? duration/2 : duration;
        return true;
    }
    int ammo(const Inventory& kit) const { return kit.loaded()+int(kit.chamber()!=0); }
    bool blocked{};
    int emptyClicks{};
    int cooldown{},loading{},shots{};
    bool operator==(const Rifle&) const = default;

    template<class Clearance>
    std::optional<Discharge> tick(Player& p,Input input,Inventory& kit,const Clearance& queries,std::optional<Vec> dropPoint={},bool handling=false) {
        if (cooldown) --cooldown;
        auto& limits=p.physical;
        if (!p.armed || p.pulling() || !kit.hasRifle() || !limits.hands() || (loading && !limits.canReload(p.supported))) {
            discard=false;
            loading=fetching=0;
            incoming=Inventory::none;
        } else if (loading && limits.hands()==1 && (halfStep=!halfStep)) {
            // Both hand-offs still occur once, at the same pose fractions.
        } else if (loading==duration/2 && fetching) --fetching;
        else if (loading) {
            --loading;
            if (loading==removal()) {
                if(!kit.removeMagazine(discard ? dropPoint : std::nullopt)) {
                    loading=fetching=0;
                    incoming=Inventory::none;
                    discard=false;
                    return std::nullopt;
                }
                discard=false;
                ++removals;
            }
            if (loading==duration*26/100) {
                if(!kit.insertMagazine(incoming)) {
                    loading=0;
                    incoming=Inventory::none;
                    return std::nullopt;
                }
                incoming=Inventory::none;
                ++insertions;
            }
        } else if(input.reload && limits.canReload(p.supported)) startReload(kit,kit.replacement(),(input.keys&sprint)!=0);
        bool sprinting=(input.keys&sprint) && length2(p.velocity.x,p.velocity.z)>16;
        bool ready=limits.hands() && !p.pulling() && !handling && p.armed && kit.hasRifle() && !loading && !sprinting;
        float target=ready && input.observing ? 1.f : 0.f;
        p.aim=p.armed ? std::clamp(p.aim+std::clamp(target-p.aim,-.06f,.06f),0.f,1.f) : 0;
        p.kick*=.89f;
        if (p.kick<.00001f) p.kick=0;
        Vec dir=p.look(),eye=p.camera(),rightAxis=p.viewRight();
        Vec up=p.viewUp();
        float sway=limits.sway(p.supported);
        if(sway!=0) dir=dir*std::cos(sway)-up*std::sin(sway);
        auto parts=kit.fittings();
        Vec offset=dir*parts.muzzle()+rightAxis*(p.shoulderSide()*.16f*(1-p.aim))-up*(.07f+.10f*(1-p.aim));
        // A little extra clearance on release prevents boundary chatter.
        blocked=p.armed && queries.obstructed(eye,dir,offset,blocked ? .08f : .02f);
        float low=handling || blocked || sprinting ? 1.f : 0.f;
        p.lowered=p.armed ? p.lowered+std::clamp(low-p.lowered,-.07f,.12f) : 0;
        bool trigger=ready && !blocked && p.lowered==0 && input.fire && !cooldown;
        if (trigger && !kit.chamber()) ++emptyClicks;
        if (trigger && kit.chamber()) {
            const auto& weapon=kit.info(kit.primary());
            p.kick+=weapon.recoilScale*(.024f-.010f*p.aim)*kit.recoil(kit.primary(),limits.hands()==2)
                    *(1+limits.instability(p.supported));
            auto ammo=kit.appearance(kit.chamber());
            auto token=kit.chamber();
            auto profile=kit.profile(token);
            float speed=profile?profile->speed:weapon.speed[int(ammo)];
            ++shots;
            kit.cycle();
            cooldown=spacing=weapon.interval;
            return Discharge{eye+offset,dir*speed,ammo,token>>16};
        }
        return std::nullopt;
    }
};
} // namespace top::range
