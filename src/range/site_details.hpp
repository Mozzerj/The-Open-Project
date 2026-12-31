// World surveys share these static fixtures with Landscape and the solid scenery
// index. Coordinates arrive in survey metres and are rebased once by Meridia.
#pragma once
#include "landmarks.hpp"
#include <istream>
#include <stdexcept>
#include <string>

namespace top::range::island {
struct SiteDetails {
    struct Marking { Vec a,b; float width; unsigned colour; };
    struct Beacon { Vec base; float height; unsigned colour; };
    struct Parking { Vec centre; float heading,radius; };
    std::vector<Marking> markings;
    std::vector<Beacon> beacons;
    std::map<std::string,Parking> parking;
    std::vector<Landmark> boxes;

    void read(const std::string& type,std::istream& row,int half) {
        auto require=[&](bool valid){
            if(!valid) throw std::runtime_error("Invalid world "+type);
        };
        if(markings.size()+beacons.size()+parking.size()+boxes.size()>=16384)
            throw std::runtime_error("Too many site fixtures");
        auto inside=[&](Vec p,float w=0,float d=0){
            return std::abs(p.x)+w<=half && std::abs(p.z)+d<=half;
        };
        std::string extra;
        if(type=="marking") {
            Marking m{};
            require((row>>m.a.x>>m.a.z>>m.b.x>>m.b.z>>m.width>>m.colour) &&
                    m.width>=.05f && m.width<=12 && m.colour<=0xffffff && !(row>>extra));
            float length=std::hypot(m.b.x-m.a.x,m.b.z-m.a.z);
            require(length>=.05f && length<=128 && inside(m.a) && inside(m.b));
            markings.push_back(m);
        } else if(type=="beacon") {
            Beacon b{};
            require((row>>b.base.x>>b.base.z>>b.height>>b.colour) && inside(b.base) &&
                    b.height>=.1f && b.height<=8 && b.colour<=0xffffff && !(row>>extra));
            beacons.push_back(b);
        } else if(type=="parking") {
            Parking p{};
            std::string id;
            require((row>>id>>p.centre.x>>p.centre.z>>p.heading>>p.radius) &&
                    id.size()<=96 && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==std::string::npos &&
                    std::abs(p.heading)<=360 && p.radius>=.5f && p.radius<=100 &&
                    inside(p.centre,p.radius,p.radius) && !(row>>extra));
            require(parking.emplace(id,p).second);
        } else {
            Vec p{};
            float w,d,h;
            unsigned colour;
            require(type=="site_box" && (row>>p.x>>p.z>>w>>d>>h>>colour) &&
                    w>=.25f && w<=46 && d>=.25f && d<=46 && h>=.25f && h<=32 &&
                    inside(p,w/2,d/2) && colour<=0xffffff && !(row>>extra));
            boxes.push_back({{p-Vec{w/2,0,d/2},p+Vec{w/2,h,d/2}},Form::container,colour});
        }
    }

    template<class Height>
    void place(Vec origin,Landmarks& index,Height node) {
        for(auto& m:markings) {m.a=m.a-origin; m.b=m.b-origin;}
        for(auto& b:beacons) b.base=b.base-origin;
        for(auto& [id,p]:parking) p.centre=p.centre-origin;
        for(auto& box:boxes) {
            // Enclose the full two-metre ground lattice under the foundation.
            // A sloping site mustn't leave a visible or physical gap at one end.
            auto& a=box.bounds.lo;
            auto& b=box.bounds.hi;
            a=a-origin;
            b=b-origin;
            float low=1e9f,high=-1e9f;
            int endX=2*int(std::ceil(b.x/2)),endZ=2*int(std::ceil(b.z/2));
            for(int z=2*int(std::floor(a.z/2));z<=endZ;z+=2)
                for(int x=2*int(std::floor(a.x/2));x<=endX;x+=2) {
                    float y=node(x,z);
                    low=std::min(y,low);
                    high=std::max(y,high);
                }
            a.y=low-.15f;
            b.y+=high;
            index.add(box);
        }
    }
};
}
