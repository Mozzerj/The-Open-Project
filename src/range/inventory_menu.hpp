// inventory_sheet.hpp and range.cpp use this file to translate inventory navigation into checked transfer requests.
// It uses inventory.hpp to validate and commit movements, swaps, repacking and reloads.
#pragma once
#include "inventory.hpp"
#include "self_view.hpp"
#include <algorithm>

namespace top::range {
struct PanelState {
    Inventory kit;
    std::string objective{};
    struct Standing {
        std::string name;
        int64_t kills{},deaths{},assists{};
        bool operator==(const Standing&)const=default;
    };
    std::array<std::vector<Standing>,2> standings{};
    std::array<int64_t,2> totals{};
    std::string notice{};
    bool nearCrate{},loading{},ground{};
    Nearby nearby{};
    static constexpr Store garments[]{Store::none,Store::jacket,Store::carrier,Store::ruck};
    Store opened=Store::none;
    static constexpr int openX=232,openWidth=62,backWidth=80;
    bool external() const { return nearCrate || nearby.hasSource(); }
    const char* label() const { return nearby.soldier ? "Soldier" : nearby.sharedPack>=0 ? "Pack" : "Crate"; }
    Store source() const {
        if(nearby.soldier) return {Store::none,nearby.soldier};
        return nearby.sharedPack>=0 ? contentsOf(nearby.sharedPack) : Store(Store::crate);
    }
    Store storage(int col) const {
        if(col) return kit.contents(garments[col]);
        if(opened!=Store::none) return opened;
        return ground ? Store(Store::ground) : source();
    }
    std::array<int,4> scroll{};
    int selected=-1,hover=-1,filter{};
    static constexpr const char* filters[]{"ALL","AMMO","MEDICAL","GEAR"};
    Store column=Store::none;
    Result result{};
    bool operator==(const PanelState&) const = default;

    static constexpr int width=1600,height=900,header=256,top=332,row=66,rows=7,bottom=top+rows*row+10;
    static constexpr Store clothing[]{Store::trousers,Store::gloves,Store::boots,Store::facewear};
    static constexpr Store sockets[]{Store::head,Store::eyes,Store::radio,Store::compass};
    static constexpr int leftEdge(int col) { return 16+315*col; }
    static constexpr Store mounts[]{Store::muzzle,Store::rail,Store::optic};
    static constexpr int mountX(int i) { return leftEdge(1)+210*i; }
    bool sameStack(int i,int j) const {
        if(kit.where(i)==Store::ground || kit.info(i).litres10 || kit.info(i).sockets ||
           kit.holdsAmmo(i)) return i==j;
        return kit.where(i)==kit.where(j) && kit.definition(i)==kit.definition(j);
    }
    int quantity(int id) const {
        int n=0;
        for(int i=0;i<kit.count();++i) if(sameStack(id,i)) ++n;
        return n;
    }
    bool visible(int col,int id) const {
        if(!col && !ground && opened==Store::none && nearby.soldier)
            return kit.where(id).host==nearby.soldier;
        auto at=kit.where(id);
        if(at==Store::none || (at!=storage(col) && !(pocket(at) && kit.fitted(at.host) &&
            kit.where(at.host)==storage(col)))) return false;
        if(col==0 && opened==Store::none) {
            if(ground) return nearby.contains(id);
            if(nearby.sharedPack>=0) return true;
            if(!nearCrate) return false;
            int group=kit.holdsAmmo(id) ? 1 : (kit.pouch(id) || kit.treatments(id)) ? 2 : 3;
            if(filter && group!=filter) return false;
        }
        for(int i=0;i<id;++i) if(sameStack(i,id)) return false;
        return true;
    }
    int item(int col,int line) const {
        for(int i=0;i<kit.count();++i)
            if(visible(col,i) && !line--) return i;
        return -1;
    }
    int total(int col) const {
        int n=0;
        for(int i=0;i<kit.count();++i) if(visible(col,i)) ++n;
        return n;
    }
    int maxScroll(int col) const { return std::max(0,total(col)-rows); }
};

// The OS sends pointer events in client coordinates. The simulation only
// receives a stable item id, expected source and requested destination.
struct InventoryMenu {
    PanelState state;
    Selector selector;
    SelfView self;
    int cursorX{},cursorY{};
    // The gear sheet occupies the right 1280 units, the model the left 320.
    void pointer(int px,int py,int w,int h) {
        if(w<=0 || h<=0) return;
        double scale=std::min(w/1600.,h/900.);
        cursorX=int(std::lround((px-w*.5)/scale));
        cursorY=int(std::lround((py-h*.5)/scale));
        self.move(cursorX,cursorY);
        point(cursorX+480,cursorY+state.height/2);
    }
    void press() {
        if(self.busy || waiting || state.loading || state.kit.work.active()) return;
        if(self.over && state.selected<0) self.down(cursorX,cursorY);
        else down();
    }
    void release(Input& input,bool single=false) {
        if(self.pressed) self.up(input.use);
        else if(!self.busy) up(input.transfer,single);
    }
    void scroll(int delta) {
        if(self.over) self.choice.wheel(delta);
        else if(!self.pressed) wheel(delta>0 ? -1 : 1);
    }
    bool open{},waiting{},canInteract{};
    int pressed=-1;
    bool overFilter{},overTab{},switching{};
    Store navigate=Store::none;
    void browse(Store slot) {
        state.opened=pocket(slot) ? slot : Store::none;
        if(!pocket(slot)) state.ground=slot==Store::ground;
        state.scroll[0]=0;
        state.column=slot;
        state.hover=pressed=-1;
        state.result=Result::ok;
    }
    void sync(const Inventory& kit,bool reachable,bool loading,Result last,bool pending,
              const Nearby& nearby={}) {
        if((waiting && !pending) || (state.kit.work.active() && !kit.work.active())) {
            waiting=false;
            state.result=last;
        }
        auto stillThere=[&](Store slot) {
            return kit.parent(slot)==state.kit.parent(slot) && kit.accessible(slot,nearby,reachable);
        };
        if(state.opened!=Store::none && !stillThere(state.opened)) {
            browse(reachable ? Store::crate : Store::ground);
            state.selected=-1;
            state.result=Result::unreachable;
        }
        if(state.selected>=0 && (kit.revision!=state.kit.revision || !kit.valid(state.selected) ||
           kit.where(state.selected)!=state.kit.where(state.selected) ||
           !stillThere(kit.where(state.selected)) ||
           (kit.where(state.selected)==Store::ground && !nearby.contains(state.selected)))) state.selected=pressed=-1;
        state.kit=kit;
        // The UI only displays tenths of a second. Avoid uploading a full
        // overlay at simulation frequency while a transfer is pending.
        state.kit.work.ticks=((kit.work.ticks+9)/10)*10;
        bool changed=state.nearby.soldier!=nearby.soldier || state.nearby.sharedPack!=nearby.sharedPack ||
                     state.nearCrate!=reachable;
        if(state.opened==Store::none && (changed || (!reachable && !nearby.hasSource()))) {
            state.ground=!reachable && !nearby.hasSource();
            if(changed) state.scroll[0]=0;
        }
        state.nearby=nearby;
        state.nearCrate=reachable;
        state.loading=loading;
        for(int c=0;c<4;++c) state.scroll[c]=std::min(state.scroll[c],state.maxScroll(c));
    }
    void cancel() { self.pressed=self.dragged=false; state.selected=pressed=-1; state.result=Result::ok; }
    void wheel(int direction) {
        if(state.column==Store::none) return;
        for(int c=0;c<4;++c) if(state.storage(c)==state.column)
            state.scroll[c]=std::clamp(state.scroll[c]+direction,0,state.maxScroll(c));
    }
    void point(int x,int y) {
        overFilter=overTab=false;
        navigate=Store::none;
        state.hover=-1;
        state.column=Store::none;
        if(x<0 || y<0 || x>=1280 || y>=state.height) return;
        for(int i=0;i<4;++i) {
            int left=961+i*77;
            auto socket=PanelState::clothing[i];
            if(y>=32 && y<136 && x>=left && x<left+71 && state.kit.capabilities(Store::player).accepts(socket.slot))
                state.column=socket;
        }
        if(y>=32 && y<164 && x>=331 && x<949) state.column=Store::primary;
        if(y>=148 && y<240 && x>=16 && x<318) state.column=Store::observer;
        if(state.column!=Store::none) {
            state.hover=state.kit.first(state.column);
            return;
        }
        for(int i=0;state.kit.hasRifle() && i<3;++i) {
            int a=state.mountX(i);
            if(y>=176 && y<240 && x>=a && x<a+198) {
                state.column=state.mounts[i];
                state.hover=state.kit.first(state.column);
                return;
            }
        }
        if(state.opened!=Store::none && x>=16 && x<16+state.backWidth && y>=state.header && y<state.top-10) {
            auto parent=state.kit.where(state.opened.host);
            navigate=state.column=pocket(parent) && !state.kit.stowed(parent) && parent!=state.source()
                ? parent : state.ground ? Store(Store::ground) : state.source();
            return;
        }
        if(state.opened==Store::none && state.external() && x>=222 && x<319 && y>=state.header && y<state.top-10) {
            overTab=true;
            state.column=state.ground ? state.source() : Store(Store::ground);
            return;
        }
        if(state.opened==Store::none && !state.ground && state.nearCrate && x>=16 && x<319 && y>=state.header && y<state.top-10 && state.selected<0) {
            overFilter=true;
            return;
        }
        for(int c=0;c<4;++c) {
            if(y>=32 && y<136 && x>=16+c*77 && x<87+c*77) {
                state.column=PanelState::sockets[c];
                state.hover=state.kit.first(state.column);
            }
            int dx=x-PanelState::leftEdge(c);
            if(dx<0 || dx>=303 || y<state.header || y>=state.bottom) continue;
            if(c && (y<state.top || (state.selected>=0 && wearable(state.kit.info(state.selected).socket)))) {
                state.column=state.garments[c];
                state.hover=state.kit.first(state.column);
                return;
            }
            state.column=state.storage(c);
            if(y>=state.top && y<state.top+state.row*state.rows)
                state.hover=state.item(c,state.scroll[c]+(y-state.top)/state.row);
            if(state.hover>=0 && dx>=state.openX && dx<state.openX+state.openWidth &&
               state.kit.info(state.hover).litres10 && state.opened!=contentsOf(state.hover))
                navigate=state.column=contentsOf(state.hover);
        }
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
        bool packing=state.kit.holdsAmmo(id) && state.kit.holdsAmmo(state.hover);
        Transfer t{id,state.kit.where(id),state.column,packing ? state.hover : -1};
        if(!packing && wearable(t.to) && !wearable(state.kit.info(id).socket))
            t.to=state.kit.contents(t.to);
        if(packing) t.to=state.kit.where(state.hover);
        else if(state.kit.valid(state.hover) && state.kit.info(state.hover).acceptCategory)
            t.to=contentsOf(state.hover);
        t.single=packing && single;
        if(state.loading) state.result=Result::busy;
        else if(!packing && t.to==Store::primary && state.kit.stowed(t.from) && state.kit.magazine(id)) {
            t.to=Store::well;
            state.result=!state.kit.hasRifle() ? Result::incompatible :
                         state.kit.rounds(id) ? Result::ok : Result::empty;
        } else state.result=state.kit.check(t,state.nearCrate,state.nearby);
        if(state.result==Result::ok && request.id==-1) {
            request=state.kit.request(t);
            waiting=true;
            state.selected=-1;
        }
    }
};
} // namespace top::range
