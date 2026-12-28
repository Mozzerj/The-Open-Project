// Windows diagnostics and the headless flight check use the same two ticks
// per frame. Only pilot inputs are scripted. Dispatch and crew run normally.
#pragma once
#include "benchmark.hpp"

namespace top::range {
struct RescueBenchmark {
    Benchmark& run;
    struct Phase {const char* name;int frames;};
    static constexpr Phase phases[]={{"startup",696},{"outbound",3300},{"collection",1400},
                                     {"return_flight",3100},{"hospital",1700}};
    Vec goal{};
    float floor{},trim=.545f;
    bool home{},descending{},landed{},treated{},boarded{};

    void target(Vec point) {
        const auto& w=run.scene.world;
        goal=point;
        floor=w.support(goal,w.terrain.ground(goal.x,goal.z)+1.f)+run.state.vehicles.truck.cabinLayout()->clearance;
        descending=landed=false;
    }
    explicit RescueBenchmark(Benchmark& b):run(b) {
        const auto& plan=*run.scene.world.response;
        // Keep the loading door facing the first incident on the eastbound leg.
        target(plan.sites.front().point+Vec{0,0,16});
    }
    void tick(){
        Input input;
        switch(run.ticks){
        case 50:run.use(Action::swing);return;
        case 143:run.use(Action::drive);return;
        case 149:run.use(Action::shut);return;
        case 240:input.drive.collective=1;break;
        case 241:input.drive.collective=-1;break;
        }
        if(run.ticks<1392){run.step(input);return;}
        auto& state=run.state;
        const auto& v=state.vehicles.truck;
        const auto& plan=*run.scene.world.response;
        auto phase=state.response.phase;
        if(!state.player.seated || !v.running || phase==RescueDispatch::failed)
            throw std::runtime_error(std::string("Rescue interrupted at ")+v.guidance.label.data());
        if(phase==RescueDispatch::care)treated=true;
        if(!home && phase==RescueDispatch::inbound){
            boarded=v.seat(state.actors.get(plan.patient).host)==plan.patientSeat &&
                    v.seat(state.actors.get(plan.medic).host)==plan.medicSeat;
            home=true;trim=.56f;
            target(plan.hospital);
        }
        const auto& f=v.body.pose;
        auto delta=goal-f.o,velocity=v.body.velocity;
        float distance=std::hypot(delta.x,delta.z),height=f.o.y-floor;
        if(distance<2 && std::hypot(velocity.x,velocity.z)<1)descending=true;
        if(descending && height<.12f && velocity.y<.1f)landed=true;
        auto& stick=input.drive;
        stick.lever=.08f;
        if(!landed){
            // Bounded speed and acceleration keep the benchmark repeatable
            // with the extra passenger mass and changing wind.
            Vec demand=delta*std::min(.32f,20.f/std::max(.1f,distance));
            if(height<5 && distance>100)demand={};
            Vec acc=(demand-velocity)*.81f;
            acc.y=0;
            acc=acc*std::min(1.f,2.2f/std::max(.1f,infantry::length(acc)));
            stick.throttle=infantry::dot(acc,f.z)*.285f;
            stick.steer=-infantry::dot(acc,f.x)*.285f;
            if(distance>100)stick.pedal=std::clamp((home?1.f:-1.f)*f.z.z*.75f,-.4f,.4f);
            float altitude=descending?-.6f:std::clamp(distance*.28f,5.f,31.f);
            float climb=std::clamp((altitude-height)*.55f,height<3?-1.f:-2.6f,4.f);
            trim=std::clamp(trim+.00019f*(climb-velocity.y),.39f,.73f);
            stick.lever=std::clamp(trim+.088f*(climb-velocity.y),.1f,.95f);
        }
        run.step(input);
    }
    Player camera() const {
        auto& s=run.state;
        auto& v=s.vehicles.truck;
        auto p=s.player;
        stationView(p,s.player,&v,Store::player,false,run.scene.collision);
        if(landed){
            // Look down the loading side during collection and transfer.
            auto sign=home?1.f:-1.f;
            p.passengerEye=v.body.pose.o+Vec{5,1.8f,sign*(home?7.f:10.f)};
            auto aim=v.body.pose.o+Vec{0,-.2f,sign*(home?1.f:6.f)}-p.passengerEye;
            p.yaw=std::atan2(aim.x,-aim.z);
            p.pitch=std::atan2(aim.y,std::hypot(aim.x,aim.z));
        }
        return p;
    }
    void verify() const {
        auto& state=run.state;
        if(!treated || !boarded || state.vehicles.truck.guidance.delivered!=1 ||
           state.response.phase!=RescueDispatch::outbound)
            throw std::runtime_error(std::string("Rescue incomplete at ")+state.vehicles.truck.guidance.label.data());
    }
};
}
