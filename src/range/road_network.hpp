// World 2 readers index baked spans once. Terrain and contact samples share
// this cross-section so road width and height never depend on camera detail.
#pragma once
#include <algorithm>
#include <cmath>
#include <istream>
#include <string>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace top::range {
struct RoadNetwork {
    struct Section {
        float width,shoulder,crown,blend,ditch,drain;
        int centre,edge,bank;
    };
    struct Span {int section; float x,z,y,dx,dz,rise,inv;};
    struct Sample {
        float height{},weight{},drain{};
        int column=-1,span=-1;
    };
    std::vector<Section> sections;
    std::vector<Span> spans;
    std::unordered_map<int,std::vector<int>> buckets;
    static int cell(float x) {return int(std::floor(x/64));}
    static int key(int x,int z) {return z*8192+x;}
    void section(std::istream& row,const auto& columns) {
        Section s{};
        char a,b,c;
        std::string extra;
        if(!(row>>s.width>>s.shoulder>>s.crown>>s.blend>>s.ditch>>s.drain>>a>>b>>c) || row>>extra ||
           sections.size()>=64 || !(s.width>=.4f && s.width<=40 && s.shoulder>=0 && s.shoulder<=10 &&
           s.crown>=0 && s.crown<=.15f && s.blend>=1 && s.blend<=40 && s.ditch>=0 && s.ditch<=2 &&
           s.drain>=0 && s.drain<=1)) throw std::runtime_error("Invalid route section");
        for(char id:{a,b,c}) if(id<'A' || id>'Z' || !columns[id-'A'].defined)
            throw std::runtime_error("Unknown route column");
        s.centre=a-'A'; s.edge=b-'A'; s.bank=c-'A';
        sections.push_back(s);
    }
    void span(std::istream& row,int half) {
        Span p{};
        float x,z,y;
        std::string extra;
        if(!(row>>p.section>>p.x>>p.z>>p.y>>x>>z>>y) || row>>extra ||
           spans.size()>=150000 || unsigned(p.section)>=sections.size() ||
           !(std::max({std::abs(p.x),std::abs(p.z),std::abs(x),std::abs(z)})<=half &&
             std::abs(y)<=10000 && std::abs(p.y)<=10000)) throw std::runtime_error("Invalid route span");
        p.dx=x-p.x; p.dz=z-p.z; p.rise=y-p.y;
        float d=p.dx*p.dx+p.dz*p.dz;
        if(!(d>.001f && d<=128*128)) throw std::runtime_error("Invalid route length");
        p.inv=1/d;
        auto& s=sections[p.section];
        float r=s.width*.5f+s.shoulder+s.blend;
        for(int j=cell(std::min(z,p.z)-r);j<=cell(std::max(z,p.z)+r);++j)
            for(int i=cell(std::min(x,p.x)-r);i<=cell(std::max(x,p.x)+r);++i)
                buckets[key(i,j)].push_back(int(spans.size()));
        spans.push_back(p);
    }
    Sample at(float x,float z) const {
        Sample hit;
        if(buckets.empty() || !(std::abs(x)<=132000 && std::abs(z)<=132000)) return hit;
        auto bucket=buckets.find(key(cell(x),cell(z)));
        if(bucket==buckets.end()) return hit;
        float best=1e8f;
        for(int id:bucket->second) {
            auto& p=spans[id];
            auto& s=sections[p.section];
            float a=x-p.x,b=z-p.z,t=std::clamp((a*p.dx+b*p.dz)*p.inv,0.f,1.f);
            a-=t*p.dx; b-=t*p.dz;
            float distance=std::sqrt(a*a+b*b),edge=distance-.5f*s.width,bank=edge-s.shoulder;
            if(bank>=s.blend || edge>=best) continue;
            best=edge;
            hit.span=id;
            float u=std::max(0.f,bank/s.blend);
            hit.weight=1-u*u*(3-2*u);
            hit.height=p.y+t*p.rise-s.crown*distance;
            hit.column=edge<=0 ? s.centre : bank<=0 ? s.edge : -1;
            hit.drain=bank<=0 ? s.drain : 0;
            if(s.ditch>0 && bank>0 && bank<4) {
                float cut=1-std::abs(bank-2)*.5f;
                hit.height-=cut*s.ditch;
                hit.column=s.bank;
                hit.drain=-cut*s.drain;
            }
        }
        return hit;
    }
};
}
