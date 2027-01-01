// Check desktop layout, pointer selection and saved display settings independently
// of Win32. Use the same page bounds and profile streams as the game shell.
#include "../../src/game/ui/menu_layout.hpp"
#include "../../src/game/ui/menu_preferences.hpp"
#include <sstream>
#include <iostream>
#include <stdexcept>
using top::range::shell::MenuLayout;
int main() {
    using top::range::shell::DetailPages;
    using top::range::shell::wrapDetail;
    std::vector<std::wstring> lines;
    wrapDetail(L"Winter Survey agency.rock",[](auto){return 8;},lines);
    if(lines!=std::vector<std::wstring>{L"Winter",L"Survey",L"agency.r",L"ock"})
        throw std::runtime_error("Word and long package ID wrapping");
    lines.clear();
    wrapDetail(L"\xd83d\xde00!",[](auto){return 1;},lines);
    if(lines!=std::vector<std::wstring>{L"\xd83d\xde00",L"!"})
        throw std::runtime_error("Split UTF-16 surrogate pair");
    auto read=[](const char* file) {
        std::istringstream saved(file),defaults("demo.convoy");
        top::range::shell::Preferences p;
        p.load(saved,defaults);
        return p;
    };
    auto old=read("random 83 30 12 1 1");
    auto fresh=read("");
    if(fresh.scene!="demo.convoy" || fresh.scale!=100 || fresh.fps!=60 ||
       old.scene!="demo.convoy" || old.scale!=83 || old.fps!=30 || old.volume!=12 ||
       read("random 83 60 30 1 1 v2").scene!="random" ||
       read("mod.forest 83 60 30 1 1").scene!="mod.forest" ||
       read("random 83 60 30 0 1").live || read("random 83 60 30 1 0").motion)
        throw std::runtime_error("Background preference migration");
    using top::range::shell::Options;
    auto profile=[](const std::string& text) {
        Options value;
        std::istringstream file(text);
        value.read(file);
        return value;
    };
    for(const auto& text:{"0 1 0 1 0","0 1 0 1 0 0","0 1 0 1 0 9 999 9"}) {
        auto saved=profile(std::string(text)+"\n60\nMissions/Example\n");
        if(saved.mods || !saved.full || saved.scope || !saved.mute || saved.stats || saved.landscape ||
           saved.fps!=120 || saved.sync!=Options::VSync::automatic ||
           !saved.disabled.contains("60") || !saved.disabled.contains("Missions/Example"))
            throw std::runtime_error("Legacy or invalid display options changed the profile");
    }
    auto settings=profile("1 0 1 0 1 4\nMy package\n");
    for(auto fps:Options::rates) for(auto sync:Options::syncModes) {
        settings.fps=fps;
        settings.sync=sync;
        std::ostringstream file;
        settings.write(file);
        auto restored=profile(file.str());
        auto ns=restored.framePeriod().count();
        if(restored.fps!=fps || restored.sync!=sync || restored.landscape!=4 ||
           !restored.disabled.contains("My package") ||
           (fps ? ns*fps>1'000'000'000 || (ns+1)*fps<=1'000'000'000 : ns!=0))
            throw std::runtime_error("Gameplay limit, VSync or disabled package changed on reload");
    }
    for(auto [w,h]:{std::pair{800,600},{1280,720},{1920,1080},{2560,1440},{3440,1440},{3840,2160}}) {
        for(int style=0;style<3;++style) {
            bool home=style==0,split=style==1;
            MenuLayout m(w,h,home,split);
            if(m.x+m.width>(split?m.right:m.margin) || m.y+(home?7:9)*m.row>h ||
               m.y-(home?4:2)*m.row<0) throw std::runtime_error("Page exceeds available space");
            if(split) {
                int capacity=m.detailRows();
                if(capacity<18 || m.y+m.row+capacity*m.detailStep()>m.playFooter() ||
                   m.y+m.visible*m.row+4*m.detailStep()>m.playFooter() ||
                   m.playFooter()+m.row/2>h)
                    throw std::runtime_error("Mission details overlap actions or footer");
                DetailPages p;
                int total=capacity*4+1;
                for(int first=0;first<total;first+=capacity) {
                    if(p.first(total,capacity)!=first || p.count!=5 ||
                       p.move(1)!=(first+capacity<total))
                        throw std::runtime_error("Cannot reach every package");
                }
                if(!p.move(-1) || p.page!=3 || p.first(capacity,capacity)!=0 || p.move(-1))
                    throw std::runtime_error("Stale detail page after reflow");
            }
            for(int count:{0,1,5,7,12,15,100}) {
                for(int scroll=0;scroll<=std::max(0,count-m.visible);++scroll) {
                    auto hit=[&](int x,int y){return m.hit(x,y,scroll,count);};
                    if(hit(m.x-1,m.y)!=-1 || hit(m.x+m.width,m.y)!=-1 || hit(m.x,m.y-1)!=-1)
                        throw std::runtime_error("Outside selection");
                    for(int i=0;i<=m.visible;++i) {
                        int y=m.y+i*m.row;
                        int expected=i<m.visible && scroll+i<count?scroll+i:-1;
                        if(hit(m.x,y)!=expected || hit(m.x+m.width-1,y+m.row/2)!=expected ||
                           hit(m.x,y+m.row*9/10)!=-1) throw std::runtime_error("Row mismatch");
                    }
                }
            }
        }
    }
    std::cout<<"PASS menu bounds, scrolling, package pages and wrapping at six resolutions\n";
}
