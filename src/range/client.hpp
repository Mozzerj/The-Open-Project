// windows.cpp and range_gl.cpp use this file to coordinate the local session, presentation and sound.
// It uses session.hpp to advance local simulation and expose the state needed by presentation.
#pragma once
#include "session.hpp"
#include <sstream>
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
    std::vector<infantry::Body> display;
    std::optional<PanelState> board;
    uint64_t boardVersion=0;
    bool boardOpen=false;
    std::optional<Meter> caption;
    std::string captionText;
public:
    bool showScores=false;
    double simulationMs{};
    Simulation simulation;
    Presentation presentation;

    template<class Resolver>
    LocalClient(Resolver resolve,const World& world,const Sight& sight,const Mesh& mesh,Capture capture=Capture::play)
        : geometry(sight),simulation(world,sight,capture),presentation(resolve,world,sight,mesh) {}

    // The status and diagnostic meters share one panel and GPU texture.
    // Windows selects a single owner per frame. Only redraw changed text.
    void missionStatus() {
        if(simulation.observingMission() && !simulation.objective().empty()) {
            if(!caption || captionText!=simulation.objective()) {
                if(!caption) caption.emplace().revision=1u<<31;
                captionText=simulation.objective();
                std::vector<std::string> lines;
                std::istringstream source(captionText);
                for(std::string row;lines.size()<6 && std::getline(source,row);) lines.push_back(row);
                caption->update(lines);
            }
            presentation.meter(*caption);
        }
    }
    template<class AudioOutput>
    void frame(std::chrono::nanoseconds elapsed,Input& input,AudioOutput& audio,
               bool muted,int width,int height,bool pip,bool review,InventoryMenu* menu=nullptr,
               FreeCamera* flight=nullptr) {
#ifdef TOP_NETWORK
        if(simulation.network) flight=nullptr;
#endif
        BindingScope scope(simulation.definitions());
        bool observer=simulation.observingMission();
        bool detached=observer || (flight && flight->active);
        Input neutral;
        if(observer) {
            // Leave the restart edge in the real input until a tick consumes it.
            auto restart=input.keys&reset;
            input={};
            input.keys=restart;
        }
        if(detached) {
            menu=nullptr;
            review=false;
        }
        auto next=workStats.frame+1;
        resetWorkStats();
        workStats.frame=next;
        auto tick=simulation.ticks();
        auto start=profileStart();
        vehicleStepMs=0;
        if(!simulation.pump(elapsed,detached && !observer ? neutral : input))
            throw std::runtime_error("Simulation rejected an input");
        workStats.ticks=int(simulation.ticks()-tick);
        simulationMs=millisecondsSince(start);
#ifdef TOP_NETWORK
        if(simulation.network && simulation.network->waiting()) return;
#endif
        const auto& actors=simulation.actors();
        auto camera=observer ? simulation.observerView() : simulation.player();
        const auto& listener=observer ? camera : simulation.player();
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
#ifdef TOP_NETWORK
        if(simulation.network) camera.feet=camera.feet+simulation.network->cameraCorrection();
#endif
        auto truck=simulation.currentVehicle();
        if(truck) stationView(camera,listener,truck,Store::player,input.observing,geometry);
        if(flight && flight->active) camera=flight->advance(camera,input,std::chrono::duration<float>(elapsed).count());
        auto visible=actors.view();
        auto& match=simulation.match();
        if(!match.fallen.empty()){
            display.assign(visible.bodies.begin(),visible.bodies.end());
            for(auto& f:match.fallen){
                display.push_back(f.body);
                display.back().host=f.owner;
            }
            visible.bodies=display;
            visible.revision+=match.revision;
        }
        presentation.draw(camera,width,height,pip,weaponView(simulation.weapon(),simulation.inventory()),simulation.score(),
                          review,visible,!detached && !listener.riding && !listener.seated,contacts,&simulation.inventory(),&simulation.flight(),simulation.objects(),simulation.vehicle(),&simulation.soil(),
                          Lighting{simulation.solarHour()},simulation.otherVehicles(),simulation.otherStreaks());
        if(!detached && awake && !browsing && listener.armed && simulation.inventory().hasRifle() &&
           simulation.weapon().reportTicks && width>0 && height>0)
            presentation.inspection(simulation.weapon(),simulation.inventory());
        else if(menu && menu->canInteract && width>0 && height>0)
            presentation.prompt(camera,actors.view(),simulation.inventory(),focus,menu->selector,care);
        if(!detached && !awake && width>0 && height>0) presentation.blackout();
        if(browsing && width>0 && height>0) {
            menu->sync(simulation.inventory(),focus.crate(),
                       simulation.weapon().loading!=0,simulation.lastTransfer(),input.transfer.id!=-1,focus.nearby);
            menu->self.sync(simulation,std::chrono::duration<float>(elapsed).count());
            menu->state.objective=simulation.objective();
            presentation.inventory(menu->state,menu->self,simulation.health(),care);
        }else if(!match.slots.empty() && (showScores || !awake)){
            if(!board)board.emplace(Inventory(loadout,RangeStock::supply));
            if(boardOpen!=showScores || boardVersion!=match.revision){
                for(auto& group:board->standings)group.clear();
                board->totals=match.score;
                if(showScores)for(size_t i=0;i<match.slots.size();++i){
                    auto& row=match.slots[i];
                    auto name=i?"AI "+std::to_string(actors.placement(i-1).id):std::string("You");
                    board->standings[row.team].push_back({name,row.kills,row.deaths,row.assists});
                }
                boardOpen=showScores;boardVersion=match.revision;
            }
            board->notice.clear();
            auto& row=match.slots.front();
            if(row.due){
                auto seconds=(row.due-contacts.tick+99)/100;
                board->notice=row.due>row.died+simulation.replacements()->delay?"Waiting for a safe spawn":
                    "Reinforcements in "+std::to_string(seconds)+" s";
            }else if(!awake)board->notice=simulation.replacements()->surrender?
                "Unconscious    Give up  ["+bind::profile.prompt(bind::Op::give_up)+"]":"Unconscious";
            presentation.standings(*board);
        }
    }
};
} // namespace top::range
