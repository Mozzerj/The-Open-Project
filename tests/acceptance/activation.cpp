// Compare driver activation and steady work using a packaged mission and
// Benchmark's normal crew inputs. Signatures exclude timers and renderer state.
#include "../../src/range/benchmark.hpp"
#include "../../src/range/content.hpp"
#include "../../src/range/fleet_probe.hpp"
#include <iostream>
using namespace top::range;

int main(int argc,char** argv) {
    if(argc!=3) throw std::invalid_argument("Expected package manifest and mission ID");
    data::Library lib(argv[1],"",false);
    auto& setup=lib.missions.at(argv[2]);
    BindingScope scope(setup.resolve());
    Scene map(setup.layout,false);
    setup.prepare(map);
    Benchmark run(map);
    auto& fleet=run.state.vehicles;
    auto& v=fleet.truck;
    std::cout<<"vehicles="<<fleet.size()<<'\n';
    auto phase=[&](const char* name,int n,auto action) {
        std::vector<double> times;
        double total=0,physics=0,collision=0;
        uint64_t samples=0,patches=0,signature=14695981039346656037ull;
        auto hash=[&](const auto& bytes){for(unsigned char b:bytes) signature=(signature^b)*1099511628211ull;};
        auto start=v.body.pose.o;
        fleetProbe={};
        for(int i=0;i<n;i++) {
            resetWorkStats();
            vehicleStepMs=0;
            auto now=profileStart();
            action(i);
            times.push_back(millisecondsSince(now));
            total+=times.back();
            physics+=vehicleStepMs;
            collision+=workStats.collision;
            samples+=workStats.heightSamples;
            patches+=workStats.patches;
            hash(fleet.suspensionState());
        }
        hash(run.state.soil.save());
        std::sort(times.begin(),times.end());
        std::cout<<name<<" n="<<n<<" mean="<<total/n<<" p50="<<times[n/2]<<" p95="<<times[n*95/100]
                 <<" p99="<<times[n*99/100]<<" max="<<times.back()<<" vehicle="<<physics/n
                 <<" collision="<<collision/n<<" samples="<<samples<<" patches="<<patches
                 <<" wheel_ms="<<fleetProbe.wheels/n<<" casts="<<fleetProbe.casts
                 <<" direct="<<fleetProbe.direct<<" reuse="<<fleetProbe.reuse
                 <<" state="<<signature<<" distance="<<infantry::length(v.body.pose.o-start)<<std::endl;
    };
    phase("parked",300,[&](int){run.step();});
    phase("enter",350,[&](int i){run.board(i);});
    phase("seat_start",1,[&](int){run.board(350);});
    phase("idle",300,[&](int){run.step();});
    phase("drive",500,[&](int){run.drive(false,false,false,[&](float){return map.world.initialVehicle.body.pose.o.x;});});
    phase("coast",300,[&](int){run.step();});
    phase("brake",300,[&](int){Input in; in.drive.brake=1; run.step(in);});
    phase("reverse",300,[&](int){Input in; in.drive.reverse=true; run.step(in);});
    if(!run.state.player.seated || run.driveTicks!=500) throw std::runtime_error("Incomplete drive");
}
