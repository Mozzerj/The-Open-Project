// client.hpp and interaction_view.hpp use this file to advance local simulation and expose the state needed by presentation.
// It uses replay.hpp to verify recorded commands against an independent simulation.
#pragma once
#include "replay.hpp"
#include "controls.hpp"
#include "../engine/persistence/campaign.hpp"
#include "../engine/diagnostics/metrics.hpp"
#ifdef TOP_NETWORK
#include "lan.hpp"
#endif
#include "../fixed_step.hpp"

namespace top::range {
struct InteractionFocus {
    Hit hit{};
    Nearby nearby;
    Options choices;
    std::optional<Vec> anchor{};
    std::uint64_t version{};
    float progress=-1;
    bool crate() const { return hit.distance>=0 && hit.surface==Surface::crate; }
};
class Simulation {
    const World& world_;
    const Sight& geometry_;
    RangeState state_;
    std::vector<Streak> visible;
    SessionLifetime life_;
    SessionClock clock_;
    std::int64_t restored_{};
    std::unique_ptr<ReplayTape> tape_;
    bind::MouseStick cyclic_;
    bool looking_=false,forceHeld_=false;
public:
#ifdef TOP_NETWORK
    std::unique_ptr<lan::Session> network;
#endif
    Simulation(const World& world,const Sight& geometry,Capture capture=Capture::play,Batch* workers=nullptr)
        : Simulation(world,geometry,capture,workers,BindingScope(world.definitions())) {}
private:
    Simulation(const World& world,const Sight& geometry,Capture capture,Batch* workers,BindingScope&&)
        : world_(world),geometry_(geometry),state_(workers,world.casualty) {
        if(capture==Capture::diagnostic && !world.preview) tape_=std::make_unique<ReplayTape>();
        state_.initialise(world);
    }
public:
    std::uint64_t ticket() const {return life_.ticket();}
    bool accepts(std::uint64_t ticket) const {return life_.accepts(ticket);}
    const Snapshot& definitions() const {return world_.definitions();}
    void resume(Campaign& campaign) {
        if(campaign.enabled()) {
            if(tape_ || clock_.completed()) throw std::logic_error("Resume requires a fresh session");
            restored_=campaign.resume(state_,world_);
        }
    }
    void save(Campaign& campaign,bool manual=false) {
        campaign.publish(state_,world_,ticks(),manual);
    }
    void duplicate(Campaign& campaign,const std::string& mission,const std::string& slot) {
        campaign.fork(mission,slot,state_,world_,ticks());
    }
    ai::Perception* previewSenses(){
        if(!world_.preview || !world_.definitions() || !world_.definitions()->assets->perception.inspect)return nullptr;
#ifdef TOP_NETWORK
        if(network)return nullptr;
#endif
        return &state_.senses;
    }
    bool recording() const { return bool(tape_); }
    bool sameState(const Simulation& other) const {
        return ticks()==other.ticks() && state_==other.state_;
    }
    const Soil& soil() const { return state_.soil; }
    const Truck* vehicle() const { return state_.vehicles.enabled ? &state_.vehicles.truck : nullptr; }
    std::span<const Truck> otherVehicles() const { return state_.vehicles.others; }
    const Truck* currentVehicle(int hit=0,int object=-1) const {
        if(auto v=state_.vehicles.find(player().aboard()?player().vehicleHost:hit)) return v;
        if(object>=0) for(auto& other:otherVehicles()) if(other.cargo==object) return &other;
        return vehicle();
    }
    ObjectView objects() const { return state_.objects; }
    const Player& player() const { return state_.player; }
    const infantry::Actors& actors() const { return state_.actors; }
    const Rifle& weapon() const { return state_.weapon; }
    const Inventory& inventory() const { return state_.inventory; }
    const Projectiles& flight() const { return state_.flight; }
    std::span<const Streak> otherStreaks() {
        BindingScope scope(world_.definitions());
#ifdef TOP_NETWORK
        if(network && network->slot()) return network->streaks();
#endif
        visible.clear();
        for(auto& [id,p]:state_.participants)
            p.flight.streaks([&](Streak s){visible.push_back(s);});
        return visible;
    }
    InteractionFocus interactionFocus(bool browsing) const {
        BindingScope scope(world_.definitions());
        InteractionFocus result;
        result.hit=state_.interactionHit(world_,geometry_);
        result.nearby=state_.loose(world_,geometry_).nearby();
        state_.focus(world_,result.hit,result.nearby);
        result.version=state_.inventory.revision;
        if(vehicle() && !browsing && !care().active() && !inventory().work.active() && !actors().frozen) {
            const Vec at=player().camera()+player().gaze()*result.hit.distance;
            Vec anchor=at;
            result.choices=vehicleOptions(*currentVehicle(result.hit.vehicleHost,result.hit.object),objects(),player(),result.hit,&anchor,&world_);
            // An open doorway can have no solid directly under the reticle.
            if(!result.choices.size && !player().aboard() && !result.hit.vehicleHost){
                for(auto& other:otherVehicles())if(other.cabinLayout()){
                    auto offer=vehicleOptions(other,objects(),player(),result.hit,&anchor,&world_);
                    if(offer.size){result.choices=std::move(offer);break;}
                }
            }
            if(!player().occupied() && player().physical.hands() && player().physical.conscious) {
                auto* held=state_.vehicles.carriedLine(Store::player);
                auto* v=state_.vehicles.find(result.hit.vehicleHost);
                if(held || v) {
                    auto choices=recoveryOptions(state_.vehicles,v?*v:*held,Store::player,result.hit,at);
                    if(held) {
                        if(choices.size) {result.choices=choices;result.anchor=at;return result;}
                    } else for(int i=0;i<choices.size;++i) result.choices.add(choices.entries[i]);
                }
                if(v && !held) {
                    ServiceAccess access{state_.vehicles,inventory(),*v,Store::player};
                    result.choices.target.host=v->host;
                    access.offer(result.choices,access.focus(result.hit,at));
                }
            }
            if(result.choices.size || player().aboard()) {
                result.anchor=player().seated && result.choices.index(Action::panelSwitch)<0 ? player().camera()+player().gaze()-player().gazeUp()*.38f
                    : anchor;
                if(result.hit.object>=0) result.choices.add(Action::equipment);
                return result;
            }
        }
        if(auto r=state_.rescues.find(Store::player); r && !browsing) {
            bool helper=r->helper==Store::player;
            result.choices.target={helper ? r->patient : r->helper,Site::torso};
            result.anchor=player().camera()+player().gaze()*.85f-player().gazeUp()*.23f;
            if(r->offer && !helper) {
                result.choices.add(Action::acceptHelp);
                result.choices.add(Action::refuseHelp);
            } else if(!r->offer && helper) {
                if(!r->lower) result.choices.add(Action::setDown);
                if(r->tick<r->duration()) result.progress=float(r->tick)/r->duration();
                if(r->drag()) result.anchor=r->pose.chest.point({0,.35f,0});
            }
            return result;
        }
        if(!browsing && (result.hit.object>=0 || player().gripping())) {
            int id=player().gripping() ? player().grasp.id : result.hit.object;
            auto& o=objects()[id];
            if(!player().gripping() && o.has(storage) && !o.owner) result.choices.add(Action::equipment);
            auto actions=objectOptions(objects(),inventory(),player(),id);
            if(o.has(storage) && !player().gripping()) {
                Vec contact=player().camera()+player().gaze()*result.hit.distance;
                if(std::abs(o.local(contact).x)<o.half.x-.01f) actions.size=0;
            }
            result.choices.target=actions.target;
            result.version=o.revision;
            for(int i=0;i<actions.size;++i) result.choices.add(actions.entries[i]);
            result.anchor=o.has(hinged) ? o.handle(o.local(player().camera()).z>=0 ? 1.f : -1.f)
                                        : o.center+Vec{0,o.half.y+.02f,0};
        } else if(!browsing) {
            result.choices=state_.options(world_,result.hit.body);
            if(result.crate() || result.nearby.hasSource() || !result.nearby.ids.empty())
                result.choices.add(Action::equipment);
            auto hit=result.hit.body;
            if(hit && !state_.rescues.recovery.active() && !state_.actors.frozen && !care().active() && !weapon().loading && !inventory().work.active()) {
                auto view=actors().view();
                auto& b=view.bodies[hit.target.slot];
                auto site=Rescues::gripSite(hit) ? Site::torso : Site::none;
                state_.rescues.offer(result.choices,player(),Store::player,b.host,*actors().patient(b.host),site);
            }
        }
        return result;
    }
    const infantry::Patient& health() const { return state_.health; }
    Options selfOptions(Site site) const { BindingScope scope(world_.definitions()); return state_.selfOptions(world_,site); }
    const Care& care() const { return state_.care; }
    Nearby nearby() const { return interactionFocus(true).nearby; }
    Result lastTransfer() const { return state_.lastTransfer; }
    bool crateInReach() const { BindingScope scope(world_.definitions()); return state_.crateInReach(world_,geometry_); }
    const BufferUsage& impactMemory() const {return state_.contacts.memory;}
    ContactView contacts() const { return state_.contacts.view(); }
    void reloadPreview(World& world,std::shared_ptr<const MissionProgram> replacement) {
        BindingScope scope(world_.definitions());
        if(&world!=&world_) throw std::logic_error("Preview world mismatch");
        state_.reloadPreview(world,std::move(replacement));
        life_.restart();
    }
    const std::string& progress() const { return state_.script.snapshot; }
    bool observingMission() const {return world_.script && world_.script->observer;}
    Player observerView() const {
        if(auto v=state_.script.view()){
            Player p{};
            p.feet={v->x,v->y,v->z};
            p.eye=0; p.yaw=v->yaw; p.pitch=v->pitch;
            p.armed=false;
            return p;
        }
        return player();
    }
    const std::string& objective() const { return state_.script.objective; }
    const Match& match() const {return state_.match;}
    const Reinforcements* replacements() const {return world_.replacements.get();}
    const Score& score() const { return state_.score; }
    float solarHour() const {
        if(state_.soil.weather.layout) return world_.daylight.sample(state_.contacts.tick+state_.soil.environmentTicks);
#ifdef TOP_NETWORK
        if(network) return world_.daylight.sample(state_.contacts.tick);
#endif
        return world_.daylight.sample(ticks());
    }
    double backlogMs() const { return std::chrono::duration<double,std::milli>(clock_.pending()).count(); }
    std::int64_t ticks() const { return restored_+clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input,
              std::span<const infantry::MotionOrder> orders={}) {
        BindingScope scope(world_.definitions());
        workStats.timed=0;
        return clock_.pump(elapsed,[&](auto) {
            const auto beginTick=profileStart();
#ifdef TOP_NETWORK
            if(network) {
                if(!network->step(world_,geometry_,state_,input)) return false;
            } else
#endif
            {
                if(state_.senses.data.roundDelay==1 && !state_.actors.frozen)input=Input{reset};
                if(input.keys&reset) life_.restart();
                if(tape_ && (input.keys&reset)) tape_->beforeReset(state_.actors,state_.health);
                // Consume relative deltas once, decay at simulation frequency
                // and record resolved controls so replay needs no input devices.
                auto step=[&](Input& cmd){
                    if(!state_.tick(world_,geometry_,cmd,orders))return false;
                    if(tape_)tape_->record(cmd,state_,orders);
                    return true;
                };
                if(input.pilotMouse){
                    auto cmd=input;
                    auto& pref=bind::profile.pilot.mouse;
                    bool looking=input.panelCursor || input.freeLook || pref.mode==2;
                    cyclic_.tick(pref,input.mx,input.my,looking);
                    if(!looking){cmd.mx=cmd.my=0;cmd.centreView|=looking_;}
                    looking_=looking;
                    cmd.drive.throttle=std::clamp(cmd.drive.throttle+cyclic_.pitch,-1.f,1.f);
                    cmd.drive.steer=std::clamp(cmd.drive.steer+cyclic_.roll,-1.f,1.f);
                    if(cmd.drive.setTrim || cmd.drive.clearTrim || (forceHeld_ && !cmd.drive.forceTrim))cyclic_={};
                    forceHeld_=cmd.drive.forceTrim;
                    cmd.pilotMouse=false;
                    if(!step(cmd))return false;
                }else{
                    cyclic_={};looking_=forceHeld_=false;
                    if(!step(input))return false;
                }
            }
            workStats.completedTick(beginTick);
            orders={};
            input.consumeEdges();
            return true;
        });
    }
    bool verify() {
        BindingScope scope(world_.definitions());
#ifdef TOP_NETWORK
        if(network) return false;
#endif
        return tape_ && clock_.stop() && tape_->verify(world_,geometry_,state_,ticks());
    }
};
} // namespace top::range
