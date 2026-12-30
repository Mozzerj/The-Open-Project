// loose_view.hpp and simulation.hpp use this file to advance shots and report their earliest contacts.
// It uses queries.hpp to compare terrain, body, vehicle and object intersections.
#pragma once
#include "queries.hpp"
#include "session_assets.hpp"
#include <array>
#include <stdexcept>

namespace top::range {
// Existing local shots must clear their own shooter. Only an explicitly
// incoming path can hit the player.
enum class RoundSource : std::uint8_t { player,incoming };
struct Round {
    Vec position{},velocity{};
    int ticks{};
    Ammo ammo=Ammo::ball;
    RoundSource source=RoundSource::player;
    unsigned profile{},contacts{};
    bool operator==(const Round&) const = default;
};

// Presentation-only segment. Never pass it to collision or use it to spawn a bullet.
struct Streak {
    Vec tip,segment;
    unsigned profile{};
    float fade{};
};
struct Projectiles {
    static constexpr int lifetime=80;
    // Keep the usual slots stable. Reuse expired slots before growing on a burst.
    std::vector<Round> rounds=std::vector<Round>(7);
    std::size_t next{};
    bool operator==(const Projectiles&) const = default;

    static const RoundProfile* definition(unsigned id){
        if(!id || !installed || !installed->stock || id>installed->stock->rounds.size())return nullptr;
        return &installed->stock->rounds[id-1];
    }
    void launch(Vec position,Vec velocity,Ammo ammo=Ammo::ball,RoundSource source=RoundSource::player,unsigned profile=0) {
        if(rounds[next].ticks) {
            auto free=std::find_if(rounds.begin(),rounds.end(),[](const Round& r){return !r.ticks;});
            next=size_t(free-rounds.begin());
            if(free==rounds.end()) rounds.emplace_back();
        }
        auto q=definition(profile);
        rounds[next]={position,velocity,q?q->life:lifetime,ammo,source,profile};
        next=(next+1)%rounds.size();
    }
    template<class Emit> void streaks(Emit emit) const {
        for(auto& r:rounds) if(r.ticks && r.ammo==Ammo::tracer) {
            const auto& e=assets().emitters.round(r.profile);
            auto q=definition(r.profile);
            int elapsed=(q?q->life:lifetime)-r.ticks-e.delay;
            if(!e.enabled || elapsed<0 || elapsed>=e.duration) continue;
            float shutter=std::min(e.shutter,elapsed*.01f);
            Vec segment=r.velocity*shutter+Vec{0,4.905f*shutter*shutter,0};
            emit(Streak{r.position,segment,r.profile,saturate((e.duration-elapsed)*8.f/e.duration)});
        }
    }
    // Thin solid props use the actual exit face. Unknown thickness stops a shot.
    static bool continues(Round& r,const RoundProfile& q,const Queries& scene,const Hit& hit,Vec point,Vec dir){
        if(hit.body || hit.vehiclePart!=-1 || r.contacts>=unsigned(q.contacts))return false;
        auto n=hit.normal;
        float depth=0,resistance=0;
        bool hard=hit.surface==Surface::steel;
        if(hit.object>=0){
            auto& o=scene.objects[hit.object];
            auto skin=o.skin==Skin::automatic?Skin::wood:o.skin;
            resistance=q.resistance[int(skin)];
            hard=skin==Skin::steel || skin==Skin::concrete || skin==Skin::rock;
            auto f=o.frame();
            Vec local=o.local(point);
            float closestGap=1e9f;
            depth=1e9f;
            auto slab=[&](float x,float h,Vec axis){
                float d=infantry::dot(dir,axis);
                if(std::abs(d)<1e-6f)return;
                float gap=std::abs(x+std::copysign(h,d));
                if(gap<closestGap){closestGap=gap;n=d>0?axis*(-1):axis;}
                depth=std::min(depth,(std::copysign(h,d)-x)/d);
            };
            slab(local.x,o.half.x,f.x);slab(local.y,o.half.y,f.y);slab(local.z,o.half.z,f.z);
        }
        ++r.contacts;
        float incidence=-infantry::dot(n,dir);
        float speed=infantry::length(r.velocity);
        float energy=.0005f*q.projectileGrams/q.pellets*speed*speed;
        if(hard && incidence>0 && incidence<q.graze && speed*q.retention>1){
            r.velocity=(dir+n*(2*incidence))*(speed*q.retention);
            r.position=point+n*.001f;
        }else if(depth>0 && resistance>0 && energy>depth*resistance){
            r.velocity=r.velocity*std::sqrt(1-depth*resistance/energy);
            r.position=point+dir*(depth+.001f);
        }else return false;
        return true;
    }
    template<class Resolve,class Intercept>
    void tick(const Queries& queries,Resolve resolve,Intercept intercept,int shooter=0,sim::SimulationBatches* providers=nullptr) {
        bool custom=providers && providers->trajectoryVM;
        size_t row=0;
        if(custom){
            auto& batch=providers->projectiles;
            batch.clear();
            for(auto& round:rounds)if(round.ticks){
                auto q=definition(round.profile);
                auto wind=q?assets().wind*q->wind:Vec{};
                auto v=round.velocity;
                batch.push_back({v.x,v.y,v.z,wind.x,wind.y,wind.z,q?q->drag:0.f,0});
            }
            if(!batch.empty())providers->integrate();
        }
        for (auto& round:rounds) {
            if (!round.ticks) continue;
            auto q=definition(round.profile);
            Vec before=round.velocity;
            if(custom){
                auto& v=providers->projectiles[row++];
                round.velocity={float(v[0]),float(v[1]),float(v[2])};
            }else if(q && q->drag){
                Vec relative=before-assets().wind*q->wind;
                float drag=q->drag*.01f*infantry::length(relative);
                auto dragLaw=responseCurve(sim::drag);
                round.velocity=before-relative*(dragLaw?(*dragLaw)(drag):drag/(1+drag));
            }
            if(!custom)round.velocity.y-=.0981f;
            Vec delta=(before+round.velocity)*.005f;
            auto impact=[&]{return q?round.velocity*std::sqrt(q->projectileGrams/(12.f*q->pellets)):round.velocity;};
            float distance=std::sqrt(length2(delta.x,delta.z)+delta.y*delta.y);
            if(distance<1e-7f){--round.ticks;continue;}
            Vec dir=delta*(1/distance);
            auto hit=queries.trace(round.position,dir,distance,0,shooter,true);
            if(round.source==RoundSource::incoming && intercept(round.position,impact(),dir,hit.distance<0 ? distance : hit.distance)) {
                round.ticks=0;
            } else if(hit.distance>=0) {
                auto point=round.position+dir*hit.distance;
                resolve(hit,point,impact(),dir);
                if(q && continues(round,*q,queries,hit,point,dir))--round.ticks;
                else round.ticks=0;
            } else {
                round.position=round.position+delta;
                --round.ticks;
            }
        }
    }
};
} // namespace top::range
