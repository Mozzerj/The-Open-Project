// windows.cpp and range_gl.cpp use this file to coordinate the local session, presentation and sound.
// It uses session.hpp to advance local simulation and expose the state needed by presentation.
#pragma once
#include "session.hpp"
#include "free_camera.hpp"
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
    double simulationMs{};
    Simulation simulation;
    Presentation presentation;

    template<class Resolver>
    LocalClient(Resolver resolve,const World& world,const Sight& sight,const Mesh& mesh,Capture capture=Capture::play)
        : geometry(sight),simulation(world,sight,capture),presentation(resolve,world,sight,mesh) {}

    template<class AudioOutput>
    void frame(std::chrono::nanoseconds elapsed,Input& input,AudioOutput& audio,
               bool muted,int width,int height,bool pip,bool review,InventoryMenu* menu=nullptr,
               FreeCamera* flight=nullptr) {
#ifdef TOP_NETWORK
        if(simulation.network) flight=nullptr;
#endif
        BindingScope scope(simulation.definitions());
        bool detached=flight && flight->active;
        Input neutral;
        if(detached) {
            menu=nullptr;
            review=false;
        }
        auto next=workStats.frame+1;
        workStats={};
        workStats.frame=next;
        auto tick=simulation.ticks();
        auto start=profileStart();
        vehicleStepMs=0;
        if(!simulation.pump(elapsed,detached ? neutral : input))
            throw std::runtime_error("Simulation rejected an input");
        workStats.ticks=int(simulation.ticks()-tick);
        simulationMs=millisecondsSince(start);
        const auto& actors=simulation.actors();
        const auto& listener=simulation.player();
        auto contacts=simulation.contacts();
        sounds.update(audio.mixer,!muted && audio.available(),geometry,listener,
                      weaponSounds(simulation.weapon(),simulation.inventory().fittings()),actors.footPhase(),contacts,simulation.objects(),&actors);
#ifdef TOP_NETWORK
        if(simulation.network) simulation.network->drainReports([&](Vec source){
            if(!muted && audio.available()) audio.mixer.start(Cue::shot,.74f,source,listener);
        });
#endif
        audio.update(listener);
        bool awake=simulation.health().vitals.awake();
        bool browsing=menu && menu->open && awake;
        bool hint=!detached && awake && !review && !listener.observing && listener.aim<.05f && !simulation.weapon().loading;
        auto focus=browsing || hint ? simulation.interactionFocus(browsing) : InteractionFocus{};
        auto& care=simulation.care();
        if(menu) {
            menu->selector.sync(focus.choices,focus.version,care.active());
            menu->selector.advance(std::chrono::duration<float>(elapsed).count());
            menu->canInteract=focus.choices.size>0;
        }
        Player camera=listener;
#ifdef TOP_NETWORK
        if(simulation.network) camera.feet=camera.feet+simulation.network->cameraCorrection();
#endif
        auto truck=simulation.currentVehicle();
        if(truck && listener.seated && truck->seat(Store::player)==0 && truck->external) {
            float extra=truck->spec().halfLength-utility.halfLength;
            Vec delta=listener.gaze()*(-6-3*extra)+Vec{0,2,0};
            auto direction=infantry::unit(delta);
            float limit=geometry.trace(listener.camera(),direction,infantry::length(delta));
            camera.passengerEye=listener.camera()+(limit<0 ? delta : direction*std::max(0.f,limit-.22f));
            camera.pitch-=.25f+.028f*extra;
        }
        if(truck && truck->spec().walkable && listener.seated && input.observing &&
           !(truck->external && truck->seat(Store::player)==0)) {
            int seat=truck->seat(Store::player);
            if(seat>=0 && truck->spec().role(seat)!=Station::gunner) {
                auto mount=truck->spec().seats[seat];
                float side=mount.x>0 ? 1.f : -1.f;
                bool front=seat<2;
                camera.passengerEye=truck->body.pose.point(front ? Vec{side*.50f,1.26f,2.60f}
                                                                  : Vec{side*1.36f,1.08f,mount.z});
                camera.yaw=vehicleYaw(*truck)-(front ? 0.f : side*infantry::pi*.5f)
                           +std::clamp(listener.seatLook,-.56f,.56f);
                camera.pitch=std::clamp(listener.pitch,-.43f,.32f);
            }
        }
        if(detached) camera=flight->advance(camera,input,std::chrono::duration<float>(elapsed).count());
        presentation.draw(camera,width,height,pip,weaponView(simulation.weapon(),simulation.inventory()),simulation.score(),
                          review,actors.view(),!detached && !listener.riding && !listener.seated,contacts,&simulation.inventory(),&simulation.flight(),simulation.objects(),simulation.vehicle(),&simulation.soil(),
                          Lighting{simulation.solarHour()},simulation.otherVehicles());
        if(menu && menu->canInteract && width>0 && height>0)
            presentation.prompt(camera,actors.view(),simulation.inventory(),focus,menu->selector,care);
        if(!detached && !awake && width>0 && height>0) presentation.blackout();
        if(browsing && width>0 && height>0) {
            menu->sync(simulation.inventory(),focus.crate(),
                       simulation.weapon().loading!=0,simulation.lastTransfer(),input.transfer.id!=-1,focus.nearby);
            menu->self.sync(simulation,std::chrono::duration<float>(elapsed).count());
            menu->state.objective=simulation.objective();
            presentation.inventory(menu->state,menu->self,simulation.health(),care);
        }
    }
};
} // namespace top::range
