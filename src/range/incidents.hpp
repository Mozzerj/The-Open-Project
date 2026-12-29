// Performance owns one recorder per explicit test. Hold recent submissions until
// delayed GPU results arrive, then keep only the worst separated incidents.
#pragma once
#include "surface_data.hpp"
#include "vehicle.hpp"
#include <memory>

namespace top::range {
// A diagnostic peak keeps the most heavily loaded wheel. No reference into
// a live vehicle or its variable-length buffers survives a frame.
struct WheelTrace {
    int index=-1;
    WheelSample sample{};
    WheelState wheel{};
    float speed{},rpm{},fuel{},temperatureC{},chargeAh{};
    int gear{};
    bool low{},locked{},soft{};
    static bool available(const Truck* vehicle) {
        if(!vehicle || workStats.wheelCount<=0 || vehicle->spec().aircraft) return false;
        auto count=size_t(workStats.wheelCount);
        return count==vehicle->wheels.size() && count<=workStats.wheels.size();
    }
    WheelTrace()=default;
    WheelTrace(const Truck& v,int i):index(i),sample(workStats.wheels[i]),wheel(v.wheels[i]),
        speed(v.speed()),rpm(v.rpm),fuel(v.fuel),temperatureC(v.temperatureC),chargeAh(v.chargeAh),
        gear(v.gear),low(v.low),locked(v.locked),soft(v.soft) {}
};

struct IncidentFrame {
    FrameCounters cpu{};
    RenderStats view{};
    double interval{},client{},swap{},sim{},physics{},debt{};
    double ram=-1,heap=-1,oldest=-1;
    unsigned phase{};
    double wall() const { return client+swap; }
    WheelTrace wheel{};
    // The same one-second summary can cover multiple peaks. Partial windows
    // have no row. Original CSV definitions stay intact.
    std::shared_ptr<std::string> window;
};

class Incidents {
    enum Reason : unsigned { hitch=1, repeated=2, debt=4, queue=8, capacity=16, resident=32 };
    static constexpr double budget=1000./60;
    struct Event {
        IncidentFrame peak;
        uint64_t first{},last{};
        unsigned reasons{};
        double score{},before=-1,after=-1,spacing=-1;
        double maxRam=-1,maxAge=-1;
        unsigned maxDeferred{};
    };
    std::array<Event,32> saved{};
    Event current{};
    size_t count{},total{};
    // Vulkan normally returns a timestamp two submissions later. Late or
    // unsupported samples stay unavailable. Never wait for a query.
    std::array<IncidentFrame,5> recent{};
    size_t head{},size{};
    unsigned misses{},phase{},activePhase{};
    bool highRam{},oldQueue{};
    double previous=-1,quiet{},blocked{};
    bool benchmark;

    void closeEvent() {
        if(!current.reasons) return;
        ++total;
        if(count<saved.size()) saved[count++]=std::move(current);
        else {
            auto worst=std::min_element(saved.begin(),saved.end(),
                [](const Event& a,const Event& b){return a.score<b.score;});
            if(current.score>worst->score) *worst=std::move(current);
        }
        current={};
    }
    void resetGroup() {
        closeEvent();
        previous=-1;
        misses=0;
        quiet=blocked=0;
        highRam=oldQueue=false;
    }
    void consume() {
        auto& f=recent[head];
        head=(head+1)%recent.size();
        --size;
        if(f.phase!=activePhase) {
            resetGroup();
            activePhase=f.phase;
        }
        // Manual diagnostics measure the preceding start-to-start interval.
        // Benchmarks time this frame through present. Don't blame a frame
        // for the previous one's stutter or trigger on ordinary limiter sleep.
        double span=benchmark ? f.interval : (size && recent[head].phase==f.phase ? recent[head].interval : -1);
        double work=std::max(f.wall(),f.view.gpuMs);
        double duration=std::max(work,span);
        // Permit 0.5 ms of pacing jitter for start-to-start observations.
        misses=(work>budget || span>budget+(benchmark ? 0 : .5)) ? misses+1 : 0;
        blocked=f.view.capacityDeferred && !f.view.landscapeUpload ? blocked+std::max(span,f.wall()) : 0;
        unsigned reasons=0;
        if(duration>2*budget) reasons|=hitch;
        if(misses>=3) reasons|=repeated;
        if(f.debt>=30) reasons|=debt;
        // The queue and resident set are sampled once per second. Report
        // threshold crossings with hysteresis so steady pressure stays quiet.
        if(f.oldest>=250 && !oldQueue) { reasons|=queue; oldQueue=true; }
        if(f.oldest>=0 && f.oldest<200) oldQueue=false;
        if(blocked>=500) reasons|=capacity;
        if(f.ram>=4096 && !highRam) { reasons|=resident; highRam=true; }
        if(f.ram>=0 && f.ram<3968) highRam=false;

        if(current.reasons && current.after<0) current.after=f.wall();
        if(reasons) {
            if(!current.reasons) current.first=f.cpu.frame;
            current.last=f.cpu.frame;
            current.reasons|=reasons;
            current.maxRam=std::max(current.maxRam,f.ram);
            current.maxAge=std::max(current.maxAge,f.oldest);
            current.maxDeferred=std::max(current.maxDeferred,f.view.capacityDeferred);
            double score=std::max({duration/budget,f.debt/30,f.oldest/250,f.ram/4096,
                                   std::min(2.,blocked/500)});
            if(score>current.score) {
                current.score=score;
                current.before=previous;
                current.after=-1;
                current.spacing=span;
                current.peak=f;
            }
            quiet=0;
        } else if(current.reasons) {
            quiet+=std::max(span,f.wall());
            if(quiet>=250) closeEvent();
        }
        previous=f.wall();
    }
public:
    explicit Incidents(bool full):benchmark(full) {}
    void push(const RenderStats& stats,double interval,double work,double swap,double simulation,
              double backlog,const Truck* truck,const std::shared_ptr<std::string>& window,
              double ram,bool measured) {
        auto& f=recent[(head+size)%recent.size()];
        ++size;
        f.phase=phase;
        f.cpu=workStats;
        f.cpu.gpuFrame=0;
        f.view=stats;
        f.view.gpuMs=-1;
        f.view.worldMs.fill(-1);
        f.view.volumeMs.fill(-1);
        f.view.invocations.fill(0);
        f.interval=interval;
        f.client=work;
        f.swap=swap;
        f.sim=simulation;
        f.physics=vehicleStepMs;
        f.debt=backlog;
        f.ram=ram;
        f.heap=measured ? stats.heapMiB : -1;
        f.oldest=measured ? stats.oldestJobMs : -1;
        f.window=window;
        f.wheel.index=-1;
        if(!benchmark && WheelTrace::available(truck)) {
            auto begin=workStats.wheels.begin();
            auto heavy=std::max_element(begin,begin+workStats.wheelCount,
                [](const auto& a,const auto& b){return a.load<b.load;});
            f.wheel=WheelTrace(*truck,int(heavy-begin));
        }
        if(stats.gpuMs>=0 && workStats.gpuFrame) for(size_t i=0;i<size;++i) {
            auto& target=recent[(head+i)%recent.size()];
            if(target.cpu.frame!=workStats.gpuFrame) continue;
            target.cpu.gpuFrame=workStats.gpuFrame;
            target.view.gpuMs=stats.gpuMs;
            target.view.passes=stats.passes;
            target.view.worldMs=stats.worldMs;
            target.view.volumeMs=stats.volumeMs;
            target.view.invocations=stats.invocations;
            break;
        }
        if(size==recent.size()) consume();
    }
    // Keep the tail in the ring for late timestamps across phase changes.
    void boundary() { ++phase; }
    template<class Emit> void finish(std::ostream& out,Emit emit) {
        while(size) consume();
        closeEvent();
        std::sort(saved.begin(),saved.begin()+count,
            [](const Event& a,const Event& b){return a.first<b.first;});
        out<<"Incidents kept="<<count<<" total="<<total<<" dropped="<<total-count<<'\n';
        for(size_t i=0;i<count;++i) {
            const auto& e=saved[i];
            const auto& f=e.peak;
            const auto& v=f.view;
            out<<"Incident first="<<e.first<<" last="<<e.last<<" peak="<<f.cpu.frame<<" flags=";
            const char* separator="";
            for(auto [flag,name]:{std::pair{hitch,"hitch"}, {repeated,"misses"}, {debt,"backlog"},
                    {queue,"queue_age"}, {capacity,"cache_full"}, {resident,"ram"}})
                if(e.reasons&flag) { out<<separator<<name; separator="|"; }
            out<<" before_ms="<<e.before<<" work_ms="<<f.wall()<<" after_ms="<<e.after
               <<" interval_ms="<<e.spacing<<" gpu_ms="<<v.gpuMs<<" wait_ms="<<f.cpu.wait
               <<" sim_ms="<<f.sim<<" backlog_ms="<<f.debt<<" trees_ms="<<v.treesMs
               <<" calls="<<v.calls<<" tris="<<v.triangles<<" ground_tris="<<v.pageTriangles[0]
               <<" clump_tris="<<v.clumpTriangles<<" trees="<<v.trees
               <<" pending="<<v.pendingTiles<<" deferred="<<v.capacityDeferred
               <<" upload_B="<<v.landscapeUpload<<" queue_ms="<<f.oldest
               <<" ram_MiB="<<f.ram<<" local_MiB="<<f.heap
               <<" max_deferred="<<e.maxDeferred<<" max_queue_ms="<<e.maxAge<<" max_ram_MiB="<<e.maxRam<<'\n';
            emit(f);
        }
    }
};
}
