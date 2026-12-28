// Simulation commits transfers and reloads here. The inventory UI asks the same rules for previews.
// Equipment owns the items. RangeStock fills ammunition and supplies the diagnostic fallback.
#pragma once
#include "range_stock.hpp"
#include <bitset>

namespace top::range {
struct Inventory : Equipment {
    friend struct StateArchive;
    friend struct lan::Packet;
    static constexpr int none=-1,roundTicks=25;
    InventoryAction work{};
    struct Scope {
        Inventory& kit;
        int previous;
        Scope(Inventory& k,int host) :kit(k),previous(k.wearer) {kit.wearer=host;}
        ~Scope() {kit.wearer=previous;}
    };
    // One local authority serialises changes. A version covers both endpoints,
    // including changes to their ancestors. Replay also compares the version.
    // The replicated owner has a local HUD alias. Keep appearance tied to the physical host.
    int localHost=Store::player;
    std::uint64_t revision=1;
    // Reuse one pass across all wearers until the next authority mutation.
    // The derived totals are local to this snapshot, never sent or persisted.
private:
    struct Mass { int grams{},penalty{}; };
    mutable std::vector<Mass> totals;
    mutable std::uint64_t measured{};
public:
    int load(bool distribution=false,int host=Store::player) const {
        if(host>=0 || size_t(-(host+1))>=hosts.size()) return 0;
        if(measured!=revision || totals.size()!=hosts.size()) {
            totals.assign(hosts.size(),{});
            for(int i=0;i<count();++i) {
                auto s=location[i];
                while(s.host>=0) s=location[s.host];
                if(s==Store::none || s==Store::ground) continue;
                auto& m=totals.at(-(s.host+1));
                int weight=ownMass(i);
                m.grams+=weight;
                if(pocket(location[i]) && s.slot==Store::ruck) m.penalty+=weight/4;
            }
            measured=revision;
        }
        const auto& m=totals[-(host+1)];
        return m.grams+(distribution?m.penalty:0);
    }
    bool operator==(const Inventory& other) const {
        return static_cast<const Equipment&>(*this)==other && work==other.work && remains==other.remains;
    }
    // Only the receiving client rebases the replicated inventory for its HUD.
    // Rebase only the two root owners. Nested items retain their instance IDs.
    void rebaseSnapshot(int host) {
        localHost=host;
        totals.clear();
        for(auto& s:location) if(s.slot!=Store::none && s.slot!=Store::ground) {
            if(s.host==host) s.host=Store::player;
            else if(s.host==Store::player) s.host=host;
        }
        std::swap(hosts.at(-host-1),hosts.front());
    }
    Transfer request(Transfer t) const { t.expected=revision; return t; }
    bool current(Transfer t) const { return !t.expected || t.expected==revision; }
    void resetStock(bool casualty=false) {
        auto next=revision+1;
        *this=Inventory(casualty);
        revision=next;
    }
    int addHost(Capabilities capabilities) {
        hosts.push_back(capabilities);
        ++revision;
        return -int(hosts.size());
    }
    // Range setup uses a second pass because magazines precede their owners.
    Inventory(Capabilities wearer,Capabilities supply) { hosts={wearer,supply}; }
    Inventory(bool casualty=false) : Inventory(issuePlan(),casualty) {}
    Inventory(std::shared_ptr<const StockPlan> selected,bool casualty) : Inventory(loadout,RangeStock::supply) {
        plan=std::move(selected);
        if(plan) {
            hosts[0]=plan->wearer;
            hosts[1]=plan->crate;
            for(auto entry:plan->entries) append(entry.definition,entry.destination);
        } else {
            auto& stock=RangeStock::stock;
            kinds.reserve(std::size(stock));
            location.reserve(std::size(stock));
            ground.reserve(std::size(stock));
            for(auto entry:stock) append(resolveRole(entry.kind),entry.slot);
        }
        for(int i=0;i<count();++i) {
            auto slot=location[i];
            if(wouldNest(i,slot) || !accepts(kinds[i],slot) || (limit(slot) ? !room(kinds[i],slot,i) : first(slot)!=i))
                throw std::logic_error("Invalid range stock");
        }
        for(int i=0;i<actorCount(casualty);++i) {
            if(!plan) { RangeStock::issue(*this,i); continue; }
            addHost(plan->wearer);
            int base=count();
            for(auto entry:plan->soldier[i]) {
                if(entry.destination.host>=0) entry.destination.host+=base;
                if(addDefinition(entry.definition,entry.destination)<0)
                    throw std::logic_error("Invalid soldier issue for "+std::to_string(i));
            }
        }
        if(plan) {
            // Resolve authored lots once at issue. Stack order is bottom to top.
            unsigned serial=0;
            auto fill=[&](AmmoStore& m,int amount,const std::string& key) {
                auto it=plan->feeds.find(key);
                const auto& pattern=it==plan->feeds.end()?plan->feeds.at("default"):it->second;
                if(amount>int(m.order.size()) || serial+amount>65535)
                    throw std::logic_error("Ammunition exceeds store or serial capacity");
                m.count=amount;
                for(int i=0;i<amount;++i) m.order[i]=(pattern[i%pattern.size()]<<16)|(++serial);
            };
            int lot=0;
            for(auto& m:ammunition){
                auto& name=plan->definitions->at(definition(m.id)).key;
                auto key=std::to_string(lot++);
                fill(m,info(m.id).rounds,plan->feeds.contains(name)?name:key);
            }
            auto box=[&](int amount,const char* key) {
                if(!amount) return;
                int id=add(Item::ammoBox,Store::crate);
                if(id<0) throw std::logic_error("No space for ammunition");
                fill(ammoStore(id),amount,key);
            };
            box(plan->ballCount,"box_ball");
            box(plan->tracerCount,"box_tracer");
            for(int i=0;i<count();++i) if(pouch(i))
                for(int h:plan->pouch) if(addDefinition(h,contentsOf(i))<0)
                    throw std::logic_error("Invalid medical pouch");
            for(int h:plan->supplies) if(addDefinition(h,Store::crate)<0)
                throw std::logic_error("Invalid extra crate item");
        } else {
            RangeStock::fill(*this);
            RangeStock::boxes(*this);
            RangeStock::pouches(*this);
        }
        for(auto& weapon:weapons) if(loaded(weapon.id)) weapon.chamber=pop(seated(weapon.id));
    }
    // Keep old loadouts on independently accessible corpse hosts. Only
    // retired slots of the same definition can be reused for a new life.
    struct Remains {int host;Vec point;bool operator==(const Remains&)const=default;};
    std::vector<Remains> remains;
    int replaceIssue(const Inventory& initial,int owner,Vec point){
        // Medical supplies consumed between lives have no parent either.
        std::vector<int> retired;
        for(int i=0;i<count();++i)if(location[i]==Store::none)retired.push_back(i);
        auto vacant=std::find_if(remains.begin(),remains.end(),[](auto& r){return !r.host;});
        int corpse;
        if(vacant==remains.end()){
            corpse=addHost(loadout);
            remains.push_back({corpse,point});
        }else{
            // Corpse hosts follow the fixed roster in allocation order.
            corpse=-int(initial.hosts.size())-1-int(vacant-remains.begin());
            *vacant={corpse,point};
        }
        for(auto& slot:location)if(slot.host==owner && slot!=Store::ground && slot!=Store::none)slot.host=corpse;
        std::vector<int> mapping(initial.count(),-1);
        for(int i=0;i<initial.count();++i){
            auto root=initial.location[i];
            while(root.host>=0)root=initial.location[root.host];
            if(root.host!=owner || root==Store::ground || root==Store::none)continue;
            int kind=initial.kinds[i];
            auto spare=std::find_if(retired.begin(),retired.end(),[&](int id){return kinds[id]==kind;});
            if(spare==retired.end())mapping[i]=append(kind,Store::none);
            else{mapping[i]=*spare;*spare=retired.back();retired.pop_back();}
        }
        // Preserve ammunition types and assign fresh serials among live rounds.
        std::bitset<65536> used;
        for(auto& m:ammunition)for(int j=0;j<m.count;++j)used.set(m.order[j]&65535);
        for(auto& gun:weapons)used.set(gun.chamber&65535);
        unsigned serial=1;
        auto fresh=[&](Cartridge token)->Cartridge{
            if(!token)return 0;
            while(serial<65536 && used[serial])++serial;
            if(serial>=65536)throw std::runtime_error("Mission exhausted active ammunition serials");
            return (token&0xffff0000u)|serial++;
        };
        for(int i=0;i<initial.count();++i)if(mapping[i]>=0){
            int id=mapping[i];auto slot=initial.location[i];
            if(slot.host>=0)slot.host=mapping.at(slot.host);
            location[id]=slot;ground[id]={};
            if(holdsAmmo(id)){
                auto& m=ammoStore(id);auto& source=initial.ammoStore(i);
                m.count=source.count;
                for(int j=0;j<m.count;++j)m.order[j]=fresh(source.order[j]);
            }
        }
        for(auto& gun:initial.weapons)if(mapping[gun.id]>=0)
            for(auto& target:weapons)if(target.id==mapping[gun.id]){
                target.selector=gun.selector;target.chamber=fresh(gun.chamber);break;
            }
        ++revision;
        return corpse;
    }
    void releaseIssue(int host){
        for(auto& r:remains)if(r.host==host){
            for(int i=0;i<count();++i)if(location[i].host==host){
                location[i]=Store::ground;ground[i]=r.point;
            }
            r.host=0;++revision;break;
        }
    }
    void retireTree(int id){
        for(int i=0;i<count();++i)if(location[i].host==id)retireTree(i);
        if(holdsAmmo(id))ammoStore(id).count=0;
        for(auto& gun:weapons)if(gun.id==id)gun.chamber=0;
        location[id]=Store::none;ground[id]={};++revision;
    }
    int add(Item kind,Store destination) {
        return kind>=Item::count ? none : addDefinition(resolveRole(kind),destination);
    }
    int issue(Item role,Store destination,int host) {
        return addDefinition(resolveRole(role,host),destination);
    }
    int addDefinition(int kind,Store destination) {
        if(kind<0 || kind>=int(plan?plan->definitions->size():itemDefaults().size()) || !accepts(kind,destination) ||
           (limit(destination) ? !room(kind,destination) :
            destination!=Store::ground && first(destination)!=none)) return none;
        ++revision;
        return append(kind,destination);
    }
    Store parent(Store slot) const {
        while(owner(slot)>=0) slot=location[slot.host];
        return slot;
    }
    Store resolve(Store s) const {
        if(weaponSlot(s) && s.host==Store::player) s.host=primary();
        return s;
    }
    bool accessible(Store s,const Nearby& nearby,bool nearCrate=false) const {
        if(s==Store::ground) return true;
        while(pocket(s)) {
            if(owner(s)<0) return false;
            if(s.host==nearby.sharedPack && location[s.host].slot==Store::ruck &&
               location[s.host].host<Store::supply) return true;
            if(location[s.host]==Store::ground) return nearby.contains(s.host);
            s=location[s.host];
        }
        if(weaponSlot(s)) return hasRifle() && resolve(s).host==primary() &&
            capabilities(primary()).accepts(s.slot);
        if(s==Store::crate) return nearCrate;
        if(s.host==wearer) return s.slot==Store::crate ? limit(s)>0 : capabilities(s.host).accepts(s.slot);
        if(s.host!=Store::supply && s.host<0) return nearby.contains(s.host) &&
            (limit(s)>0 || capabilities(s.host).accepts(s.slot));
        return false;
    }
    // An explicit destination inside a pouch is final. Automatic stowing
    // considers only fitted pouches and breaks ties by stable item ID.
    Store preferred(int id,Store to) const {
        if(!valid(id) || owner(to)<0 || !info(to.host).mounts || !info(id).category) return to;
        int best=-1;
        for(int i=0;i<count();++i) if(location[i]==to && i!=id &&
            info(i).acceptCategory==info(id).category && contentsOf(i)!=location[id] &&
            accepts(kinds[id],contentsOf(i)) && room(kinds[id],contentsOf(i)) &&
            (best<0 || info(i).fetchTicks<info(best).fetchTicks)) best=i;
        return best<0?to:contentsOf(best);
    }
    bool room(int handle,Store s,int exclude=-1) const {
        auto& item=properties(handle);
        if(owner(s)>=0) {
            auto& parent=info(s.host);
            if(parent.mounts && item.acceptCategory) {
                int n=0;
                for(int i=0;i<count();++i) if(i!=exclude && location[i]==s && fitted(i)) ++n;
                return n<parent.mounts;
            }
            if(parent.acceptCategory && inside(s)-(exclude>=0)>=parent.pieces) return false;
        }
        return used(s)+item.volume-(exclude>=0 && !fitted(exclude)?info(exclude).volume:0)<=limit(s);
    }
    Result check(Transfer t,bool nearCrate,const Nearby& nearby={}) const {
        if(!current(t) || !valid(t.id)) return Result::stale;
        if((weaponSlot(t.from) || weaponSlot(t.to)) && !hasRifle()) return Result::unreachable;
        t.from=resolve(t.from);
        t.to=resolve(t.to);
        if(location[t.id]!=t.from) return Result::stale;
        if(t.to==Store::none) return Result::incompatible;
        if(!accessible(t.from,nearby,nearCrate) || !accessible(t.to,nearby,nearCrate)) return Result::unreachable;
        if(t.from==Store::ground && !nearby.contains(t.id)) return Result::unreachable;
        if(t.target!=none) {
            if(!valid(t.target) || t.id==t.target || location[t.target]!=t.to) return Result::stale;
            if(!holdsAmmo(t.id) || !holdsAmmo(t.target) || weaponSlot(t.from) || weaponSlot(t.to) ||
               info(t.id).calibre!=info(t.target).calibre)
                return Result::incompatible;
            if(t.to==Store::ground && !nearby.contains(t.target)) return Result::unreachable;
            if(!rounds(t.id)) return Result::empty;
            return rounds(t.target)<info(t.target).rounds ? Result::ok : Result::full;
        }
        t.to=preferred(t.id,t.to);
        if(t.from==t.to) return Result::stale;
        if(wouldNest(t.id,t.to)) return Result::incompatible;
        if(t.from.slot==Store::well || t.to.slot==Store::well || !accepts(kinds[t.id],t.to))
            return Result::incompatible;
        if(t.to==Store::ground) return Result::ok;
        if(limit(t.to)) return room(kinds[t.id],t.to) ? Result::ok : Result::full;
        int old=first(t.to);
        if(old==none) return Result::ok;
        if(!exchange(t)) return Result::full;
        if(wouldNest(old,t.from) || !accepts(kinds[old],t.from)) return Result::incompatible;
        if(limit(t.from) && !room(kinds[old],t.from,t.id))
            return Result::full;
        return Result::ok;
    }
    Result move(Transfer t,bool nearCrate,const GroundAccess& accessNow={}) {
        return moveFor(work,t,nearCrate,accessNow);
    }
    Result moveFor(InventoryAction& action,Transfer t,bool nearCrate,const GroundAccess& accessNow) {
        if(action.active()) return Result::busy;
        if(t.target==none) t.to=preferred(t.id,t.to);
        auto result=check(t,nearCrate,accessNow.nearby);
        if(result!=Result::ok) return result;
        if(t.target==none && t.to==Store::ground && !accessNow.placement) return Result::blocked;
        if(t.target!=none || mount(t.from) || mount(t.to)) {
            int delay=t.target!=none ? roundTicks : 70;
            int first=delay+access(t.from)+access(t.to);
            int steps=t.target==none || t.single ? 1 :
                std::min(rounds(t.id),info(t.target).rounds-rounds(t.target));
            action={request(t),first,first+(steps-1)*roundTicks};
        } else return commit(t,accessNow);
        return Result::ok;
    }
    Result advance(bool nearCrate,const GroundAccess& accessNow={}) {
        return advanceFor(work,nearCrate,accessNow);
    }
    Result advanceFor(InventoryAction& action,bool nearCrate,const GroundAccess& accessNow) {
        if(!action.active() || --action.ticks>0) return Result::ok;
        int duration=action.duration;
        auto t=action.transfer;
        action={};
        auto result=check(t,nearCrate,accessNow.nearby);
        if(result!=Result::ok) return result;
        if(t.target==none) return commit(t,accessNow);
        auto& receiver=ammoStore(t.target);
        receiver.order[receiver.count++]=pop(t.id);
        ++revision;
        if(!t.single && rounds(t.id) && receiver.count<info(t.target).rounds) action={request(t),roundTicks,duration};
        return Result::ok;
    }
    int serviceTool(int host,unsigned tool) const {
        for(int i=0;i<count();++i) {
            auto* d=record(i);
            if(!d || !(d->serviceTools & (1u<<tool))) continue;
            auto s=where(i);
            while(valid(s.host)) s=where(s.host);
            if(s.host==host && s!=Store::none && s!=Store::ground) return i;
        }
        return -1;
    }
    bool useMaterial(int host,unsigned capability) {
        int id=serviceTool(host,capability);
        if(id<0) return false;
        location[id]=Store::none;
        ++revision;
        return true;
    }
    // A resupply point can refill a consumed medical slot without minting
    // a fresh item ID every trip. Never overwrite moved or occupied stock.
    bool replenishMedical(int id,Store dest) {
        if(!valid(id) || !treatments(id) || where(id)!=Store::none || !pocket(dest) ||
           !accepts(kinds[id],dest) || !room(kinds[id],dest)) return false;
        location[id]=dest;
        ++revision;
        return true;
    }
    bool consume(int id,Store expected) {
        if(!valid(id) || !treatments(id) || where(id)!=expected || !pocket(expected)) return false;
        location[id]=Store::none;
        ++revision;
        return true;
    }
    int carried() const {
        int total=0;
        for(auto& m:ammunition) if(magazine(m.id) && stowed(location[m.id])) total+=m.count;
        return total;
    }
    bool compatible(int id) const {
        return magazine(id) && hasRifle() && accepts(definition(id),{Store::well,primary()});
    }
    FireSelector& selector() {
        int id=primary();
        for(auto& gun:weapons)if(gun.id==id)return gun.selector;
        throw std::logic_error("Missing active weapon");
    }
    bool draw(bool side) {
        if(hasRifle() && info(primary()).mechanism.sidearm==side)return true;
        for(auto& gun:weapons) if(info(gun.id).mechanism.sidearm==side && stowed(where(gun.id)))
            return move({gun.id,where(gun.id),{Store::primary,wearer}},false)==Result::ok;
        return false;
    }
    int donor() const {
        int best=none;
        if(!hasRifle())return best;
        for(auto& m:ammunition)if(m.count && stowed(where(m.id)) && info(m.id).calibre==info(primary()).calibre &&
            (best<0 || access(where(m.id))<access(where(best)))) best=m.id;
        return best;
    }
    bool feedOne(int from) {
        int to=seated();
        if(to<0 || !valid(from) || !holdsAmmo(from) || !stowed(where(from)) ||
           info(from).calibre!=info(to).calibre || !rounds(from) || rounds(to)>=info(to).rounds)return false;
        auto& receiver=ammoStore(to);
        receiver.order[receiver.count++]=pop(from);++revision;
        return true;
    }
    int replacement() const {
        if(hasRifle() && info(primary()).mechanism.fixed())return donor();
        int best=none,minimum=loaded();
        for(auto& m:ammunition) {
            auto s=location[m.id];
            if(!compatible(m.id) || !stowed(s) || m.count<=minimum) continue;
            if(best==none || m.count>rounds(best) ||
               (m.count==rounds(best) && access(s)<access(location[best]))) best=m.id;
        }
        return best;
    }
    Store returnSlot() const {
        for(Store socket:{Store::carrier,Store::jacket,Store::ruck}) {
            socket.host=wearer;
            auto s=contents(socket);
            int old=seated();
            if(s==Store::none) continue;
            if(old<0) {if(used(s)+itemDefaults()[int(Item::mag)].volume<=limit(s)) return s;continue;}
            auto dest=preferred(old,s);
            if(accepts(kinds[old],dest) && room(kinds[old],dest)) return dest;
        }
        return Store::none;
    }
    bool removeMagazine(std::optional<Vec> drop) {
        int old=seated();
        Store slot=drop ? Store(Store::ground) : returnSlot();
        if(old<0 || slot==Store::none) return false;
        location[old]=slot;
        ground[old]=drop.value_or(Vec{});
        ++revision;
        return true;
    }
    bool insertMagazine(int id,bool feed=true) {
        if(!hasRifle() || seated()!=none || !compatible(id) || !stowed(location[id])) return false;
        location[id]={Store::well,primary()};
        ++revision;
        if(feed && !chamber()) cycle();
        return true;
    }
    void spend() {
        for(auto& gun:weapons)if(gun.id==primary()){gun.chamber=0;++revision;return;}
    }
    void cycle() {
        int rifle=primary();
        for(auto& w:weapons) if(w.id==rifle) {
            int id=seated(rifle);
            w.chamber=id>=0 && rounds(id) ? pop(id) : 0;
            ++revision;
            return;
        }
    }
private:
    // A package can give an item both storage and sockets. Walk both kinds
    // of parent link so a swap cannot put a container inside its own child.
    bool wouldNest(int id,Store s) const {
        for(int depth=0;s.host>=0;++depth) {
            if(s.host==id || !valid(s.host) || depth>=count()) return true;
            s=location[s.host];
        }
        return false;
    }
    bool accepts(int handle,Store s) const {
        if(s.host>=0 && !valid(s.host)) return false;
        auto& item=properties(handle);
        auto kind=roleOf(handle);
        if(s==Store::ground) return item.droppable;
        auto profile=capabilities(s.host);
        // Only roots may contain garments. This also prevents ownership cycles.
        if(owner(s)>=0 && info(s.host).acceptCategory)
            return info(s.host).acceptCategory==item.category && !item.litres10 && !item.equipmentOnly;
        if(owner(s)>=0 && pouch(s.host)) return plan ? item.treatments!=0 : supplyItem(kind);
        if(limit(s)>0) return !item.equipmentOnly && (!wearable(item.socket) || (s.host<0 && profile.acceptsGear));
        if(s.slot==Store::crate || s.slot==Store::cargo || s.slot==Store::none) return false;
        if(weaponSlot(s) && s.host<0) return false;
        if(!profile.accepts(s.slot)) return false;
        return s.slot==Store::well ? (plan ? item.fitsWell : kind==Item::mag) && (info(s.host).calibre==Calibre::none || info(s.host).calibre==item.calibre) : item.socket.slot==s.slot;
    }
    int append(int kind,Store slot) {
        int id=count();
        kinds.push_back(kind);
        location.push_back(slot);
        ground.emplace_back();
        if(properties(kind).rounds) ammunition.push_back({id,0,std::vector<Cartridge>(properties(kind).rounds)});
        if(properties(kind).sockets & bit(Store::well)) weapons.push_back({id,0,{0,properties(kind).mechanism.initialZero}});
        return id;
    }
    bool exchange(Transfer t) const {
        return t.to.slot==Store::primary || wearable(t.to) || (t.to.slot>=Store::trousers && t.to.slot<=Store::facewear) || (t.from.host!=wearer && t.from.host!=Store::supply && t.from.host<0 && t.to.host==wearer &&
               t.from.slot==t.to.slot);
    }
    Result commit(Transfer t,const GroundAccess& accessNow) {
        if(t.target==none && t.to==Store::ground && !accessNow.placement) return Result::blocked;
        if(exchange(t)) {
            int old=first(t.to);
            if(old!=none) {
                location[old]=t.from;
                ground[old]=ground[t.id];
            }
        }
        ground[t.id]=t.to==Store::ground ? *accessNow.placement : Vec{};
        location[t.id]=resolve(t.to);
        ++revision;
        return Result::ok;
    }
    Cartridge pop(int id) {
        auto& m=ammoStore(id);
        auto& token=m.order[--m.count];
        auto result=token;
        token=0;
        return result;
    }
};
} // namespace top::range
