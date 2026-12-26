// The launcher and --m04 runner exercise physical commands and ownership on
// the CPU. Synthetic sweeps compare lookup work only, never whole battles.
#include "../../src/range/scene.hpp"
#include "../../src/range/replication.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace top::range;
namespace {
void check(bool ok,const char* message) {if(!ok) throw std::runtime_error(message);}
void claims() {
    ControlPolicy policy;
    Claim claim;
    ReturnKey first{1},second{2};
    check(claim.assign({},first,0,policy),"Initial claim");
    auto old=claim.generation;
    check(!claim.assign(first,second,0,policy),"Duplicate login");
    check(claim.accept(old,1) && !claim.accept(old,1),"Duplicate input");
    claim.drop(10,policy);
    check(claim.held(120009) && !claim.held(120010),"Server time boundary");
    check(!claim.accept(old,2) && !claim.assign({},second,100,policy),"Reserved slot stolen");
    check(claim.assign(first,second,100,policy),"Return denied");
    check(!claim.accept(old,3) && claim.accept(claim.generation,1),"Delayed old input");
    policy.substituteSeconds=5;
    claim.drop(100,policy);
    check(claim.held(5099) && !claim.held(5100) && claim.reserved(5100),"Substitution released claim");
    check(!claim.assign(first,first,120099,policy),"Old credential replay");
    check(claim.assign({},first,120100,policy),"Expired claim");
    policy.substituteSeconds=0;
    claim.drop(120101,policy);
    check(!claim.held(120101) && claim.reserved(120101),"Immediate AI");
}
void conflict() {
    Reservations pool;
    for(int tick=0;tick<64;++tick) {
        pool.begin();
        Input a,b;
        a.transfer.id=b.transfer.id=12;
        Result x{},y{};
        pool.fresh.values.push_back({{-1,12},&a,&x});
        pool.fresh.values.push_back({{-3,12},&b,&y});
        if(tick%3==0) std::reverse(pool.fresh.values.begin(),pool.fresh.values.end());
        pool.settle(tick);
        check((a.transfer.id==12)==(tick%2==0) && (b.transfer.id==12)==(tick%2!=0),"Tie bias");
        check((x==Result::busy)!=(y==Result::busy),"Missing conflict result");
    }
    pool.begin();
    pool.held.values.push_back({-1,7,-1,-4,0});
    Input a,b,c;
    Result x{},y{},z{};
    pool.fresh.values.push_back({{-2,8,-1,-4,0},&a,&x});
    pool.fresh.values.push_back({{-3,9,-1,-4,1},&b,&y});
    pool.fresh.values.push_back({{-5,7},&c,&z});
    pool.settle(0);
    check(x==Result::busy && y==Result::ok && z==Result::busy,"Wound or supply lock");
}
void driving() {
    Scene scene(Scene::Layout::grid,false);
    RangeState s(nullptr,true);
    auto& v=s.vehicles.truck;
    auto def=std::make_shared<VehicleSpec>(v.spec());
    def->alternateDriver=1;
    v.definition=def;
    int host=s.actors.get(infantry::guardId).host;
    v.occupants[0]=Store::player;
    v.occupants[1]=host;
    v.reconcileDriver();
    auto& w=scene.world;
    auto group=v.driving;
    auto crew=CrewStep{s.vehicles,w,scene.collision,s.player,s.health,s.actors,s.inventory,s.objects};
    auto pilot=s.actors.motion(host);
    pilot.seated=s.player.seated=true;
    pilot.deck=def->seats[1];
    s.player.deck=def->seats[0];
    pilot.vehicleHost=s.player.vehicleHost=v.host;
    Input request,consent;
    request.use={{v.host},Action::requestDrive,s.inventory.revision};
    consent.use={{v.host},Action::grantDrive,s.inventory.revision};
    crew.command(pilot,host,request,false);
    check(v.driving==group && v.requestedBy==host,"Unapproved handover");
    crew.command(s.player,Store::player,consent,false);
    check(v.driving.owner==host && v.occupants[0]==Store::player && v.occupants[1]==host,"Seat moved");
    Input throttle;
    throttle.remoteDrive=true;
    throttle.driveGeneration=group.generation;
    throttle.keys=forward;
    crew.command(pilot,host,throttle,false);
    check(!crew.pedals.throttle,"Old drive input survived");
    throttle.driveGeneration=v.driving.generation;
    crew.command(pilot,host,throttle,false);
    check(crew.pedals.throttle==1,"New operator denied");
    auto rev=v.driving.generation;
    check(v.handover(Store::player,rev,TransferMode::administrator,w.control,true,2)==Decision::denied,"GM policy");
    v.emergencyAllowed=w.control.emergency=true;
    check(v.handover(Store::player,rev,TransferMode::emergency,w.control,true,1)==Decision::denied,"Healthy takeover");
    v.operatorIncapacitated=true;
    check(v.handover(Store::player,rev,TransferMode::emergency,w.control,true,1)==Decision::accepted && v.lastOverride==1,"Emergency denial");
    w.control.gameMaster=true;
    check(v.handover(host,rev,TransferMode::administrator,w.control,true,2)==Decision::stale,"Delayed override");
    check(v.handover(host,v.driving.generation,TransferMode::administrator,w.control,true,2)==Decision::accepted,"GM grant");
}
void interrupted() {
    Scene scene(Scene::Layout::grid,false);
    RangeState s(nullptr,true);
    auto id=infantry::guardId;
    int host=s.actors.get(id).host;
    infantry::Patient p;
    p.add({infantry::Part::forearm,-1,{},{},0,.08f,.0001f});
    s.actors.replicatePatient(host,p);
    Input use;
    use.use={{host,infantry::siteOf(p.wounds.front())},Action::dress,s.inventory.revision};
    infantry::MotionOrder order{s.actors.handle(id),use};
    check(s.tick(scene.world,scene.collision,{},{&order,1}),"Treatment tick");
    auto& actor=s.participants.at(id);
    check(actor.care.active(),"Treatment did not start");
    auto supply=actor.care.supply;
    auto origin=actor.care.origin;
    actor.interrupt();
    check(!actor.care.active() && s.inventory.where(supply)==origin &&
          !s.actors.patient(host)->wounds.front().dressed,"Uncommitted work survived disconnect");
}
void sweep(size_t count) {
    using namespace std::chrono;
    std::vector<infantry::MotionOrder> commands(count);
    std::vector<infantry::Body> bodies(count);
    for(size_t i=0;i<count;++i) {
        bodies[i].handle={1,i,1};
        commands[count-1-i]={bodies[i].handle,Input{}};
        commands[count-1-i].intent.mx=int(i+1);
    }
    infantry::OrderIndex index;
    for(bool indexed:{false,true}) {
        std::array<double,201> sample{};
        std::uint64_t sum=0;
        for(size_t tick=0;tick<sample.size();++tick) {
            std::swap(commands[0],commands[tick%count]);
            auto start=steady_clock::now();
            if(indexed) index.build(commands,bodies);
            for(auto& b:bodies) {
                if(indexed) {
                    auto* intent=index.find(commands,b.handle);
                    check(intent && intent->mx==int(b.handle.slot+1),"Wrong lookup");
                    sum+=intent->mx;
                } else {
                    auto i=std::find_if(commands.begin(),commands.end(),[&](auto& c){return c.target==b.handle;});
                    check(i!=commands.end() && i->intent.mx==int(b.handle.slot+1),"Wrong reference");
                    sum+=i->intent.mx;
                }
            }
            sample[tick]=duration<double,std::micro>(steady_clock::now()-start).count();
        }
        check(sum==count*(count+1)/2*sample.size(),"Work mismatch");
        std::sort(sample.begin(),sample.end());
        std::cout<<"orders="<<count<<" indexed="<<indexed<<" p50/p95/p99_us="<<sample[100]<<"/"<<sample[190]<<"/"<<sample[198]<<" sum="<<sum<<"\n";
    }
    ++commands.front().target.generation;
    index.build(commands,bodies);
    check(!index.find(commands,commands.front().target),"Stale generation resolved");
}
}
int main() {
    claims();
    conflict();
    driving();
    interrupted();
    for(auto n:{38,132,264,628}) sweep(n);
    std::cout<<"PASS command identity, expiry, ties, care interruption and control groups\n";
}
