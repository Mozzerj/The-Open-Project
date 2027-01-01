// Windows and the headless acceptance probe share this bounded frame and step sampler.
// It uses Windows timing counters and CSV streams for local diagnostics.
#pragma once
#include "../engine/diagnostics/metrics.hpp"
#include "panel_canvas.hpp"
#include "profile.hpp"
#include "incidents.hpp"
#include <iomanip>
#include <sstream>
#include <fstream>

namespace top::range {
// Explicit diagnostics retain incident peaks. Formal benchmarks keep complete CSVs.
class Performance {
    std::ofstream traction;
    std::ofstream frames;
    std::ofstream file;
    const bool csv,benchmarking;
    std::unique_ptr<Incidents> incidents;
    std::shared_ptr<std::string> window;
    bool sampling{},hasSample{},showOverlay{};
    std::vector<double> samples,tickSamples;
    unsigned misses{},worst{};
    std::uint64_t allocations{},uploadBytes{};
    static double quantile(const std::vector<double>& sorted,double q) {
        return sorted.empty() ? -1 : sorted[std::size_t(std::ceil(q*double(sorted.size())))-1];
    }
    double elapsed{},cpu{},sim{},physics{},present{},gpu{};
    int stamps{};
    // Average main-thread CPU time over the sample window. Wall-clock
    // client time also includes waiting on the previous frame's fence.
    static uint64_t threadTime() {
#ifdef _WIN32
        FILETIME created,exited,kernel,user;
        if(!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user)) return 0;
        auto ticks=[](FILETIME t){ return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime; };
        return ticks(kernel)+ticks(user);
#else
        return 0;
#endif
    }
    uint64_t start{},firstFrame{};
    void reset(uint64_t now) {
        elapsed=cpu=sim=physics=present=gpu=0;
        samples.clear();
        tickSamples.clear();
        allocations=uploadBytes=0;
        worst=0;
        stamps=0;
        firstFrame=0;
        start=now;
    }
    static std::string number(double value) {
        if(value<0) return "n/a";
        std::ostringstream out;
        out<<std::fixed<<std::setprecision(2)<<value;
        return out.str();
    }
    void writeFrame(const FrameCounters& s,const RenderStats& stats,double backlog,double interval,
                    double simulationMs,double vehicleMs,double work,double swap,double spacing=-1) {
        frames<<s.frame<<','<<s.ticks<<','<<s.prepare<<','<<s.record<<','<<s.wait<<','<<s.soil
              <<','<<s.terrain<<','<<s.rigid<<','<<s.visibility<<','<<s.collision<<','<<s.solve
              <<','<<s.uploads<<','<<s.allocations<<','<<s.bytes<<','<<s.soilBytes<<','<<s.sections
              <<','<<s.patches<<','<<s.gpuFrame
              <<','<<backlog<<','<<interval<<','<<simulationMs<<','<<vehicleMs<<','<<work<<','<<swap<<','<<stats.gpuMs;
        for(double value:stats.passes) frames<<','<<(stats.gpuMs<0 ? -1 : value);
        frames<<','<<(interval>1000./30)<<','<<s.mode<<','<<s.acquire<<','<<s.submit
              <<','<<s.present<<','<<s.submitted<<','<<s.presented
              <<','<<stats.landscapeTiles<<','<<stats.pendingTiles<<','<<stats.landscapeBytes<<','<<stats.landscapeUpload
              <<','<<s.heightSampling<<','<<s.heightUpload<<','<<s.shapeNotify<<','<<s.heightSamples;
        for(int i=0;i<8;++i) {
            frames<<',';
            if(i<s.timed) frames<<s.tickMs[i];
        }
        frames<<','<<stats.treesMs<<','<<stats.coverMs<<','<<stats.instanceBytes;
        for(double ms:stats.worldMs) frames<<','<<(stats.gpuMs<0 ? -1 : ms);
        for(auto n:stats.invocations) frames<<','<<(stats.gpuMs<0 ? 0 : n);
        frames<<','<<s.terrainReuses<<','<<s.pipelineBuilds
              <<','<<s.mappedLocal<<','<<s.mappedHost<<','<<s.deviceCopies<<','<<s.uniformWrites<<','<<s.pageHits<<','<<s.pageSaved<<','<<s.partialSaved<<','<<s.plantSaved<<','<<s.gridSaved<<','<<s.fenceReady<<','<<s.shadowLayers<<','<<s.rigidBytes;
        for(double ms:stats.volumeMs) frames<<','<<(stats.gpuMs<0 ? -1 : ms);
        if(benchmarking) frames<<','<<spacing;
        frames<<'\n';
    }
    void writeWheel(const FrameCounters& s,const WheelTrace& v) {
        const auto& wheel=v.wheel;
        const auto& a=v.sample;
        traction<<s.frame<<','<<v.index<<','<<wheel.pose.o.x<<','<<wheel.pose.o.z<<','<<v.speed
                <<','<<v.rpm<<','<<v.gear<<','<<v.low<<','<<v.locked<<','<<v.soft<<','<<s.throttle
                <<','<<s.rolling<<','<<s.belly<<','<<wheel.contact<<','<<a.load<<','<<wheel.slip
                <<','<<wheel.sideSlip<<','<<a.grip<<','<<a.drag<<','<<a.material<<','<<a.depth
                <<','<<a.packing<<','<<a.churn<<','<<a.x<<','<<a.z<<','<<a.pressure
                <<','<<a.patch<<','<<a.sliding<<','<<wheel.travel<<','<<v.fuel<<','<<v.temperatureC<<','<<v.chargeAh<<'\n';
    }
public:
    Meter overlay;
    void startPhase() {
        if(incidents) incidents->boundary();
        if(window) window=std::make_shared<std::string>();
        misses=0;
        reset(threadTime());
    }
    bool ready() const { return hasSample; }
    void enable(bool show) {
        showOverlay=show;
        profiling=csv || show;
        if(sampling==profiling) return;
        sampling=profiling;
        hasSample=false;
        reset(sampling ? threadTime() : 0);
    }
    void finish() {
        if(!csv) return;
        const std::string* written=nullptr;
        incidents->finish(std::cout,[&](const IncidentFrame& f){
            if(benchmarking) return;
            writeFrame(f.cpu,f.view,f.debt,f.interval,f.sim,f.physics,f.client,f.swap);
            if(f.wheel.index>=0) writeWheel(f.cpu,f.wheel);
            if(f.window.get()!=written) {
                written=f.window.get();
                file<<*written;
            }
        });
        frames.close();
        traction.close();
        file.close();
        if(!frames || !traction || !file) throw std::runtime_error("Incomplete diagnostic CSV output");
    }
    explicit Performance(Capture mode):csv(writesCsv(mode)),benchmarking(mode==Capture::benchmark) {
        enable(mode==Capture::overlay);
        if(!csv) return;
        incidents=std::make_unique<Incidents>(benchmarking);
        if(!benchmarking) window=std::make_shared<std::string>();
        file.open("Performance.csv");
        frames.open("Frames.csv");
        // Preserve small differences at the frame budget boundary for offline analysis.
        frames<<std::setprecision(9);
        traction.open("Traction.csv");
        traction<<"frame,wheel,x,z,speed_mps,rpm,gear,low,locked,soft,throttle,rolling,belly,contact,load_n,slip,side_slip,grip,drag,material,depth_mm,packing,churn,contact_x,contact_z,pressure_kpa,patch_m,sliding_mps,travel_m,fuel_l,engine_c,charge_ah\n";
        frames<<"frame,ticks,prepare,record,wait,soil,terrain,rigid,visibility,collision,solve,uploads,"
                "allocations,bytes,soilBytes,sections,patches,gpuFrame,backlog_ms,"
              <<(benchmarking ? "frame_ms" : "previous_interval_ms")
              <<",simulation_ms,vehicle_physics_ms,client_ms,present_ms,gpu_ms,gpu_setup_ms,near_ms,far_ms,"
                "world_ms,local_ms,finish_ms,over_33ms,mode,acquire_ms,submit_ms,queue_present_ms,submitted,present_queued,landscape_tiles,pending_tiles,landscape_buffer_bytes,landscape_upload_bytes,height_sampling_ms,height_upload_ms,shape_notify_ms,height_samples,tick1_ms,tick2_ms,tick3_ms,tick4_ms,tick5_ms,tick6_ms,tick7_ms,tick8_ms,"
                "tree_prepare_ms,cover_prepare_ms,plant_upload_bytes,scene_geometry_gpu_ms,vegetation_rocks_gpu_ms,lens_scene_geometry_gpu_ms,lens_vegetation_rocks_gpu_ms,"
                "scene_geometry_vs,scene_geometry_fs,vegetation_rocks_vs,vegetation_rocks_fs,lens_scene_geometry_vs,lens_scene_geometry_fs,lens_vegetation_rocks_vs,lens_vegetation_rocks_fs,terrain_reuses,pipeline_builds,mapped_local_bytes,mapped_other_bytes,device_copy_bytes,uniform_write_bytes,page_cache_hits,page_cache_saved_bytes,page_partial_saved_bytes,plant_saved_bytes,grid_saved_bytes,fence_ready,shadow_layers,rigid_upload_bytes,"
                "depth_copy_gpu_ms,weather_gpu_ms,smoke_gpu_ms,lens_depth_copy_gpu_ms,lens_weather_gpu_ms,lens_smoke_gpu_ms"
              <<(benchmarking ? ",previous_interval_ms" : "")<<'\n';
        if(!file || !frames || !traction) {
            throw std::runtime_error("Cannot open performance logs");
        }
        file<<"frame,width,height,fps,low_1pct,mean_ms,p95_ms,p99_ms,cpu_thread_ms,client_ms,simulation_ms,vehicle_physics_ms,present_ms,gpu_ms,ram_mib,local_heap_mib,calls,triangles,trees,objects,p50_ms,tick_samples,tick_p50_ms,tick_p95_ms,tick_p99_ms,worst_consecutive_over_60hz,peak_ram_mib,private_commit_mib,gpu_samples,gpu_allocations,upload_bytes,impact_live_bytes,impact_reserved_bytes,impact_peak_bytes,impact_growths,soil_live_bytes,soil_reserved_bytes,soil_peak_bytes,changed_tiles,visible_mesh_bytes,landscape_pages,request_scratch_bytes,queued_payload_bytes,oldest_job_ms,cancelled_jobs\n";
    }
    template<class Client>
    void frame(Client& client,int w,int h,uint64_t frame,double interval,double work,double swap) {
        record(client.presentation,client.simulation.vehicle(),client.simulation.backlogMs(),
               client.simulation.objects().size(),client.simulationMs,w,h,frame,interval,work,swap,
               client.simulation.impactMemory(),&client.simulation.soil());
    }
    template<class View>
    void record(View& view,const Truck* truck,double backlog,size_t objects,double simulationMs,
                int w,int h,uint64_t frame,double interval,double work,double swap,
                const BufferUsage& impacts={},const Soil* ground=nullptr,double spacing=-1) {
        if(!sampling) return;
        if(interval<=0) {
            startPhase();
            // A restart has no preceding interval. Its own work can still hitch.
            if(incidents && !benchmarking)
                incidents->push(view.stats(false),-1,work,swap,simulationMs,backlog,truck,window,-1,false);
            return;
        }
        if(samples.empty()) firstFrame=workStats.frame;
        samples.push_back(interval);
        elapsed+=interval;
        cpu+=work;
        sim+=simulationMs;
        physics+=vehicleStepMs;
        present+=swap;
        auto stats=view.stats(elapsed>=1000 || samples.size()>=4096);
        const auto& s=workStats;
        if(s.timed!=s.ticks) throw std::runtime_error("Missing per-step timing samples");
        tickSamples.insert(tickSamples.end(),s.tickMs,s.tickMs+s.timed);
        misses=interval>1000./60 ? misses+1 : 0;
        worst=std::max(worst,misses);
        allocations+=s.allocations;
        uploadBytes+=s.bytes;
        if(benchmarking) {
            writeFrame(s,stats,backlog,interval,simulationMs,vehicleStepMs,work,swap,spacing);
            if(frame%5==0 && WheelTrace::available(truck)) for(int i=0;i<s.wheelCount;++i)
                writeWheel(s,WheelTrace(*truck,i));
        }
        auto observe=[&](double ram,bool measured){
            if(incidents) incidents->push(stats,interval,work,swap,simulationMs,backlog,truck,window,ram,measured);
        };
        // A result can arrive after its sampling window has closed. Raw benchmark
        // rows preserve the ID for offline joins. Do not charge it to a new phase.
        if(stats.gpuMs>=0 && s.gpuFrame && s.gpuFrame>=firstFrame && s.gpuFrame<=s.frame) {
            gpu+=stats.gpuMs;
            ++stamps;
        }
        if(elapsed<1000 && samples.size()<4096) { observe(-1,false); return; }
        std::sort(samples.begin(),samples.end());
        std::sort(tickSamples.begin(),tickSamples.end());
        double n=double(samples.size()),tail=std::ceil(n*.01),slow=0;
        for(int i=0;i<int(tail);++i) slow+=samples[samples.size()-1-i];
        double low=1000*tail/slow,fps=1000*n/elapsed;
        double p95=samples[size_t(std::ceil(n*.95))-1],p99=samples[size_t(std::ceil(n*.99))-1];
        double device=stamps ? gpu/stamps : -1;
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS_EX counters{};
        bool available=GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof(counters))!=0;
        double peak=available ? double(counters.PeakWorkingSetSize)/1048576 : -1;
        double committed=available ? double(counters.PrivateUsage)/1048576 : -1;
        double ram=available ?
            double(counters.WorkingSetSize)/1048576 : -1;
#else
        double ram=-1,peak=-1,committed=-1;
#endif
        auto now=threadTime();
        double threadMs=start && now>=start ? double(now-start)/10000/n : -1;
        const auto nodes=ground ? ground->nodeUsage : BufferUsage{};
        observe(ram,true);
        if(csv) {
            std::ostringstream summary;
            std::ostream& dest=benchmarking ? static_cast<std::ostream&>(file) : summary;
            dest<<frame<<','<<w<<','<<h<<','<<fps<<','<<low<<','<<elapsed/n<<','<<p95<<','<<p99
                <<','<<threadMs<<','<<cpu/n<<','<<sim/n<<','<<physics/n<<','<<present/n<<','<<device<<','<<ram
                <<','<<stats.heapMiB<<','<<stats.calls<<','<<stats.triangles<<','<<stats.trees<<','<<objects
                <<','<<quantile(samples,.5)<<','<<tickSamples.size()<<','<<quantile(tickSamples,.5)
                <<','<<quantile(tickSamples,.95)<<','<<quantile(tickSamples,.99)<<','<<worst
                <<','<<peak<<','<<committed<<','<<stamps<<','<<allocations<<','<<uploadBytes
                <<','<<impacts.live<<','<<impacts.reserved<<','<<impacts.peak<<','<<impacts.growths
                <<','<<nodes.live<<','<<nodes.reserved<<','<<nodes.peak<<','<<(ground ? ground->published.size():0)
                <<','<<stats.visibleMeshBytes<<','<<stats.residentPages<<','<<stats.scratchBytes<<','<<stats.queuedBytes
                <<','<<stats.oldestJobMs<<','<<stats.cancelledJobs<<'\n';
            if(window) {
                *window=std::move(summary).str();
                window=std::make_shared<std::string>();
            }
        }
        hasSample=showOverlay;
        if(showOverlay) overlay.update({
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
