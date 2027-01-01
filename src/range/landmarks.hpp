// World and Jolt query this immutable cell index for solid scenery.
// Landscape reads the same placements through Meridia, independently of camera LOD.
// math.hpp supplies the shared metric bounds and ray tests.
#pragma once
#include "math.hpp"
#include <cstdint>
#include <map>
#include <vector>

namespace top::range {
enum class Form : std::uint16_t { pine, broad, shrub, rock, house, shed, hangar, tower, container, barracks, hedge, timber };
struct Landmark {
    Box bounds;
    Form form;
    std::uint16_t finish; // Optional home and face role, zero keeps ordinary colour.
    unsigned colour;
    Landmark(Box b,Form f,unsigned rgb,std::uint16_t style=0):bounds(b),form(f),finish(style),colour(rgb) {}
    Vec centre() const { return (bounds.lo+bounds.hi)*.5f; }
    bool solid() const { return form!=Form::shrub && form!=Form::hedge; }
};
static_assert(sizeof(Landmark)==32); // Includes every streamed tree.
struct Landmarks {
    using Cell=std::pair<int,int>;
    std::map<Cell,std::vector<Landmark>> cells;
    const std::vector<Landmark>& (*stream)(int,int)=nullptr;
    static int index(float x) {return int(std::floor(x/64));}
    void add(Landmark item) {
        auto p=item.centre();
        cells[{index(p.x),index(p.z)}].push_back(item);
    }
    template<class F> void visit(float x,float z,float right,float end,F emit,bool includeStream=true) const {
        // Match the half-open centre test below. A 64 m tile ending on a
        // cell boundary must not generate its three neighbours.
        int stopX=int(std::ceil(right/64)),stopZ=int(std::ceil(end/64));
        for(int i=index(x);i<stopX;++i)
            for(int j=index(z);j<stopZ;++j) {
                auto it=cells.find({i,j});
                auto each=[&](const auto& items){
                    for(auto& item:items) {
                        auto p=item.centre();
                        if(p.x>=x && p.z>=z && p.x<right && p.z<end) emit(item);
                    }
                };
                if(it!=cells.end()) each(it->second);
                if(includeStream && stream) each(stream(i,j));
            }
    }
    // Local cover planning uses authored solids without requesting forest
    // generation or holding a reference into a potentially evicted stand.
    template<class F> void fixedSolids(Vec p,float range,F emit) const {
        if(cells.empty()) return;
        float r=range+24;
        visit(p.x-r,p.z-r,p.x+r,p.z+r,[&](const Landmark& item){
            if(item.solid()) emit(item.bounds);
        },false);
    }
    template<class F> void nearby(Vec p,F emit) const {
        // Every solid footprint is narrower than 48 m.
        visit(p.x-26,p.z-26,p.x+26,p.z+26,[&](const Landmark& item){
            if(item.solid()) emit(item.bounds);
        });
    }
};
}
