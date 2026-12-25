// windows.cpp uses this file to record frame, simulation and wheel measurements.
// It uses Windows timing counters and CSV streams for local diagnostics.
#pragma once
#include <iomanip>
#include <sstream>
#include <fstream>

namespace top::range {
// Local client only. One row per active second. Never block for GPU samples.
class Performance {
    std::ofstream traction{"Traction.csv"};
    std::ofstream frames{"Frames.csv"};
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
    void startPhase() { reset(threadTime()); }
    Performance(bool benchmarking=false) {
        traction<<"frame,wheel,x,z,speed_mps,rpm,gear,low,locked,soft,throttle,rolling,belly,contact,load_n,slip,side_slip,grip,drag,material,depth_mm,packing,churn,contact_x,contact_z,pressure_kpa,patch_m,sliding_mps,travel_m,fuel_l,engine_c,charge_ah\n";
        frames<<"frame,ticks,prepare,record,wait,soil,terrain,rigid,visibility,collision,solve,uploads,"
                "allocations,bytes,soilBytes,sections,patches,gpuFrame,backlog_ms,"
              <<(benchmarking ? "frame_ms" : "previous_interval_ms")
              <<",simulation_ms,vehicle_physics_ms,client_ms,present_ms,gpu_ms,near_ms,far_ms,"
                "world_ms,local_ms,finish_ms,over_33ms,mode,acquire_ms,submit_ms,queue_present_ms,submitted,present_queued,landscape_tiles,pending_tiles,landscape_buffer_bytes,landscape_upload_bytes,height_sampling_ms,height_upload_ms,shape_notify_ms,height_samples\n";
        if(!file || !frames || !traction) {
            if(benchmarking) throw std::runtime_error("Cannot open performance logs");
            std::cerr<<"Some performance logs are unavailable\n";
        }
        file<<"frame,width,height,fps,low_1pct,mean_ms,p95_ms,p99_ms,cpu_thread_ms,client_ms,simulation_ms,vehicle_physics_ms,present_ms,gpu_ms,ram_mib,local_heap_mib,calls,triangles,trees,objects\n";
    }
    void frame(LocalClient& client,int w,int h,uint64_t frame,double interval,double work,double swap) {
        record(client.presentation,client.simulation.vehicle(),client.simulation.backlogMs(),
               client.simulation.objects().size(),client.simulationMs,w,h,frame,interval,work,swap);
    }
    void record(Presentation& view,const Truck* truck,double backlog,size_t objects,double simulationMs,
                int w,int h,uint64_t frame,double interval,double work,double swap) {
        if(interval<=0) { reset(threadTime()); return; }
        samples.push_back(interval);
        elapsed+=interval;
        cpu+=work;
        sim+=simulationMs;
        physics+=vehicleStepMs;
        present+=swap;
        auto stats=view.stats(elapsed>=1000);
        const auto& s=workStats;
        frames<<s.frame<<','<<s.ticks<<','<<s.prepare<<','<<s.record<<','<<s.wait<<','<<s.soil
              <<','<<s.terrain<<','<<s.rigid<<','<<s.visibility<<','<<s.collision<<','<<s.solve
              <<','<<s.uploads<<','<<s.allocations<<','<<s.bytes<<','<<s.soilBytes<<','<<s.sections
              <<','<<s.patches<<','<<s.gpuFrame
              <<','<<backlog<<','<<interval<<','<<simulationMs<<','<<vehicleStepMs<<','<<work<<','<<swap<<','<<stats.gpuMs;
        for(double value:stats.passes) frames<<','<<(stats.gpuMs<0 ? -1 : value);
        frames<<','<<(interval>1000./30)<<','<<s.mode<<','<<s.acquire<<','<<s.submit
              <<','<<s.present<<','<<s.submitted<<','<<s.presented
              <<','<<stats.landscapeTiles<<','<<stats.pendingTiles<<','<<stats.landscapeBytes<<','<<stats.landscapeUpload
              <<','<<s.heightSampling<<','<<s.heightUpload<<','<<s.shapeNotify<<','<<s.heightSamples<<'\n';
        if(truck && frame%5==0) for(int i=0;i<s.wheelCount;++i) {
            const auto& v=*truck;
            auto& a=s.wheels[i];
            auto& wheel=v.wheels[i];
            traction<<s.frame<<','<<i<<','<<wheel.pose.o.x<<','<<wheel.pose.o.z<<','<<v.speed()
                    <<','<<v.rpm<<','<<v.gear<<','<<v.low<<','<<v.locked<<','<<v.soft<<','<<s.throttle
                    <<','<<s.rolling<<','<<s.belly<<','<<wheel.contact<<','<<a.load<<','<<wheel.slip
                    <<','<<wheel.sideSlip<<','<<a.grip<<','<<a.drag<<','<<a.material<<','<<a.depth
                    <<','<<a.packing<<','<<a.churn<<','<<a.x<<','<<a.z<<','<<a.pressure
                    <<','<<a.patch<<','<<a.sliding<<','<<wheel.travel<<','<<v.fuel<<','<<v.temperatureC<<','<<v.chargeAh<<'\n';
        }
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
