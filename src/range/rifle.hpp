#pragma once
#include "soldier.hpp"
#include "effects.hpp"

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
    bool blocked{};
    int emptyClicks{};
    int flashTicks() const { return std::max(0,cooldown-interval+4); }
    int ammo=capacity,reserve=60,cooldown{},loading{},shots{},impacts{};
    bool operator==(const Rifle&) const = default;

    // Probe the requested pose even while the rendered weapon is down.
    // Otherwise lowering clears the obstruction and raises it again each tick.
    static bool obstructed(const World& world,const Sight& geometry,Vec eye,
                           Vec dir,Vec offset,float margin,const infantry::Depot* depot=nullptr) {
        float length=std::sqrt(length2(offset.x,offset.z)+offset.y*offset.y);
        if (geometry.trace(eye,offset*(1/length),length+margin)>=0) return true;
        // The receiver and barrel run parallel to the view, offset from
        // the eye. Give this segment width, including at the edge of cover.
        Vec start=eye+offset-dir*.60f;
        constexpr Vec pad{.04f,.04f,.04f};
        for (const auto& box:world.solids)
            if (boxEntry({box.lo-pad,box.hi+pad},start,dir,.60f+margin)>=0) return true;
        if(depot && (depot->trace(eye,offset*(1/length),length+margin).index>=0 ||
                     depot->trace(start,dir,.60f+margin).index>=0)) return true;
        return geometry.trace(start,dir,.60f+margin)>=0;
    }
    void tick(Player& p,Input input,const World& world,const Sight& geometry,Score* score=nullptr,infantry::Depot* depot=nullptr,Effects* events=nullptr) {
        if (input.keys&reset) {
            *this=Rifle{};
            if (score) *score=Score{};
            return;
        }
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
        blocked=p.armed && obstructed(world,geometry,eye,dir,offset,blocked ? .08f : .02f,depot);
        float low=blocked || sprinting ? 1.f : 0.f;
        p.lowered=p.armed ? p.lowered+std::clamp(low-p.lowered,-.07f,.12f) : 0;
        bool trigger=ready && !blocked && p.lowered==0 && input.fire && !cooldown;
        if (trigger && !ammo) ++emptyClicks;
        if (trigger && ammo) {
            rounds[shots%rounds.size()]={eye+offset,dir*420.f,lifetime};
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
            int material=0;
            float t=geometry.trace(round.position,dir,distance,0,&material);
            // Resolve one nearest contact. A nearer wall or panel wins ties.
            auto body=depot ? depot->trace(round.position,dir,distance) : infantry::Contact{};
            if(body.index>=0 && (t<0 || body.distance<t)) {
                auto& unit=depot->units[body.index];
                Vec at=round.position+dir*body.distance;
                unit.record(body,at,round.velocity);
                if(events) events->add(at,Effect::body,unit.id);
                ++impacts;
                round.ticks=0;
            } else if (t>=0) {
                Vec at=round.position+dir*t;
                if(events) events->add(at,(material==8 || material==steelPlate) ? Effect::steel :
                                      material==blastPlate ? Effect::blast : Effect::dust);
                if (material==8 && score) score->record(at);
                ++impacts;
                round.ticks=0;
            } else {
                round.position=round.position+delta;
                --round.ticks;
            }
        }
    }
};

struct Run { Input input; int ticks; Player end; Rifle weapon; infantry::Depot depot; };
class Simulation {
    const World& world_;
    const Sight& geometry_;
    Rifle rifle_;
    Score score_;
    Effects effects_;
    FixedStep clock_{std::chrono::milliseconds(10),8};
    std::vector<Run> tape_;
    Player player_;
    infantry::Depot depot_;
    bool advance(Player& p,Rifle& weapon,Score& score,infantry::Depot& depot,Effects& events,Input in) const {
        if(!depot.tick(world_,p,in)) return false;
        if(in.keys&reset) events={};
        else ++events.tick;
        weapon.tick(p,in,world_,geometry_,&score,&depot,&events);
        return true;
    }
public:
    Simulation(const World& world,const Sight& geometry) : world_(world),geometry_(geometry) { clock_.start(); }
    const Player& player() const { return player_; }
    const infantry::Depot& depot() const { return depot_; }
    const Rifle& weapon() const { return rifle_; }
    const Effects& effects() const { return effects_; }
    const Score& score() const { return score_; }
    auto ticks() const { return clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input) {
        return clock_.pump(elapsed,[&](auto) {
            if (!advance(player_,rifle_,score_,depot_,effects_,input)) return false;
            if (tape_.empty() || tape_.back().input!=input || tape_.back().ticks>=60000)
                tape_.push_back({input,0,{},{},{}});
            ++tape_.back().ticks;
            tape_.back().end=player_;
            tape_.back().weapon=rifle_;
            tape_.back().depot=depot_;
            input.toggleFreeze=input.toggleInfantry=false;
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
        Score replayScore;
        Effects replayEffects;
        infantry::Depot replayDepot;
        std::int64_t n=0;
        for (const auto& r:tape_) {
            for (int i=0;i<r.ticks;++i) {
                if (!advance(replay,weapon,replayScore,replayDepot,replayEffects,r.input)) return false;
                ++n;
            }
            if (replay!=r.end || weapon!=r.weapon || replayDepot!=r.depot) return false;
        }
        return n==ticks() && replay==player_ && replayScore==score_ && replayDepot==depot_ && replayEffects==effects_;
    }
};
} // namespace top::range
