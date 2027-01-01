// The desktop shell loads gameplay and live background settings independently.
// Stream overloads let the layout suite check migrations without editing user files.
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

namespace top::range::shell {
struct Options {
    bool mods=true,full=true,scope=true,mute=false,stats=false;
    static constexpr std::array<int,6> distances{-1,5000,10000,15000,25000,0};
    unsigned landscape{};
    std::set<std::string> disabled;
    enum class VSync : unsigned {automatic,on,off};
    static constexpr std::array syncModes{VSync::automatic,VSync::on,VSync::off};
    static constexpr std::array rates{30u,60u,75u,90u,100u,120u,144u,165u,240u,0u};
    unsigned fps=120;
    VSync sync=VSync::automatic;
    std::chrono::nanoseconds framePeriod() const {
        return std::chrono::nanoseconds(fps?1'000'000'000/fps:0);
    }
    void read(std::istream& file) {
        Options value;
        // All options live on the first line. Never consume a disabled package
        // path as a setting when opening a five- or six-field profile.
        std::string line;
        std::getline(file,line);
        std::istringstream fields(line);
        if(!(fields>>value.mods>>value.full>>value.scope>>value.mute>>value.stats)) return;
        unsigned n;
        if(fields>>n && n<distances.size()) value.landscape=n;
        if(fields>>n && std::count(rates.begin(),rates.end(),n)) value.fps=n;
        if(fields>>n && n<syncModes.size()) value.sync=syncModes[n];
        while(std::getline(file,line)) if(!line.empty()) value.disabled.insert(line);
        *this=value;
    }
    void read() {
        std::ifstream file("profile.ini");
        read(file);
    }
    void write(std::ostream& file) const {
        file<<mods<<' '<<full<<' '<<scope<<' '<<mute<<' '<<stats<<' '<<landscape<<' '
            <<fps<<' '<<unsigned(sync)<<'\n';
        for(auto& path:disabled) file<<path<<'\n';
    }
    void save() const {
        std::ofstream file("profile.ini");
        write(file);
        if(!file.flush()) throw std::runtime_error("Cannot write profile.ini. Extract to a writable folder.");
    }
};

struct Preferences {
    std::string scene;
    unsigned scale=100,fps=60,volume=30;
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
