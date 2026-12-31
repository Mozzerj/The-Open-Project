// Meridia applies surveyed floor levels after natural relief. Its render
// workers, physics and mission queries all read this same 2 m lattice.
#pragma once
#include "road_network.hpp"
#include "site_details.hpp"

namespace top::range::island {
class SiteGround {
    struct Area {
        float left,back,right,front,level;
        bool yard;
        float outside(float x,float z) const {
            return std::max(std::max(left-x,x-right),std::max(back-z,z-front));
        }
    };
    static constexpr float apron=1.5f, blend=4.f;
    std::unordered_map<int,std::vector<Area>> cells;
    float left=1e9f,back=1e9f,right=-1e9f,front=-1e9f;

    void add(Area area,float margin) {
        left=std::min(left,area.left-margin);
        back=std::min(back,area.back-margin);
        right=std::max(right,area.right+margin);
        front=std::max(front,area.front+margin);
        for(int j=RoadNetwork::cell(area.back-margin);j<=RoadNetwork::cell(area.front+margin);++j)
            for(int i=RoadNetwork::cell(area.left-margin);i<=RoadNetwork::cell(area.right+margin);++i)
                cells[RoadNetwork::key(i,j)].push_back(area);
    }

    bool overlaps(float x,float z,float radius,bool solid) const {
        if(x+radius<left || x-radius>right || z+radius<back || z-radius>front) return false;
        for(int j=RoadNetwork::cell(z-radius);j<=RoadNetwork::cell(z+radius);++j)
            for(int i=RoadNetwork::cell(x-radius);i<=RoadNetwork::cell(x+radius);++i) {
                auto it=cells.find(RoadNetwork::key(i,j));
                if(it==cells.end()) continue;
                for(const auto& a:it->second)
                    if((solid || !a.yard) && a.outside(x,z)<=radius) return true;
            }
        return false;
    }

public:
    explicit SiteGround(const SiteDetails& sites) {
        for(const auto& home:sites.homes) {
            auto half=home.extent()*.5f;
            // Round outwards. Every vertex of every triangle touching a
            // doorway or interior must be level, even across cell borders.
            Vec lo=home.centre-half,hi=home.centre+half;
            add({2*std::floor((lo.x-apron)*.5f),2*std::floor((lo.z-apron)*.5f),
                 2*std::ceil((hi.x+apron)*.5f),2*std::ceil((hi.z+apron)*.5f),home.centre.y,false},blend);
        }
        for(const auto& yard:sites.yards) {
            auto c=yard.centre;
            float x=yard.width*.5f,z=yard.depth*.5f;
            add({c.x-x,c.z-z,c.x+x,c.z+z,0,true},0);
        }
    }

    // Keep gardens grassy. Only the house and doorway exclude small cover.
    // Solid trees, logs and stones must clear the whole yard, even when their
    // centre belongs to the neighbouring stand.
    bool bare(float x,float z) const {return overlaps(x,z,0,false);}
    bool cleared(float x,float z,float radius) const {return overlaps(x,z,radius,true);}

    float grade(int x,int z,float natural) const {
        if(x<left || x>right || z<back || z>front) return natural;
        auto it=cells.find(RoadNetwork::key(RoadNetwork::cell(x),RoadNetwork::cell(z)));
        if(it==cells.end()) return natural;
        float sum=0,levels=0;
        for(const auto& pad:it->second) {
            if(pad.yard) continue;
            float d=pad.outside(x,z);
            if(d<=0) return pad.level;
            if(d>=blend) continue;
            float t=1-d/blend,w=t*t*(3-2*t);
            sum+=w;
            levels+=w*pad.level;
        }
        // Average overlapping shoulders rather than letting insertion order
        // choose which building controls the ground between two foundations.
        return sum>=1 ? levels/sum : natural*(1-sum)+levels;
    }
};
}
