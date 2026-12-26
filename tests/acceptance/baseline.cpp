// The M01 runner compares the same headless session with each diagnostic cost isolated.
// Real session, replay and CSV paths run against a neutral display with no GPU.
// Run in a disposable directory so generated logs never replace a player's measurements.
#include "../../src/peak_memory.hpp"
#include "../../src/range/session.hpp"
#include "../../src/range/content.hpp"
#include "../../src/range/surface_data.hpp"
#include "../../src/range/performance.hpp"
#include <iostream>
using namespace top::range;
using namespace std::chrono_literals;

static std::int64_t residentKiB() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS c{};
    if(GetProcessMemoryInfo(GetCurrentProcess(),&c,sizeof c)) return c.WorkingSetSize/1024;
#else
    std::ifstream status("/proc/self/status");
    std::string field;
    while(status>>field) if(field=="VmRSS:") {
        std::int64_t n{};
        if(status>>n) return n;
        break;
    }
#endif
    throw std::runtime_error("Missing resident memory counter");
}

struct NoDisplay {
    RenderStats stats(bool) const { return {}; }
};

int main(int argc,char** argv) try {
    if(argc!=5) throw std::runtime_error("Expected manifest, mission, mode and input pattern");
    const std::string mode=argv[3],pattern=argv[4];
    const bool tape=mode=="replay",overlay=mode=="overlay",csv=mode=="csv";
    if(!tape && !overlay && !csv && mode!="play") return 2;
    if(pattern!="constant" && pattern!="alternating" && pattern!="reset") return 2;
    for(auto name:{"Frames.csv","Performance.csv","Traction.csv"})
        if(std::filesystem::exists(name)) throw std::runtime_error("Use a fresh output folder");
    data::Library library(argv[1],{},false,{},argv[2]);
    auto& m=library.missions.at(argv[2]);
    m.install();
    Scene scene(m.layout,false);
    m.prepare(scene);
    Simulation run(scene.world,scene.collision,tape ? Capture::diagnostic : Capture::play);
    if(run.recording()!=tape) return 3;
    Performance stats(csv ? Capture::benchmark : Capture::play);
    stats.enable(overlay);
    NoDisplay view;
    auto input=[&](int i) {
        Input in{};
        if(pattern!="constant") in.mx=i%2 ? 1 : -1;
        if(pattern=="reset" && i==500) in.keys=reset;
        return in;
    };
    constexpr int count=12000;
    auto before=residentKiB();
    const auto start=ProfileClock::now();
    for(int i=0;i<count;++i) {
        auto in=input(i);
        workStats={};
        workStats.frame=i+1;
        if(!run.pump(10ms,in)) return 4;
        if(overlay || csv) {
            workStats.ticks=1;
            // Synthetic cadence drives aggregation only. Never report these as displayed frames.
            stats.record(view,nullptr,run.backlogMs(),run.objects().size(),workStats.tickMs[0],
                         1920,1080,i+1,10,workStats.tickMs[0],0);
        }
    }
    stats.finish();
    auto us=std::chrono::duration_cast<std::chrono::microseconds>(ProfileClock::now()-start).count();
    auto delta=residentKiB()-before;
    if(run.ticks()!=count || run.backlogMs()!=0 || stats.ready()!=overlay) return 5;
    for(auto name:{"Frames.csv","Performance.csv","Traction.csv"})
        if(std::filesystem::exists(name)!=csv) return 6;
    stats.enable(false);
    if(stats.ready()) return 7;
    profiling=false;
    Simulation reference(scene.world,scene.collision);
    for(int i=0;i<count;++i) {
        auto in=input(i);
        if(!reference.pump(10ms,in)) return 8;
    }
    if(!run.sameState(reference) || run.verify()!=tape || reference.verify()) return 9;
    FrameHistory history;
    history.add(1);history.add(2);history.add(3);history.add(1001);
    if(history.percentile(.5)!=2 || history.percentile(.99)!=-1) return 10;
    std::cout<<"PASS "<<mode<<' '<<pattern<<' '<<count<<' '<<delta<<' '<<us<<'\n';
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
