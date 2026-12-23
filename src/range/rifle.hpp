#pragma once
#include "sight.hpp"

namespace top::range {
struct Round {
    Vec position{},velocity{};
    int ticks{};
    bool operator==(const Round&) const = default;
};

struct Rifle {
    static constexpr int capacity=20, reloadTime=150, lifetime=80, interval=12;
    std::array<Round,7> rounds{};
    static_assert(7*interval>=lifetime);
    Vec impact{};
    int ammo=capacity,reserve=60,cooldown{},loading{},mark{},shots{},impacts{};
    bool operator==(const Rifle&) const = default;

    void hit(Vec at) {
        impact=at;
        mark=90;
        ++impacts;
    }
    void tick(Player& p,Input input,const Sight& geometry) {
        if (input.keys&reset) { *this=Rifle{}; return; }
        if (mark) --mark;
        if (cooldown) --cooldown;
        if (!p.armed) loading=0;
        if (loading && --loading==0) {
            int transfer=std::min(capacity-ammo,reserve);
            ammo+=transfer;
            reserve-=transfer;
        }
        if (p.armed && input.reload && !loading && ammo<capacity && reserve) loading=reloadTime;
        bool ready=p.armed && !loading && !((input.keys&sprint) && length2(p.velocity.x,p.velocity.z)>16);
        float target=ready && input.observing ? 1.f : 0.f;
        p.aim=p.armed ? std::clamp(p.aim+std::clamp(target-p.aim,-.06f,.06f),0.f,1.f) : 0;
        p.kick*=.89f;
        if (p.kick<.00001f) p.kick=0;
        if (ready && input.fire && !cooldown && ammo) {
            Vec dir=p.look(),eye=p.camera();
            Vec rightAxis=p.lateral();
            Vec up{-rightAxis.z*dir.y,rightAxis.z*dir.x-rightAxis.x*dir.z,rightAxis.x*dir.y};
            Vec offset=dir*.72f+rightAxis*(.16f*(1-p.aim))-up*(.07f+.10f*(1-p.aim));
            float length=std::sqrt(length2(offset.x,offset.z)+offset.y*offset.y);
            Vec bore=offset*(1/length);
            // Trace the reach of the weapon before spawning a moving round.
            float obstruction=geometry.trace(eye,bore,length);
            if (obstruction>=0) hit(eye+bore*obstruction);
            else rounds[shots%rounds.size()]={eye+offset,dir*420.f,lifetime};
            p.kick+=.024f-.010f*p.aim;
            ++shots;
            --ammo;
            cooldown=interval;
        }
        for (auto& round:rounds) {
            if (!round.ticks) continue;
            Vec delta=round.velocity*.01f-Vec{0,.0004905f,0};
            round.velocity.y-=.0981f;
            float distance=std::sqrt(length2(delta.x,delta.z)+delta.y*delta.y);
            Vec dir=delta*(1/distance);
            float t=geometry.trace(round.position,dir,distance);
            if (t>=0) {
                hit(round.position+dir*t);
                round.ticks=0;
            } else {
                round.position=round.position+delta;
                --round.ticks;
            }
        }
    }
};

struct Run { Input input; int ticks; Player end; Rifle weapon; };
class Simulation {
    const World& world_;
    const Sight& geometry_;
    Rifle rifle_;
    FixedStep clock_{std::chrono::milliseconds(10),8};
    std::vector<Run> tape_;
    Player player_;
public:
    Simulation(const World& world,const Sight& geometry) : world_(world),geometry_(geometry) { clock_.start(); }
    const Player& player() const { return player_; }
    const Rifle& weapon() const { return rifle_; }
    auto ticks() const { return clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input) {
        return clock_.pump(elapsed,[&](auto) {
            if (!world_.tick(player_,input)) return false;
            rifle_.tick(player_,input,geometry_);
            if (tape_.empty() || tape_.back().input!=input || tape_.back().ticks>=60000)
                tape_.push_back({input,0,{},{}});
            ++tape_.back().ticks;
            tape_.back().end=player_;
            tape_.back().weapon=rifle_;
            input.selectRifle=input.selectOptics=input.fire=input.reload=false;
            input.mx=input.my=0;
            input.keys &= ~(jump|reset);
            return true;
        });
    }
    bool verify() {
        if (!clock_.stop()) return false;
        Player replay;
        Rifle weapon;
        std::int64_t n=0;
        for (const auto& r:tape_) {
            for (int i=0;i<r.ticks;++i) {
                if (!world_.tick(replay,r.input)) return false;
                weapon.tick(replay,r.input,geometry_);
                ++n;
            }
            if (replay!=r.end || weapon!=r.weapon) return false;
        }
        return n==ticks() && replay==player_;
    }
};
} // namespace top::range
