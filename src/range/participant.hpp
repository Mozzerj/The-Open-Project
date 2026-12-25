// LAN authority keeps action progress on the roster character across disconnects.
// RangeState owns the only item pool, medical roster, contact stream and score.
#pragma once
#include "simulation.hpp"

namespace top::range {
struct Participant {
    bool connected{};
    Input intent{};
    Rifle weapon;
    Projectiles flight;
    InventoryAction work;
    Care care;
    Result result{};
    void exchange(RangeState& s,int host,Player& motion,infantry::Body& body,bool entering) {
        s.inventory.exchangeWearer(host);
        s.actors.exchangeView(body.handle,body,s.health,entering);
        std::swap(s.player,motion);
        std::swap(s.weapon,weapon);
        std::swap(s.inventory.work,work);
        std::swap(s.lastTransfer,result);
        std::swap(s.care,care);
        std::swap(s.flight,flight);
    }
    void act(RangeState& s,const World& world,const Sight& geometry,int id,Input input,bool connected) {
        auto& roster=s.actors;
        int host=roster.get(id).host;
        if(connected && roster.active) {
            auto motion=roster.motion(host);
            auto body=s.rescues.localBody(s.player,world,s.inventory,float(s.weapon.loading)/s.weapon.duration);
            body.handle=roster.handle(id);
            body.host=host;
            body.subject=s.health.vitals.life==infantry::Life::dead ? Subject::dead :
                         s.health.vitals.awake() ? roster.get(id).subject : Subject::unconscious;
            auto revision=s.inventory.revision;
            exchange(s,host,motion,body,true);
            auto& p=s.player;
            p.physical=s.health.vitals.capabilities();
            if(!p.physical.hands() || !p.physical.conscious || p.occupied() || p.crossing.active() || p.stumble) {
                input={};
                input.cancelWork=true;
                p.armed=false;
            }
            s.handleEquipment(world,geometry,input,true);
            s.discharge(world,geometry,input,RoundSource::incoming);
            exchange(s,host,motion,body,false);
            if(revision!=s.inventory.revision) roster.refresh(s.inventory);
            if(!motion.riding && !motion.rescuing && motion!=roster.motion(host)) roster.relocate(host,motion,world);
        } else {
            work={};
            care={};
            weapon.loading=0;
            if(weapon.cooldown) --weapon.cooldown;
        }
        // Always finish in-flight shots, even when the shooter disconnects.
        s.advanceRounds(world,geometry,flight,host);
    }
};
}
