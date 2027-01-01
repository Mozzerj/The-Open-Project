// Run by tests/build.py in a fresh directory. Inject known counters into the
// real sampler, including late Vulkan timestamps, without a window or GPU.
#include "../../src/peak_memory.hpp"
#include "../../src/range/session.hpp"
#include "../../src/range/content.hpp"
#include "../../src/range/performance.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>

using namespace top::range;
struct Display {
    RenderStats result{};
    RenderStats stats(bool) const {return result;}
};

static std::vector<std::string> rows(const char* path) {
    std::ifstream in(path);
    std::string header,line;
    assert(std::getline(in,header));
    std::vector<std::string> result;
    while(std::getline(in,line)) {
        assert(std::count(line.begin(),line.end(),',')==std::count(header.begin(),header.end(),','));
        result.push_back(line);
    }
    return result;
}

int main() {
    for(auto path:{"Performance.csv","Frames.csv","Traction.csv"})
        if(std::filesystem::exists(path)) throw std::runtime_error("Run in a fresh temporary directory");
    Display display;
    std::ostringstream log;
    auto old=std::cout.rdbuf(log.rdbuf());
    for(auto mode:{Capture::play,Capture::overlay,Capture::diagnostic,Capture::benchmark}) {
        Performance perf(mode);
        Truck truck;
        truck.wheels.resize(2);
        for(int i=1;i<=200;++i) {
            resetWorkStats();
            workStats.frame=i;
            workStats.wheels.resize(2);
            workStats.wheelCount=2;
            workStats.wheels[1].load=750;
            // A delayed GPU hitch on frame 3, followed by a smaller CPU hitch.
            workStats.gpuFrame=i>2 ? i-2 : 0;
            display.result.gpuMs=i==5 ? 62 : i>2 ? 6 : -1;
            display.result.worldMs[0]=i==5 ? 11 : 2;
            double interval=(mode==Capture::benchmark ? i==7 : i==8) ? 42 : 10;
            perf.record(display,&truck,0,5,2,1920,1080,i,interval,i==7 ? 41 : 9,1);
        }
        perf.finish();
        if(!writesCsv(mode)) {
            for(auto path:{"Performance.csv","Frames.csv","Traction.csv"}) assert(!std::filesystem::exists(path));
            assert(log.str().empty());
            continue;
        }
        assert(log.str().find("first=3 last=7 peak=3 flags=hitch")!=std::string::npos);
        auto frames=rows("Frames.csv"),traction=rows("Traction.csv");
        if(mode==Capture::diagnostic) {
            assert(frames.size()==1 && frames[0].starts_with("3,"));
            assert(frames[0].find(",3,0,10,2,0,9,1,62,")!=std::string::npos);
            assert(frames[0].find(",11,0,0,0,")!=std::string::npos);
            assert(traction.size()==1 && traction[0].starts_with("3,1,"));
            assert(rows("Performance.csv").size()==1);
        } else {
            assert(frames.size()==200 && traction.size()==80);
            assert(rows("Performance.csv").size()==2);
        }
        log.str("");
    }
    // Results 1 and 2 arrive in the next phase. Keep both in the raw log,
    // but only the result for frame 3 belongs to the completed window.
    {
        Performance phases(Capture::benchmark);
        for(int i=1;i<=5;++i) {
            if(i==3) phases.startPhase();
            resetWorkStats();
            workStats.frame=i;
            workStats.gpuFrame=i>2 ? i-2 : 0;
            display.result.gpuMs=i<=2 ? -1 : i==5 ? 6 : 60;
            display.result.passes.fill(i==5 ? 1 : 10);
            phases.record(display,nullptr,0,0,0,1920,1080,i,334,333,1,{},nullptr,i==1 ? -1 : 335);
        }
        phases.finish();
        auto field=[](const char* name,size_t row,const std::string& key){
            std::ifstream in(name);
            std::string header,data,label,value;
            std::getline(in,header);
            for(size_t i=0;i<=row;++i) std::getline(in,data);
            std::istringstream keys(header),values(data);
            while(std::getline(keys,label,',') && std::getline(values,value,','))
                if(label==key) return std::stod(value);
            throw std::runtime_error("Missing field "+key);
        };
        assert(rows("Frames.csv").size()==5 && rows("Performance.csv").size()==1);
        assert(field("Frames.csv",0,"previous_interval_ms")==-1);
        assert(field("Frames.csv",2,"previous_interval_ms")==335);
        assert(field("Frames.csv",2,"gpuFrame")==1 && field("Frames.csv",2,"gpu_setup_ms")==10);
        assert(field("Performance.csv",0,"gpu_samples")==1 && field("Performance.csv",0,"gpu_ms")==6);
        display.result={};
        log.str("");
    }
    {
        Performance idle(Capture::diagnostic);
        for(int i=1;i<=1000;++i) {
            resetWorkStats();
            workStats.frame=i;
            idle.record(display,nullptr,0,0,0,1920,1080,i,16.8,5,1);
        }
        idle.finish();
        assert(log.str()=="Incidents kept=0 total=0 dropped=0\n");
        for(auto path:{"Performance.csv","Frames.csv","Traction.csv"}) assert(rows(path).empty());
    }
    {
        // Opening and resuming produce no previous interval. A slow first
        // frame still counts. A partial second has no completed summary.
        log.str("");
        Performance first(Capture::diagnostic);
        resetWorkStats();
        workStats.frame=1;
        Truck mixed;
        workStats.wheelCount=6;
        first.record(display,&mixed,0,0,0,1920,1080,1,0,48,1);
        first.finish();
        assert(log.str().find("peak=1 flags=hitch")!=std::string::npos);
        assert(rows("Frames.csv").size()==1 && rows("Performance.csv").empty());
        assert(rows("Traction.csv").empty());
    }
    std::cout.rdbuf(old);
    Incidents capture(false);
    RenderStats view{};
    uint64_t id=0;
    auto sample=[&](double work=9,double interval=10,double ram=-1,double debt=0){
        resetWorkStats();
        workStats.frame=++id;
        capture.push(view,interval,work,0,0,debt,nullptr,{},ram,ram>=0);
    };
    for(int i=0;i<60;++i) sample();
    view.capacityDeferred=9;
    for(int i=0;i<55;++i) sample();
    view.capacityDeferred=0;
    capture.boundary();
    for(int i=0;i<5;++i) sample(10,22);
    capture.boundary();
    sample(10,10,4200);
    for(int i=0;i<100;++i) sample();
    sample(10,10,4210);
    capture.boundary();
    view.oldestJobMs=300;
    sample(10,10,1000,45);
    capture.boundary();
    view.oldestJobMs=0;
    sample(51);
    capture.boundary();
    sample(36);
    log.str("");
    capture.finish(log,[](const IncidentFrame& f){assert(f.view.gpuMs==-1);});
    assert(log.str().find("kept=6 total=6 dropped=0")!=std::string::npos);
    for(auto token:{"cache_full","misses","ram","backlog|queue_age","hitch"})
        assert(log.str().find(std::string("flags=")+token)!=std::string::npos);

    // The first GPU result of a new benchmark phase can belong to the
    // preceding phase. Attribute it there without grouping the two peaks.
    Incidents phases(true);
    for(int i=1;i<=4;++i) {
        resetWorkStats();
        workStats.frame=i;
        if(i==3) {
            phases.boundary();
            workStats.gpuFrame=2;
            view.gpuMs=52;
        } else view.gpuMs=-1;
        phases.push(view,i==3 ? 42 : 10,9,1,0,0,nullptr,{},-1,false);
    }
    log.str("");
    phases.finish(log,[](const IncidentFrame& f){
        assert((f.cpu.frame==2 && f.view.gpuMs==52) || (f.cpu.frame==3 && f.view.gpuMs<0));
    });
    assert(log.str().find("kept=2 total=2")!=std::string::npos);
    Incidents capped(true);
    for(int i=1;i<=100;++i) {
        workStats.frame=i;
        capped.push(view,i+40,i+40,0,0,0,nullptr,{},-1,false);
        capped.boundary();
    }
    log.str("");
    int first=69;
    capped.finish(log,[&](const IncidentFrame& f){assert(f.cpu.frame==uint64_t(first++));});
    assert(first==101 && log.str().find("kept=32 total=100 dropped=68")!=std::string::npos);
    std::cout<<"PASS incident retention, frame attribution, pressure and isolation, recorder bytes "<<sizeof(Incidents)<<'\n';
}
