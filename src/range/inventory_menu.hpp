#pragma once
#include "inventory.hpp"
#include <algorithm>

namespace top::range {
struct PanelState {
    Inventory kit;
    bool nearCrate{},chambered{},loading{};
    std::array<int,4> scroll{};
    int selected=-1,hover=-1,filter{};
    static constexpr const char* filters[]{"ALL","AMMO","MEDICAL","GEAR"};
    Store column=Store::none;
    Result result{};
    bool operator==(const PanelState&) const = default;

    static constexpr int width=1280,height=720,top=282,row=52,rows=7;
    static constexpr Store sockets[]{Store::head,Store::eyes,Store::radio,Store::compass};
    static constexpr int leftEdge(int col) { return 10+317*col; }
    bool sameStack(int i,int j) const {
        return kit.location[i]==kit.location[j] && kit.kinds[i]==kit.kinds[j] &&
               (kit.kinds[i]!=Item::mag || kit.rounds[i]==kit.rounds[j]);
    }
    int quantity(int id) const {
        int n=0;
        for(int i=0;i<Inventory::count;++i) if(sameStack(id,i)) ++n;
        return n;
    }
    bool visible(int col,int id) const {
        if(kit.location[id]!=Store(col)) return false;
        if(col==0) {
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
    bool overFilter{};
    void sync(const Inventory& kit,bool reachable,bool chambered,bool loading,Result last,bool pending) {
        if(waiting && !pending) {
            waiting=false;
            state.result=last;
        }
        if(state.selected>=0 && (kit.location[state.selected]!=state.kit.location[state.selected] ||
           (!reachable && kit.location[state.selected]==Store::crate))) state.selected=pressed=-1;
        state.kit=kit;
        state.nearCrate=reachable;
        state.chambered=chambered;
        state.loading=loading;
        for(int c=0;c<4;++c) state.scroll[c]=std::min(state.scroll[c],state.maxScroll(c));
    }
    void cancel() { state.selected=pressed=-1; state.result=Result::ok; }
    void wheel(int direction) {
        int c=int(state.column);
        if(c<4) state.scroll[c]=std::clamp(state.scroll[c]+direction,0,state.maxScroll(c));
    }
    bool point(int px,int py,int w,int h) {
        overFilter=false;
        state.hover=-1;
        state.column=Store::none;
        if(w<=0 || h<=0) return false;
        double scale=std::min(w/1280.,h/720.);
        int x=int((px-w*.5)/scale+640),y=int((py-h*.5)/scale+360);
        if(x<0 || y<0 || x>=1280 || y>=720) return false;
        if(y<34 && x>=1140) return true;
        if(state.nearCrate && x>=10 && x<317 && y>=256 && y<281 && state.selected<0) {
            overFilter=true;
            return false;
        }
        for(int c=0;c<4;++c) {
            if(y>=46 && y<114 && x>=10+c*77 && x<80+c*77) {
                state.column=PanelState::sockets[c];
                state.hover=state.kit.first(state.column);
            }
            int dx=x-PanelState::leftEdge(c);
            if(dx<0 || dx>=307 || y<194 || y>=678) continue;
            state.column=Store(c);
            if(y>=state.top && y<state.top+state.row*state.rows)
                state.hover=state.item(c,state.scroll[c]+(y-state.top)/state.row);
        }
        return false;
    }
    void down() {
        if(waiting) return;
        if(overFilter) {
            state.filter=(state.filter+1)%4;
            state.scroll[0]=0;
            return;
        }
        if(state.selected<0) {
            state.selected=state.hover;
            state.result=Result::ok;
            pressed=state.hover;
        } else pressed=-1;
    }
    void up(Transfer& request) {
        int id=state.selected;
        if(id<0 || waiting) return;
        if(state.hover==id) {
            if(pressed!=id) cancel();
            pressed=-1;
            return;
        }
        pressed=-1;
        if(state.column==Store::none) { cancel(); return; }
        Transfer t{id,state.kit.location[id],state.column};
        state.result=state.loading ? Result::busy : state.kit.check(t,state.nearCrate);
        if(state.result==Result::ok && request.id==-1) {
            request=t;
            waiting=true;
            state.selected=-1;
        }
    }
};
} // namespace top::range
