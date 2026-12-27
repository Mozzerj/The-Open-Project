// Optional Linux microbenchmark for developers comparing Effects::update.
// Use the same source at both revisions. Counts CPU-prepared instance payload,
// not bus traffic, draw time or the cost of constructing the contact stream.
#include "../src/range/scene.hpp"
#include "../src/range/effects.hpp"
#include "../src/range/contacts.hpp"
#include "../src/range/content.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;
template<class Frame> static size_t instances(const Frame& frame) {
    if constexpr(requires { frame.debris; }) return frame.particles.size()+frame.bursts.size()+frame.debris.size();
    else if constexpr(requires { frame.bursts; }) return frame.particles.size()+frame.bursts.size();
    else return frame.particles.size();
}
void run(Surface surface) {
    Effects fx;
    Contacts log;
    size_t bytes=0;
    std::vector<double> us;
    for(int i=0;i<3000;++i) {
        log.tick=i;
        for(int j=0;j<4;++j) log.add({float(j),1,0},surface,0,{0,0,-800});
        auto start=std::chrono::steady_clock::now();
        const auto& frame=fx.update(log.view());
        bytes+=instances(frame)*sizeof(ParticleSprite);
        us.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
    }
    std::sort(us.begin(),us.end());
    std::cout<<(surface==Surface::steel?"steel ":"soil ")<<bytes/us.size()<<" bytes mean, "<<us[1500]<<" median "
             <<us[2850]<<" p95 "<<us[2970]<<" p99 us\n";
}
int main() {
    std::cout<<"Fixture defaults\n";
    run(Surface::ordinary);
    run(Surface::steel);
    std::cout<<"Public package\n";
    data::Library library("assets/package.json",{},false);
    library.missions.at("core.grid").install();
    run(Surface::ordinary);
    run(Surface::steel);
}
