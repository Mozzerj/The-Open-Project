#pragma once
#include "session.hpp"
#include "presentation.hpp"
#include "audio_events.hpp"
#include "weapon_view.hpp"

namespace top::range {
// One local client per session. Both event readers live exactly as long
// as the simulation whose contact stream they consume.
class LocalClient {
    const Sight& geometry;
    RangeAudio sounds;
public:
    Simulation simulation;
    Presentation presentation;

    template<class Resolver>
    LocalClient(Resolver resolve,const World& world,const Sight& sight,const Mesh& mesh)
        : geometry(sight),simulation(world,sight),presentation(resolve,world,sight,mesh) {}

    template<class AudioOutput>
    void frame(std::chrono::nanoseconds elapsed,Input& input,AudioOutput& audio,
               bool muted,int width,int height,bool pip,bool review,InventoryMenu* menu=nullptr) {
        if(!simulation.pump(elapsed,input))
            throw std::runtime_error("Simulation rejected an input");
        const auto& actors=simulation.actors();
        const auto& listener=simulation.player();
        auto contacts=simulation.contacts();
        sounds.update(audio.mixer,!muted && audio.available(),geometry,listener,
                      weaponSounds(simulation.weapon(),simulation.inventory().fittings()),actors.footPhase(),contacts);
        audio.update(listener);
        bool browsing=menu && menu->open;
        bool hint=!review && !listener.observing && listener.aim<.05f && !simulation.weapon().loading;
        Nearby nearby;
        bool crate=false;
        if(browsing || hint) {
            nearby=simulation.nearby();
            crate=simulation.crateInReach();
        }
        hint=hint && !browsing && (crate || nearby.hasSource() || !nearby.ids.empty());
        if(menu) menu->canInteract=hint;
        presentation.draw(listener,width,height,pip,weaponView(simulation.weapon(),simulation.inventory()),simulation.score(),
                          review,actors.view(),true,contacts,&simulation.inventory(),&simulation.flight(),hint);
        if(menu && menu->open && width>0 && height>0) {
            menu->sync(simulation.inventory(),crate,
                       simulation.weapon().loading!=0,simulation.lastTransfer(),input.transfer.id!=-1,nearby);
            presentation.inventory(menu->state);
        }
    }
};
} // namespace top::range
