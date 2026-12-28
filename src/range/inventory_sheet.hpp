// surface_data.hpp uses this file to draw slot contents, treatment choices and transfer progress.
// InventoryMenu supplies the selected slots. Kit art renders the item each slot actually holds.
#pragma once
#include "controls.hpp"
#include "session_assets.hpp"
#include "inventory_menu.hpp"
#include "kit_art.hpp"
#include "interaction_view.hpp"

namespace top::range {
class InventorySheet : public KitArt {
    unsigned white=assets().palette[0],dim=assets().palette[1],accent=assets().palette[2],edge=assets().palette[3],
        base=assets().palette[4],row=assets().palette[5],over=assets().palette[6],focus=assets().palette[7];
    static std::string decimal(int n) { return std::to_string(n/10)+"."+std::to_string(n%10); }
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
        outline(x,832,w,30,white,182);
        text(x+8,852,label,14,white,true);
    }
    void slot(const PanelState& s,int x,int y,int w,Store dest,const char* label) {
        int id=s.kit.first(dest);
        bool mount=top::range::mount(dest);
        if(mount && !s.kit.hasRifle()) return;
        bool selected=id!=-1 && s.selected==id;
        bool target=s.selected>=0 && s.kit.info(s.selected).socket==dest;
        bool hover=s.column==dest;
        int h=mount ? 64 : 104;
        outline(x,y,w,h,selected || target ? white : edge,selected || target ? 245 : 105);
        box(x+1,y+1,w-2,h-2,selected || target ? focus : hover ? over : row,173);
        progress(s,id,x+1,y+h-3,w-2);
        if(mount) {
            if(id>=0) icon(x+30,y+32,s.kit.kind(id),s.kit,false,id);
            else {
                line(x+22,y+32,x+34,y+32,1.5f,dim);
                line(x+28,y+26,x+28,y+38,1.5f,dim);
            }
            text(x+55,y+26,label,13,dim,true);
            text(x+55,y+48,id<0 ? "Empty" : std::string(s.kit.info(id).name),17,id<0 ? dim : white);
        } else {
            if(id>=0) icon(x+35,y+41,s.kit.kind(id),s.kit,false,id);
            else {line(x+30,y+41,x+40,y+41,2,dim);line(x+35,y+36,x+35,y+46,2,dim);}
            text(x+5,y+89,label,13,id<0 ? dim : white);
        }
    }
    static constexpr unsigned amber=0xd89459;
    void sequence(const Inventory& kit,int id,int x,int y) {
        if(!assets().exactAmmo)return;
        int capacity=kit.info(id).rounds;
        int samples=std::min(120,capacity);
        for(int i=0;i<samples;++i) {
            auto type=kit.nextRound(id,i*capacity/samples);
            box(x+i*120/samples,y,std::max(1,120/samples-1),5,type==Ammo::ball ? accent : type==Ammo::tracer ? amber : edge);
        }
    }
    static const char* loadName(const Inventory& kit,int id) {
        auto& store=kit.ammoStore(id);
        if(store.count) if(auto p=kit.profile(store.order[0])) {
            for(int i=1;i<store.count;++i) if(kit.profile(store.order[i])!=p) return "Mixed";
            return p->name.c_str();
        }
        Ammo first=kit.nextRound(id);
        for(int i=1;i<kit.rounds(id);++i) if(kit.nextRound(id,i)!=first) return "Mixed";
        return first==Ammo::ball ? "Ball" : first==Ammo::tracer ? "Tracer" : "Empty";
    }
    void equipment(const PanelState& s) {
        for(int i=0;i<4;++i) slot(s,16+i*77,32,71,s.sockets[i],assets().labels[i].c_str());
        for(int i=0;i<4;++i) if(s.kit.capabilities(Store::player).accepts(s.clothing[i].slot))
            slot(s,961+i*77,32,71,s.clothing[i],assets().labels[7+i].c_str());
        auto surface=[&](Store slot) {
            int id=s.kit.first(slot);
            if(id>=0 && id==s.selected) return focus;
            return s.column==slot ? over : base;
        };
        box(16,148,302,92,surface(Store::observer),173);
        outline(16,148,302,92,edge,105);
        if(s.kit.hasFinder()) icon(57,194,Item::finder,s.kit,false,s.kit.first(Store::observer));
        text(94,184,"OBSERVATION",14,dim,true);
        text(94,211,s.kit.hasFinder() ? "4x rangefinder" : "Equip rangefinder",17,white,true);
        box(331,32,618,132,surface(Store::primary),173);
        outline(331,32,618,132,edge,105);
        text(346,58,s.kit.hasRifle()?s.kit.info(s.kit.primary()).name:"PRIMARY",14,dim,true);
        bool armed=s.kit.hasRifle();
        if(armed) icon(640,98,Item::rifle,s.kit,true);
        else text(579,104,"Equip weapon",17,dim,true);
        const char* mounts[]{"MUZZLE","LOWER RAIL","OPTIC"};
        for(int i=0;i<3;++i) slot(s,s.mountX(i),176,198,s.mounts[i],mounts[i]);
        if(armed && s.kit.seated()>=0) {
            int id=s.kit.seated();
            text(346,130,s.kit.estimate(id,assets().exactAmmo),15,white);
            sequence(s.kit,id,346,140);
        }
    }
    void storage(const PanelState& s,int c) {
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
        outline(x,s.header,303,s.bottom-s.header,target ? white : edge,target ? 210 : 100);
        box(x+1,s.header+1,301,s.bottom-s.header-2,base,147);
        box(x+1,s.header+1,301,s.top-s.header-11,selected || match ? focus : c && s.column==socket ? over : base,211);
        if(inside) {
            outline(x+6,268,s.backWidth-6,42,edge);
            line(x+14,289,x+19,284,1.5f,accent);
            line(x+14,289,x+19,294,1.5f,accent);
            text(x+24,294,s.kit.pouch(dest.host) ? "Back" : s.ground ? "Ground" : s.label(),12,accent,true);
            text(x+92,282,s.kit.info(s.kit.owner(dest)).name,18,white,true);
            text(x+92,306,decimal(volume)+" / "+decimal(limit)+" L",15,dim);
        } else if(worn>=0) {
            icon(x+30,289,s.kit.kind(worn),s.kit,false,worn);
            text(x+57,282,std::string(s.kit.info(worn).name),18,white,true);
        } else text(x+15,295,ground ? "Ground" : c ? assets().labels[c+3].c_str() : s.label(),18,white,true);
        if(!c && !ground && !inside && !s.nearby.hasSource()) {
            text(x+85,295,s.filters[s.filter],14,accent,true);
            line(x+152,288,x+156,292,1.5f,accent);line(x+156,292,x+160,288,1.5f,accent);
        }
        if(!c && !inside && s.external()) {
            outline(222,268,87,42,edge);
            text(239,295,ground ? s.label() : "Ground",14,accent,true);
        } else if(worn>=0) text(x+57,306,decimal(volume)+" / "+decimal(limit)+" L",15,dim);
        box(x+1,s.top-11,301,1,edge,120);
        if(limit) box(x+1,s.top-11,301*volume/limit,1,volume==limit ? amber : accent);
        if(dest==Store::none) {
            text(x+16,365,std::string("Equip a ")+(c==1 ? "uniform" : c==2 ? "vest" : "backpack"),17,dim);
            return;
        }
        if(!s.total(c)) {
            text(x+16,365,ground ? "Drop equipment here" : !c && !inside && s.filter ? "No matches" : "Empty",15,dim);
            if(ground) text(x+16,391,"Look down at nearby items to pick up.",15,dim);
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
            box(x+2,y,299,s.row,active ? focus : s.hover==id ? over : row,active || s.hover==id ? 213 : 155);
            box(x+9,y+s.row-2,284,1,edge,70);
            if(active || receiver) outline(x+2,y,299,s.row,white,200);
            progress(s,id,x+4,y+s.row-5,295);
            icon(x+36,y+32,kind,s.kit,false,id);
            auto title=std::string(s.kit.info(id).name);
            if(ammo) title+=" / "+std::string(loadName(s.kit,id));
            text(x+65,y+26,title,18,white);
            if(ammo) {
                sequence(s.kit,id,x+65,y+40);
                text(x+213,y+44,s.kit.estimate(id,assets().exactAmmo),15,white);
            } else if(s.kit.info(id).litres10) {
                auto store=contentsOf(id);
                if((!c && !inside) || ((s.kit.pouch(id) || s.kit.info(id).acceptCategory) && s.opened!=store)) {
                    if(s.column==store) box(x+s.openX,y+14,s.openWidth,37,focus);
                    line(x+282,y+28,x+286,y+32,1.3f,accent);
                    line(x+286,y+32,x+282,y+36,1.3f,accent);
                    text(x+s.openX+6,y+37,"Open",14,accent,true);
                }
                text(x+65,y+50,decimal(s.kit.used(store))+" / "+decimal(s.kit.limit(store))+" L    /    "+
                     std::to_string(s.kit.inside(store))+" inside",15,dim);
            } else if(kind==Item::rifle) {
                text(x+65,y+50,s.kit.estimate(s.kit.seated(id),assets().exactAmmo),15,dim);
            } else if(kind==Item::finder) text(x+65,y+50,"Observation slot",15,dim);
            else text(x+65,y+50,decimal(s.kit.info(id).volume)+" L    /    "+std::to_string(s.kit.grams(id))+" g",15,dim);
            int n=s.quantity(id);
            if(n>1) text(x+262,y+38,"x"+std::to_string(n),13,white,true);
        }
        if(s.maxScroll(c)) {
            int h=s.row*s.rows*s.rows/s.total(c);
            box(x+297,s.top+(s.row*s.rows-h)*s.scroll[c]/s.maxScroll(c),4,h,accent);
        }
    }
    void footer(const PanelState& s) {
        box(16,820,1248,54,base,178);
        const char* errors[]{"","Item moved","Equipment out of reach","No room in destination",
                              "Incompatible item or slot","Hands busy","Source is empty","No clear ground within reach"};
        std::string message;
        unsigned colour=accent;
        auto task=s.kit.work;
        if(s.loading) message="Reloading";
        else if(task.active()) {
            int a=task.transfer.id,b=task.transfer.target;
            if(b<0) message="Changing "+std::string(s.kit.info(a).name)+"    /    "+decimal(task.ticks/10)+" s";
            else message="Repacking    /    "+s.kit.estimate(b,assets().exactAmmo);
        } else if(s.result!=Result::ok) { message=errors[int(s.result)]; colour=0xf3b27c; }
        else if(s.kit.holdsAmmo(s.selected) || (s.selected<0 && s.kit.holdsAmmo(s.hover)))
            message="Drag between magazines or boxes to transfer rounds. Hold "+bind::profile.prompt(bind::Op::single)+" for one round.";
        else if(s.selected>=0 && wearable(s.kit.info(s.selected).socket))
            message=s.kit.where(s.selected).host==Store::player && wearable(s.kit.where(s.selected)) ? "Move to Ground or Crate. Contents stay inside." :
                "Drag onto the matching column to equip. Your current kit goes back in its place.";
        else if(s.selected>=0 && s.kit.where(s.selected)==Store::ground && s.kit.info(s.selected).socket!=Store::none)
            message="Drag to the matching equipment slot to equip.";
        else if(s.selected>=0) message=std::string(s.kit.info(s.selected).name)+" selected. Choose a destination.";
        else if(s.hover>=0 && (s.kit.where(s.hover).host!=Store::player || !wearable(s.kit.where(s.hover))) && wearable(s.kit.info(s.hover).socket))
            message="Open to access contents, or drag the garment onto its column to equip.";
        else if(s.opened!=Store::none)
            message=s.ground ? "Drag items in or out. Select Ground to return." :
                               std::string("Drag items in or out. Select ")+s.label()+" to return.";
        else if(s.nearby.soldier && !s.ground)
            message="Open clothing to search it. Drag gear onto a matching slot to exchange it.";
        else if(s.hover>=0 && wearable(s.kit.info(s.hover).socket))
            message="Drag clothing with its contents. Drop on the matching column to swap.";
        else if(s.hover>=0 && s.kit.kind(s.hover)==Item::brake) message="Muzzle brake    /    Less recoil, longer barrel clearance";
        else if(s.hover>=0 && s.kit.kind(s.hover)==Item::grip) message="Vertical grip    /    Reduced recoil from the support hand";
        else if(s.hover>=0 && s.kit.kind(s.hover)==Item::reflex) message="Reflex sight    /    Unmagnified red dot";
        else if(!s.objective.empty()) message=s.objective;
        else { message="Drag a header to move gear with its contents. Drag a magazine to the carbine to load."; colour=dim; }
        text(32,853,message,17,colour);
        key(976,47,bind::profile.prompt(bind::Op::cancel));text(1034,853,"Cancel",16,dim);
        key(1122,43,"Esc");text(1176,853,"Close",16,dim);
    }
public:
    // Five rows let either neighbour slide into place with one row
    // entering from outside the visible three. The last strip holds the key.
    void prompt(const InteractionPrompt& p) {
        constexpr const char* gear[]{"Equipment","Backpack","Supply case","Ground items"};
        constexpr const char* labels[]{"","Equipment","Examine","Check response","Check pulse",
            "Check breathing","Dress","Pressure dressing","Tourniquet","Splint","Chest seal",
            "Open","Close","Locked","Grab (hold)","Carry","Push / pull (hold)","Place","Drop","Throw","Release",
            "Drag casualty","Shoulder carry","Set down","Accept help","Decline help",
            "Drive","Ride","Get out","Secure case","Unload case",
            "Open door","Close door","Lower step","Raise step","Open hatch","Close hatch",
            "Climb in","Climb out","Commander","Gunner","Leave seat","Open visor","Close visor","Request controls","Give controls","Emergency takeover",
            "Inspect","Basic repair","Field repair","Reconstruct / repair","Extinguish","Refuel","Charge battery","Restock","Refill extinguisher",
            "Stop work","Take cable","Attach cable","Anchor cable","Winch / stop","Pay out","Disconnect","Fit tow bar","Secure load","Release load","Swap seat / rack","Shut down engines","Operate"};
        static_assert(std::size(labels)==int(Action::count));
        constexpr const char* sites[]{"","head","torso","left arm","right arm","left leg","right leg"};
        constexpr const char* reports[]{"","No visible wound","Bleeding","Possible fracture","Treated",
            "Responsive","Unresponsive","Absent","Weak","Rapid","Steady","Laboured","Regular"};
        margin=0;
        pixels.assign(1280*192,0);
        for(int i=0;i<5;++i) {
            auto action=p.rows[i];
            bool report=i==2 && p.self && action==Action::none && !p.detail.empty();
            if(action==Action::none && !report)continue;
            std::string title=labels[int(action)];
            if(report)title=p.detail;
            else if(action==Action::equipment) title=gear[p.source];
            else if(i==2 && p.result!=Finding::none) {
                title=action==Action::pulse ? "Pulse" : action==Action::breathing ? "Breathing" : sites[int(p.site)];
                title+="  /  "+std::string(reports[int(p.result)]);
            } else if(action<Action::open) title+="  /  "+std::string(sites[int(p.site)]);
            if(i==2 && action>=Action::inspectVehicle && !p.detail.empty()) title+=" / "+p.detail;
            text(8,32*i+21,title,15,white,true);
            int end=0;
            for(int y=32*i;y<32*i+32;++y)
                for(int x=end;x<312;++x) if(pixels[y*1280+x]) end=x;
            // A spare texel stores the measured right edge in two-pixel units.
            pixels[32*i*1280+319]=unsigned((end+11)/2);
        }
        if(p.rows[2]!=Action::none){
        outline(3,6+160,52,20,white,185);
        text(p.working || p.self ? 14 : 9,180,bind::profile.prompt(p.working ? bind::Op::cancel : p.self ? bind::Op::select : bind::Op::interact),12,white,true);
        }
        for(int y=1;y<192;++y) std::copy_n(pixels.data()+y*1280,320,pixels.data()+y*320);
    }
    void paint(const PanelState& s) {
        pixels.resize(s.width*s.height);
        margin=320;
        if(!s.standings[0].empty() || !s.notice.empty()){
            std::fill(pixels.begin(),pixels.end(),0u);
            using std::to_string;
            if(!s.standings[0].empty())for(int team:{0,1}){
                int x=-172+team*660;
                auto& list=s.standings[team];
                int rows=std::min(16,int(list.size()));
                auto accent=team?0xf0ad8d:0x91dfcb;
                box(x,92,644,108+rows*34,0x0b1217,230);
                box(x,92,644,3,accent);
                text(x+22,137,team?"OPPOSITION":"FRIENDLY",24,accent,true);
                text(x+531,137,to_string(s.totals[team]),26,white,true);
                text(x+22,174,"PLAYER",15,dim);
                text(x+336,174,"KILLS          DEATHS        ASSISTS",15,dim);
                for(int j=0;j<rows;++j){
                    auto& a=list[j];int y=204+j*34;
                    if(j%2==0)box(x+10,y-20,624,31,0x253036,186);
                    text(x+22,y,a.name,17,j==0 && !team?accent:white);
                    text(x+340,y,to_string(a.kills),17,white);
                    text(x+436,y,to_string(a.deaths),17,white);
                    text(x+558,y,to_string(a.assists),17,white);
                }
            }
            if(!s.notice.empty()){
                box(190,779,580,58,0x0c1419,230);
                text(215,816,s.notice,21,white,true);
            }
            return;
        }
        box(-margin,0,s.width,s.height,0x060a0d,85);
        box(-304,32,304,s.bottom-32,base,194);
        outline(-304,32,304,s.bottom-32,edge,100);
        text(-288,66,"Self care",18,white,true);
        text(-121,65,"Drag to rotate",14,dim);
        box(-304,820,304,54,base,178);
        text(-288,853,"Wheel to select    /    Click to start",15,accent,true);
        equipment(s);
        for(int c=0;c<4;++c) storage(s,c);
        footer(s);
    }
};
} // namespace top::range
