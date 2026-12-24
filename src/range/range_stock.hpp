// inventory.hpp uses this file to issue default supplies and preserve the original diagnostic loadout.
// It uses equipment.hpp to track item instances, ownership, ammunition and carried mass.
#pragma once
#include "equipment.hpp"

namespace top::range {
// Ridge scenario data. Indices are stable across a diagnostic replay.
struct RangeStock {
    static constexpr Capabilities supply{0,240,true};
    static constexpr int rifle=17;
    static constexpr auto uniform=contentsOf(19),vest=contentsOf(20),pack=contentsOf(21);
    struct Entry { Item kind; Store slot; };
    static constexpr Entry stock[]{
        {Item::mag,{Store::well,rifle}},{Item::mag,vest},{Item::mag,vest},{Item::mag,vest},
        {Item::helmet,Store::head},{Item::goggles,Store::eyes},{Item::radio,Store::radio},
        {Item::compass,Store::compass},{Item::aid,uniform},{Item::water,pack},{Item::dressing,uniform},
        {Item::tools,Store::crate},{Item::water,Store::crate},{Item::aid,Store::crate},
        {Item::reflex,{Store::optic,rifle}},{Item::brake,pack},{Item::grip,pack},
        {Item::rifle,Store::primary},{Item::finder,Store::observer},
        {Item::uniform,Store::jacket},{Item::vest,Store::carrier},{Item::pack,Store::ruck},
        {Item::fieldUniform,Store::crate},{Item::fieldVest,Store::crate},{Item::fieldPack,Store::crate}
    };
    // Host order matches the scenario placements. No item IDs are reserved
    // for a garment, a rifle, or its children.
    static constexpr int host(int index) { return Store::supply-1-index; }
    template<class Stock>
    static void issue(Stock& kit,int index) {
        const int owner=kit.addHost(loadout);
        if(owner!=host(index)) throw std::logic_error("Invalid range host");
        auto give=[&](Item type,Store dest) {
            int id=kit.issue(type,dest,owner);
            if(id<0) throw std::logic_error("Invalid soldier equipment");
            return id;
        };
        bool field=index!=0;
        int gun=give(Item::rifle,{Store::primary,owner});
        int shirt=give(field ? Item::fieldUniform : Item::uniform,{Store::jacket,owner});
        int rig=give(field ? Item::fieldVest : Item::vest,{Store::carrier,owner});
        int bag=give(field ? Item::fieldPack : Item::pack,{Store::ruck,owner});
        give(Item::helmet,{Store::head,owner});
        give(Item::goggles,{Store::eyes,owner});
        give(Item::radio,{Store::radio,owner});
        give(Item::mag,{Store::well,gun});
        give(Item::mag,contentsOf(rig));
        give(Item::reflex,{Store::optic,gun});
        give(Item::dressing,contentsOf(shirt));
        give(Item::aid,contentsOf(bag));
        give(Item::water,contentsOf(bag));
    }
    template<class Stock>
    static void pouches(Stock& kit) {
        for(int i=0;i<kit.count();++i) if(kit.kind(i)==Item::aid)
            for(auto supply:{Item::pressure,Item::tourniquet,Item::splint,Item::seal})
                if(kit.add(supply,contentsOf(i))<0) throw std::logic_error("Invalid medical pouch");
    }
    template<class Stock>
    static void boxes(Stock& kit,int ball=60,int tracer=20) {
        // Separate lots leave room for the soldier loadouts on both layouts.
        for(auto first:{boxedBall,boxedTracer}) {
            int amount=first==boxedBall?ball:tracer;
            if(!amount) continue;
            int id=kit.add(Item::ammoBox,Store::crate);
            if(id<0) throw std::logic_error("No space for range ammunition");
            auto& box=kit.ammoStore(id);
            box.count=std::min(amount,kit.info(id).rounds);
            if(box.count>kit.info(id).rounds || (first==boxedBall && first+box.count>boxedTracer))
                throw std::logic_error("Invalid range ammunition lot");
            for(int i=0;i<box.count;++i) box.order[i]=Cartridge(first+i);
        }
    }
    static void fill(Equipment& kit) {
        int token=0;
        for(auto& m:kit.ammunition) {
            m.count=kit.info(m.id).rounds;
            for(int i=0;i<m.count;++i) {
                // Reserve the two boxed lots. Extended lots use a repeating mixed belt.
                if(++token==boxedBall) token=boxedTracer+60;
                if(token>65535) throw std::logic_error("Range magazine lot exhausted");
                m.order[i]=Cartridge(token);
            }
        }
    }
};
} // namespace top::range
