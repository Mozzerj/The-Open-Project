#pragma once
#include "inventory_menu.hpp"
#include "kit_art.hpp"
#include "interaction_view.hpp"

namespace top::range {
class InventorySheet : public KitArt {
    static constexpr unsigned white=0xf3f4ee,dim=0xced1ca,accent=0xe5e8d9,edge=0xa6aaa6,
        base=0x101518,row=0x121718,over=0x384044,focus=0x49564e;
    static std::string decimal(int n) { return std::to_string(n/10)+"."+std::to_string(n%10); }
    static std::string name(Item k) { return items[int(k)].name; }
    void outline(int x,int y,int w,int h,unsigned colour,unsigned alpha=132) {
        box(x,y,w,1,colour,alpha);
        box(x,y+h-1,w,1,colour,alpha);
        box(x,y,1,h,colour,alpha);
        box(x+w-1,y,1,h,colour,alpha);
    }
    void progress(const PanelState& s,int id,int x,int y,int width) {
        const auto& work=s.kit.work;
        if(id<0 || !work.duration || (work.transfer.id!=id && work.transfer.target!=id)) return;
        int remaining=work.ticks;
        if(work.transfer.target>=0 && !work.transfer.single)
            remaining+=Inventory::roundTicks*(std::min(s.kit.rounds(work.transfer.id),
                s.kit.info(work.transfer.target).rounds-s.kit.rounds(work.transfer.target))-1);
        box(x,y,width,2,edge,120);
        box(x,y,width*std::clamp(work.duration-remaining,0,work.duration)/work.duration,2,white);
    }
    void key(int x,int w,const std::string& label) {
        outline(x,674,w,26,white,182);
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
        outline(x,y,w,h,selected || target ? white : edge,selected || target ? 245 : 105);
        box(x+1,y+1,w-2,h-2,selected || target ? focus : hover ? over : row,173);
        progress(s,id,x+1,y+h-3,w-2);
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
    void sequence(const Inventory& kit,int id,int x,int y) {
        int capacity=kit.info(id).rounds;
        for(int i=0;i<capacity;++i) {
            auto type=kit.nextRound(id,i);
            box(x+i*120/capacity,y,capacity==20 ? 4 : 2,5,type==Ammo::ball ? accent : type==Ammo::tracer ? amber : edge);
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
        box(16,153,302,72,surface(Store::observer),173);
        outline(16,153,302,72,edge,105);
        if(s.kit.hasFinder()) icon(57,189,Item::finder,s.kit);
        text(94,181,"OBSERVATION",11,dim,true);
        text(94,204,s.kit.hasFinder() ? "4x rangefinder" : "Equip rangefinder",17,white,true);
        box(331,60,618,104,surface(Store::primary),173);
        outline(331,60,618,104,edge,105);
        text(346,81,"CARBINE",11,dim,true);
        bool armed=s.kit.hasRifle();
        if(armed) icon(640,111,Item::rifle,s.kit,true);
        else text(579,118,"Equip carbine",17,dim,true);
        const char* mounts[]{"MUZZLE","LOWER RAIL","OPTIC"};
        for(int i=0;i<3;++i) slot(s,s.mountX(i),172,198,s.mounts[i],mounts[i]);
        if(armed && s.kit.seated()>=0) {
            int id=s.kit.seated();
            text(346,130,std::to_string(s.kit.rounds(id))+" / "+std::to_string(s.kit.info(id).rounds),13,white);
            sequence(s.kit,id,346,140);
        }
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
        outline(x,237,303,417,target ? white : edge,target ? 210 : 100);
        box(x+1,238,301,415,base,147);
        box(x+1,238,301,44,selected || match ? focus : c && s.column==socket ? over : base,211);
        if(inside) {
            outline(x+6,244,s.backWidth-6,31,edge);
            line(x+14,259,x+19,254,1.5f,accent);
            line(x+14,259,x+19,264,1.5f,accent);
            text(x+24,264,s.kit.kind(dest.host)==Item::aid ? "Back" : s.ground ? "Ground" : s.label(),12,accent,true);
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
            outline(222,244,87,31,edge);
            text(239,265,ground ? s.label() : "Ground",14,accent,true);
        } else if(worn>=0) text(x+201,265,decimal(volume)+" / "+decimal(limit)+" L",13,dim);
        box(x+1,282,301,1,edge,120);
        if(limit) box(x+1,282,301*volume/limit,1,volume==limit ? amber : accent);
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
            bool ammo=s.kit.holdsAmmo(id);
            bool receiver=ammo && s.hover==id && s.selected!=id && s.kit.holdsAmmo(s.selected);
            box(x+2,y-1,299,50,active ? focus : s.hover==id ? over : row,active || s.hover==id ? 213 : 155);
            box(x+9,y+48,284,1,edge,70);
            if(active || receiver) outline(x+2,y-1,299,50,white,200);
            progress(s,id,x+4,y+45,295);
            icon(x+36,y+23,kind,s.kit,false,id);
            auto title=ammo ? std::string(loadName(s.kit,id))+(kind==Item::mag ? " magazine" : " ammo box") : name(kind);
            text(x+65,y+20,title,15,white);
            if(ammo) {
                sequence(s.kit,id,x+65,y+30);
                text(x+213,y+28,std::to_string(s.kit.rounds(id))+" / "+std::to_string(s.kit.info(id).rounds),14,white);
            } else if(s.kit.info(id).litres10) {
                auto store=contentsOf(id);
                if((!c && !inside) || (kind==Item::aid && s.opened!=store)) {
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
        box(16,665,1248,44,base,178);
        const char* errors[]{"","Item moved","Equipment out of reach","No room in destination",
                              "Incompatible item or slot","Hands busy","Source is empty","No clear ground within reach"};
        std::string message;
        unsigned colour=accent;
        auto task=s.kit.work;
        if(s.loading) message="Reloading";
        else if(task.active()) {
            int a=task.transfer.id,b=task.transfer.target;
            if(b<0) message="Changing "+name(s.kit.kind(a))+"    /    "+decimal(task.ticks/10)+" s";
            else message="Repacking    /    "+std::to_string(s.kit.rounds(b))+" / "+std::to_string(s.kit.info(b).rounds);
        } else if(s.result!=Result::ok) { message=errors[int(s.result)]; colour=0xf3b27c; }
        else if(s.kit.holdsAmmo(s.selected) || (s.selected<0 && s.kit.holdsAmmo(s.hover)))
            message="Drag onto a magazine or box to transfer rounds.    Shift for one round.    Drop on storage to move the item.";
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
    // Five rows let either neighbour slide into place with one row
    // entering from outside the visible three. The last strip holds the key.
    void prompt(const InteractionPrompt& p) {
        constexpr const char* gear[]{"Equipment","Backpack","Supply case","Ground items"};
        constexpr const char* labels[]{"","Equipment","Examine","Check response","Check pulse",
            "Check breathing","Dress","Pressure dressing","Tourniquet","Splint","Chest seal"};
        constexpr const char* sites[]{"","head","torso","left arm","right arm","left leg","right leg"};
        constexpr const char* reports[]{"","No visible wound","Bleeding","Possible fracture","Treated",
            "Responsive","Unresponsive","Absent","Weak","Rapid","Steady","Laboured","Regular"};
        margin=0;
        pixels.assign(1280*192,0);
        for(int i=0;i<5;++i) {
            auto action=p.rows[i];
            if(action==Action::none) continue;
            std::string title=labels[int(action)];
            if(action==Action::equipment) title=gear[p.source];
            else if(i==2 && p.result!=Finding::none) {
                title=action==Action::pulse ? "Pulse" : action==Action::breathing ? "Breathing" : sites[int(p.site)];
                title+="  /  "+std::string(reports[int(p.result)]);
            } else title+="  /  "+std::string(sites[int(p.site)]);
            text(8,32*i+21,title,15,white,true);
            int end=0;
            for(int y=32*i;y<32*i+32;++y)
                for(int x=end;x<312;++x) if(pixels[y*1280+x]) end=x;
            // A spare texel stores the measured right edge in two-pixel units.
            pixels[32*i*1280+319]=unsigned((end+11)/2);
        }
        outline(3,6+160,52,20,white,185);
        text(p.working || p.self ? 14 : 9,180,p.working ? "RMB" : p.self ? "LMB" : "SPACE",12,white,true);
        for(int y=1;y<192;++y) std::copy_n(pixels.data()+y*1280,320,pixels.data()+y*320);
    }
    void paint(const PanelState& s) {
        pixels.resize(s.width*s.height);
        margin=320;
        box(-margin,0,s.width,s.height,0x060a0d,85);
        box(-304,60,304,593,base,194);
        outline(-304,60,304,593,edge,100);
        text(-288,89,"Self care",18,white,true);
        text(-121,88,"Drag to rotate",14,dim);
        box(-304,665,304,44,base,178);
        text(-288,692,"Wheel to select    /    Click to start",15,accent,true);
        equipment(s);
        for(int c=0;c<4;++c) storage(s,c);
        footer(s);
    }
};
} // namespace top::range
