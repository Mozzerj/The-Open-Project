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
               bool muted,int width,int height,bool pip,bool review) {
        if(!simulation.pump(elapsed,input))
            throw std::runtime_error("Simulation rejected an input");
        const auto& actors=simulation.actors();
        const auto& listener=simulation.player();
        auto contacts=simulation.contacts();
        sounds.update(audio.mixer,!muted && audio.available(),geometry,listener,
                      weaponSounds(simulation.weapon()),actors.footPhase(),contacts);
        audio.update(listener);
        presentation.draw(listener,width,height,pip,weaponView(simulation.weapon()),simulation.score(),
                          review,actors.view(),true,contacts);
    }
};
} // namespace top::range
