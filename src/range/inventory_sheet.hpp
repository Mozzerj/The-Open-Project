#pragma once
#include "inventory_menu.hpp"
#include "kit_art.hpp"

namespace top::range {
class InventorySheet : public KitArt {
    static constexpr unsigned white=0xeeede7,dim=0xb2b4ac,accent=0xc3c99c,edge=0x52554d,
        base=0x22251f,row=0x1c1f1c,over=0x43463b,focus=0x565b43;
    static std::string decimal(int n) { return std::to_string(n/10)+"."+std::to_string(n%10); }
    static std::string name(Item k) { return items[int(k)].name; }
    void key(int x,int w,const std::string& label) {
        box(x,674,w,26,edge);
        text(x+8,692,label,13,white,true);
    }
    void slot(const PanelState& s,int x,int y,int w,Store dest,const char* label) {
        int id=s.kit.first(dest);
        bool mount=top::range::mount(dest);
        if(mount && !s.kit.hasRifle()) return;
        bool selected=id!=-1 && s.selected==id;
        bool target=s.selected>=0 && s.kit.info(s.selected).socket==dest;
        bool hover=s.column==dest;
        int h=mount ? 53 : 85;
        box(x,y,w,h,selected || target ? accent : 0x494c44,210);
        box(x+1,y+1,w-2,h-2,selected || target ? focus : hover ? over : row,215);
        if(mount) {
            if(id>=0) icon(x+30,y+26,s.kit.kind(id),s.kit);
            else {
                line(x+22,y+26,x+34,y+26,1.5f,dim);
                line(x+28,y+20,x+28,y+32,1.5f,dim);
            }
            text(x+55,y+20,label,11,dim,true);
            text(x+55,y+39,id<0 ? "Empty" : name(s.kit.kind(id)),15,id<0 ? dim : white);
        } else {
            if(id>=0) icon(x+35,y+32,s.kit.kind(id),s.kit);
            else {line(x+30,y+32,x+40,y+32,2,dim);line(x+35,y+27,x+35,y+37,2,dim);}
            text(x+9,y+72,label,12,id<0 ? dim : white);
        }
    }
    static constexpr unsigned amber=0xd89459;
    void sequence(const Inventory& kit,int id,int x,int y,int step) {
        for(int i=0;i<Inventory::capacity;++i) {
            auto type=kit.nextRound(id,i);
            box(x+i*step,y,step-2,6,type==Ammo::ball ? accent : type==Ammo::tracer ? amber : edge);
        }
    }
    static const char* loadName(const Inventory& kit,int id) {
        Ammo first=kit.nextRound(id);
        for(int i=1;i<kit.rounds(id);++i) if(kit.nextRound(id,i)!=first) return "Mixed";
        return first==Ammo::ball ? "Ball" : first==Ammo::tracer ? "Tracer" : "Empty";
    }
    void equipment(const PanelState& s) {
        const char* labels[]{"Helmet","Goggles","Radio","Compass"};
        for(int i=0;i<4;++i) slot(s,16+i*77,60,71,s.sockets[i],labels[i]);
        auto surface=[&](Store slot) {
            int id=s.kit.first(slot);
            if(id>=0 && id==s.selected) return focus;
            return s.column==slot ? over : base;
        };
        box(16,153,302,72,surface(Store::observer),211);
        if(s.kit.hasFinder()) icon(57,189,Item::finder,s.kit);
        text(94,181,"OBSERVATION",11,dim,true);
        text(94,204,s.kit.hasFinder() ? "4x rangefinder" : "Equip rangefinder",17,white,true);
        box(331,60,618,104,surface(Store::primary),230);
        text(346,81,"CARBINE",11,dim,true);
        bool armed=s.kit.hasRifle();
        if(armed) icon(640,111,Item::rifle,s.kit,true);
        else text(579,118,"Equip carbine",17,dim,true);
        const char* mounts[]{"MUZZLE","LOWER RAIL","OPTIC"};
        for(int i=0;i<3;++i) slot(s,s.mountX(i),172,198,s.mounts[i],mounts[i]);
        box(961,60,303,165,base,220);
        text(980,85,"AMMUNITION",12,dim,true);
        text(980,120,!armed || s.kit.seated()<0 ? "--" : std::to_string(s.kit.loaded()),29,white,true);
        text(1025,119,"/ 20",16,dim);
        auto type=armed ? ammoType(s.kit.chamber()) : Ammo::empty;
        text(1090,116,type==Ammo::tracer ? "Tracer in chamber" : type==Ammo::ball ?
             "Ball in chamber" : "Chamber empty",14,type==Ammo::tracer ? amber : accent,true);
        sequence(s.kit,armed ? s.kit.seated() : -1,980,132,13);
        text(980,161,std::to_string(s.kit.carried())+" reserve",14,dim);
        text(1110,161,"Ball",14,accent,true);
        text(1170,161,"Tracer",14,amber,true);
        bool busy=s.kit.work.active() || s.loading;
        box(975,175,275,40,busy ? edge : s.repack ? 0x74794f : 0x51573e);
        text(1029,201,busy ? "Handling equipment" : s.repack ? "Exit repack mode" : "Repack magazines",
             15,white,true);
    }
    void storage(const PanelState& s,int c) {
        const char* labels[]{"Crate","Uniform","Vest","Backpack"};
        int x=s.leftEdge(c);
        auto dest=s.storage(c);
        bool ground=dest==Store::ground;
        bool inside=!c && s.opened!=Store::none;
        auto socket=s.garments[c];
        int worn=c ? s.kit.first(socket) : -1;
        bool selected=worn>=0 && s.selected==worn;
        bool match=c && s.selected>=0 && s.kit.info(s.selected).socket==socket;
        bool target=match || (s.selected>=0 && dest!=Store::none && s.column==dest);
        int volume=s.kit.used(dest),limit=s.kit.limit(dest);
        box(x,237,303,417,target ? accent : edge,185);
        box(x+1,238,301,415,0x0d0f0d,174);
        box(x+1,238,301,44,selected || match ? focus : c && s.column==socket ? over : 0x2c2f29,236);
        if(inside) {
            box(x+6,244,s.backWidth-6,31,over);
            line(x+14,259,x+19,254,1.5f,accent);
            line(x+14,259,x+19,264,1.5f,accent);
            text(x+24,264,s.ground ? "Ground" : s.label(),12,accent,true);
            text(x+92,257,s.kit.info(s.kit.owner(dest)).name,15,white,true);
            text(x+92,274,decimal(volume)+" / "+decimal(limit)+" L",12,dim);
        } else if(worn>=0) {
            icon(x+30,260,s.kit.kind(worn),s.kit);
            text(x+57,265,name(s.kit.kind(worn)),15,white,true);
        } else text(x+15,266,ground ? "Ground" : c ? labels[c] : s.label(),18,white,true);
        if(!c && !ground && !inside && !s.nearby.hasSource()) {
            text(x+85,265,s.filters[s.filter],11,accent,true);
            line(x+152,258,x+156,262,1.5f,accent);line(x+156,262,x+160,258,1.5f,accent);
        }
        if(!c && !inside && s.external()) {
            box(222,244,87,31,over);
            text(239,265,ground ? s.label() : "Ground",14,accent,true);
        } else if(worn>=0) text(x+201,265,decimal(volume)+" / "+decimal(limit)+" L",13,dim);
        box(x+1,282,301,2,edge);
        if(limit) box(x+1,282,301*volume/limit,2,volume==limit ? amber : 0x9da580);
        if(dest==Store::none) {
            text(x+16,324,std::string("Equip a ")+(c==1 ? "uniform" : c==2 ? "vest" : "backpack"),15,dim);
            return;
        }
        if(!s.total(c)) {
            text(x+16,324,ground ? "Drop equipment here" : !c && !inside && s.filter ? "No matches" : "Empty",15,dim);
            if(ground) text(x+16,348,"Look down at nearby items to pick up.",13,dim);
        }
        for(int i=0;i<s.rows;++i) {
            int id=s.item(c,i+s.scroll[c]);
            if(id<0) break;
            int y=s.top+s.row*i;
            auto kind=s.kit.kind(id);
            const auto& task=s.kit.work.transfer;
            bool active=s.selected==id || task.id==id || task.target==id;
            bool available=!s.repack || (kind==Item::mag && c && (s.selected<0 ?
                s.kit.rounds(id)>0 : s.kit.rounds(id)<Inventory::capacity));
            box(x+2,y-1,299,50,active ? focus : s.hover==id ? over : row,active || s.hover==id ? 235 : 206);
            box(x+9,y+48,284,1,edge,145);
            if(active) box(x+8,y+4,3,39,accent);
            icon(x+36,y+23,kind,s.kit,false,id);
            auto title=kind==Item::mag ? std::string(loadName(s.kit,id))+" magazine" : name(kind);
            text(x+65,y+20,title,16,available ? white : dim);
            if(kind==Item::mag) {
                sequence(s.kit,id,x+65,y+30,6);
                text(x+202,y+28,std::to_string(s.kit.rounds(id))+"/20",14,accent,true);
            } else if(wearable(s.kit.info(id).socket)) {
                auto store=contentsOf(id);
                if(!c && !inside) {
                    if(s.column==store) box(x+s.openX,y+8,s.openWidth,31,focus);
                    line(x+282,y+20,x+286,y+24,1.3f,accent);
                    line(x+286,y+24,x+282,y+28,1.3f,accent);
                    text(x+s.openX+6,y+28,"Open",13,accent,true);
                }
                text(x+65,y+38,decimal(s.kit.used(store))+" / "+decimal(s.kit.limit(store))+" L    /    "+
                     std::to_string(s.kit.inside(store))+" inside",12,dim);
            } else if(kind==Item::rifle) {
                text(x+65,y+38,std::to_string(s.kit.loaded(id))+" in magazine    /    "+
                     (s.kit.chamber(id) ? "1 chambered" : "Chamber empty"),12,dim);
            } else if(kind==Item::finder) text(x+65,y+38,"Observation slot",12,dim);
            else text(x+65,y+38,decimal(s.kit.info(id).volume)+" L    /    "+std::to_string(s.kit.grams(id))+" g",12,dim);
            int n=s.quantity(id);
            if(n>1) text(x+262,y+28,"x"+std::to_string(n),13,white,true);
        }
        if(s.maxScroll(c)) {
            int h=350*s.rows/s.total(c);
            box(x+297,294+(350-h)*s.scroll[c]/s.maxScroll(c),4,h,accent);
        }
    }
    void footer(const PanelState& s) {
        box(0,665,1280,55,0x111310);
        box(0,665,1280,1,edge);
        const char* errors[]{"","Item moved","Equipment out of reach","No room in destination",
                              "Incompatible item or slot","Hands busy","Source magazine is empty","No clear ground within reach"};
        std::string message;
        unsigned colour=accent;
        auto task=s.kit.work;
        if(s.loading) message="Reloading";
        else if(task.active()) {
            int a=task.transfer.id,b=task.transfer.target;
            if(b<0) message="Changing "+name(s.kit.kind(a))+"    /    "+decimal(task.ticks/10)+" s";
            else message="Repacking    /    Source "+std::to_string(s.kit.rounds(a))+"    /    Destination "+
                         std::to_string(s.kit.rounds(b))+" of 20";
        } else if(s.result!=Result::ok) { message=errors[int(s.result)]; colour=0xf3b27c; }
        else if(s.repack) message=s.selected<0 ? "Select a carried magazine to take rounds from" :
                                                "Select another magazine to fill, or Shift-click for one round";
        else if(s.selected>=0 && wearable(s.kit.info(s.selected).socket))
            message=s.kit.where(s.selected).host==Store::player && wearable(s.kit.where(s.selected)) ? "Move to Ground or Crate. Contents stay inside." :
                "Drag onto the matching column to equip. Your current kit goes back in its place.";
        else if(s.selected>=0 && s.kit.where(s.selected)==Store::ground && s.kit.info(s.selected).socket!=Store::none)
            message="Drag to the matching equipment slot to equip.";
        else if(s.selected>=0) message=name(s.kit.kind(s.selected))+" selected. Choose a destination.";
        else if(s.hover>=0 && (s.kit.where(s.hover).host!=Store::player || !wearable(s.kit.where(s.hover))) && wearable(s.kit.info(s.hover).socket))
            message="Open to access contents, or drag the garment onto its column to equip.";
        else if(s.opened!=Store::none)
            message=s.ground ? "Drag items in or out. Select Ground to return." :
                               std::string("Drag items in or out. Select ")+s.label()+" to return.";
        else if(s.nearby.soldier && !s.ground)
            message="Open clothing to search it. Drag gear onto a matching slot to exchange it.";
        else if(s.hover>=0 && wearable(s.kit.info(s.hover).socket))
            message="Drag the garment to move it with its contents. Drop it on the matching column to swap.";
        else if(s.hover>=0 && s.kit.kind(s.hover)==Item::brake) message="Muzzle brake    /    Less recoil, longer barrel clearance";
        else if(s.hover>=0 && s.kit.kind(s.hover)==Item::grip) message="Vertical grip    /    Reduced recoil from the support hand";
        else if(s.hover>=0 && s.kit.kind(s.hover)==Item::reflex) message="Reflex sight    /    Unmagnified red dot";
        else { message="Drag a column header to move loaded gear.   /   Drag a magazine to the carbine to load it."; colour=dim; }
        text(22,699,message,15,colour);
        key(976,47,"RMB");text(1034,693,"Cancel",14,dim);
        key(1122,43,"Esc");text(1176,693,"Close",14,dim);
    }
public:
    void paint(const PanelState& s) {
        pixels.resize(s.width*s.height);
        box(0,0,1280,720,0x11130e,155);
        box(0,0,1280,48,0x111310);
        box(16,13,4,23,accent);
        text(31,32,"EQUIPMENT",21,white,true);
        text(1010,30,"Carried load",14,dim);
        text(1114,31,decimal((s.kit.load()+50)/100)+" kg",18,accent,true);
        box(1209,11,1,26,edge);
        line(1234,17,1248,31,2,white);line(1248,17,1234,31,2,white);
        equipment(s);
        for(int c=0;c<4;++c) storage(s,c);
        footer(s);
    }
};
} // namespace top::range
