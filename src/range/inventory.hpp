#pragma once
#include "math.hpp"
#include <array>
#include <optional>
#include <cstdint>

namespace top::range {
enum class Store : std::uint8_t { crate,uniform,vest,pack,fieldUniform,fieldVest,fieldPack,head,eyes,radio,compass,optic,muzzle,rail,primary,observer,well,ground,jacket,carrier,ruck,none };
enum class Item { mag,helmet,goggles,radio,compass,aid,water,dressing,tools,reflex,brake,grip,rifle,finder,uniform,vest,pack,fieldUniform,fieldVest,fieldPack,count };
struct ItemInfo {
    const char* name;
    int volume,grams; // tenths of a litre, empty mass for a magazine
    Store socket=Store::none;
    Store pocket=Store::none;
    int litres10{};
};
inline constexpr ItemInfo items[]={
    {"Rifle magazine",5,110},{"Helmet",30,1340,Store::head},{"Goggles",4,130,Store::eyes},
    {"Radio",7,540,Store::radio},{"Compass",2,90,Store::compass},
    {"First aid kit",9,430},{"Canteen",12,1100},{"Dressing",3,80},{"Tool kit",24,2400},
    {"Reflex sight",4,225,Store::optic},{"Muzzle brake",2,95,Store::muzzle},
    {"Vertical grip",4,145,Store::rail},{"Carbine",0,3200,Store::primary},
    {"Rangefinder",0,650,Store::observer},
    {"Patrol uniform",12,800,Store::jacket,Store::uniform,18},
    {"Patrol vest",20,1000,Store::carrier,Store::vest,35},
    {"Patrol backpack",35,800,Store::ruck,Store::pack,80},
    {"Field uniform",14,950,Store::jacket,Store::fieldUniform,24},
    {"Field vest",25,1450,Store::carrier,Store::fieldVest,50},
    {"Field backpack",42,1350,Store::ruck,Store::fieldPack,120}
};
struct Transfer {
    int id=-1;
    Store from=Store::none,to=Store::none;
    int target=-1; // second magazine for a repack, otherwise a location change
    bool single{};
    bool operator==(const Transfer&) const = default;
};
enum class Result { ok,stale,unreachable,full,incompatible,busy,empty,blocked };
enum class Ammo { empty,ball,tracer };
// Immutable range lot manifest. Tokens travel with the cartridge even
// after a repack. Lot three starts with a tracer and repeats every fifth.
constexpr Ammo ammoType(std::uint8_t token) {
    if(!token) return Ammo::empty;
    if(token>60 || (token>40 && token%5==0)) return Ammo::tracer;
    return Ammo::ball;
}
struct GroundAccess {
    std::uint32_t nearby{};
    std::optional<Vec> placement;
};
constexpr bool mount(Store s) { return s>=Store::optic && s<=Store::rail; }
constexpr bool pocket(Store s) { return s>=Store::uniform && s<=Store::fieldPack; }
constexpr bool wearable(Store s) { return s>=Store::jacket && s<=Store::ruck; }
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
// two magazines have the same fill. The first four carry the compatible ball and tracer lots.
struct Inventory {
    static constexpr int capacity=20,none=-1;
    static constexpr std::array kinds{Item::mag,Item::mag,Item::mag,Item::mag,
        Item::helmet,Item::goggles,Item::radio,Item::compass,Item::aid,Item::water,
        Item::dressing,Item::tools,Item::water,Item::aid,Item::reflex,Item::brake,Item::grip,Item::rifle,Item::finder,
        Item::uniform,Item::vest,Item::pack,Item::fieldUniform,Item::fieldVest,Item::fieldPack};
    static constexpr int count=int(kinds.size());
    std::array<int,4> rounds{19,20,20,20};
    // Bottom to feed lips. Nonzero tokens let replay and tests distinguish
    // individual cartridges with the same loading.
    using Stack=std::array<std::uint8_t,capacity>;
    std::array<Stack,4> order=[] {
        std::array<Stack,4> stacks{};
        for(int i=0;i<4;++i) for(int j=0;j<(i ? capacity : capacity-1);++j)
            stacks[i][j]=std::uint8_t(i*capacity+j+1);
        return stacks;
    }();
    InventoryAction work{};
    std::array<Vec,count> ground{};
    std::array<Store,count> location{Store::well,Store::vest,Store::vest,Store::vest,
        Store::head,Store::eyes,Store::radio,Store::compass,Store::uniform,Store::pack,
        Store::uniform,Store::crate,Store::crate,Store::crate,Store::optic,Store::pack,Store::pack,Store::primary,Store::observer,
        Store::jacket,Store::carrier,Store::ruck,Store::crate,Store::crate,Store::crate};
    bool operator==(const Inventory&) const = default;

    static constexpr ItemInfo info(int id) { return items[int(kinds[id])]; }
    // Pocket keys identify physical garments. Swapping the wearer never
    // rewrites a child location or changes the order of a magazine.
    static constexpr auto owners=[] {
        std::array<int,int(Store::fieldPack)+1> result{};
        result.fill(none);
        for(int i=0;i<count;++i) {
            auto key=items[int(kinds[i])].pocket;
            if(pocket(key)) result[int(key)]=i;
        }
        return result;
    }();
    static constexpr int owner(Store slot) {
        return pocket(slot) ? owners[int(slot)] : none;
    }
    static constexpr int limit(Store slot) {
        if(slot==Store::crate) return 240;
        return pocket(slot) ? info(owner(slot)).litres10 : 0;
    }
    bool stowed(Store slot) const {
        int id=owner(slot);
        return id!=none && location[id]==info(id).socket;
    }
    Store contents(Store socket) const {
        int id=first(socket);
        return id==none ? Store::none : info(id).pocket;
    }
    int first(Store slot) const {
        for(int i=0;i<count;++i) if(location[i]==slot) return i;
        return none;
    }
    bool hasRifle() const { return first(Store::primary)!=none; }
    bool hasFinder() const { return first(Store::observer)!=none; }
    Ammo nextRound(int id,int offset=0) const {
        if(id<0 || id>=int(rounds.size()) || offset<0 || offset>=rounds[id]) return Ammo::empty;
        return ammoType(order[id][rounds[id]-offset-1]);
    }
    bool sameLoad(int a,int b) const {
        if(rounds[a]!=rounds[b]) return false;
        for(int j=0;j<rounds[a];++j) if(nextRound(a,j)!=nextRound(b,j)) return false;
        return true;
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
        bool rifle=hasRifle();
        int total=12*int(chambered && rifle);
        for(int i=0;i<count;++i) {
            auto s=location[i];
            if((pocket(s) && !stowed(s)) || s==Store::crate || s==Store::ground || (!rifle && (mount(s) || s==Store::well))) continue;
            total+=grams(i);
            if(distribution && (s==Store::pack || s==Store::fieldPack)) total+=grams(i)/4;
        }
        return total;
    }
    Store parent(Store slot) const {
        return pocket(slot) ? location[owner(slot)] : slot;
    }
    bool accessible(Store slot,std::uint32_t nearby,bool nearCrate=false) const {
        if(parent(slot)==Store::crate) return nearCrate;
        if(!pocket(slot) || stowed(slot)) return true;
        int id=owner(slot);
        return location[id]==Store::ground && (nearby & (1u<<id));
    }
    Result check(Transfer t,bool nearCrate,std::uint32_t nearby=0) const {
        if(t.id<0 || t.id>=count || location[t.id]!=t.from) return Result::stale;
        if(!accessible(t.from,nearby,nearCrate) || !accessible(t.to,nearby,nearCrate)) return Result::unreachable;
        if(t.from==Store::ground && !(nearby & (1u<<t.id))) return Result::unreachable;
        if(t.target!=none) {
            if(t.target<0 || t.target>=count || t.id==t.target || location[t.target]!=t.to)
                return Result::stale;
            if(kinds[t.id]!=Item::mag || kinds[t.target]!=Item::mag ||
               !stowed(t.from) || !stowed(t.to))
                return Result::incompatible;
            if(!rounds[t.id]) return Result::empty;
            return rounds[t.target]<capacity ? Result::ok : Result::full;
        }
        if(t.from==t.to) return Result::stale;
        if(t.from==Store::well || t.to==Store::well || t.to>=Store::none) return Result::incompatible;
        if((mount(t.from) || mount(t.to)) && !hasRifle()) return Result::unreachable;
        auto item=info(t.id);
        if(t.to==Store::ground) return Result::ok;
        if((kinds[t.id]==Item::rifle || kinds[t.id]==Item::finder) && t.to!=item.socket)
            return Result::incompatible;
        if(wearable(item.socket)) {
            if(t.to==item.socket) {
                int old=first(t.to);
                if(old!=none && t.from==Store::crate && used(t.from)-item.volume+info(old).volume>limit(t.from))
                    return Result::full;
                return Result::ok;
            }
            if(t.to!=Store::crate) return Result::incompatible;
        }
        if(t.to>Store::fieldPack) {
            if(t.to!=item.socket) return Result::incompatible;
            return first(t.to)==none ? Result::ok : Result::full;
        }
        return used(t.to)+item.volume<=limit(t.to) ? Result::ok : Result::full;
    }
    static constexpr int roundTicks=25;
private:
    Result commit(Transfer t,GroundAccess access) {
        if(t.to==Store::ground && !access.placement) return Result::blocked;
        if(wearable(t.to)) {
            int old=first(t.to);
            if(old!=none) {
                location[old]=t.from;
                ground[old]=ground[t.id];
            }
        }
        ground[t.id]=t.to==Store::ground ? *access.placement : Vec{};
        location[t.id]=t.to;
        return Result::ok;
    }
public:
    Result move(Transfer t,bool nearCrate,GroundAccess groundAccess={}) {
        if(work.active()) return Result::busy;
        auto result=check(t,nearCrate,groundAccess.nearby);
        if(result!=Result::ok) return result;
        if(t.to==Store::ground && !groundAccess.placement) return Result::blocked;
        if(t.target!=none || mount(t.from) || mount(t.to)) {
            int delay=t.target!=none ? roundTicks : 70;
            work={t,delay+access(t.from)+access(t.to)};
        } else return commit(t,groundAccess);
        return Result::ok;
    }
    Result advance(bool nearCrate,GroundAccess groundAccess={}) {
        if(!work.active() || --work.ticks>0) return Result::ok;
        auto t=work.transfer;
        work={};
        auto result=check(t,nearCrate,groundAccess.nearby);
        if(result!=Result::ok) return result;
        if(t.target==none) return commit(t,groundAccess);
        else {
            auto token=pop(t.id);
            order[t.target][rounds[t.target]++]=token;
            if(!t.single && rounds[t.id] && rounds[t.target]<capacity) work={t,roundTicks};
        }
        return Result::ok;
    }
    int seated() const { return first(Store::well); }
    int loaded() const { int id=seated(); return id==none ? 0 : rounds[id]; }
    int carried() const {
        int total=0;
        for(int i=0;i<int(rounds.size());++i)
            if(stowed(location[i])) total+=rounds[i];
        return total;
    }
    static int access(Store s) {
        return s==Store::pack || s==Store::fieldPack ? 100 :
               s==Store::uniform || s==Store::fieldUniform ? 25 : 0;
    }
    int replacement() const {
        int best=none,minimum=loaded();
        for(int i=0;i<int(rounds.size());++i) {
            auto s=location[i];
            if(!stowed(s) || rounds[i]<=minimum) continue;
            if(best==none || rounds[i]>rounds[best] ||
               (rounds[i]==rounds[best] && access(s)<access(location[best]))) best=i;
        }
        return best;
    }
    Store returnSlot() const {
        for(Store socket:{Store::carrier,Store::jacket,Store::ruck}) {
            auto s=contents(socket);
            if(s!=Store::none && used(s)+info(0).volume<=limit(s)) return s;
        }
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
static_assert([] {
    for(int s=int(Store::uniform);s<=int(Store::fieldPack);++s)
        if(Inventory::owner(Store(s))==Inventory::none) return false;
    for(int i=0;i<Inventory::count;++i) {
        auto key=Inventory::info(i).pocket;
        if(key!=Store::none && Inventory::owner(key)!=i) return false;
    }
    return true;
}());
} // namespace top::range
