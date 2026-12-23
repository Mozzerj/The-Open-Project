#pragma once
#include <array>
#include <cstdint>

namespace top::range {
enum class Store : std::uint8_t { crate,uniform,vest,pack,head,eyes,radio,compass,well,none };
enum class Item { mag,helmet,goggles,radio,compass,aid,water,dressing,tools };
struct ItemInfo {
    const char* name;
    int volume,grams; // tenths of a litre, empty mass for a magazine
    Store socket=Store::none;
};
inline constexpr ItemInfo items[]={
    {"RIFLE MAG",5,110},{"HELMET",30,1340,Store::head},{"GOGGLES",4,130,Store::eyes},
    {"RADIO",7,540,Store::radio},{"COMPASS",2,90,Store::compass},
    {"FIRST AID KIT",9,430},{"CANTEEN",12,1100},{"DRESSING",3,80},{"TOOL KIT",24,2400}
};
struct Transfer {
    int id=-1;
    Store from=Store::none,to=Store::none;
    bool operator==(const Transfer&) const = default;
};
enum class Result { ok,stale,unreachable,full,incompatible,busy };

// One dry-range fixture. Stable indices identify physical items even when
// two magazines have the same fill. The first four carry the one ammo type.
struct Inventory {
    static constexpr int capacity=20,none=-1;
    static constexpr std::array kinds{Item::mag,Item::mag,Item::mag,Item::mag,
        Item::helmet,Item::goggles,Item::radio,Item::compass,Item::aid,Item::water,
        Item::dressing,Item::tools,Item::water,Item::aid};
    static constexpr int count=int(kinds.size());
    std::array<int,4> rounds{19,20,20,20};
    std::array<Store,count> location{Store::well,Store::vest,Store::vest,Store::vest,
        Store::head,Store::eyes,Store::radio,Store::compass,Store::uniform,Store::pack,
        Store::uniform,Store::crate,Store::crate,Store::crate};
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
        if(t.id<0 || t.id>=count || location[t.id]!=t.from || t.from==t.to) return Result::stale;
        if(t.from==Store::well || t.to>=Store::well) return Result::incompatible;
        if(!nearCrate && (t.from==Store::crate || t.to==Store::crate)) return Result::unreachable;
        auto item=info(t.id);
        if(t.to>Store::pack) {
            if(t.to!=item.socket) return Result::incompatible;
            return first(t.to)==none ? Result::ok : Result::full;
        }
        return used(t.to)+item.volume<=limit(t.to) ? Result::ok : Result::full;
    }
    Result move(Transfer t,bool nearCrate) {
        auto result=check(t,nearCrate);
        if(result==Result::ok) location[t.id]=t.to;
        return result;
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
    bool feed() {
        int id=seated();
        if(id==none || !rounds[id]) return false;
        --rounds[id];
        return true;
    }
};
} // namespace top::range
