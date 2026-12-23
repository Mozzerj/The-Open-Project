#pragma once
#include "renderer.hpp"
#include "scene.hpp"
#include "queries.hpp"
#include "first_person.hpp"
#include "weapon_view.hpp"
#include "effects.hpp"

namespace top::range {
// A single owner prepares all view-independent work before either GL pass.
class Presentation {
    const World& world;
    const Sight& geometry;
    infantry::Model patrol{true},guard{false};
    infantry::FirstPerson body{patrol};
    infantry::Depot lastPose{};
    std::vector<infantry::BodyVertex> actors,local;
    std::uint64_t revision{};
    Effects effects;
    Renderer renderer;
public:
    template<class Resolver>
    Presentation(Resolver resolve,const Scene& scene)
        : world(scene.world),geometry(scene.collision),renderer(resolve,scene.mesh) {}

    void draw(const Player& p,int width,int height,bool pip=true,const Rifle& weapon={},
              const Score& score={},bool review=false,const infantry::Depot* depot=nullptr,
              bool showBody=true,const Contacts* contacts=nullptr) {
        if(width<=0 || height<=0) return;
        bool present=depot && depot->active;
        if(present && (!revision || *depot!=lastPose)) {
            actors.clear();
            patrol.skin(depot->units[0].pose(),actors);
            guard.skin(depot->units[1].pose(),actors);
            lastPose=*depot;
            ++revision;
        }
        float distance=-1;
        if(p.observing)
            distance=Queries{world,geometry,depot}.trace(p.camera(),p.look(),500,.08f).distance;
        auto gun=weaponView(weapon);
        local.clear();
        int lower=showBody && !p.observing ? body.build(patrol,world,p,gun.reload,local) : 0;
        using Vertices=std::span<const infantry::BodyVertex>;
        const EffectFrame empty;
        renderer.draw({p,gun,score,pip,review,float(bearing(p.yaw)),distance,
                       present ? Vertices(actors) : Vertices{},local,revision,lower,
                       contacts ? effects.update(*contacts) : empty},width,height);
    }
    auto omittedLightFrames() const { return renderer.omittedLightFrames(); }
    auto capture(int width,int height) { return renderer.capture(width,height); }
};
} // namespace top::range
