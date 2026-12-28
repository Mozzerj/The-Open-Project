// range_stock.hpp uses this file to track item instances, ownership, ammunition and carried mass.
// It uses compact definition indices for lookup and vectors for append-only instance state.
#pragma once
#include "bindings.hpp"
#include "impact_material.hpp"
#include "math.hpp"
#include <memory>
#include <string>
#include <map>
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

namespace top::range {
// A location is a parent and a slot. Nonnegative parents are item IDs.
// Negative IDs address non-item hosts. Neither pool recycles IDs in a session.
struct Store {
    enum Slot : std::uint8_t { none,ground,crate,cargo,head,eyes,radio,compass,primary,observer,jacket,carrier,ruck,
                optic,muzzle,rail,well,trousers,gloves,boots,facewear };
    static constexpr int player=-1,supply=-2;
    Slot slot;
    int host;
    constexpr Store(Slot s=none) : slot(s),host(s==crate ? supply : player) {}
    constexpr Store(Slot s,int owner) : slot(s),host(owner) {}
    bool operator==(const Store&) const = default;
};
constexpr Store contentsOf(int id) { return {Store::cargo,id}; }
constexpr bool mount(Store s) { return s.slot>=Store::optic && s.slot<=Store::rail; }
constexpr bool pocket(Store s) { return s.slot==Store::cargo; }
constexpr bool wearable(Store s) { return s.slot>=Store::jacket && s.slot<=Store::ruck; }
constexpr bool weaponSlot(Store s) { return mount(s) || s.slot==Store::well; }
constexpr unsigned bit(Store::Slot slot) {
    return slot>Store::none && slot<=Store::facewear ? 1u<<unsigned(slot) : 0;
}
struct Capabilities {
    unsigned sockets{};
    int litres10{};
    bool acceptsGear{};
    constexpr bool accepts(Store::Slot s) const { return (sockets & bit(s))!=0; }
    bool operator==(const Capabilities&) const = default;
};
constexpr Capabilities loadout{bit(Store::head)|bit(Store::eyes)|bit(Store::radio)|bit(Store::compass)|
    bit(Store::primary)|bit(Store::observer)|bit(Store::trousers)|bit(Store::gloves)|bit(Store::boots)|bit(Store::facewear)|bit(Store::jacket)|bit(Store::carrier)|bit(Store::ruck)};
constexpr Capabilities carbineSlots{bit(Store::optic)|bit(Store::muzzle)|bit(Store::rail)|bit(Store::well)};
// Behaviour and fallback art roles only. Multiple definitions may share a role.
enum class Item : std::uint8_t { mag,helmet,goggles,radio,compass,aid,water,dressing,tools,reflex,brake,grip,rifle,finder,uniform,vest,pack,fieldUniform,fieldVest,fieldPack,ammoBox,pressure,tourniquet,splint,seal,generic,count };
constexpr bool supplyItem(Item k) { return k==Item::dressing || (k>=Item::pressure && k<Item::generic); }
enum class Calibre { none,rifle };
// Camera-local metres: right, up, forward. Public item data is independent of mesh sockets.
struct WeaponFit {
    Vec stock{0,-.07f,.18f},support{-.044f,-.122f,.47f},rail{-.035f,-.17f,.49f};
    Vec trigger{.033f,-.184f,.217f},mag{.039f,-.21f,.346f};
    float barrel=.72f,extension=.075f,bore=-.07f,side=.16f,drop=.10f,angle=.73f;
    float raise=.07f,lower=.12f,aim=.06f,sightX=0,sightY=0;
    int remove=74,insert=26,chamber=0;
    bool operator==(const WeaponFit&) const = default;
};
// Resolved once per item definition, shared by live inventory instances.
enum class Feed {magazine,belt,internal,tube,single};
struct Mechanism {
    Feed feed{};
    bool fixed() const {return feed!=Feed::magazine && feed!=Feed::belt;}
    bool manual{},sidearm{};
    // 0 automatic, 1 semi, >1 burst. Safety is an independent selector.
    std::array<int,3> modes{1,0,0};
    int count=1,cycle=32,insert=35,rpm=0,zeroStep=50,maxZero=0,initialZero=0;
    float lamp=0,focus=1.3f;
    float maxZoom=1.55f,recovery=.89f,horizontal=0,spread=0;
};
struct ItemInfo {
    const char* name;
    int volume,grams; // tenths of a litre, empty mass for ammunition stores
    Store socket=Store::none;
    int litres10{},fetchTicks{};
    bool droppable=true;
    bool equipmentOnly=false;
    unsigned sockets{};
    int rounds{};
    Calibre calibre{};
    float recoilScale=1,resistance=-1;
    int interval=12,reload=150;
    std::array<float,3> speed{0,420,420};
    std::array<int,3> mass{0,12,12};
    unsigned treatments{};
    bool medicalOnly{},fitsWell{};
    float attachmentRecoil=1;
    // Category handles are local to the resolved item table. Ownership stays
    // in the existing cargo tree, including while a pouch is detached.
    int category{},acceptCategory{},mounts{},pieces{};
    WeaponFit fit{};
    Mechanism mechanism{};
    float visibility=1,hearing=1;
};
inline constexpr ItemInfo fixtureItems[]={
    {"Rifle magazine",5,110,Store::none,0,0,true,false,0,20,Calibre::rifle},
    {"Helmet",30,1340,Store::head},{"Goggles",4,130,Store::eyes},
    {"Radio",7,540,Store::radio},{"Compass",2,90,Store::compass},
    {"Medical pouch",9,90,Store::none,9,20},{"Canteen",12,1100},{"Dressing",3,80},{"Tool kit",24,2400},
    {"Reflex sight",4,225,Store::optic},{"Muzzle brake",2,95,Store::muzzle},
    {"Vertical grip",4,145,Store::rail},{"Carbine",0,3200,Store::primary,0,0,true,true,carbineSlots.sockets},
    {"Rangefinder",0,650,Store::observer,0,0,true,true},
    {"Patrol uniform",12,800,Store::jacket,18,25},
    {"Patrol vest",20,1000,Store::carrier,35,0},
    {"Patrol backpack",35,800,Store::ruck,80,100},
    {"Field uniform",14,950,Store::jacket,24,25},
    {"Field vest",25,1450,Store::carrier,50,0},
    {"Field backpack",42,1350,Store::ruck,120,100},
    {"Ammo box",8,95,Store::none,0,0,true,false,0,60,Calibre::rifle},
    {"Pressure dressing",3,110},{"Tourniquet",2,75},{"Splint",3,125},{"Chest seal",1,30},{"Item",1,1}
};
static_assert(std::size(fixtureItems)==int(Item::count));
struct EquipmentDefaults {decltype(std::to_array(fixtureItems)) items=std::to_array(fixtureItems);};
inline const auto& itemDefaults() {
    static const EquipmentDefaults fixture{};
    return installed && installed->equipment ? installed->equipment->items : fixture.items;
}
struct ItemDefinition {
    std::string key,name,model;
    Item role;
    ItemInfo data;
    unsigned serviceTools{};
};
enum class Ammo { empty,ball,tracer };
struct RoundProfile {
    std::string key,name;
    int grams;
    float speed;
    Ammo appearance;
    float projectileGrams=12,drag{},wind=1,cone{},graze{},retention=.5f;
    int life=80,pellets=1,contacts=0;
    // Joules per metre for solid object volumes. Zero means opaque.
    std::array<float,std::size(skinNames)> resistance{};

};
namespace infantry { struct Placement; }
struct StockPlan {
    std::shared_ptr<const std::vector<infantry::Placement>> members;
    Capabilities wearer=loadout;
    std::vector<RoundProfile> rounds;
    std::map<std::string,std::vector<unsigned>> feeds;
    struct Entry { int definition; Store destination; };
    std::shared_ptr<const std::vector<ItemDefinition>> definitions;
    std::array<int,int(Item::count)> defaults{};
    std::vector<Entry> entries;
    std::vector<int> supplies,pouch;
    std::vector<std::vector<Entry>> soldier;
    int ballCount{},tracerCount{};
    std::map<int,std::array<int,int(Item::count)>> issue;
    Capabilities crate{0,240,true};
};
inline std::shared_ptr<const StockPlan> issuePlan() {return installed ? installed->stock : nullptr;}
struct Transfer {
    int id=-1;
    Store from=Store::none,to=Store::none;
    int target=-1; // receiving ammunition store for a repack, otherwise a location change
    bool single{};
    std::uint64_t expected{}; // UI snapshot revision, zero for a synchronous local intent
    bool operator==(const Transfer&) const = default;
};
enum class Result { ok,stale,unreachable,full,incompatible,busy,empty,blocked };
// The high half identifies the immutable round definition after a transfer.
// Zero in that half preserves the original standalone diagnostic fixtures.
// Immutable range lot manifest. Tokens travel with the cartridge even
// after a repack. Lot three starts with a tracer and repeats every fifth.
using Cartridge=std::uint32_t;
constexpr Cartridge boxedBall=256,boxedTracer=316;
constexpr Ammo ammoType(Cartridge token) {
    if(!token) return Ammo::empty;
    if(token>=boxedTracer+60) return token%5?Ammo::ball:Ammo::tracer;
    if(token>=boxedBall) return token<boxedTracer ? Ammo::ball : Ammo::tracer;
    if((token>60 && token<=80) || (token>40 && token%5==0)) return Ammo::tracer;
    return Ammo::ball;
}
// The world supplies only IDs it has verified for this interaction.
struct Nearby {
    std::vector<int> ids;
    int soldier{}; // fully accessible equipment host
    int sharedPack=-1; // contents only
    bool hasSource() const { return soldier!=0 || sharedPack>=0; }
    void add(int id) { ids.push_back(id); }
    bool contains(int id) const { return (soldier && soldier==id) || std::find(ids.begin(),ids.end(),id)!=ids.end(); }
    bool operator==(const Nearby&) const = default;
};
struct GroundAccess {
    Nearby nearby{};
    std::optional<Vec> placement;
};
struct InventoryAction {
    Transfer transfer{};
    int ticks{},duration{};
    bool active() const { return transfer.id>=0; }
    bool operator==(const InventoryAction&) const = default;
};
struct Fittings {
    bool reflex=true,brake{},grip{};
    WeaponFit fit{};
    float muzzle() const { return fit.barrel+(brake ? fit.extension : 0.f); }
};

struct AmmoStore {
    int id;
    static constexpr int capacity=4096;
    int count{};
    std::vector<Cartridge> order;
    bool operator==(const AmmoStore&) const = default;
};
static_assert([] {
    for(auto& item:fixtureItems)
        if(item.rounds<0 || item.rounds>AmmoStore::capacity ||
           (item.rounds>0)!=(item.calibre!=Calibre::none)) return false;
    return true;
}());
struct FireSelector {
    int mode{},zero{},zoom{};
    bool safe{},backup{},enabled{};
    bool operator==(const FireSelector&) const=default;
};
struct WeaponState {
    int id;
    Cartridge chamber{};
    FireSelector selector{};
    bool operator==(const WeaponState&) const = default;
};

// Append-only instance pools. Only ammunition stores allocate cartridge stacks.
namespace lan { struct Packet; }
struct Equipment {
    friend struct StateArchive;
    friend struct lan::Packet;
protected:
    std::vector<Capabilities> hosts;
    std::shared_ptr<const StockPlan> plan=issuePlan();
    std::vector<int> kinds;
    int resolveRole(Item role,int owner=Store::player) const {
        if(!plan) return int(role);
        auto it=plan->issue.find(owner);
        return (it==plan->issue.end()?plan->defaults:it->second)[int(role)];
    }
    Item roleOf(int handle) const { return plan?plan->definitions->at(handle).role:Item(handle); }
    const ItemInfo& properties(int handle) const {
        return plan?plan->definitions->at(handle).data:itemDefaults().at(handle);
    }
    std::vector<Store> location;
    std::vector<Vec> ground;
public:
    const auto* members() const { return plan ? plan->members.get() : nullptr; }
    int actorCount(bool casualty) const {
        return plan ? int(plan->soldier.size()) : 2+int(casualty);
    }
    Store where(int id) const { return location.at(id); }
    Vec placement(int id) const { return ground.at(id); }
    int definition(int id) const { return kinds.at(id); }
    Item kind(int id) const { return roleOf(definition(id)); }
    const ItemDefinition* record(int id) const {
        return plan && valid(id)?&plan->definitions->at(definition(id)):nullptr;
    }
    int inside(Store slot) const { return int(std::count(location.begin(),location.end(),slot)); }
    bool sameGround(const Equipment& other) const {
        return ground==other.ground && ((first(Store::ground)<0 && other.first(Store::ground)<0) ||
               (location==other.location && kinds==other.kinds));
    }
    std::vector<AmmoStore> ammunition;
    std::vector<WeaponState> weapons;
    bool operator==(const Equipment&) const = default;
    int count() const { return int(kinds.size()); }
    bool valid(int id) const { return id>=0 && id<count(); }
    const ItemInfo& info(int id) const { return properties(definition(id)); }
    Capabilities capabilities(int id) const {
        if(id<0) return -(id+1)<int(hosts.size()) ? hosts[-(id+1)] : Capabilities{};
        if(!valid(id)) return {};
        return {info(id).sockets,info(id).litres10};
    }
    int owner(Store s) const {
        return pocket(s) && valid(s.host) && info(s.host).litres10 ? s.host : -1;
    }
    int limit(Store s) const {
        return (s.slot==Store::crate && s.host<0) || owner(s)>=0 ? capabilities(s.host).litres10 : 0;
    }
    bool holdsAmmo(int id) const { return valid(id) && info(id).rounds>0; }
    bool magazine(int id) const { return valid(id) && (plan ? info(id).fitsWell : kind(id)==Item::mag); }
    bool pouch(int id) const { return valid(id) && (plan ? info(id).medicalOnly : kind(id)==Item::aid); }
    unsigned treatments(int id) const {
        if(!valid(id)) return 0;
        return plan ? info(id).treatments : supplyItem(kind(id)) ? 1u<<unsigned(kind(id)) : 0;
    }
    float recoil(int weapon,bool supported) const {
        float scale=1;
        for(auto mount:{Store::optic,Store::muzzle,Store::rail}) {
            int id=first({mount,weapon});
            if(id<0 || (mount==Store::rail && !supported)) continue;
            scale*=plan ? info(id).attachmentRecoil : mount==Store::muzzle ? .78f : mount==Store::rail ? .88f : 1.f;
        }
        return scale;
    }
    const AmmoStore& ammoStore(int id) const {
        for(auto& m:ammunition) if(m.id==id) return m;
        throw std::logic_error("Missing ammunition component");
    }
    AmmoStore& ammoStore(int id) {
        for(auto& m:ammunition) if(m.id==id) return m;
        throw std::logic_error("Missing ammunition component");
    }
    int rounds(int id) const { return ammoStore(id).count; }
    int first(Store s) const {
        if(weaponSlot(s) && s.host==Store::player) {
            s.host=primary();
            if(s.host<0) return -1;
        }
        for(int i=0;i<count();++i) if(location[i]==s) return i;
        return -1;
    }
    // Scope implicit sockets to the current wearer without rewriting item roots.
    int wearer=Store::player;
    const FireSelector& selection(int id) const {
        static const FireSelector empty{};
        for(auto& w:weapons)if(w.id==id)return w.selector;
        return empty;
    }
    int primary() const { return first({Store::primary,wearer}); }
    bool hasRifle() const { return primary()>=0; }
    bool hasFinder() const { return first({Store::observer,wearer})>=0; }
    Store contents(Store socket) const {
        int id=first(socket);
        return id>=0 && info(id).litres10 ? contentsOf(id) : Store{};
    }
    bool stowed(Store s) const {
        int id=owner(s);
        if(id>=0 && fitted(id)) id=owner(location[id]);
        return id>=0 && location[id]==Store(info(id).socket.slot,wearer);
    }
    int access(Store s) const {
        int cost=0;
        while(owner(s)>=0) { cost+=info(s.host).fetchTicks; s=where(s.host); }
        return cost;
    }
    bool fitted(int id) const {
        return valid(id) && info(id).acceptCategory && owner(location[id])>=0 &&
               info(location[id].host).mounts;
    }
    int used(Store slot) const {
        int total=0;
        for(int i=0;i<count();++i) if(location[i]==slot && !fitted(i)) total+=info(i).volume;
        return total;
    }
    std::string estimate(int id,bool exact) const {
        if(id<0)return "No magazine";
        int n=rounds(id),cap=info(id).rounds;
        if(exact)return std::to_string(n)+" / "+std::to_string(cap);
        return !n?"Empty":n==cap?"Full":4*n>=3*cap?"Mostly full":4*n<=cap?"Nearly empty":"About half";
    }
    int seated(int id) const { return id<0 ? -1 : first({Store::well,id}); }
    int seated() const { return seated(primary()); }
    int loaded(int id) const { int m=seated(id); return m<0 ? 0 : rounds(m); }
    int loaded() const { return loaded(primary()); }
    Cartridge chamber(int id) const {
        for(auto& w:weapons) if(w.id==id) return w.chamber;
        return 0;
    }
    Cartridge chamber() const { return chamber(primary()); }
    Fittings fittings(int id) const {
        if(id<0) return {false,false,false};
        return {first({Store::optic,id})>=0,first({Store::muzzle,id})>=0,first({Store::rail,id})>=0,info(id).fit};
    }
    Fittings fittings() const { return fittings(primary()); }
    const RoundProfile* profile(Cartridge token) const {
        return token>>16 ? &plan->rounds.at((token>>16)-1) : nullptr;
    }
    Ammo appearance(Cartridge token) const {
        auto p=profile(token);
        return p?p->appearance:ammoType(token);
    }
    int roundMass(int id,Cartridge token) const {
        auto p=profile(token);
        return p?p->grams:info(id).mass[int(ammoType(token))];
    }
    Ammo nextRound(int id,int offset=0) const {
        if(!holdsAmmo(id) || offset<0) return Ammo::empty;
        auto& m=ammoStore(id);
        return offset<m.count ? appearance(m.order[m.count-offset-1]) : Ammo::empty;
    }
    int grams(int id) const {
        if(pouch(id) || info(id).acceptCategory) {
            int mass=info(id).grams;
            for(int i=0;i<count();++i) if(where(i)==contentsOf(id)) mass+=ownMass(i);
            return mass;
        }
        return ownMass(id);
    }
    int ownMass(int id) const {
        int mass=info(id).grams;
        if(holdsAmmo(id)) {
            auto& store=ammoStore(id);
            for(int i=0;i<store.count;++i) mass+=roundMass(id,store.order[i]);
        } else if(info(id).sockets & bit(Store::well)) mass+=roundMass(id,chamber(id));
        return mass;
    }
    int load(bool distribution=false,int host=Store::player) const {
        int total=0;
        for(int i=0;i<count();++i) {
            auto s=location[i];
            if(s==Store::none || s==Store::ground || (s.host<0 && s.host!=host)) continue;
            // Follow every level once per leaf. Never sum a container's
            // aggregate mass again for children in this same inventory.
            while(s.host>=0) s=location[s.host];
            if(s.host!=host || s==Store::none || s==Store::ground) continue;
            int mass=ownMass(i);
            total+=mass;
            if(distribution && pocket(location[i]) && s.slot==Store::ruck) total+=mass/4;
        }
        return total;
    }
};
} // namespace top::range
