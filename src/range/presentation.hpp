#pragma once
#include "renderer.hpp"
#include "queries.hpp"
#include "first_person.hpp"
#include "effects.hpp"
#include "loose_view.hpp"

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
    std::size_t bodyVertices{},staticVertices{};
    Inventory lastKit;
    bool hadTracer{};
    Effects effects;
    Renderer renderer;
public:
    template<class Resolver>
    Presentation(Resolver resolve,const World& level,const Sight& sight,const Mesh& mesh)
        : world(level),geometry(sight),renderer(resolve,mesh) {}

    void draw(const Player& p,int width,int height,bool pip=true,WeaponView gun={},
              const Score& score={},bool review=false,infantry::BodyView view={},
              bool showBody=true,ContactView contacts={},
              const Inventory* kit=nullptr,const Projectiles* flight=nullptr) {
        if(width<=0 || height<=0) return;
        bool present=!view.bodies.empty();
        bool changed=present ? view.world!=lastWorld || view.revision!=lastRevision || !bodyVertices :
                               bodyVertices!=0;
        // A stationary pickup should not invalidate a frozen actor buffer.
        static const Inventory emptyKit(true);
        const auto& current=kit ? *kit : emptyKit;
        bool gearChanged=!current.sameGround(lastKit);
        if(changed) {
            actors.clear();
            for(const auto& actor:view.bodies) {
                const auto& model=actor.role==infantry::Role::patrol ? patrol : guard;
                soldierModel(actors,model,actor,current,body.undershirt);
            }
            lastWorld=view.world;
            lastRevision=view.revision;
            bodyVertices=actors.size();
        }
        if(changed || gearChanged) {
            actors.resize(bodyVertices);
            if(kit) groundModels(actors,*kit);
            staticVertices=actors.size();
            lastKit=current;
        }
        actors.resize(staticVertices);
        if(flight) tracerModels(actors,*flight);
        bool tracer=actors.size()>staticVertices;
        if(changed || gearChanged || hadTracer || tracer) ++revision;
        hadTracer=tracer;
        float distance=-1;
        if(p.observing)
            distance=Queries{world,geometry,view}.trace(p.camera(),p.look(),500,.08f).distance;
        local.clear();
        int lower=showBody && !p.observing ? body.build(patrol,world,p,gun.reload,local,gun.showMagazine,gun.fittings,kit) : 0;
        using Vertices=std::span<const infantry::BodyVertex>;
        const EffectFrame empty;
        renderer.draw({p,gun,score,pip,review,float(bearing(p.yaw)),distance,
                       Vertices(actors),local,revision,lower,
                       contacts.stream ? effects.update(contacts,&world.terrain) : empty},width,height);
    }
    void prompt(const Player& player,infantry::BodyView actors,const Inventory& kit,
                const InteractionFocus& focus,const Selector& selector,const Care& care) {
        auto anchor=interactionAnchor(focus,player,kit,{world,geometry,actors},selector.action());
        float progress=care.active() ? 1.f-float(care.remaining)/care.duration : -1.f;
        renderer.prompt(promptFor(selector,care,anchor.source),anchor.point,selector.slide,progress);
    }
    void inventory(const PanelState& state) { renderer.inventory(state); }
    auto omittedLightFrames() const { return renderer.omittedLightFrames(); }
    auto capture(int width,int height) { return renderer.capture(width,height); }
};
} // namespace top::range
