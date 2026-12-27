// Exercise the same desktop layout used by GDI drawing and pointer selection.
#include "../../src/game/ui/menu_layout.hpp"
#include "../../src/game/ui/menu_preferences.hpp"
#include <sstream>
#include <iostream>
#include <stdexcept>
using top::range::shell::MenuLayout;
int main() {
    auto read=[](const char* file) {
        std::istringstream saved(file),defaults("demo.convoy");
        top::range::shell::Preferences p;
        p.load(saved,defaults);
        return p;
    };
    auto old=read("random 83 30 12 1 1");
    if(read("").scene!="demo.convoy" || old.scene!="demo.convoy" || old.fps!=30 || old.volume!=12 ||
       read("random 83 60 30 1 1 v2").scene!="random" ||
       read("mod.forest 83 60 30 1 1").scene!="mod.forest" ||
       read("random 83 60 30 0 1").live || read("random 83 60 30 1 0").motion)
        throw std::runtime_error("Background preference migration");
    for(auto [w,h]:{std::pair{800,600},{1280,720},{1920,1080},{2560,1440},{3440,1440},{3840,2160}}) {
        for(int style=0;style<3;++style) {
            bool home=style==0,split=style==1;
            MenuLayout m(w,h,home,split);
            if(m.x+m.width>(split?m.right:m.margin) || m.y+(home?7:9)*m.row>h ||
               m.y-(home?4:2)*m.row<0) throw std::runtime_error("Page exceeds available space");
            for(int count:{0,1,5,7,12,100}) {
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
    std::cout<<"PASS menu bounds, scrolling and gaps at six resolutions\n";
}
