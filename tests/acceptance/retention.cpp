// The M02 runner exercises actual session buffers, producer queues and terrain.
// Compare retained payloads and committed work separately from noisy timings.
#include "../../src/range/contacts.hpp"
#include "../../src/range/delivery.hpp"
#include "../../src/range/island.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
using namespace top::range;

static void require(bool ok,int line) {
    if(!ok) throw std::runtime_error("Retention invariant failed at line "+std::to_string(line));
}
#define CHECK(x) require((x),__LINE__)
using Clock=std::chrono::steady_clock;
static auto elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
}
static void impacts() {
    Contacts log;
    ContactReader prompt,late;
    constexpr int burst=1000000;
    for(int cycle=0;cycle<3;++cycle) {
        auto start=Clock::now();
        int seen=0;
        for(int i=1;i<=burst;++i) {
            log.tick=i;
            log.add({},Surface::ordinary);
            if(i%100==0) seen+=int(prompt.read(log.view()).size());
        }
        CHECK(seen==burst && !prompt.missed());
        auto us=elapsed(start);
        auto skipped=late.missed();
        auto tail=late.read(log.view());
        CHECK(tail.size()+late.missed()-skipped==burst && tail.back().born==burst);
        CHECK(tail.front().born==int64_t(log.first)+1 && late.read(log.view()).empty());
        CHECK(log.memory.peak<=Contacts::limit*sizeof(Impact)*2);
        std::cout<<"burst "<<cycle<<" us "<<us<<" late "<<tail.size()<<" reserved "<<log.memory.reserved<<'\n';
        log.reset();
        CHECK(!log.memory.live && prompt.read(log.view()).empty());
    }
    log.add({},Surface::steel);
    CHECK(late.read(log.view()).size()==1);
}
static void pressure() {
    lan::Delivery peer;
    for(int k=0;k<2000;++k) peer.dirty(k,{1,1,3,3},1);
    CHECK(peer.restart && peer.patches.size()==peer.maxPatches);
    peer.begin(2);
    CHECK(peer.rebuilding && peer.patches.empty() && !peer.disconnected);
    for(int i=1;i<=3;++i) {
        peer.pressure(true,i*300);
        peer.pressure(true,i*300+201);
        CHECK(peer.restart);
        peer.begin(i*300+202);
    }
    CHECK(peer.disconnected);
    lan::Delivery stopped;
    stopped.pressure(true,1);
    stopped.pressure(true,1001);
    CHECK(stopped.disconnected);
    top::Scratch<int> scratch;
    scratch.beginUse().resize(100000);
    for(int i=0;i<305;++i) scratch.beginUse().push_back(5);
    CHECK(scratch.values.capacity()<100);
    island::Workers workers;
    std::promise<void> gate;
    auto wait=gate.get_future().share();
    std::promise<void> a,b;
    auto first=workers.submit([&]{a.set_value(); wait.wait();return 1;});
    auto second=workers.submit([&]{b.set_value(); wait.wait();return 2;});
    a.get_future().wait(); b.get_future().wait();
    for(int i=1;i<=32;++i) workers.submit([]{return 4;},i);
    auto load=workers.load();
    auto refused=workers.submit([]{return 6;},40);
    auto required=workers.submit([]{return 5;});
    auto cancelled=workers.cancel(7);
    gate.set_value();
    CHECK(first.get()+second.get()==3 && required.get()==5 && !refused.valid());
    CHECK(cancelled && load.count==32 && load.bytes>0 && load.oldestMs>=0);
}
static void regions() {
    Soil soil;
    for(int i=0;i<50000;++i) soil.changed[i]={0,0,0,0,1};
    soil.revision=1;
    auto start=Clock::now();
    for(int k=0;k<500;++k) {
        soil.mark(49999,0,0);
        soil.mark(49999,1,1);
        soil.publish();
        CHECK(soil.published.size()==1 && soil.published.front()==49999);
    }
    CHECK(soil.revision==501);
    std::cout<<"publish us "<<elapsed(start)<<'\n';
    Soil world;
    world.area.columns=128;
    world.area.rows=1;
    world.area.surfaces.resize(128,SurfaceType::mud);
    for(int lap=0;lap<4;++lap) {
        for(int k=0;k<128;++k) {
            world.write(80*k+1,1,{k+1,35,12});
            world.commit();
            CHECK(world.published.size()==1);
        }
        auto checkpoint=world.save();
        Soil restored;
        restored.start(world.area);
        CHECK(restored.restore(checkpoint) && restored==world);
        checkpoint.pop_back();
        CHECK(!restored.restore(checkpoint) && restored==world);
        world=std::move(restored);
        for(int k=127;k>=0;--k) {
            CHECK(world.node(80*k+1,1).depth==k+1);
            world.write(80*k+1,1,{});
            world.commit();
            CHECK(world.published.size()==1 && world.published.front()==k);
        }
        CHECK(world.tiles.empty() && world.nodeUsage.reserved==0);
        world.commit();
        CHECK(world.published.empty());
    }
}
int main() {
    for(int i=0;i<2;++i) { impacts(); pressure(); regions(); }
    std::cout<<"PASS M02 repeated sessions, delayed readers, saturation and terrain retention\n";
}
