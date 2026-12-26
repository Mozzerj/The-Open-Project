// Session tuning uses equivalent mutation, validation and commit paths on identical inputs.
// Compare the serial reference against indexed work and bounded workers, never wall-clock gates.
#include "../../src/changes.hpp"
#include <chrono>
#include <iostream>
#include <memory>

using Clock=std::chrono::steady_clock;
using Store=top::Entities<int>;
static void check(bool ok) {if(!ok) throw std::runtime_error("Publication mismatch");}
static auto run(int count,int changes,bool full,int workers) {
    Store store(count);
    std::vector<top::Handle> keys;
    for(int i=0;i<count;++i) keys.push_back(store.create(i+1,0).value());
    std::vector<unsigned> scratch(count),output(count);
    std::vector<long long> samples;
    auto pool=workers ? std::make_unique<top::Batch>(workers,count) : nullptr;
    std::uint64_t hash=0;
    for(int tick=0;tick<100;++tick) {
        auto start=Clock::now();
        for(int j=0;j<changes;++j) {
            int i=(j*53+tick*37)%count;
            check(store.set(keys[i],tick+1));
        }
        auto derive=[](const Store::Row& row,unsigned& out) {
            out=unsigned(row.id)+unsigned(row.value);
            for(unsigned k=0;k<row.id%19;++k) out=out*33+k;
            return true;
        };
        auto commit=[&](const Store::Row& row,unsigned value) noexcept {output[row.id-1]=value;};
        if(full) {
            auto rows=store.rows();
            for(int i=0;i<count;++i) check(derive(rows[i],scratch[i]));
            for(int i=0;i<count;++i) commit(rows[i],scratch[i]);
            store.acknowledge();
        } else {
            auto work=top::publish_changes(store,std::span<unsigned>(scratch),derive,commit,pool.get());
            check(work.success && work.completed==size_t(tick ? changes : count));
        }
        auto elapsed=Clock::now()-start;
        samples.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
        for(auto value:output) hash=hash*31+value;
    }
    std::sort(samples.begin(),samples.end());
    std::cout<<count<<" rows "<<changes<<" changes "<<(full?"full":"indexed")<<" workers="<<workers
             <<" ns p50="<<samples[49]<<" p95="<<samples[94]<<" p99="<<samples[98]<<" hash="<<hash<<'\n';
    return hash;
}
int main() {
    for(int n:{64,4096}) for(int changes:{0,(n+99)/100,n/4,n}) {
        auto reference=run(n,changes,true,0);
        for(int workers:{0,1,4}) check(run(n,changes,false,workers)==reference);
    }
}
