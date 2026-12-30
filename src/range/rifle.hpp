// content.hpp and simulation.hpp use this file to sequence magazine handoffs, clearance checks and discharge.
// It uses player.hpp to collect character commands and equipment-dependent movement state.
#pragma once
#include "player_pose.hpp"
#include <cstdint>
#include <optional>

namespace top::range {
struct Discharge { Vec position,velocity; Ammo ammo; unsigned profile{}; };

struct Rifle {
    static constexpr int minimumInterval=12;
    int reloadTime=installed ? itemDefaults()[int(Item::rifle)].reload : 150;
    int interval=installed ? itemDefaults()[int(Item::rifle)].interval : minimumInterval;
    // Remaining ticks at the two hand-offs in the existing low reload.
    int removeAt=reloadTime*74/100, resumeAt=reloadTime/2, insertAt=reloadTime*26/100;
    int duration=reloadTime,spacing=interval;
    int removal(const Inventory& kit) const {
        return kit.hasRifle() ? duration*kit.info(kit.primary()).fit.remove/100 : 0;
    }
    int fetching{},incoming=Inventory::none;
    int removals{},insertions{};
    int bound=-1,burst{},fraction{},cycling{},report{},reportTicks{};
    bool deployed{};
    bool discard{},halfStep{};
    bool startReload(const Inventory& kit,int id,bool drop=false) {
        if(loading || !kit.hasRifle() || kit.info(kit.primary()).mechanism.fixed() || !kit.compatible(id) ||
           !kit.stowed(kit.where(id)) || !kit.rounds(id)) return false;
        if(!drop && kit.seated()!=Inventory::none && kit.returnSlot()==Store::none) return false;
        halfStep=false;
        discard=drop && kit.seated()!=Inventory::none;
        incoming=id;
        fetching=kit.access(kit.where(id));
        duration=kit.info(kit.primary()).reload;
        loading=kit.seated()==Inventory::none ? duration/2 : duration;
        return true;
    }
    int ammo(const Inventory& kit) const { return kit.loaded()+int(kit.chamber()!=0); }
    bool blocked{};
    int emptyClicks{};
    int cooldown{},loading{},shots{};
    bool operator==(const Rifle&) const = default;

    template<class Clearance>
    std::optional<Discharge> tick(Player& p,Input input,Inventory& kit,const Clearance& queries,std::optional<Vec> dropPoint={},bool handling=false) {
        if (cooldown) --cooldown;
        auto& limits=p.physical;
        auto parts=kit.fittings();
        const auto& fit=parts.fit;
        int id=kit.primary();
        static constexpr Mechanism empty{};
        const auto& mech=kit.hasRifle()?kit.info(id).mechanism:empty;
        if(bound!=id){
            if(bound>=0){loading=fetching=0;incoming=Inventory::none;discard=false;}
            bound=id;burst=fraction=cycling=reportTicks=0;deployed=false;
        }
        if(reportTicks)--reportTicks;
        bool usable=p.armed && !handling && !p.pulling() && limits.hands() && kit.hasRifle();
        if(usable && !loading && (input.keys&weaponEdges)){
            auto& s=kit.selector();
            auto before=s;
            if(input.keys&changeMode){s.mode=(s.mode+1)%mech.count;burst=0;}
            if(input.keys&changeSafety)s.safe=!s.safe;
            if(input.keys&manualCycle)cycling=mech.cycle;
            if(input.keys&backupSight)s.backup=!s.backup;
            if((input.keys&accessory) && mech.lamp>0)s.enabled=!s.enabled;
            if(input.keys&restWeapon)deployed=!deployed && p.supported;
            if(input.keys&(checkMag|checkChamber)){report=input.keys&checkMag?1:2;reportTicks=175;}
            s.zero=std::clamp(s.zero+mech.zeroStep*(int(bool(input.keys&zeroUp))-int(bool(input.keys&zeroDown))),0,mech.maxZero);
            s.zoom=std::clamp(s.zoom+int(bool(input.keys&zoomIn))-int(bool(input.keys&zoomOut)),0,4);
            if(before!=s){
                ++kit.revision;report=3;reportTicks=125;
            }
        }
        if(!p.supported || !usable)deployed=false;
        if(cycling && usable && !loading && !--cycling)kit.cycle();
        const auto& selector=kit.selection(id);
        p.weaponZoom=selector.backup?1.f:std::min(1.55f,mech.maxZoom)+(mech.maxZoom-std::min(1.55f,mech.maxZoom))*selector.zoom*.25f;
        p.focusZoom=input.keys&focusView?mech.focus:1;
        if(p.armed && !handling && (input.keys&toggleReady)) p.lowReady=!p.lowReady;
        if(input.selectRifle) p.lowReady=false;
        if (!p.armed || p.pulling() || !kit.hasRifle() || !limits.hands() || (loading && (handling || !limits.canReload(p.supported)))) {
            discard=false;
            loading=fetching=0;
            incoming=Inventory::none;
        } else if (loading && limits.hands()==1 && (halfStep=!halfStep)) {
            // Both hand-offs still occur once, at the same pose fractions.
        } else if(loading && mech.fixed()){
            // Each inserted round is committed independently.
            if(input.fire || --loading==0){
                if(!input.fire && kit.feedOne(incoming)){
                    ++insertions;
                    if(!kit.chamber())kit.cycle();
                    if(kit.loaded()<kit.info(kit.seated()).rounds && (incoming=kit.donor())>=0)loading=duration;
                }else loading=0;
                if(!loading)incoming=Inventory::none;
            }
        } else if (loading==duration/2 && fetching) --fetching;
        else if (loading) {
            --loading;
            if (loading==duration*fit.remove/100) {
                if(!kit.removeMagazine(discard ? dropPoint : std::nullopt)) {
                    loading=fetching=0;
                    incoming=Inventory::none;
                    discard=false;
                    return std::nullopt;
                }
                discard=false;
                ++removals;
            }
            if (loading==duration*fit.insert/100) {
                if(!kit.valid(incoming) || !kit.rounds(incoming) || !kit.insertMagazine(incoming,!fit.chamber)) {
                    loading=0;
                    incoming=Inventory::none;
                    return std::nullopt;
                }
                incoming=Inventory::none;
                ++insertions;
            }
            if(fit.chamber && loading==duration*fit.chamber/100 && !kit.chamber() && kit.loaded())
                kit.cycle();
        } else if(input.reload && mech.fixed() && usable && !cycling && limits.canReload(p.supported)){
            if(kit.seated()>=0 && kit.loaded()<kit.info(kit.seated()).rounds && kit.donor()>=0){
                incoming=kit.donor();loading=duration=mech.insert;
            }else if(!kit.chamber() && kit.loaded())cycling=mech.cycle;
        } else if(input.reload && !cycling && !handling && limits.canReload(p.supported)) {
            // Resume a committed insertion without replacing a full magazine.
            if(fit.chamber && !kit.chamber() && kit.loaded()) {
                duration=kit.info(kit.primary()).reload;
                loading=duration*fit.insert/100;
            } else startReload(kit,kit.replacement(),(input.keys&dropReload)!=0);
        }
        p.reloadPose=float(loading)/duration;
        float jog=infantry::person().gait.pace[1];
        bool sprinting=(input.keys&sprint) && !(input.keys&walkPace) && length2(p.velocity.x,p.velocity.z)>jog*jog;
        bool ready=limits.hands() && !p.pulling() && !handling && p.armed && kit.hasRifle() && !loading && !sprinting;
        float target=ready && input.observing ? 1.f : 0.f;
        p.aim=p.armed ? std::clamp(p.aim+std::clamp(target-p.aim,-fit.aim,fit.aim),0.f,1.f) : 0;
        p.kick*=mech.recovery;
        if (p.kick<.00001f) p.kick=0;
        Vec dir=p.look(),eye=p.camera(),rightAxis=p.viewRight();
        Vec up=p.viewUp();
        // Test the raised pose even while lowered, so obstruction cannot oscillate.
        auto frame=infantry::weaponFrame(p,0,0,parts);
        auto worldAxis=[&](Vec q){return rightAxis*q.x+up*q.y+dir*q.z;};
        Vec offset=worldAxis(frame.point({0,fit.bore,parts.muzzle()}));
        dir=worldAxis(frame.z);
        // A little extra clearance on release prevents boundary chatter.
        blocked=p.armed && queries.obstructed(eye,dir,offset,blocked ? .08f : .02f);
        float low=handling || blocked || sprinting || (p.lowReady && !input.observing) ? 1.f : 0.f;
        p.lowered=p.armed ? p.lowered+std::clamp(low-p.lowered,-fit.raise,fit.lower) : 0;
        int mode=mech.modes[selector.mode];
        bool canShoot=ready && !blocked && !selector.safe && !cycling && p.lowered==0;
        if(!canShoot || !kit.chamber())burst=0;
        bool trigger=canShoot && !cooldown && (input.fire || burst || (!mode && kit.chamber() && (input.keys&triggerHeld)));
        if (trigger && !kit.chamber()) ++emptyClicks;
        if (trigger && kit.chamber()) {
            const auto& weapon=kit.info(kit.primary());
            auto kick=responseCurve(sim::recoil);
            p.kick+=weapon.recoilScale*(kick?(*kick)(p.aim):(.024f-.010f*p.aim))*kit.recoil(kit.primary(),limits.hands()==2)
                    *(1+limits.instability(p.supported));
            auto ammo=kit.appearance(kit.chamber());
            auto token=kit.chamber();
            auto profile=kit.profile(token);
            float speed=profile?profile->speed:weapon.speed[int(ammo)];
            ++shots;
            if(mode>1)burst=burst?burst-1:mode-1;
            if(mech.manual){kit.spend();cycling=mech.cycle;}
            else kit.cycle();
            if(mech.rpm){
                fraction+=6000;
                spacing=fraction/mech.rpm;fraction%=mech.rpm;
            }else spacing=weapon.interval;
            cooldown=spacing;
            p.yaw+=mech.horizontal*(shots%2?1:-1);
            if(deployed)p.kick*=.6f;
            if(mech.spread){
                float angle=shots*2.399963f;
                dir=dir+(rightAxis*std::cos(angle)+up*std::sin(angle))*(mech.spread*(1-.6f*p.aim));
            }
            if(selector.zero && !selector.backup){
                // Small-angle drop with quadratic drag in still air. Wind stays uncompensated.
                float x=profile?std::min(3.f,profile->drag*selector.zero):0.f;
                float correction=x<.01f?1+2*x/3:(std::expm1(2*x)-2*x)/(2*x*x);
                dir=dir+up*(4.905f*selector.zero*correction/(speed*speed)-infantry::dot(offset,up)/selector.zero);
            }
            dir=dir*(1.f/infantry::length(dir));
            return Discharge{eye+offset,dir*speed,ammo,token>>16};
        }
        return std::nullopt;
    }
};
} // namespace top::range
