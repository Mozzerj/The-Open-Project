#pragma once
#include "inventory.hpp"
#include <algorithm>

namespace top::range {
struct PanelState {
    Inventory kit;
    bool nearCrate{},loading{},repack{},ground{};
    std::uint8_t chambered{};
    std::uint32_t nearby{};
    static constexpr Store garments[]{Store::none,Store::jacket,Store::carrier,Store::ruck};
    Store opened=Store::none;
    static constexpr int openX=232,openWidth=62,backWidth=80;
    Store storage(int col) const {
        if(col) return kit.contents(garments[col]);
        if(opened!=Store::none) return opened;
        return ground ? Store::ground : Store::crate;
    }
    std::array<int,4> scroll{};
    int selected=-1,hover=-1,filter{};
    static constexpr const char* filters[]{"ALL","AMMO","MEDICAL","GEAR"};
    Store column=Store::none;
    Result result{};
    bool operator==(const PanelState&) const = default;

    static constexpr int width=1280,height=720,top=294,row=50,rows=7;
    static constexpr Store sockets[]{Store::head,Store::eyes,Store::radio,Store::compass};
    static constexpr int leftEdge(int col) { return 16+315*col; }
    static constexpr Store mounts[]{Store::muzzle,Store::rail,Store::optic};
    static constexpr int mountX(int i) { return leftEdge(1)+210*i; }
    bool sameStack(int i,int j) const {
        if(kit.location[i]==Store::ground || (repack && kit.kinds[i]==Item::mag)) return i==j;
        return kit.location[i]==kit.location[j] && kit.kinds[i]==kit.kinds[j] &&
               (kit.kinds[i]!=Item::mag || kit.sameLoad(i,j));
    }
    int quantity(int id) const {
        int n=0;
        for(int i=0;i<Inventory::count;++i) if(sameStack(id,i)) ++n;
        return n;
    }
    bool visible(int col,int id) const {
        if(kit.location[id]!=storage(col) || kit.location[id]==Store::none) return false;
        if(col==0 && opened==Store::none) {
            if(ground) return (nearby & (1u<<id))!=0;
            if(!nearCrate) return false;
            auto kind=kit.kinds[id];
            int group=kind==Item::mag ? 1 : (kind==Item::aid || kind==Item::dressing) ? 2 : 3;
            if(filter && group!=filter) return false;
        }
        for(int i=0;i<id;++i) if(sameStack(i,id)) return false;
        return true;
    }
    int item(int col,int line) const {
        for(int i=0;i<Inventory::count;++i)
            if(visible(col,i) && !line--) return i;
        return -1;
    }
    int total(int col) const {
        int n=0;
        for(int i=0;i<Inventory::count;++i) if(visible(col,i)) ++n;
        return n;
    }
    int maxScroll(int col) const { return std::max(0,total(col)-rows); }
};

// The OS sends pointer events in client coordinates. The simulation only
// receives a stable item id, expected source and requested destination.
struct InventoryMenu {
    PanelState state;
    bool open{},waiting{};
    int pressed=-1;
    bool overFilter{},overRepack{},overTab{},switching{};
    Store navigate=Store::none;
    void browse(Store slot) {
        state.opened=slot==Store::ground ? Store::none : slot;
        state.ground=true;
        state.scroll[0]=0;
        state.column=slot;
        state.hover=pressed=-1;
        state.result=Result::ok;
    }
    void sync(const Inventory& kit,bool reachable,std::uint8_t chambered,bool loading,Result last,bool pending,
              std::uint32_t nearby=0) {
        if((waiting && !pending) || (state.kit.work.active() && !kit.work.active())) {
            waiting=false;
            state.result=last;
        }
        auto stillThere=[&](Store slot) {
            return pocket(slot) && kit.location[kit.owner(slot)]==Store::ground && kit.accessible(slot,nearby);
        };
        if(state.opened!=Store::none && !stillThere(state.opened)) {
            browse(Store::ground);
            state.selected=-1;
            state.result=Result::unreachable;
        }
        if(state.selected>=0 && (kit.location[state.selected]!=state.kit.location[state.selected] ||
           (!state.kit.stowed(kit.location[state.selected]) && pocket(kit.location[state.selected]) &&
            !stillThere(kit.location[state.selected])) ||
           (!reachable && kit.location[state.selected]==Store::crate) ||
           (kit.location[state.selected]==Store::ground && !(nearby & (1u<<state.selected))))) state.selected=pressed=-1;
        if(state.kit.work.active() && !kit.work.active()) state.repack=false;
        state.kit=kit;
        // The UI only displays tenths of a second. Avoid uploading a full
        // overlay at simulation frequency while a transfer is pending.
        state.kit.work.ticks=((kit.work.ticks+9)/10)*10;
        if(state.opened==Store::none && (!reachable || !state.nearCrate)) state.ground=!reachable;
        state.nearby=nearby;
        state.nearCrate=reachable;
        state.chambered=chambered;
        state.loading=loading;
        for(int c=0;c<4;++c) state.scroll[c]=std::min(state.scroll[c],state.maxScroll(c));
    }
    void cancel() { state.repack=false; state.selected=pressed=-1; state.result=Result::ok; }
    void wheel(int direction) {
        if(state.column==Store::none) return;
        for(int c=0;c<4;++c) if(state.storage(c)==state.column)
            state.scroll[c]=std::clamp(state.scroll[c]+direction,0,state.maxScroll(c));
    }
    bool point(int px,int py,int w,int h) {
        overFilter=overRepack=overTab=false;
        navigate=Store::none;
        state.hover=-1;
        state.column=Store::none;
        if(w<=0 || h<=0) return false;
        double scale=std::min(w/1280.,h/720.);
        int x=int((px-w*.5)/scale+640),y=int((py-h*.5)/scale+360);
        if(x<0 || y<0 || x>=1280 || y>=720) return false;
        if(y<50 && x>=1210) return true;
        if(x>=975 && x<1250 && y>=175 && y<217) {
            overRepack=true;
            return false;
        }
        if(y>=60 && y<164 && x>=331 && x<949) state.column=Store::primary;
        if(y>=153 && y<225 && x>=16 && x<318) state.column=Store::observer;
        if(state.column!=Store::none) {
            state.hover=state.kit.first(state.column);
            return false;
        }
        for(int i=0;state.kit.hasRifle() && i<3;++i) {
            int a=state.mountX(i);
            if(y>=172 && y<225 && x>=a && x<a+198) {
                state.column=state.mounts[i];
                state.hover=state.kit.first(state.column);
                return false;
            }
        }
        if(state.opened!=Store::none && x>=16 && x<16+state.backWidth && y>=236 && y<287) {
            navigate=state.column=Store::ground;
            return false;
        }
        if(state.opened==Store::none && state.nearCrate && x>=222 && x<319 && y>=236 && y<287) {
            overTab=true;
            state.column=state.ground ? Store::crate : Store::ground;
            return false;
        }
        if(!state.ground && state.nearCrate && x>=16 && x<319 && y>=236 && y<287 && state.selected<0) {
            overFilter=true;
            return false;
        }
        for(int c=0;c<4;++c) {
            if(y>=60 && y<148 && x>=16+c*77 && x<87+c*77) {
                state.column=PanelState::sockets[c];
                state.hover=state.kit.first(state.column);
            }
            int dx=x-PanelState::leftEdge(c);
            if(dx<0 || dx>=303 || y<235 || y>=653) continue;
            if(c && (y<state.top || (state.selected>=0 && wearable(state.kit.info(state.selected).socket)))) {
                state.column=state.garments[c];
                state.hover=state.kit.first(state.column);
                return false;
            }
            state.column=state.storage(c);
            if(y>=state.top && y<state.top+state.row*state.rows)
                state.hover=state.item(c,state.scroll[c]+(y-state.top)/state.row);
            if(state.column==Store::ground && state.hover>=0 && dx>=state.openX &&
               dx<state.openX+state.openWidth && wearable(state.kit.info(state.hover).socket))
                navigate=state.column=state.kit.info(state.hover).pocket;
        }
        return false;
    }
    void down() {
        if(waiting || state.loading || state.kit.work.active()) return;
        switching=overTab || navigate!=Store::none;
        if(navigate!=Store::none) { browse(navigate); return; }
        if(overTab) {
            state.ground=!state.ground;
            state.scroll[0]=0;
            return;
        }
        if(overRepack) {
            bool enable=!state.repack;
            cancel();
            state.repack=enable;
            return;
        }
        if(overFilter) {
            state.filter=(state.filter+1)%4;
            state.scroll[0]=0;
            return;
        }
        if(state.selected<0) {
            if(state.repack && (state.hover<0 || state.kit.kinds[state.hover]!=Item::mag ||
               !state.kit.stowed(state.column) || state.kit.rounds[state.hover]==0)) {
                state.result=state.hover>=0 && state.kit.kinds[state.hover]==Item::mag &&
                             !state.kit.rounds[state.hover] ? Result::empty : Result::incompatible;
                return;
            }
            state.selected=state.hover;
            state.result=Result::ok;
            pressed=state.hover;
        } else pressed=-1;
    }
    void up(Transfer& request,bool single=false) {
        if(switching) { switching=false; return; }
        int id=state.selected;
        if(id<0 || waiting) return;
        if(state.hover==id) {
            if(pressed!=id) cancel();
            pressed=-1;
            return;
        }
        pressed=-1;
        if(state.column==Store::none) { cancel(); return; }
        if(state.repack && state.hover<0) { state.result=Result::incompatible; return; }
        Transfer t{id,state.kit.location[id],state.column,state.repack ? state.hover : -1};
        if(!state.repack && wearable(t.to) && !wearable(state.kit.info(id).socket))
            t.to=state.kit.contents(t.to);
        if(state.repack) t.single=single;
        if(state.loading) state.result=Result::busy;
        else if(!state.repack && t.to==Store::primary && state.kit.stowed(t.from) && state.kit.kinds[id]==Item::mag) {
            t.to=Store::well;
            state.result=!state.kit.hasRifle() ? Result::incompatible :
                         state.kit.rounds[id] ? Result::ok : Result::empty;
        } else state.result=state.kit.check(t,state.nearCrate,state.nearby);
        if(state.result==Result::ok && request.id==-1) {
            request=t;
            waiting=true;
            state.selected=-1;
        }
    }
};
} // namespace top::range
