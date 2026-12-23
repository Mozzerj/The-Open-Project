#pragma once
#include "inventory_menu.hpp"
#include "kit_art.hpp"

namespace top::range {
class InventorySheet : public KitArt {
    static constexpr unsigned white=0xf0f4f3,dim=0xa3b1b8,mint=0x8cdeca,edge=0x354149,
        base=0x161e24,row=0x242e35,over=0x34444d,focus=0x204641;
    static std::string decimal(int n) { return std::to_string(n/10)+"."+std::to_string(n%10); }
    static std::string name(Item k) { return items[int(k)].name; }
    void key(int x,int w,const std::string& label) {
        tile(x,674,w,26,5,edge);
        text(x+8,692,label,13,white,true);
    }
    void slot(const PanelState& s,int x,int y,int w,Store dest,const char* label) {
        int id=s.kit.first(dest);
        bool mount=dest>=Store::optic;
        bool selected=id!=-1 && s.selected==id;
        bool target=s.selected>=0 && s.kit.info(s.selected).socket==dest;
        bool hover=s.column==dest;
        int h=mount ? 53 : 85;
        tile(x,y,w,h,7,selected || target ? mint : edge);
        tile(x+1,y+1,w-2,h-2,6,selected || target ? focus : hover ? over : row);
        if(mount) {
            if(id>=0) icon(x+30,y+26,s.kit.kinds[id]);
            else {
                disc(x+28,y+26,15,edge);
                line(x+22,y+26,x+34,y+26,1.5f,dim);
                line(x+28,y+20,x+28,y+32,1.5f,dim);
            }
            text(x+55,y+20,label,11,dim,true);
            text(x+55,y+39,id<0 ? "Empty" : name(s.kit.kinds[id]),15,id<0 ? dim : white,true);
        } else {
            if(id>=0) icon(x+35,y+32,s.kit.kinds[id]);
            else {line(x+30,y+32,x+40,y+32,2,dim);line(x+35,y+27,x+35,y+37,2,dim);}
            text(x+9,y+72,label,12,id<0 ? dim : white);
        }
    }
    void equipment(const PanelState& s) {
        const char* labels[]{"Helmet","Goggles","Radio","Compass"};
        for(int i=0;i<4;++i) slot(s,16+i*77,60,71,s.sockets[i],labels[i]);
        tile(16,153,302,72,7,base);
        for(int i:{38,58}) {
            tile(i,173,17,32,6,steel);tile(i+2,170,13,11,3,dark);
            tile(i,186,17,17,4,moss);tile(i+2,198,13,4,2,lens);
        }
        text(94,181,"OBSERVATION",11,dim,true);
        text(94,204,"4x rangefinder",17,white,true);
        tile(331,60,618,104,8,base);
        text(346,81,"CARBINE",11,dim,true);
        profile(407,108,s.kit.fittings(),s.kit.seated()!=-1);
        const char* mounts[]{"MUZZLE","LOWER RAIL","OPTIC"};
        for(int i=0;i<3;++i) slot(s,s.mountX(i),172,198,s.mounts[i],mounts[i]);
        tile(961,60,303,165,8,base);
        text(980,85,"AMMUNITION",12,dim,true);
        text(980,120,s.kit.seated()<0 ? "--" : std::to_string(s.kit.loaded()),29,white,true);
        text(1025,119,"/ 20",16,dim);
        text(1101,116,s.chambered ? "1 in chamber" : "Chamber empty",14,mint,true);
        for(int i=0;i<20;++i) tile(980+i*13,132,10,5,2,i<s.kit.loaded() ? mint : edge);
        text(980,160,std::to_string(s.kit.carried())+" rounds in reserve",14,dim);
        bool busy=s.kit.work.active() || s.loading;
        tile(975,175,275,40,6,busy ? edge : s.repack ? focus : mint);
        text(1029,201,busy ? "Handling equipment" : s.repack ? "Exit repack mode" : "Repack magazines",
             16,busy || s.repack ? white : 0x102420,true);
    }
    void storage(const PanelState& s,int c) {
        const char* labels[]{"Crate","Uniform","Vest","Backpack"};
        int x=s.leftEdge(c);
        auto dest=Store(c);
        bool locked=c==0 && !s.nearCrate;
        bool target=s.column==dest && s.selected>=0;
        int volume=s.kit.used(dest),limit=s.kit.limit(dest);
        box(x,237,303,417,target ? mint : edge);
        box(x+1,238,301,415,0x0c141a,210);
        box(x+1,238,301,44,base);
        text(x+15,266,labels[c],18,white,true);
        if(!c && !locked) {
            text(x+85,265,s.filters[s.filter],11,mint,true);
            line(x+152,258,x+156,262,1.5f,mint);line(x+156,262,x+160,258,1.5f,mint);
        }
        if(locked) {
            text(x+16,323,"No crate in reach",16,dim,true);
            text(x+16,348,"Look at a nearby case before opening",13,dim);
            text(x+16,367,"your inventory.",13,dim);
            return;
        }
        text(x+191,265,decimal(volume)+" / "+decimal(limit)+" L",13,dim);
        box(x+1,282,301,3,edge);
        box(x+1,282,301*volume/limit,3,volume==limit ? 0xeabe76 : mint);
        if(!s.total(c)) text(x+16,324,c==0 && s.filter ? "No matches" : "Empty",15,dim);
        for(int i=0;i<s.rows;++i) {
            int id=s.item(c,i+s.scroll[c]);
            if(id<0) break;
            int y=s.top+s.row*i;
            auto kind=s.kit.kinds[id];
            const auto& task=s.kit.work.transfer;
            bool active=s.selected==id || task.id==id || task.target==id;
            bool available=!s.repack || (kind==Item::mag && c && (s.selected<0 ?
                s.kit.rounds[id]>0 : s.kit.rounds[id]<Inventory::capacity));
            tile(x+8,y,287,47,5,active ? focus : s.hover==id ? over : row);
            if(active) tile(x+8,y+4,3,39,1,mint);
            icon(x+36,y+23,kind);
            text(x+65,y+20,name(kind),15,available ? white : dim,true);
            text(x+65,y+38,decimal(s.kit.info(id).volume)+" L    /    "+std::to_string(s.kit.grams(id))+" g",12,dim);
            if(kind==Item::mag) text(x+202,y+28,std::to_string(s.kit.rounds[id])+"/20",14,mint,true);
            int n=s.quantity(id);
            if(n>1) text(x+262,y+28,"x"+std::to_string(n),13,white,true);
        }
        if(s.maxScroll(c)) {
            int h=350*s.rows/s.total(c);
            tile(x+297,294+(350-h)*s.scroll[c]/s.maxScroll(c),4,h,2,mint);
        }
    }
    void footer(const PanelState& s) {
        box(0,665,1280,55,0x10171c);
        box(0,665,1280,1,edge);
        const char* errors[]{"","Item moved","Crate out of reach","No room in destination",
                              "Incompatible item or slot","Hands busy","Source magazine is empty"};
        std::string message;
        unsigned colour=mint;
        auto task=s.kit.work;
        if(s.loading) message="Reloading";
        else if(task.active()) {
            int a=task.transfer.id,b=task.transfer.target;
            if(b<0) message="Changing "+name(s.kit.kinds[a])+"    /    "+decimal(task.ticks/10)+" s";
            else message="Repacking    /    Source "+std::to_string(s.kit.rounds[a])+"    /    Destination "+
                         std::to_string(s.kit.rounds[b])+" of 20";
        } else if(s.result!=Result::ok) { message=errors[int(s.result)]; colour=0xf3b27c; }
        else if(s.repack) message=s.selected<0 ? "Select a carried magazine to take rounds from" :
                                                "Select a different magazine to fill";
        else if(s.selected>=0) message=name(s.kit.kinds[s.selected])+" selected. Choose a destination.";
        else if(s.hover>=0 && s.kit.kinds[s.hover]==Item::brake) message="Muzzle brake    /    Less recoil, longer barrel clearance";
        else if(s.hover>=0 && s.kit.kinds[s.hover]==Item::grip) message="Vertical grip    /    Reduced recoil from the support hand";
        else if(s.hover>=0 && s.kit.kinds[s.hover]==Item::reflex) message="Reflex sight    /    Unmagnified red dot";
        else { message="Drag equipment or click an item and its destination."; colour=dim; }
        text(22,699,message,15,colour);
        key(976,47,"RMB");text(1034,693,"Cancel",14,dim);
        key(1122,43,"Esc");text(1176,693,"Close",14,dim);
    }
public:
    void paint(const PanelState& s) {
        pixels.resize(s.width*s.height);
        box(0,0,1280,720,0x080f16,206);
        box(0,0,1280,48,0x10171c);
        for(int i=0;i<3;++i) line(20+7*i,32,27+7*i,16,4,mint);
        text(56,32,"Equipment",23,white,true);
        text(221,30,"RIDGE   /   01",12,dim,true);
        text(1010,30,"Carried load",14,dim);
        text(1114,31,decimal((s.kit.load(s.chambered)+50)/100)+" kg",18,mint,true);
        box(1209,11,1,26,edge);
        line(1234,17,1248,31,2,white);line(1248,17,1234,31,2,white);
        equipment(s);
        for(int c=0;c<4;++c) storage(s,c);
        footer(s);
    }
};
} // namespace top::range
