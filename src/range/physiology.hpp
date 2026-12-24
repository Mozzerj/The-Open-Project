#pragma once
#include "anatomy.hpp"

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
    float bleeding{};
    int stableTicks{};
    bool operator==(const Physiology&) const = default;
    bool awake() const { return life==Life::conscious; }
    void die() {
        life=Life::dead;
        circulation=breathing=pulse=0;
        stableTicks=0;
    }
    void injure(const Wound& w) {
        if(life==Life::dead) return;
        float amount=w.severity;
        bleeding+=w.loss;
        pain=saturate(pain+amount*(w.has(bone) ? .67f : .32f));
        trauma=saturate(trauma+amount*(w.has(brain) ? 1.f :
                          w.part==Part::head ? .74f : .18f));
        if(w.has(heart)) cardiac=saturate(cardiac-amount);
        if(w.has(leftLung)) lung[0]=saturate(lung[0]-amount);
        if(w.has(rightLung)) lung[1]=saturate(lung[1]-amount);
        if(w.side) {
            int side=w.side>0;
            bool upper=w.part==Part::upperArm || w.part==Part::forearm || w.part==Part::hand;
            float& capacity=upper ? arm[side] : leg[side];
            capacity=saturate(capacity-amount*(w.has(bone|nerve) ? 1.25f : .42f));
        }
        if(w.has(spine) && amount>.55f) {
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
        } else if(oxygen<.55f || trauma>.67f || pain>.96f) {
            life=Life::unconscious;
            stableTicks=0;
        }
    }
    // Range simulation runs at 100 Hz. Wake only after sustained improvement.
    void tick() {
        if(life==Life::dead) return;
        blood=saturate(blood-bleeding*.01f);
        pain=std::max(0.f,pain-.00035f);
        trauma=std::max(0.f,trauma-.0006f);
        assess();
        float delivery=circulation*breathing;
        oxygen+=(delivery-oxygen)*.006f;
        oxygenDebt=std::max(0.f,oxygenDebt+(.38f-oxygen)*.01f);
        if(oxygenDebt>=8.f) { die(); return; }
        if(oxygen<.55f && awake()) life=Life::unconscious;
        if(!awake()) {
            if(oxygen>.68f && delivery>.68f && trauma<.42f && pain<.76f) {
                if(++stableTicks>=100) { life=Life::conscious; stableTicks=0; }
            } else stableTicks=0;
        }
    }
};
struct Patient {
    std::vector<Wound> wounds;
    Physiology vitals;
    void add(Wound w) { wounds.push_back(w); vitals.injure(w); }
    bool operator==(const Patient&) const = default;
};
} // namespace top::range::infantry
