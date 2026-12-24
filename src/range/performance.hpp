#pragma once
#include <iomanip>
#include <sstream>
#include <fstream>

namespace top::range {
// Local client only. One row per active second. Never block for GPU samples.
class Performance {
    std::ofstream file{"Performance.csv"};
    std::vector<double> samples;
    double elapsed{},cpu{},sim{},physics{},present{},gpu{};
    int stamps{};
    // Average main-thread CPU time over the sample window. Wall-clock
    // client time also includes waiting on the previous frame's fence.
    static uint64_t threadTime() {
        FILETIME created,exited,kernel,user;
        if(!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user)) return 0;
        auto ticks=[](FILETIME t){ return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime; };
        return ticks(kernel)+ticks(user);
    }
    uint64_t start{};
    void reset(uint64_t now) {
        elapsed=cpu=sim=physics=present=gpu=0;
        samples.clear();
        stamps=0;
        start=now;
    }
    static std::string number(double value) {
        if(value<0) return "n/a";
        std::ostringstream out;
        out<<std::fixed<<std::setprecision(2)<<value;
        return out.str();
    }
public:
    Meter overlay;
    Performance() {
        if(!file) std::cerr<<"Cannot write Performance.csv\n";
        file<<"frame,width,height,fps,low_1pct,mean_ms,p95_ms,p99_ms,cpu_thread_ms,client_ms,simulation_ms,vehicle_physics_ms,present_ms,gpu_ms,ram_mib,local_heap_mib,calls,triangles,trees,objects\n";
    }
    void frame(LocalClient& client,int w,int h,uint64_t frame,double interval,double work,double swap) {
        if(interval<=0) { reset(threadTime()); return; }
        samples.push_back(interval);
        elapsed+=interval;
        cpu+=work;
        sim+=client.simulationMs;
        physics+=vehicleStepMs;
        present+=swap;
        auto stats=client.presentation.stats(elapsed>=1000);
        if(stats.gpuMs>=0) { gpu+=stats.gpuMs; ++stamps; }
        if(elapsed<1000) return;
        std::sort(samples.begin(),samples.end());
        double n=double(samples.size()),tail=std::ceil(n*.01),slow=0;
        for(int i=0;i<int(tail);++i) slow+=samples[samples.size()-1-i];
        double low=1000*tail/slow,fps=1000*n/elapsed;
        double p95=samples[size_t(std::ceil(n*.95))-1],p99=samples[size_t(std::ceil(n*.99))-1];
        double device=stamps ? gpu/stamps : -1;
        PROCESS_MEMORY_COUNTERS counters{};
        double ram=GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters)) ?
            double(counters.WorkingSetSize)/1048576 : -1;
        auto objects=client.simulation.objects().size();
        auto now=threadTime();
        double threadMs=start && now>=start ? double(now-start)/10000/n : -1;
        file<<frame<<','<<w<<','<<h<<','<<fps<<','<<low<<','<<elapsed/n<<','<<p95<<','<<p99
            <<','<<threadMs<<','<<cpu/n<<','<<sim/n<<','<<physics/n<<','<<present/n<<','<<device<<','<<ram
            <<','<<stats.heapMiB<<','<<stats.calls<<','<<stats.triangles<<','<<stats.trees<<','<<objects<<std::endl;
        overlay.update({
            number(fps)+" FPS     1% low "+number(low)+"      "+std::to_string(w)+" x "+std::to_string(h),
            "Frame "+number(elapsed/n)+" ms     P95 "+number(p95)+"     P99 "+number(p99),
            "CPU "+number(threadMs)+"     GPU "+number(device)+"     Present "+number(present/n)+" ms",
            "Simulation "+number(sim/n)+"     Vehicle physics "+number(physics/n)+" ms",
            "RAM "+number(ram)+"     GPU local "+number(stats.heapMiB)+" MiB",
            std::to_string(stats.calls)+" draws   "+std::to_string(stats.triangles)+" tris   "+
            std::to_string(stats.trees)+" trees   "+std::to_string(objects)+" objects"});
        reset(now);
    }
};
}
