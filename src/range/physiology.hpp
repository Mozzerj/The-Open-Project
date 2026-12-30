// soldier.hpp uses this file to update patient state and track the effects of treatment.
// It uses anatomy.hpp to trace wound paths through joint-local volumes.
#pragma once
#include "anatomy.hpp"
#include "capabilities.hpp"

namespace top::range::infantry {
enum class Life { conscious,unconscious,arrest,dead };

// Normalised game variables. A wound persists independently of the transient
// animation. There is no hit point total, death roll or universal down timer.
struct Physiology {
    Life life=Life::conscious;
    float blood=1,breathing=1,circulation=1,oxygen=1,pulse=72;
    float pain{},trauma{},oxygenDebt{};
    float cardiac=1,lung[2]{1,1};
    float arm[2]{1,1},leg[2]{1,1};
    Fracture armBend[2]{},legBend[2]{};
    // Bracing changes usable support, never the underlying injury.
    float armBrace[2]{},legBrace[2]{};
    bool armBlocked[2]{},legBlocked[2]{};
    float bleeding{};
    float exertion{},breathPhase{};
    bool winded{};
    int stableTicks{};
    bool operator==(const Physiology&) const = default;
    bool awake() const { return life==Life::conscious; }
    PhysicalCapabilities capabilities() const {
        PhysicalCapabilities result;
        result.conscious=awake();
        result.pain=pain;
        result.effort=exertion;
        result.winded=winded;
        result.breath=1-breathing;
        result.phase=breathPhase;
        result.weakness=saturate((1-std::min(blood,oxygen))*1.65f);
        for(int i:{0,1}) {
            result.armBend[i]=armBend[i];
            result.legBend[i]=legBend[i];
            result.arm[i]=armBlocked[i] ? arm[i] : std::max(arm[i],armBrace[i]);
            result.leg[i]=legBlocked[i] ? leg[i] : std::max(leg[i],legBrace[i]);
        }
        return result;
    }
    void die() {
        life=Life::dead;
        circulation=breathing=pulse=0;
        stableTicks=0;
    }
    void injure(const Wound& w) {
        if(life==Life::dead) return;
        float amount=w.severity;
        bleeding+=w.loss;
        pain=saturate(pain+amount*(w.has(bone) ? person().fracturePain : person().tissuePain));
        trauma=saturate(trauma+amount*(w.has(brain) ? 1.f :
                          w.part==Part::head ? .74f : .18f));
        if(w.has(heart)) cardiac=saturate(cardiac-amount);
        if(w.has(leftLung)) lung[0]=saturate(lung[0]-amount);
        if(w.has(rightLung)) lung[1]=saturate(lung[1]-amount);
        if(w.side) {
            int side=w.side>0;
            bool upper=w.part==Part::upperArm || w.part==Part::forearm || w.part==Part::hand;
            if(w.has(nerve)) (upper ? armBlocked[side] : legBlocked[side])=true;
            auto& brace=upper ? armBrace[side] : legBrace[side];
            brace=w.has(bone) ? 0.f : std::max(0.f,brace-amount*.42f);
            if(w.has(bone)) {
                auto& bend=upper ? armBend[side] : legBend[side];
                auto& angle=w.part==Part::hand || w.part==Part::foot ? bend.tip :
                            w.part==Part::upperArm || w.part==Part::thigh ? bend.proximal : bend.distal;
                angle=std::max(angle,amount);
            }
            float& capacity=upper ? arm[side] : leg[side];
            capacity=saturate(capacity-amount*(w.has(bone|nerve) ? 1.25f : .42f));
        }
        if(w.has(spine) && amount>.55f) {
            legBlocked[0]=legBlocked[1]=true;
            if(w.part==Part::neck) armBlocked[0]=armBlocked[1]=true;
            leg[0]=leg[1]=0;
            if(w.part==Part::neck) arm[0]=arm[1]=0;
        }
        if(w.has(brain) && amount>=.85f) { die(); return; }
        assess();
    }
    void assess() {
        breathing=(lung[0]+lung[1])*.5f*(1-.12f*pain);
        // Limited compensation initially preserves flow. Tachycardia alone
        // cannot restore circulation once too much blood has been lost.
        float filling=saturate((blood-.28f)/.72f);
        pulse=72.f+std::min(80.f,(1-filling)*105.f+pain*18.f);
        circulation=cardiac*saturate(filling*std::min(1.24f,pulse/72.f));
        if(circulation<.065f) {
            pulse=circulation=0;
            life=Life::arrest;
            stableTicks=0;
        } else if(oxygen<person().collapse || trauma>.67f || pain>.96f) {
            life=Life::unconscious;
            stableTicks=0;
        }
    }
    // Range simulation runs at 100 Hz. Wake only after sustained improvement.
    void tick(float activity=0) {
        if(life==Life::dead) return;
        auto loss=responseCurve(sim::bleeding);
        blood=saturate(blood-(loss && bleeding>0?(*loss)(bleeding):bleeding)*.01f);
        pain=std::max(0.f,pain-.00035f);
        trauma=std::max(0.f,trauma-.0006f);
        assess();
        // Injury-related exertion only. Rest releases the sprint lock
        // well below its onset to avoid alternating sprint/walk ticks.
        float delivery=circulation*breathing;
        float strain=(1-delivery)+pain*.5f;
        if(auto effort=responseCurve(sim::exertion))activity=(*effort)(activity);
        exertion=saturate(exertion+(awake() ? activity : 0)*strain*.006f-.00085f);
        if(exertion>.84f) winded=true;
        if(exertion<.45f) winded=false;
        breathPhase=std::fmod(breathPhase+.016f+.026f*(strain+exertion),2*pi);
        oxygen+=(delivery-oxygen)*.006f;
        oxygenDebt=std::max(0.f,oxygenDebt+(.38f-oxygen)*.01f);
        if(oxygenDebt>=person().debtLimit) { die(); return; }
        if(oxygen<person().collapse && awake()) life=Life::unconscious;
        if(!awake()) {
            if(oxygen>person().recover && delivery>person().recover && trauma<.42f && pain<.76f) {
                if(++stableTicks>=person().recoveryTicks) { life=Life::conscious; stableTicks=0; }
            } else stableTicks=0;
        }
    }
};
inline Site siteOf(Region r,int side) {
    if(r==Region::arm) return side>0 ? Site::leftArm : Site::rightArm;
    if(r==Region::leg) return side>0 ? Site::leftLeg : Site::rightLeg;
    if(r==Region::head) return Site::head;
    if(r==Region::torso) return Site::torso;
    return Site::none;
}
inline Site siteOf(const Wound& w) {
    if(w.part<=Part::neck) return Site::head;
    if(w.part<=Part::pelvis) return Site::torso;
    return siteOf(w.part<=Part::hand ? Region::arm : Region::leg,w.side);
}
inline bool limbSite(Site site) { return site>=Site::leftArm; }
struct Patient {
    std::vector<Wound> wounds;
    Physiology vitals;
    std::array<unsigned,7> applied{};
    static unsigned mark(Action a) { return 1u<<unsigned(a); }
    float loss(const Wound& w) const {
        if(w.constricted) return 0;
        // Internal injuries persist even when the external wound is covered.
        float internal=w.has(heart|liver|spleen|kidney|abdomen|leftLung|rightLung) ? .75f : 0.f;
        float external=w.compressed ? (w.has(vessel) ? .2f : 0.f) :
                       w.dressed ? (w.has(vessel) ? .65f : 0.f) : 1.f;
        return w.loss*(internal+(1-internal)*external);
    }
    void add(Wound w) {
        w.constricted=(applied[int(siteOf(w))]&mark(Action::tourniquet))!=0;
        wounds.push_back(w);
        vitals.injure(w);
        if(w.constricted && vitals.life!=Life::dead) vitals.bleeding-=w.loss;
    }
    void landing(float impact,float stride) {
        if(impact<=0 || vitals.life==Life::dead) return;
        int side=stride<.5f ? 1 : -1;
        add({Part::shin,side,{0,-.32f,0},{0,-.24f,0},impact>.53f ? unsigned(bone) : 0u,impact,0});
        if(impact>.8f) add({Part::pelvis,0,{},{},bone,impact*.45f,0});
    }
    int candidate(Site site,Action a) const {
        int best=-1;
        for(int i=0;i<int(wounds.size());++i) {
            auto& w=wounds[i];
            if(siteOf(w)!=site) continue;
            bool fits=false;
            switch(a) {
                case Action::dress: fits=!w.dressed && !w.compressed && !w.constricted && w.loss>0; break;
                case Action::pressure: fits=!w.compressed && !w.constricted && (!w.dressed || w.has(vessel)) && w.loss>0; break;
                case Action::tourniquet: fits=limbSite(site) && !w.constricted && loss(w)>0; break;
                case Action::splint: fits=limbSite(site) && w.has(bone) && !w.splinted; break;
                case Action::seal: fits=w.has(leftLung|rightLung) && !w.sealed; break;
                default: break;
            }
            if(fits && (best<0 || loss(w)>loss(wounds[best]))) best=i;
        }
        return best;
    }
    void apply(Site site,Action a,int index) {
        auto& w=wounds.at(index);
        applied[int(site)]|=mark(a);
        if(a==Action::dress) w.dressed=true;
        if(a==Action::pressure) w.compressed=true;
        if(a==Action::tourniquet || a==Action::splint) {
            for(auto& injury:wounds) if(siteOf(injury)==site) {
                if(a==Action::tourniquet) injury.constricted=true;
                else if(injury.has(bone)) injury.splinted=true;
            }
            if(a==Action::splint) {
                int side=site==Site::leftArm || site==Site::leftLeg;
                bool upper=site==Site::leftArm || site==Site::rightArm;
                float damage=0;
                for(const auto& injury:wounds) if(siteOf(injury)==site) damage+=injury.severity;
                auto& brace=upper ? vitals.armBrace[side] : vitals.legBrace[side];
                brace=std::max(0.f,.57f-.21f*damage);
                auto& bend=upper ? vitals.armBend[side] : vitals.legBend[side];
                bend={};
                vitals.pain=std::max(0.f,vitals.pain-.12f);
            }
        }
        if(a==Action::seal) {
            w.sealed=true;
            for(int i:{0,1}) if(w.has(i ? rightLung : leftLung))
                vitals.lung[i]+=std::min(.18f,(1-vitals.lung[i])*.35f);
        }
        vitals.bleeding=0;
        for(auto& injury:wounds) vitals.bleeding+=loss(injury);
        if(vitals.life!=Life::dead) vitals.assess();
    }
    bool operator==(const Patient&) const = default;
};
} // namespace top::range::infantry
