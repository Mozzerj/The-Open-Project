#pragma once
#include "inventory_menu.hpp"
#include "lettering.hpp"
#include <string>
#include <vector>

namespace top::range {
// Original range pictograms. The sheet is rebuilt only when visible data changes.
class InventorySheet {
    static constexpr unsigned white=0xeff1ed,muted=0xaeb7ba,edge=0x666d70,
        gold=0xf2c470,ink=0x121619,slot=0x282e31,light=0x43494c;
    static std::string decimal(int n) { return std::to_string(n/10)+"."+std::to_string(n%10); }
    void box(int x,int y,int w,int h,unsigned rgb,unsigned opacity=255) {
        std::uint32_t value=(opacity<<24)|((rgb&255)<<16)|(rgb&0xff00)|(rgb>>16);
        for(int j=y;j<y+h;++j) std::fill_n(pixels.data()+j*1280+x,w,value);
    }
    void frame(int x,int y,int w,int h,unsigned fill,unsigned rim=edge,int opacity=240) {
        box(x,y,w,1,rim); box(x,y+h-1,w,1,rim);
        box(x,y,1,h,rim); box(x+w-1,y,1,h,rim);
        box(x+1,y+1,w-2,h-2,fill,opacity);
    }
    void text(int x,int y,const std::string& s,unsigned colour=white,int size=2) {
        for(char c:s) {
            letter(c,x,y,size,colour,[this](int a,int b,int w,int h,unsigned tint){box(a,b,w,h,tint);});
            x+=size*6;
        }
    }
    void icon(int x,int y,Item kind) {
        auto r=[&](int a,int b,int w,int h,unsigned col){box(x+a,y+b,w,h,col);};
        constexpr unsigned dark=0x111619,steel=0x737b7e,olive=0x767658,khaki=0xb4a77c;
        switch(kind) {
        case Item::mag:
            for(int i=0;i<36;++i) {
                int a=18-i*i/140;
                r(a,i+4,16,1,dark); r(a+1,i+4,13,1,i<9 ? 0x7b8180 : 0x454b4a);
                for(int j:{2,6,10}) r(a+j,i+4,2,1,i<9 ? 0x535856 : 0x272c2d);
            }
            r(8,39,19,4,dark); r(20,2,11,3,khaki); break;
        case Item::helmet:
            for(int j=0;j<18;++j) {
                int a=2+(17-j)*(17-j)/19;
                r(a,10+j,48-2*a,1,j<6 ? khaki : olive);
                r(40-a/2,16+j,4,1,dark);
            }
            r(2,27,44,4,dark); r(25,22,18,15,0x494e3c); r(28,25,11,9,olive);
            r(8,21,22,4,0x58593e); r(17,14,7,8,dark); break;
        case Item::goggles:
            r(2,14,44,15,dark);
            for(int a:{5,26}) {
                r(a,17,17,16,0x555546); r(a+1,18,15,13,0x121e20);
                r(a+2,19,13,6,0x405c61); r(a+2,19,7,2,0x9fb2ae);
            }
            break;
        case Item::radio:
            r(14,1,3,17,dark); r(26,11,6,5,steel); r(11,15,25,29,dark);
            r(13,17,21,24,0x414a41); r(16,19,15,7,0x93a99a);
            for(int j=29;j<40;j+=3) r(16,j,14,2,dark);
            break;
        case Item::compass:
            for(int j=-19;j<=19;++j) {
                int a=int(std::sqrt(361-j*j));
                r(24-a,24+j,2*a+1,1,olive);
                if(a>4) r(27-a,24+j,2*a-5,1,dark);
            }
            for(int j=0;j<13;++j) {
                r(24+j/3,24-j,3,1,0xe2784e); r(23-j/3,24+j,3,1,white);
            }
            r(13,23,6,1,white);r(30,23,6,1,white);break;
        case Item::aid:
        case Item::dressing:
            r(8,7,32,35,dark); r(9,8,29,32,kind==Item::aid ? 0xb69139 : 0xbcb69e);
            r(10,10,26,3,kind==Item::aid ? gold : white);r(10,35,27,3,0x665839);
            r(21,16,5,16,0x7b3726);r(16,21,15,5,0x7b3726);break;
        case Item::water:
            r(18,3,12,7,dark);r(15,10,18,32,olive);r(10,15,28,24,olive);
            r(11,19,26,18,0x545a40);r(14,22,20,4,khaki);r(22,20,4,10,dark);break;
        case Item::tools:
            r(14,7,20,14,dark);r(17,10,14,5,light);r(3,14,42,26,dark);
            r(4,16,40,21,0x706752);r(4,22,40,4,0x413f36);
            for(int a:{10,32}) r(a,20,5,9,khaki);
            break;
        }
    }
    void carrier(int x,int y,int col) {
        constexpr unsigned tan=0x948568,green=0x5d6550,brown=0x504b3f;
        if(col==0) {
            box(x,y+12,58,36,green);box(x,y+12,58,7,0x909671);
            box(x+21,y+26,16,7,gold);
            for(int n:{7,45}) box(x+n,y+11,6,38,ink);
        } else if(col==1) {
            box(x+10,y+5,38,48,green);box(x+2,y+7,54,20,green);
            box(x+23,y+4,12,7,ink);box(x+28,y+10,2,43,brown);
            for(int n:{12,33}) {box(x+n,y+18,13,14,brown);box(x+n,y+18,13,5,0x888b6d);}
            box(x+10,y+43,38,5,brown);
        } else if(col==2) {
            box(x+10,y+3,9,21,tan);box(x+39,y+3,9,21,tan);
            box(x+6,y+17,46,36,brown);box(x+10,y+15,38,19,tan);
            for(int i=18;i<32;i+=5) box(x+13,y+i,32,2,0x6b5a43);
            for(int i=9;i<50;i+=14) {box(x+i,y+33,12,17,tan);box(x+i,y+33,12,5,0xb6a585);}
        } else {
            box(x+15,y+1,28,14,ink);box(x+7,y+8,44,46,green);
            box(x+10,y+9,38,12,0x84846b);box(x+11,y+28,36,23,0x414a39);
            for(int n:{15,38}) box(x+n,y+10,5,34,brown);
            box(x+12,y+31,34,5,0x757958);
        }
    }
    void weapons(const PanelState& s) {
        for(int c=1;c<4;++c) {
            int x=s.leftEdge(c);
            frame(x,46,307,89,slot);
            text(x+10,54,c==1 ? "PRIMARY" : c==2 ? "LAUNCHER" : "SIDEARM",muted,1);
            if(c==1) {
                box(x+28,89,247,7,0x0b0f10);box(x+78,80,133,20,ink);
                box(x+75,79,136,3,0x7b807b);box(x+78,83,65,11,0x515748);
                for(int i=0;i<8;++i) box(x+82+i*8,86,4,5,ink);
                box(x+145,83,62,13,0x353c39);box(x+155,66,32,13,0x111517);
                box(x+159,65,21,3,0x6e7677);box(x+178,98,17,14,ink);
                box(x+180,100,12,9,slot);box(x+225,84,47,18,0x40463e);
                box(x+264,84,10,28,ink);box(x+30,87,24,11,ink);
                for(int i=0;i<22;++i) {
                    box(x+193+i/3,98+i,11,1,ink);
                    if(s.kit.seated()!=-1) box(x+155-i/4,99+i,17,1,0x080c0e);
                }
            } else if(c==2) {
                box(x+42,82,221,20,light);box(x+48,76,15,31,light);
                box(x+237,77,30,30,light);box(x+106,71,34,13,light);
            } else {
                box(x+102,74,93,19,light);box(x+141,90,23,17,light);
                box(x+144,94,16,10,slot);
                for(int i=0;i<29;++i) box(x+162+i/4,90+i,22,1,light);
            }
            for(int i=0;i<5;++i) {
                int a=x+i*62;
                frame(a,139,59,38,slot,0x484e50);
                unsigned tint=c==1 && (i==1 || (i==4 && s.kit.seated()!=-1)) ? muted : light;
                if(i==4) {
                    for(int j=0;j<20;++j) box(a+26-j/5,148+j,10,1,tint);
                } else {
                    box(a+14,155,31,7,tint);
                    if(i==1) {box(a+19,151,20,12,tint);box(a+24,163,10,4,tint);}
                    if(i==2) box(a+25,162,7,8,tint);
                    if(i==3) box(a+18,152,23,7,tint);
                }
            }
        }
    }
public:
    std::vector<std::uint32_t> pixels;
    void paint(const PanelState& s) {
        pixels.resize(1280*720);
        box(0,0,1280,720,0x070c10,182);
        box(0,0,1280,34,ink);
        for(int i=0;i<3;++i) box(13,9+6*i,19-4*i,3,gold);
        text(46,10,"RIDGE  /  EQUIPMENT");
        text(992,10,decimal((s.kit.load(s.chambered)+50)/100)+" KG",gold);
        text(1158,10,"CLOSE",muted);
        for(int i=0;i<15;++i) { box(1249+i,10+i,3,2,white); box(1263-i,10+i,3,2,white); }
        for(int c=0;c<4;++c) {
            Store slotId=s.sockets[c];
            int x=10+c*77,id=s.kit.first(slotId);
            frame(x,46,70,68,slot,s.column==slotId || (id>=0 && id==s.selected) ? gold : edge);
            if(id>=0) icon(x+11,50,s.kit.kinds[id]);
            const char* names[]{"HEAD","EYES","RADIO","COMPASS"};
            text(x+35-int(std::string(names[c]).size())*3,101,names[c],muted,1);
        }
        frame(10,121,301,56,slot);
        for(int a:{26,48}) {
            box(a,134,19,28,ink);box(a+2,138,15,18,0x575e4c);box(a+3,134,13,4,0x819398);
        }
        text(80,142,"RANGEFINDER");
        text(255,142,"4X",muted);
        weapons(s);
        const char* labels[]{"CRATE","UNIFORM","VEST","BACKPACK"};
        for(int c=0;c<4;++c) {
            int x=s.leftEdge(c);
            Store dest=Store(c);
            bool locked=c==0 && !s.nearCrate;
            unsigned border=s.column==dest && s.selected>=0 ? gold : edge;
            if(c==0 && !locked) {
                frame(x,191,73,65,slot,border);
                carrier(x+8,194,c);
                text(x+86,216,labels[c]);
                frame(x,256,307,25,ink,border);
                text(x+10,262,s.filters[s.filter]);
                for(int k=0;k<7;++k) box(x+280+k,265+k,15-2*k,1,muted);
            } else {
                frame(x+117,191,73,65,slot,border);
                carrier(x+125,194,c);
                text(x+153-int(std::string(labels[c]).size())*6,262,labels[c],locked ? muted : white);
            }
            frame(x,281,307,368,0x05080a,border,170);
            if(locked) {
                text(x+39,320,"LOOK AT THE CRATE",muted);
                text(x+58,346,"WITHIN REACH",muted);
                continue;
            }
            for(int row=0;row<s.rows;++row) {
                int id=s.item(c,row+s.scroll[c]);
                if(id<0) break;
                int y=s.top+row*s.row;
                bool selected=id==s.selected;
                box(x+1,y,305,51,selected ? 0x71603c : s.hover==id ? 0x535c5f : 0x32383a,230);
                if(selected || id==s.hover) box(x+1,y,4,51,selected ? gold : white);
                icon(x+7,y+1,s.kit.kinds[id]);
                text(x+60,y+11,s.kit.info(id).name);
                text(x+60,y+33,decimal(s.kit.info(id).volume)+" L   /   "+std::to_string(s.kit.grams(id))+" G",muted,1);
                if(s.kit.kinds[id]==Item::mag)
                    text(x+185,y+11,std::to_string(s.kit.rounds[id])+"/20",gold);
                int quantity=s.quantity(id);
                if(quantity>1) text(x+266,y+18,"X"+std::to_string(quantity));
            }
            if(s.maxScroll(c)) {
                int h=364*s.rows/s.total(c);
                box(x+302,282+(364-h)*s.scroll[c]/s.maxScroll(c),4,h,white);
            }
            int used=s.kit.used(dest),limit=s.kit.limit(dest);
            frame(x,654,307,10,ink);
            box(x+2,656,303*used/limit,6,used==limit ? gold : muted);
            text(x+2,670,decimal(used)+" / "+decimal(limit)+" L",white,1);
        }
        box(0,688,1280,32,ink);
        const char* messages[]{"","ITEM HAS MOVED","CRATE OUT OF REACH","NO SPACE","INCOMPATIBLE SLOT","HANDS BUSY"};
        if(s.loading) text(14,697,"RELOADING",gold);
        else if(s.result!=Result::ok) text(14,697,messages[int(s.result)],gold);
        else text(14,697,s.selected<0 ? "DRAG ONE ITEM OR CLICK TO SELECT" : "CHOOSE DESTINATION     RMB CANCEL",muted);
        text(914,697,"RIFLE   "+std::to_string(s.kit.loaded())+"/20",white);
        text(1112,697,s.chambered ? "CHAMBER 1" : "CHAMBER 0",s.chambered ? gold : muted);
    }
};
} // namespace top::range
