// M06 checks headless LAN grants and contacts using packaged missions.
// The optional reference build runs the same timed loop against M05 headers.
#include "../../src/range/replica_history.hpp"
#include "../../src/range/content.hpp"
#include "../../src/range/prediction.hpp"
#include <chrono>
#include <iostream>
using namespace top::range;
#ifndef TOP_M06_REFERENCE
// A second unsealed copy is the old ordered scan. Rebuild after editing
// the final partial batch to catch stale bounds and equal-distance changes.
void staticChecks(const Sight& scene) {
    Sight flat;
    for(int n=0;n<2048;++n) {
        float x=float(n%64)-32,z=float(n/64);
        flat.triangle({x,0,z},{x+1,0,z},{x,2,z},Surface::panel);
    }
    auto indexed=flat;
    indexed.seal();
    if(!indexed.indexBytes()) throw std::runtime_error("missing hierarchy");
    for(int i=0;i<4096;++i) {
        Vec p{float(i%128)*.5f-32,float(i%9)*.25f,float(i%41)-5};
        Vec d{float(i%3-1),0,1};
        d=d*(1/infantry::length(d));
        Surface a{},b{};
        if(flat.trace(p,d,100,0,&a)!=indexed.trace(p,d,100,0,&b) || a!=b)
            throw std::runtime_error("triangle mismatch");
    }
    indexed.triangle({0,0,0},{1,0,0},{0,2,0},Surface::steel);
    for(int i=0;i<2;++i) {
        Surface type{};
        if(indexed.trace({0,0,-1},{0,0,1},1,1,&type)!=1 || type!=Surface::steel)
            throw std::runtime_error("endpoint or tie mismatch");
        indexed.seal();
    }
    std::cerr<<"vertices="<<scene.vertexCount()<<" index bytes="<<scene.indexBytes()<<'\n';
}
// A direct section traversal bypasses all published envelopes. Check every
// selected component, including host exclusion, against the fast path.
void bodyChecks(infantry::BodyView view) {
    for(auto& target:view.bodies) {
        Vec p=target.joints.chest.o;
        for(Vec d:{Vec{0,0,1},Vec{1,0,0},Vec{0,-1,0}}) for(int ignore:{0,target.host}) {
            auto origin=p-d*4;
            auto hit=view.trace(origin,d,10,0,ignore);
            infantry::Contact ref;
            float limit=10;
            for(auto& body:view.bodies) if(!ignore || body.host!=ignore)
                body.trace(origin,d,0,limit,ref);
            if(ref.distance!=hit.distance || ref.target!=hit.target || ref.part!=hit.part ||
               ref.region!=hit.region || ref.side!=hit.side) throw std::runtime_error("body contact changed");
        }
    }
}
#endif
int main(int argc,char** argv) {
    const char* mission=argc>1?argv[1]:"core.grid";
    data::Library l("assets/package.json",argc>2?argv[2]:"Mods",false,{},mission);
    auto& m=l.missions.at(mission); m.install();
    Scene scene(m.layout,false); m.prepare(scene);
#ifndef TOP_M06_REFERENCE
    staticChecks(scene.collision);
#endif
    RangeState s(nullptr,scene.world.casualty);s.initialise(scene.world);
#ifndef TOP_M06_REFERENCE
    bodyChecks(s.actors.view());
#endif
    auto id=m.slots.front();
    auto& person=s.participants[id];
    person.connected=true;
    int host=s.actors.get(id).host;
    lan::Candidates candidates;
    candidates.prepare(s,scene.world);
    lan::Audience a;lan::StaticRays rays;
    lan::Packet img,delta;
    lan::ReplicaHistory h;
    auto gather=[&](){
        a.gather(s,scene.world,scene.collision,id,m.visibility,{},&candidates,&rays);
        img.words.clear();
        img.snapshot(s,scene.world,id,person,&a);
    };
    gather(); h.remember(1,img);h.acknowledge(1);
    lan::Packet stock; stock.stock(s.inventory,host,&a);
    // Compare complete grants and bytes outside timed loops.
    lan::Audience full;
    lan::Packet reference;
    auto original=s.actors.motion(host);
    for(int i=0;i<10;i++) for(int k=0;k<2;k++){
        bool moving=(i+k)%2;
        double prep=0,filter=0,pack=0,move=0;
        for(int n=0;n<51;n++){
            auto motion=original;
            if(moving)motion.feet.x+=.002f*n;
            auto start=std::chrono::steady_clock::now();
            s.actors.relocate(host,motion,scene.world);
            using C=std::chrono::steady_clock;
            auto t=C::now();
            candidates.prepare(s,scene.world);
            auto u=C::now();
            a.gather(s,scene.world,scene.collision,id,m.visibility,{},&candidates,&rays);
            auto v=C::now();
            img.words.clear();
            img.snapshot(s,scene.world,id,person,&a);
            delta.words.clear();h.encode(delta,img);
            auto w=C::now();
            if(!n || n==50) {
                full.gather(s,scene.world,scene.collision,id,m.visibility);
                reference.words.clear();
                reference.snapshot(s,scene.world,id,person,&full);
                if(!a.sameGrants(full) || reference.words!=img.words) throw std::runtime_error("visibility changed");
            }
            if(!n)continue;
            move+=std::chrono::duration<double,std::micro>(t-start).count();
            prep+=std::chrono::duration<double,std::micro>(u-t).count();
            filter+=std::chrono::duration<double,std::micro>(v-u).count();
            pack+=std::chrono::duration<double,std::micro>(w-v).count();
        }
        std::cout<<s.actors.size()<<" "<<moving<<" "<<prep/50<<" "<<filter/50<<" "<<pack/50<<" "<<move/50<<std::endl;
    }
}
