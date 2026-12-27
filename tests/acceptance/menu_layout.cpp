// Exercise the same desktop layout used by GDI drawing and pointer selection.
#include "../../src/game/ui/menu_layout.hpp"
#include <iostream>
#include <stdexcept>
using top::range::shell::MenuLayout;
int main() {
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
