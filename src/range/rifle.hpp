#pragma once
#include "player.hpp"
#include <cstdint>
#include <optional>

namespace top::range {
struct Discharge { Vec position,velocity; };

struct Rifle {
    static constexpr int capacity=20, reloadTime=150, interval=12;
    bool blocked{};
    int emptyClicks{};
    int ammo=capacity,reserve=60,cooldown{},loading{},shots{};
    bool operator==(const Rifle&) const = default;

    template<class Clearance>
    std::optional<Discharge> tick(Player& p,Input input,const Clearance& queries) {
        if (cooldown) --cooldown;
        if (!p.armed) loading=0;
        if (loading && --loading==0) {
            int transfer=std::min(capacity-ammo,reserve);
            ammo+=transfer;
            reserve-=transfer;
        }
        if (p.armed && input.reload && !loading && ammo<capacity && reserve) loading=reloadTime;
        bool sprinting=(input.keys&sprint) && length2(p.velocity.x,p.velocity.z)>16;
        bool ready=p.armed && !loading && !sprinting;
        float target=ready && input.observing ? 1.f : 0.f;
        p.aim=p.armed ? std::clamp(p.aim+std::clamp(target-p.aim,-.06f,.06f),0.f,1.f) : 0;
        p.kick*=.89f;
        if (p.kick<.00001f) p.kick=0;
        Vec dir=p.look(),eye=p.camera(),rightAxis=p.viewRight();
        Vec up=p.viewUp();
        Vec offset=dir*.72f+rightAxis*(.16f*(1-p.aim))-up*(.07f+.10f*(1-p.aim));
        // A little extra clearance on release prevents boundary chatter.
        blocked=p.armed && queries.obstructed(eye,dir,offset,blocked ? .08f : .02f);
        float low=blocked || sprinting ? 1.f : 0.f;
        p.lowered=p.armed ? p.lowered+std::clamp(low-p.lowered,-.07f,.12f) : 0;
        bool trigger=ready && !blocked && p.lowered==0 && input.fire && !cooldown;
        if (trigger && !ammo) ++emptyClicks;
        if (trigger && ammo) {
            p.kick+=.024f-.010f*p.aim;
            ++shots;
            --ammo;
            cooldown=interval;
            return Discharge{eye+offset,dir*420.f};
        }
        return std::nullopt;
    }
};
} // namespace top::range
