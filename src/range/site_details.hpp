// World surveys share these static fixtures with Landscape and the solid scenery
// index. Building, yard and fence specifications stay in survey metres so
// foundations and vegetation can read them before local solids are built.
#pragma once
#include "landmarks.hpp"
#include <array>
#include <istream>
#include <stdexcept>
#include <string>

namespace top::range::island {
struct SiteDetails {
    struct Marking { Vec a,b; float width; unsigned colour; };
    struct Beacon { Vec base; float height; unsigned colour; };
    struct Parking { Vec centre; float heading,radius; };
    struct Finish { float repeat,tint,material; };
    struct Home {
        std::string id;
        Vec centre; // Y is the surveyed floor level, before subtracting the map datum.
        float width,depth,height,door,doorHeight,wall;
        int turn; // Clockwise quarter-turns from a north-facing entrance.
        bool windows;
        unsigned colour,roof;
        enum Role { Wall, Trim, Roof, Roles };
        std::array<std::uint16_t,Roles> finishes{};
        Vec extent() const {
            return turn%2 ? Vec{depth,height,width} : Vec{width,height,depth};
        }
        Vec rotate(Vec v) const {
            if(turn==1) return {-v.z,v.y,v.x};
            if(turn==2) return {-v.x,v.y,-v.z};
            if(turn==3) return {v.z,v.y,-v.x};
            return v;
        }
        Vec entrance() const {return centre+rotate({0,0,(wall-depth)*.5f});}

        // Use one set of bounds for drawing, sight, movement and Jolt. The
        // levelled ground is the floor, with no duplicate slab at the entrance.
        void build(Vec datum,std::vector<Landmark>& out,std::size_t index) const {
            Vec at=centre-datum;
            float x=width*.5f,z=depth*.5f;
            unsigned paint[]{colour,0xbfbfbf+((colour&0xfcfcfc)>>2),roof};
            auto solid=[&](Vec lo,Vec hi,Role role){
                auto a=at+rotate(lo),b=at+rotate(hi);
                Box box{{std::min(a.x,b.x),a.y,std::min(a.z,b.z)},
                        {std::max(a.x,b.x),b.y,std::max(a.z,b.z)}};
                // The survey caps all fixtures at 16,384. A 1-based key
                // locates the shell on either landscape path without pointers.
                auto key=finishes[role] ? index*Roles+role+1 : 0;
                out.emplace_back(box,Form::container,paint[role],std::uint16_t(key));
            };
            // Split the panel itself for pale jambs and sills. Nothing is
            // overlaid on a wall or placed across a window opening.
            auto face=[&](bool side,float edge,float half,bool front) {
                auto panel=[&](float l,float r,float bottom,float top,Role role=Wall){
                    if(side) solid({edge,bottom,l},{edge+wall,top,r},role);
                    else solid({l,bottom,edge},{r,top,edge+wall},role);
                };
                if(!front && !windows) {
                    panel(-half,half,-.15f,height);
                    return;
                }
                float gap=front ? door*.5f : std::min(1.1f,half*.4f);
                float jamb=front ? .12f : 0;
                panel(-half,-gap-jamb,-.15f,height);
                panel(gap+jamb,half,-.15f,height);
                if(front) {
                    panel(-gap-jamb,-gap,-.15f,height,Trim);
                    panel(gap,gap+jamb,-.15f,height,Trim);
                    panel(-gap,gap,doorHeight,doorHeight+.12f,Trim);
                    panel(-gap,gap,doorHeight+.12f,height);
                } else {
                    panel(-gap,gap,-.15f,.9f);
                    panel(-gap,gap,.9f,1.f,Trim);
                    panel(-gap,gap,2.1f,height);
                }
            };
            face(false,-z,x,true);
            face(false,z-wall,x,false);
            face(true,-x,z-wall,false);
            face(true,x-wall,z-wall,false);
            // The ridge runs along the longer axis. Shallow stepped courses
            // give it a pitched silhouette and exactly matching roof contacts.
            constexpr int courses=7;
            float rise=std::min(2.4f,.4f*std::min(x,z));
            for(int i=0;i<courses;++i) {
                float scale=1-float(i)/courses;
                float u=x<z ? x*scale : x,v=x<z ? z : z*scale;
                solid({-u,height+rise*i/courses,-v},{u,height+rise*(i+1)/courses,v},Roof);
            }
        }
    };
    struct Fence { Vec a,b; float height; unsigned colour; };
    struct Yard { Vec centre; float width,depth; };
    std::vector<Marking> markings;
    std::vector<Beacon> beacons;
    std::map<std::string,Parking> parking;
    std::vector<Landmark> boxes;
    std::vector<Home> homes;
    std::vector<Finish> finishes;
    Vec datum{};
    std::map<std::string,std::size_t> homeById;
    std::vector<Fence> fences;
    std::vector<Yard> yards;

    void read(const std::string& type,std::istream& row,int half) {
        auto require=[&](bool valid){
            if(!valid) throw std::runtime_error("Invalid world "+type);
        };
        if(markings.size()+beacons.size()+parking.size()+boxes.size()+
           homes.size()+finishes.size()+fences.size()+yards.size()>=16384)
            throw std::runtime_error("Too many site fixtures");
        auto inside=[&](Vec p,float w=0,float d=0){
            return std::abs(p.x)+w<=half && std::abs(p.z)+d<=half;
        };
        auto rgb24=[&](unsigned& colour){
            int value{};
            if(!(row>>value) || value<0 || value>0xffffff) return false;
            colour=unsigned(value);
            return true;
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
        } else if(type=="site_finish") {
            int layer{},detail{};
            float repeat{},roughness{};
            unsigned tint{};
            require((row>>layer>>detail>>repeat) && rgb24(tint) && (row>>roughness) && !(row>>extra)
                && layer>=0 && layer<8 && detail>=0 && detail<=8 && repeat>=.05f && repeat<=64
                && roughness>=0 && roughness<=1);
            // Exact 15-bit payload for the static material path in shaders.hpp.
            int code=layer | (detail<<3) | (int(roughness*255+.5f)<<7);
            finishes.push_back({repeat,float(tint),2.5f+float(code)/65536.f});
        } else if(type=="site_home") {
            Home h{};
            require((row>>h.id>>h.centre.x>>h.centre.z>>h.centre.y>>h.width>>h.depth>>h.height
                        >>h.door>>h.doorHeight>>h.wall>>h.turn>>h.windows) &&
                    rgb24(h.colour) && rgb24(h.roof));
            if(!(row>>std::ws).eof()) {
                for(auto& f:h.finishes) {
                    int ref{};
                    require((row>>ref) && ref>=0 && std::size_t(ref)<=finishes.size());
                    f=std::uint16_t(ref);
                }
                require(!(row>>extra));
            }
            auto size=h.extent();
            require(h.id.size()<=128 && h.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.-")==std::string::npos &&
                    inside(h.centre,size.x/2,size.z/2) && std::abs(h.centre.y)<=10000 &&
                    h.width>=5 && h.width<=30 && h.depth>=5 && h.depth<=30 && h.height>=2.6f && h.height<=6 &&
                    h.door>=2 && h.door<=5 && h.door<=h.width-2+.000001f &&
                    h.doorHeight>=2.1f && h.doorHeight<=h.height-.3f+.000001f &&
                    h.wall>=.15f && h.wall<=.5f && h.turn>=0 && h.turn<=3);
            if(!homeById.emplace(h.id,homes.size()).second)
                throw std::runtime_error("Duplicate site_home "+h.id);
            homes.push_back(std::move(h));
        } else if(type=="site_fence") {
            Fence f{};
            require((row>>f.a.x>>f.a.z>>f.b.x>>f.b.z>>f.height) && rgb24(f.colour) && !(row>>extra));
            float dx=std::abs(f.b.x-f.a.x),dz=std::abs(f.b.z-f.a.z);
            require(inside(f.a) && inside(f.b) && (dx==0 || dz==0) && dx+dz>=.5f && dx+dz<=40 &&
                    f.height>=.5f && f.height<=2.5f);
            fences.push_back(f);
        } else if(type=="site_yard") {
            Yard y{};
            require((row>>y.centre.x>>y.centre.z>>y.width>>y.depth) && !(row>>extra) &&
                    y.width>=4 && y.width<=120 && y.depth>=4 && y.depth<=120 &&
                    inside(y.centre,y.width/2,y.depth/2));
            yards.push_back(y);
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
    void place(Vec origin,Landmarks& index,Height node,float roadLevel=0) {
        for(auto& m:markings) {m.a=m.a-origin; m.b=m.b-origin;}
        for(auto& b:beacons) b.base=b.base-origin;
        for(auto& [id,p]:parking) p.centre=p.centre-origin;
        // The same ground fit used by site boxes also seats short, solid
        // fence panels on slopes. Never close a gap between authored spans.
        boxes.reserve(boxes.size()+28*homes.size()+3*fences.size());
        for(auto& fence:fences) {
            Vec lo{std::min(fence.a.x,fence.b.x),0,std::min(fence.a.z,fence.b.z)};
            Vec hi{std::max(fence.a.x,fence.b.x),0,std::max(fence.a.z,fence.b.z)};
            Vec run=hi-lo,side=run.x>0 ? Vec{0,0,.08f} : Vec{.08f,0,0};
            int panels=int(std::ceil((run.x+run.z)/4));
            for(int i=0;i<panels;++i) {
                Vec a=lo+run*(float(i)/panels)-side;
                Vec b=lo+run*(float(i+1)/panels)+side;
                b.y=fence.height;
                boxes.push_back({{a,b},Form::container,fence.colour});
            }
        }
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
        }
        datum={origin.x,roadLevel,origin.z};
        for(std::size_t i=0;i<homes.size();++i) homes[i].build(datum,boxes,i);
        for(auto& box:boxes) index.add(box);
    }
};
}
