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
        float snow=1,trunks=-1,young{},regrowth{},strip{};
        float rut{},gauge{},tyre{},verge{},grass{},wave{},tread{},variation{},lipRatio=.26f;
        float snowEdge{},snowFrequency{},slush{},rutSnow=1;
        bool rutCover{},inUse{};
        // Sample in survey metres. Oblique waves spaced across the road
        // give opposite banks distinct profiles without a route-side seam.
        float snowOffset(float x,float z) const {
            if(!snowEdge) return 0;
            float u=x*snowFrequency,v=z*snowFrequency;
            float broad=.55f*std::sin(u+.48f*v)+.45f*std::sin(v-.73f*u);
            float patch=.55f*std::sin(1.13f*x+.67f*z)+.45f*std::sin(1.42f*z-.52f*x);
            return snowEdge*std::clamp(.94f*broad+.68f*patch,-1.f,1.f);
        }
    };
    struct Span {
        int section;
        float x,z,y,dx,dz,rise,inv,drain0{},drain1{};
        // One coefficient per station fades the cross-section into a flat
        // junction. Legacy spans retain their full profile by default.
        float taper0=1,taper1=1;
    };
    struct Sample {
        float height{},weight{},drain{};
        int column=-1,span=-1;
        float distance{},taper=1;
    };
    std::vector<Section> sections;
    std::vector<Span> spans;
    std::unordered_map<int,std::vector<int>> buckets;
    static int cell(float x) {return int(std::floor(x/64));}
    static int key(int x,int z) {return z*8192+x;}
    void section(std::istream& row,const auto& columns) {
        if(sections.size()>=64) throw std::runtime_error("At most 64 route sections. Share compatible road presets.");
        Section s{};
        char a,b,c;
        std::string extra;
        if(!(row>>s.width>>s.shoulder>>s.crown>>s.blend>>s.ditch>>s.drain>>a>>b>>c) || row>>extra ||
           !(s.width>=.4f && s.width<=40 && s.shoulder>=0 && s.shoulder<=10 &&
           s.crown>=0 && s.crown<=.15f && s.blend>=1 && s.blend<=40 && s.ditch>=0 && s.ditch<=2 &&
           s.drain>=0 && s.drain<=1)) throw std::runtime_error("Invalid route section");
        for(char id:{a,b,c}) if(id<'A' || id>'Z' || !columns[id-'A'].defined)
            throw std::runtime_error("Unknown route column");
        s.centre=a-'A'; s.edge=b-'A'; s.bank=c-'A';
        sections.push_back(s);
    }
    bool hasMargins{};
    void margin(std::istream& row) {
        if(sections.empty()) throw std::runtime_error("Missing section for forest margin");
        auto& s=sections.back();
        if(s.inUse) throw std::runtime_error("Place route_margin before the first span of its section");
        std::string extra;
        if(s.trunks>=0 || !(row>>s.trunks>>s.young>>s.regrowth>>s.strip>>s.snow) ||
           !(s.snow>=0 && s.snow<=1 && s.trunks>=s.young && s.trunks<=s.blend+s.shoulder && s.young>=.25f &&
             s.regrowth>=0 && s.regrowth<=1 && s.strip>=0 && s.strip<=s.blend+s.shoulder))
            throw std::runtime_error("Invalid route forest margin");
        row>>std::ws;
        if(row.peek()=='r') {
            std::string mode;
            if(!(row>>mode>>s.rutSnow) || mode!="ruts" || s.snow!=1 ||
               !(s.rutSnow>=0 && s.rutSnow<=1) || row>>extra)
                throw std::runtime_error("Invalid rut snow retention");
            s.rutCover=true;
        } else if(!row.eof()) {
            float wave;
            if(!(row>>s.snowEdge>>wave>>s.slush) || row>>extra ||
               !(s.snowEdge>=0 && s.snowEdge<=std::min(4.f,s.width*.5f) &&
                 wave>=5 && wave<=40 && s.slush>=0 && s.slush<=1))
                throw std::runtime_error("Invalid route snow edge");
            s.snowFrequency=6.2831853f/wave;
        }
        hasMargins=true;
    }
    bool worn{};
    void wear(std::istream& row) {
        if(sections.empty()) throw std::runtime_error("Missing route section for wear");
        auto& s=sections.back();
        if(s.inUse) throw std::runtime_error("Place route_wear before the first span of its section");
        std::string extra;
        if(s.rut || !(row>>s.rut>>s.gauge>>s.tyre>>s.verge>>s.grass))
            throw std::runtime_error("Invalid route wear");
        row>>std::ws;
        if(!row.eof()) {
            if(!(row>>s.wave) || !(s.wave>=1 && s.wave<=100)) throw std::runtime_error("Invalid bank wavelength");
            row>>std::ws;
            if(!row.eof() && (!(row>>s.tread) || !(s.tread>=0 && s.tread<=.03f)))
                throw std::runtime_error("Invalid tread relief");
            row>>std::ws;
            if(!row.eof() && (!(row>>s.variation) || !(s.variation>=0 && s.variation<=1)))
                throw std::runtime_error("Invalid rut variation");
            row>>std::ws;
            if(!row.eof() && (!(row>>s.lipRatio) || !(s.lipRatio>=0 && s.lipRatio<=.6f) || row>>extra))
                throw std::runtime_error("Invalid rut lip ratio");
        }
        if(!(s.rut>0 && s.rut<=.25f && s.tyre>=.1f && s.tyre<=2 && s.gauge>s.tyre &&
             s.gauge+s.tyre<s.width && s.verge>=0 && s.verge<=1 && s.grass>=0 && s.grass<=1))
            throw std::runtime_error("Invalid route wear");
        worn=true;
    }
    void span(std::istream& row,int half) {
        if(spans.size()>=150000) throw std::runtime_error("At most 150000 route spans per survey");
        Span p{};
        float x,z,y;
        std::string extra;
        if(!(row>>p.section>>p.x>>p.z>>p.y>>x>>z>>y) ||
           unsigned(p.section)>=sections.size() ||
           !(std::max({std::abs(p.x),std::abs(p.z),std::abs(x),std::abs(z)})<=half &&
             std::abs(y)<=10000 && std::abs(p.y)<=10000)) throw std::runtime_error("Invalid route span");
        p.dx=x-p.x; p.dz=z-p.z; p.rise=y-p.y;
        float d=p.dx*p.dx+p.dz*p.dz;
        if(!(d>.001f && d<=128*128)) throw std::runtime_error("Route span is too short or longer than 128 m");
        p.inv=1/d;
        auto& s=sections[p.section];
        if(s.rutCover && !s.rut) throw std::runtime_error("Rut snow retention requires route_wear");
        p.drain0=p.drain1=s.drain;
        if(s.variation && (!(row>>p.drain0>>p.drain1) ||
            !(p.drain0>=0 && p.drain0<=1 && p.drain1>=0 && p.drain1<=1)))
            throw std::runtime_error("Invalid road station drainage");
        if((row>>extra) && (extra!="taper" || !(row>>p.taper0>>p.taper1) || row>>extra ||
               !(p.taper0>=0 && p.taper0<=1 && p.taper1>=0 && p.taper1<=1)))
            throw std::runtime_error("Expected taper followed by two factors in [0,1]");
        s.inUse=true;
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
        float best=1e8f,station=0;
        for(int id:bucket->second) {
            auto& p=spans[id];
            auto& s=sections[p.section];
            float a=x-p.x,b=z-p.z,t=std::clamp((a*p.dx+b*p.dz)*p.inv,0.f,1.f);
            a-=t*p.dx; b-=t*p.dz;
            float distance=std::sqrt(a*a+b*b),edge=distance-.5f*s.width,bank=edge-s.shoulder;
            if(bank>=s.blend || edge>=best) continue;
            best=edge;
            station=t;
            hit.span=id;
            hit.distance=distance;
        }
        // Several segments overlap at bends and junctions. Evaluate the
        // detailed profile and drainage only once for the winning segment.
        if(hit.span<0) return hit;
        const auto& p=spans[hit.span];
        const auto& s=sections[p.section];
        float bank=best-s.shoulder,u=std::max(0.f,bank/s.blend);
        hit.weight=1-u*u*(3-2*u);
        hit.taper=std::lerp(p.taper0,p.taper1,station);
        hit.height=p.y+station*p.rise-s.crown*hit.distance*hit.taper;
        if(s.verge && bank>0 && hit.taper>0) {
            float rough=s.wave>0 ?
                .78f+.36f*std::sin((x+.34f*z)*(6.283185f/s.wave))+.25f*std::sin(z*1.7f-x*.23f) :
                .72f+.21f*std::sin(x*.77f+z*.44f)+.23f*std::sin(z*1.7f-x*.23f);
            hit.height+=s.verge*rough*4*u*(1-u)*hit.taper;
        }
        hit.column=best<=0 ? s.centre : bank<=0 ? s.edge : -1;
        hit.drain=bank<=0 ? (s.variation ? std::lerp(p.drain0,p.drain1,station) : s.drain) : 0;
        if(s.ditch>0 && bank>0 && bank<4 && hit.taper>0) {
            float cut=(1-std::abs(bank-2)*.5f)*hit.taper;
            hit.height-=cut*s.ditch;
            hit.column=s.bank;
            hit.drain=-cut*s.drain;
        }
        return hit;
    }
    // World coordinates keep the grooves continuous across span and page ends.
    // Positive values cut the base. Negative values form displaced shoulders.
    float cut(float x,float z) const {
        if(!worn) return 0;
        return cut(at(x,z),x,z);
    }
    float cut(const Sample& hit,float x,float z) const {
        if(hit.span<0) return 0;
        auto& s=sections[spans[hit.span].section];
        if(!s.rut || !hit.taper || hit.distance>=s.width*.5f) return 0;
        float drift=.09f*std::sin(x*.62f+z*.47f)+.035f*std::sin(z*2.1f-x);
        float d=std::abs(hit.distance-s.gauge*.5f-drift)/s.tyre;
        // Break up sustained wear without changing the route alignment.
        // The two tyres sample different phases of the same continuous bed.
        float wear=1;
        if(s.variation && d<1.6f) {
            float patch=.5f+.31f*std::sin(.67f*x+.38f*z)+.19f*std::sin(1.7f*z-1.1f*x);
            wear=1-s.variation*patch;
            d*=1+s.variation*(patch-.45f)*.65f;
        }
        float track=std::max(0.f,1-2.25f*d*d);
        float lip=std::max(0.f,1-3*std::abs(d-.81f));
        float pressure=.76f+.18f*std::sin(x*.31f-z*.54f)+.12f*std::sin(z*2.6f+x*1.7f);
        float depth=s.rut*(track*pressure-s.lipRatio*lip);
        // Continuous across survey spans. Taper the broken ridges to the
        // rut edges so authored relief never changes a neighbouring road.
        if(s.tread && track>0)
            depth+=s.tread*track*(.6f*std::sin(x*12+z*15)+.4f*std::sin(z*8-x*5));
        return wear*depth*std::min(1.f,(s.width*.5f-hit.distance)*4)*hit.taper;
    }
};
}
