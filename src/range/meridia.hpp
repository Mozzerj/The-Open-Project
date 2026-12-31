// Scene loading, terrain workers and the survey sample the same immutable world lattice.
// Regional maps use the survey and habitat layers. koivu.hpp supplies legacy fixture heights only.
#pragma once
#include "koivu.hpp"
#include "population.hpp"
#include "site_ground.hpp"

namespace top::range::island {
// Embed the local road datum in the survey. This samples an immutable
// base lattice only. Mission soil edits stay with the live simulation.
inline const std::vector<Landmark>& regionalSolids(int,int);
struct Meridia {
    Plan plan;
    SiteGround sites{plan.fixtures};
    float roadLevel=survey(plan,float(plan.origin.x),float(plan.origin.z)).land.metres;
    Landmarks landmarks=populate(*this);
    Meridia() {
        if(assets().regional) landmarks.stream=regionalSolids;
        auto fit=[&](const auto& wall) {
            if(assets().regional || !plan.ground.pagedBed) throw std::runtime_error("Cliff requires plain bedrock");
            wall->fit(plan.origin.x,plan.origin.z,[&](int x,int z){
                return elevation(x+plan.origin.x,z+plan.origin.z)-roadLevel;
            });
        };
        auto& bed=plan.ground;
        if(bed.cliff) fit(bed.cliff);
        for(auto& [key,w]:bed.faces) {
            fit(w);
            auto& c=bed.cliff;
            if(w->x%2 || w->z%2 || key!=SoilMap::faceKey(w->x,w->z) ||
               key!=SoilMap::faceKey(w->x+w->width()-1,w->z+w->depth()-1) ||
               (c && (c->x-w->x<32 && w->x-c->x<32 && w->z<c->z+c->length+32 && c->z<w->z+32)))
                throw std::runtime_error("Fault page overlaps another cut or crosses a page boundary");
        }
        if(plan.ground.rocks) plan.ground.rocks->finish({float(plan.origin.x),roadLevel,float(plan.origin.z)});
        plan.fixtures.place({float(plan.origin.x),0,float(plan.origin.z)},landmarks,[&](int x,int z){
            return elevation(x+plan.origin.x,z+plan.origin.z)-roadLevel-bed.initialWear(x,z);
        },roadLevel);
    }
    // Negative offsets describe peat hollows. Surface water can occupy
    // these without modifying the permanent bed or any saved tyre marks.
    float peat(int x,int z,SoilMap::Blend w,float wet) const {
        auto& mask=plan.ground.habitats;
        float depth=w.sample([&](int k){return assets().habitats[mask[k]].hummock;});
        if(depth<=0 || wet<=0) return 0;
        float spacing=w.sample([&](int k){return assets().habitats[mask[k]].spacing;});
        float u=x/spacing,v=z/spacing;
        float ridge=std::sin(4.8f*u+std::sin(v*2.4f)+std::cos(u*.6f));
        float hollow=std::cos(3.1f*v+.82f*std::sin(u*2));
        float drain=std::max(0.f,1-3*std::abs(std::sin(.8f*u+.28f*v+.63f*hollow)));
        return depth*wet*(.57f*ridge+.43f*hollow-.68f*drain);
    }
    float terrainNode(int x,int z) const {
        float h=survey(plan,float(x),float(z)).land.metres;
        auto& ground=plan.ground;
        if(!ground.side) return h;
        if(!assets().regional) return h+ground.erosionAt(x,z);
        auto site=ground.site(x,z);
        float water=ground.level(x,z);
        if(h<water-1.8f) return h;
        auto weights=ground.blend(x,z);
        auto relief=weights.sample([&](int i){return assets().habitats[ground.habitats[i]].relief;});
        float exposure=(1-ground.routes.at(x,z).weight)*saturate((h-water+1.8f)/1.8f);
        // Fixed world-space taps keep local undulations identical on both
        // sides of every streaming edge. Never disturb surveyed road grades.
        auto tap=[&](int i,int j){return float(scatter(unsigned(i)^scatter(unsigned(j)^assets().seed))>>8)/8388608.f-1;};
        int i=int(std::floor(x/8.f)),j=int(std::floor(z/8.f));
        float a=(x-8*i)/8.f,b=(z-8*j)/8.f;
        float broad=std::lerp(std::lerp(tap(i,j),tap(i+1,j),a),std::lerp(tap(i,j+1),tap(i+1,j+1),a),b);
        // Vary the actual bank silhouette, including the shallow bed.
        float beach=saturate(1-site.bank/30)*saturate(1-std::abs(h-water)/2);
        // Short ridges between the broad hummocks. Shared by walking,
        // suspension, stand roots and every level of the terrain mesh.
        float micro=weights.sample([&](int k){return assets().habitats[ground.habitats[k]].microRelief;});
        float ridge=micro*(tap(x+2,z)*.52f+tap(x,z+2)*.48f);
        // Fine drainage follows local relief and the baked wetness field.
        // No per-frame erosion solve or separate collision approximation.
        if(site.wet>0) {
            float channel=weights.sample([&](int k){return assets().habitats[ground.habitats[k]].channel;});
            float cut=std::max(0.f,1-std::abs(3*broad+.18f*tap(x,z)));
            ridge-=channel*site.wet*cut*cut;
        }
        return h+exposure*(ground.erosionAt(x,z)+ridge+relief*(broad*(1+beach)+.22f*tap(x,z))+peat(x,z,weights,site.wet));
    }
    float elevation(int x,int z) const {
        int u=x-plan.origin.x,v=z-plan.origin.z;
        if(assets().regional || !plan.forestry) return sites.grade(x,z,terrainNode(x,z));
        int outside=std::max(std::abs(u),std::abs(v))-koivu::radius;
        if(outside<=0) return roadLevel+koivu::node(u,v);
        float base=terrainNode(x,z);
        if(outside>=edge) return base;
        float f=float(outside)/edge;
        float local=roadLevel+koivu::node(u,v);
        return local+(base-local)*f*f*(3-2*f);
    }
};
// Session assets are frozen before scene construction. Workers share read-only data.
inline const Meridia& activeMap() {
    if(installed && installed->survey) return *installed->survey;
    static const Meridia map=[]{
        Meridia value;
        if(assets().surveyRevision && assets().surveyRevision!=value.plan.revision)
            throw std::runtime_error("Map changed during load");
        return value;
    }();
    return map;
}
inline float localNode(int x,int z) {
    auto& map=activeMap();
    if(!assets().regional && map.plan.forestry && std::max(std::abs(x),std::abs(z))<=koivu::radius) return koivu::node(x,z);
    return map.elevation(x+map.plan.origin.x,z+map.plan.origin.z)-map.roadLevel;
}
inline Terrain surface() {
    auto& p=activeMap().plan;
    return Terrain{localNode,float(p.half-2),nullptr,p.origin.x,p.origin.z,true,&activeMap().landmarks,installed,&p.ground};
}
// The native benchmark and headless route checks sample the identical path.
// Altitude follows terrain or sea level, whichever is higher.
inline Player flightView(const Flight& route,int frame) {
    auto& map=activeMap();
    float t=float(frame)/(route.frames-1);
    auto x=std::lerp(float(route.from.x),float(route.to.x),t)-map.plan.origin.x;
    auto z=std::lerp(float(route.from.z),float(route.to.z),t)-map.plan.origin.z;
    Player p{};
    p.armed=false;
    p.eye=0;
    p.feet={x,std::max(-map.roadLevel,surface().ground(x,z))+route.altitude,z};
    p.yaw=std::atan2(float(route.to.x-route.from.x),float(route.from.z-route.to.z));
    p.pitch=-.37f;
    return p;
}
// Traverse every regional page, or the area beyond a legacy fixture.
// Height is linear between crossings, so solve the first intersection exactly.
inline float ray(Vec eye,Vec dir,float limit,float start) {
    auto terrain=surface();
    auto local=[](Vec p){return !assets().regional && activeMap().plan.forestry && std::max(std::abs(p.x),std::abs(p.z))<=koivu::radius;};

    // Bound each broad-phase query even on very long oblique sight lines.
    float hit=-1;
    auto& cliff=terrain.surveyBed->cliff;
    if(cliff) {
        hit=cliff->ray(eye,dir,start,limit);
        if(hit>=0) limit=hit;
    }
    if(auto* rocks=terrain.surveyBed->rocks.get()) {
        for(float t=start;t<limit;t+=128) {
            Vec p=eye+dir*t,q=eye+dir*std::min(limit,t+128);
            rocks->visit(std::min(p.x,q.x)-24,std::min(p.z,q.z)-24,
                         std::max(p.x,q.x)+24,std::max(p.z,q.z)+24,[&](const RockBlock& b){
                float first=start,last=limit;
                if(b.clip(rocks->shapes[b.shape],eye,dir,first,last)) hit=limit=first;
            });
        }
    }
    if(terrain.landmarks && (terrain.landmarks->stream || !terrain.landmarks->cells.empty()))
        for(float t=start;t<limit;t+=64) {
            Vec p=eye+dir*t,q=eye+dir*std::min(limit,t+64);
            terrain.landmarks->visit(std::min(p.x,q.x)-24,std::min(p.z,q.z)-24,
                                     std::max(p.x,q.x)+24,std::max(p.z,q.z)+24,
              [&](const Landmark& item){
                if(!item.solid()) return;
                float d=boxEntry(item.bounds,eye,dir,limit,start);
                if(d>=0) hit=limit=d;
              });
        }
    if(local(eye) && local(eye+dir*limit)) return hit;
    auto gap=[&](Vec p){return p.y-terrain.ground(p.x,p.z);};
    while(start<limit) {
        Vec p=eye+dir*start;
        float end=limit;
        auto edge=[&](float x,float dx){
            if(std::abs(dx)<1e-7f) return;
            float next=dx>0 ? std::floor(x*.5f+.00001f)+1 : std::ceil(x*.5f-.00001f)-1;
            end=std::min(end,start+(2*next-x)/dx);
        };
        edge(p.x,dir.x); edge(p.z,dir.z); edge(p.x-p.z,dir.x-dir.z);
        if(end<=start) end=std::nextafter(start,limit);
        Vec q=eye+dir*end;
        if(auto w=terrain.surveyBed->wallAt((p.x+q.x)*.5f,(p.z+q.z)*.5f)) {
            if(w->singlePage) {
                float d=w->ray(eye,dir,start,end);
                if(d>=0) return d;
            }
            start=end;
            continue;
        }
        if((!local(p) || !local(q)) && terrain.contains((p.x+q.x)*.5f,(p.z+q.z)*.5f)) {
            float a=gap(p),b=gap(q);
            if(a==0) return start;
            if(a*b<=0) return start+(end-start)*a/(a-b);
        }
        start=end;
    }
    return hit;
}
}
#include "stands.hpp"
