#pragma once
#include "renderer.hpp"
#include "queries.hpp"
#include "first_person.hpp"
#include "effects.hpp"

namespace top::range {
// A single owner prepares all view-independent work before either GL pass.
class Presentation {
    const World& world;
    const Sight& geometry;
    infantry::Model patrol{true},guard{false};
    infantry::FirstPerson body{patrol};
    std::uint64_t lastWorld{},lastRevision{};
    std::vector<infantry::BodyVertex> actors,local;
    std::uint64_t revision{};
    Effects effects;
    Renderer renderer;
public:
    template<class Resolver>
    Presentation(Resolver resolve,const World& level,const Sight& sight,const Mesh& mesh)
        : world(level),geometry(sight),renderer(resolve,mesh) {}

    void draw(const Player& p,int width,int height,bool pip=true,WeaponView gun={},
              const Score& score={},bool review=false,infantry::BodyView view={},
              bool showBody=true,ContactView contacts={}) {
        if(width<=0 || height<=0) return;
        bool present=!view.bodies.empty();
        if(present && (view.world!=lastWorld || view.revision!=lastRevision)) {
            actors.clear();
            for(const auto& actor:view.bodies) {
                const auto& model=actor.role==infantry::Role::patrol ? patrol : guard;
                model.skin(actor.joints,actors);
            }
            lastWorld=view.world;
            lastRevision=view.revision;
            ++revision;
        }
        float distance=-1;
        if(p.observing)
            distance=Queries{world,geometry,view}.trace(p.camera(),p.look(),500,.08f).distance;
        local.clear();
        int lower=showBody && !p.observing ? body.build(patrol,world,p,gun.reload,local,gun.showMagazine,gun.fittings) : 0;
        using Vertices=std::span<const infantry::BodyVertex>;
        const EffectFrame empty;
        renderer.draw({p,gun,score,pip,review,float(bearing(p.yaw)),distance,
                       present ? Vertices(actors) : Vertices{},local,revision,lower,
                       contacts.stream ? effects.update(contacts,&world.terrain) : empty},width,height);
    }
    void inventory(const PanelState& state) { renderer.inventory(state); }
    auto omittedLightFrames() const { return renderer.omittedLightFrames(); }
    auto capture(int width,int height) { return renderer.capture(width,height); }
};
} // namespace top::range
