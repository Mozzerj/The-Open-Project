// The shell reads the packaged mission ID separately from the user settings.
// Stream inputs let the menu regression check old settings without editing them.
#pragma once
#include <algorithm>
#include <array>
#include <fstream>
#include <stdexcept>
#include <string>

namespace top::range::shell {
struct Preferences {
    std::string scene;
    unsigned scale=83,fps=60,volume=30;
    bool live=true,motion=true;
    static constexpr std::array scales{50u,67u,83u,100u};
    static constexpr std::array rates{15u,24u,30u,60u,0u};
    void load(std::istream& f,std::istream& defaults) {
        defaults>>scene;
        Preferences saved;
        if(f>>saved.scene>>saved.scale>>saved.fps>>saved.volume>>saved.live>>saved.motion &&
           std::count(scales.begin(),scales.end(),saved.scale) &&
           std::count(rates.begin(),rates.end(),saved.fps) && saved.volume<=100) {
            // Old six-field files persisted Random even when the user had
            // never chosen a scene. New files mark explicit selections.
            std::string version;
            if(saved.scene=="random" && (!(f>>version) || version!="v2")) saved.scene=scene;
            *this=saved;
        }
    }
    void load() {
        std::ifstream f("background.ini"),defaults("assets/default-background.txt");
        load(f,defaults);
    }
    void save() const {
        std::ofstream f("background.ini");
        f<<scene<<' '<<scale<<' '<<fps<<' '<<volume<<' '<<live<<' '<<motion<<" v2\n";
        if(!f.flush()) throw std::runtime_error("Cannot save background.ini");
    }
};
}
