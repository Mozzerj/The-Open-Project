#pragma once
#include <array>
#include <cstdint>

namespace top::range {
enum class Store : std::uint8_t { crate,uniform,vest,pack,head,eyes,radio,compass,optic,muzzle,rail,well,none };
enum class Item { mag,helmet,goggles,radio,compass,aid,water,dressing,tools,reflex,brake,grip };
struct ItemInfo {
    const char* name;
    int volume,grams; // tenths of a litre, empty mass for a magazine
    Store socket=Store::none;
};
inline constexpr ItemInfo items[]={
    {"Rifle magazine",5,110},{"Helmet",30,1340,Store::head},{"Goggles",4,130,Store::eyes},
    {"Radio",7,540,Store::radio},{"Compass",2,90,Store::compass},
    {"First aid kit",9,430},{"Canteen",12,1100},{"Dressing",3,80},{"Tool kit",24,2400},
    {"Reflex sight",4,225,Store::optic},{"Muzzle brake",2,95,Store::muzzle},
    {"Vertical grip",4,145,Store::rail}
};
struct Transfer {
    int id=-1;
    Store from=Store::none,to=Store::none;
    int target=-1; // second magazine for a repack, otherwise a location change
    bool operator==(const Transfer&) const = default;
};
enum class Result { ok,stale,unreachable,full,incompatible,busy,empty };
struct InventoryAction {
    Transfer transfer{};
    int ticks{};
    bool active() const { return transfer.id>=0; }
    bool operator==(const InventoryAction&) const = default;
};
struct Fittings {
    bool reflex=true,brake{},grip{};
    float muzzle() const { return brake ? .795f : .72f; }
};

// One dry-range fixture. Stable indices identify physical items even when
// two magazines have the same fill. The first four carry the one ammo type.
struct Inventory {
    static constexpr int capacity=20,none=-1;
    static constexpr std::array kinds{Item::mag,Item::mag,Item::mag,Item::mag,
        Item::helmet,Item::goggles,Item::radio,Item::compass,Item::aid,Item::water,
        Item::dressing,Item::tools,Item::water,Item::aid,Item::reflex,Item::brake,Item::grip};
    static constexpr int count=int(kinds.size());
    std::array<int,4> rounds{19,20,20,20};
    // Bottom to feed lips. Nonzero tokens let replay and tests distinguish
    // individual rounds even in this single-cartridge fixture.
    using Stack=std::array<std::uint8_t,capacity>;
    std::array<Stack,4> order=[] {
        std::array<Stack,4> stacks{};
        for(int i=0;i<4;++i) for(int j=0;j<(i ? capacity : capacity-1);++j)
            stacks[i][j]=std::uint8_t(i*capacity+j+1);
        return stacks;
    }();
    InventoryAction work{};
    std::array<Store,count> location{Store::well,Store::vest,Store::vest,Store::vest,
        Store::head,Store::eyes,Store::radio,Store::compass,Store::uniform,Store::pack,
        Store::uniform,Store::crate,Store::crate,Store::crate,Store::optic,Store::pack,Store::pack};
    bool operator==(const Inventory&) const = default;

    static constexpr ItemInfo info(int id) { return items[int(kinds[id])]; }
    static constexpr int limit(Store slot) {
        switch(slot) {
            case Store::crate: return 140;
            case Store::uniform: return 18;
            case Store::vest: return 35;
            case Store::pack: return 80;
            default: return 0;
        }
    }
    int first(Store slot) const {
        for(int i=0;i<count;++i) if(location[i]==slot) return i;
        return none;
    }
    Fittings fittings() const {
        return {first(Store::optic)!=none,first(Store::muzzle)!=none,first(Store::rail)!=none};
    }
    int used(Store slot) const {
        int total=0;
        for(int i=0;i<count;++i) if(location[i]==slot) total+=info(i).volume;
        return total;
    }
    int grams(int id) const { return info(id).grams+(kinds[id]==Item::mag ? rounds[id]*12 : 0); }
    int load(bool chambered,bool distribution=false) const {
        int total=6450+12*int(chambered); // fixed clothing, webbing, rifle and rangefinder
        for(int i=0;i<count;++i) if(location[i]!=Store::crate) {
            total+=grams(i);
            if(distribution && location[i]==Store::pack) total+=grams(i)/4;
        }
        return total;
    }
    Result check(Transfer t,bool nearCrate) const {
        if(t.id<0 || t.id>=count || location[t.id]!=t.from) return Result::stale;
        if(t.target!=none) {
            if(t.target<0 || t.target>=count || t.id==t.target || location[t.target]!=t.to)
                return Result::stale;
            if(kinds[t.id]!=Item::mag || kinds[t.target]!=Item::mag ||
               t.from<Store::uniform || t.from>Store::pack || t.to<Store::uniform || t.to>Store::pack)
                return Result::incompatible;
            if(!rounds[t.id]) return Result::empty;
            return rounds[t.target]<capacity ? Result::ok : Result::full;
        }
        if(t.from==t.to) return Result::stale;
        if(t.from==Store::well || t.to>=Store::well) return Result::incompatible;
        if(!nearCrate && (t.from==Store::crate || t.to==Store::crate)) return Result::unreachable;
        auto item=info(t.id);
        if(t.to>Store::pack) {
            if(t.to!=item.socket) return Result::incompatible;
            return first(t.to)==none ? Result::ok : Result::full;
        }
        return used(t.to)+item.volume<=limit(t.to) ? Result::ok : Result::full;
    }
    static constexpr int roundTicks=25;
    Result move(Transfer t,bool nearCrate) {
        if(work.active()) return Result::busy;
        auto result=check(t,nearCrate);
        if(result!=Result::ok) return result;
        if(t.target!=none || t.from>=Store::optic || t.to>=Store::optic) {
            int delay=t.target!=none ? roundTicks : 70;
            work={t,delay+access(t.from)+access(t.to)};
        } else location[t.id]=t.to;
        return Result::ok;
    }
    Result advance(bool nearCrate) {
        if(!work.active() || --work.ticks>0) return Result::ok;
        auto t=work.transfer;
        work={};
        auto result=check(t,nearCrate);
        if(result!=Result::ok) return result;
        if(t.target==none) location[t.id]=t.to;
        else {
            auto token=pop(t.id);
            order[t.target][rounds[t.target]++]=token;
            if(rounds[t.id] && rounds[t.target]<capacity) work={t,roundTicks};
        }
        return Result::ok;
    }
    int seated() const { return first(Store::well); }
    int loaded() const { int id=seated(); return id==none ? 0 : rounds[id]; }
    int carried() const {
        int total=0;
        for(int i=0;i<int(rounds.size());++i)
            if(location[i]!=Store::well && location[i]!=Store::crate) total+=rounds[i];
        return total;
    }
    static int access(Store s) { return s==Store::pack ? 100 : s==Store::uniform ? 25 : 0; }
    int replacement() const {
        int best=none,minimum=loaded();
        for(int i=0;i<int(rounds.size());++i) {
            auto s=location[i];
            if(s==Store::well || s==Store::crate || rounds[i]<=minimum) continue;
            if(best==none || rounds[i]>rounds[best] ||
               (rounds[i]==rounds[best] && access(s)<access(location[best]))) best=i;
        }
        return best;
    }
    Store returnSlot() const {
        for(Store s:{Store::vest,Store::uniform,Store::pack})
            if(used(s)+info(0).volume<=limit(s)) return s;
        return Store::none;
    }
    std::uint8_t feed() {
        int id=seated();
        return id==none || !rounds[id] ? 0 : pop(id);
    }
private:
    std::uint8_t pop(int id) {
        auto& token=order[id][--rounds[id]];
        auto result=token;
        token=0;
        return result;
    }
};
} // namespace top::range
