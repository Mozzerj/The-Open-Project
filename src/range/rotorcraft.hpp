// VehiclePhysics supplies the current rigid body, weather and collision queries.
// SI units throughout. One mean inflow state per main disc, no blade bodies.
// Local +Z is forward, +X is left. Outputs are world forces and moments.
#pragma once
#include "world.hpp"
namespace top::range {
struct AirLoads {Vec force{},moment{};};
template<class Trace>
AirLoads flightLoads(Truck& v,DriveInput input,const World& world,Trace trace){
    constexpr float dt=.01f,pi=infantry::pi;
    auto& a=*v.spec().aircraft;
    auto& r=v.rotor;
    auto& f=v.body.pose;
    auto project=[&](Vec u){return Vec{infantry::dot(u,f.x),infantry::dot(u,f.y),infantry::dot(u,f.z)};};
    auto rotate=[&](Vec u){return f.x*u.x+f.y*u.y+f.z*u.z;};
    auto& b=v.body;
    if(input.trim && a.allowPedal)r.trim=!r.trim;
    if(input.sas && a.allowSas)r.sas=!r.sas;
    // Capture the commanded cyclic, then wait for spring sticks to centre.
    // Releasing force trim and tapping instant trim share this path.
    auto limitStick=[](float n){return std::clamp(n,-1.f,1.f);};
    float deflection=std::max(std::abs(input.throttle),std::abs(input.steer));
    if(input.clearTrim){r.trimRoll=r.trimPitch=0;r.centring=false;}
    else if(a.allowTrim && (input.setTrim || (r.forceHeld && !input.forceTrim))){
        r.trimPitch=limitStick(r.trimPitch+input.throttle);
        r.trimRoll=limitStick(r.trimRoll+input.steer);
        r.centring=true;
    }
    r.forceHeld=input.forceTrim && a.allowTrim;
    if(deflection<.04f)r.centring=false;
    input.throttle=limitStick(r.trimPitch+(r.centring?0.f:input.throttle));
    input.steer=limitStick(r.trimRoll+(r.centring?0.f:input.steer));
    float sas=r.sas && a.allowSas?a.assist*v.function(a.stabiliser):0;
    if(input.hover && !r.hover && a.allowHover && v.speed()<=a.hoverSpeed){
        r.target=f.o;r.hoverPower=r.collective;r.hover=true;
    }else if(input.hover)r.hover=false;
    if(!v.running || sas<=0 || !v.function(a.main) || !v.function(a.tail) ||
       !v.function(a.gear) || r.speed<a.rpm*pi/40 || r.forceHeld || deflection>.12f ||
       std::abs(input.collective)>.01f)r.hover=false;
    float step=a.collectiveRate*dt;
    if(r.hover){
        // The controller only moves the same cyclic and collective as the
        // pilot. Close position feedback through measured world velocity.
        auto error=r.target-f.o;
        auto demand=project(error*a.hoverGain-b.velocity*(1.8f*std::sqrt(a.hoverGain)));
        input.throttle=std::clamp(sas*demand.z/9.81f,-.75f,.75f);
        input.steer=std::clamp(-sas*demand.x/9.81f,-.75f,.75f);
        r.hoverPower=saturate(r.hoverPower+dt*.015f*std::clamp(error.y,-2.f,2.f));
        float desired=saturate(r.hoverPower+.09f*demand.y);
        r.collective+=std::clamp(desired-r.collective,-step,step);
    }else if(input.lever>=0 && !input.collective)r.collective=saturate(input.lever);
    else r.collective=saturate(r.collective+limitStick(input.collective)*step);
    r.spool=std::clamp(r.spool+(v.running?1:-1)*dt/a.spool,0.f,1.f);
    float power=0;
    for(auto& motor:a.engines)power+=motor.watts*v.output(motor.slot);
    power*=v.function(a.gear)*r.spool;
    if(!v.running)power=0;
    const float nominal=a.rpm*(pi/30);
    Vec wind=world.breeze;
    float temp=v.spec().ambientC;
    if(auto soil=world.terrain.soil;soil && soil->weather.layout){
        auto weather=soil->weather.air(f.o.x,f.o.z);
        wind={weather.windX,0,weather.windZ};
        temp=weather.temperature;
    }
    float rho=1.225f*std::exp(-std::max(0.f,f.o.y)/8500.f)*288.15f/std::max(180.f,273.15f+temp);
    Vec air=project(b.velocity-wind),rate=project(b.spin);
    float horizontal=std::hypot(air.x,air.z);
    float speed=r.speed/nominal;
    float disc=pi*a.radius*a.radius;
    float base=a.maxLift*(rho/1.225f)*speed*speed*v.function(a.main);
    float hover=std::sqrt(std::max(0.f,base*r.collective/(2*rho*disc)));
    float ratio=horizontal/std::max(1.f,hover);
    float through=hover/std::sqrt(.5f*ratio*ratio+std::sqrt(1+.25f*ratio*ratio*ratio*ratio));
    r.inflow+=(through-r.inflow)*dt/a.response;
    // Average support under the disc so moving past an edge is continuous.
    r.ground=0;
    if(speed>.05f && f.y.y>0){
        float span=2*a.radius;
        auto hub=f.point(a.hub);
        for(auto side:{f.x,f.x*(-1),f.z,f.z*(-1)}){
            auto gap=trace(hub+side*(a.radius*.55f),Vec{0,-span,0});
            r.ground+=.25f*saturate(1-gap)*f.y.y;
        }
    }
    float descent=-air.y/std::max(1.f,hover);
    float risk=saturate(1-std::abs(descent-1.2f))*saturate(1-horizontal/12)*saturate(hover/5);
    r.vortex+=(risk-r.vortex)*dt*2;
    float translation=1+.18f*saturate(1-r.inflow/std::max(hover,1.f));
    float axial=std::clamp(1-air.y*.038f,.35f,1.45f);
    auto liftLaw=v.spec().curve(sim::lift);
    r.lift=base*(liftLaw?(*liftLaw)(r.collective):r.collective*translation*axial)*(1+a.effect*r.ground)*(1-a.vortex*r.vortex);
    // The governor can only supply available shaft torque. The freewheel
    // lets descending airflow replenish energy when the drive falls behind.
    float induced=r.lift*(r.inflow*a.induced+std::max(0.f,air.y));
    float drag=a.profile*speed*speed*speed+induced;
    r.autoPower=a.autorotate*std::max(0.f,-air.y-r.inflow)*base*(.16f+.35f*r.collective);
    float demand=(drag-r.autoPower)/std::max(.15f*nominal,r.speed);
    float torque=std::clamp(demand+(nominal*r.spool-r.speed)*a.inertia*3,0.f,power/nominal);
    r.speed=std::max(0.f,r.speed+(torque-demand)*dt/a.inertia);
    r.angle=std::fmod(r.angle+r.speed*dt,2*pi);
    r.tailAngle=std::fmod(r.tailAngle+r.speed*a.tailRatio*dt,2*pi);
    v.rpm=r.speed*(30/pi);
    r.power=power>0?saturate(torque*nominal/power):0;
    float burn=0;
    auto consumption=v.spec().curve(sim::fuel);
    for(auto& motor:a.engines)if(v.running && v.output(motor.slot)>0)
        burn+=motor.idle+(motor.full-motor.idle)*(consumption?(*consumption)(r.power):r.power);
    v.fuel=std::max(0.,v.fuel-dt*(burn/3600+v.spec().leak*(1-v.function(2))));
    v.temperatureC+=((v.running?v.spec().operatingC:temp)-v.temperatureC)*dt/v.spec().thermalSeconds;
    // Stability augmentation commands the same bounded cyclic and tail as
    // the pilot. Zero cyclic levels attitude, without cancelling drift.
    auto cyclic=[&](float pilot,float tilt,float spin){
        return a.cyclic*std::clamp(pilot-sas*(tilt+spin*.36f),-1.f,1.f);
    };
    r.pitch+=(cyclic(input.throttle,-f.z.y,rate.x)-r.pitch)*dt/a.response;
    r.roll+=(cyclic(input.steer,f.x.y,rate.z)-r.roll)*dt/a.response;
    float limit=a.tailForce*speed*speed*v.function(a.tail)*(rho/1.225f);
    float compensate=r.trim?torque/(-a.fan.z):0;
    float side=std::clamp(limit*(limitStick(input.pedal)+rate.y*sas*.3f)-compensate,-limit,limit);
    Vec tail{side,0,0};
    // Counter the lateral tail thrust with the automatic pedal mixer.
    // Keep the full unbalanced force when the helper is switched off.
    float bank=r.trim?std::clamp(-side/std::max(r.lift,1.f),-.12f,.12f):0;
    Vec lift=infantry::unit(Vec{bank-r.roll,1,r.pitch})*r.lift;
    auto resistance=[&](float u,float area){return -.5f*rho*area*u*std::abs(u);};
    Vec resistanceForce{resistance(air.x,a.drag.x),resistance(air.y,a.drag.y),resistance(air.z,a.drag.z)};
    Vec moment=infantry::cross(a.hub-v.centre,lift)+infantry::cross(a.fan-v.centre,tail);
    if(sas>0){
        // Neutralise static payload and tail moments within cyclic authority.
        // Large offsets still cost control authority and can overwhelm it.
        float reserve=a.cyclic*std::max(0.f,a.hub.y-v.centre.y)*r.lift;
        moment.x-=std::clamp((v.centre.z-a.hub.z)*lift.y,-reserve,reserve);
        moment.z-=std::clamp((a.hub.x-v.centre.x)*lift.y-(a.fan.y-v.centre.y)*side-
                              (a.hub.y-v.centre.y)*bank*lift.y,-reserve,reserve);
    }
    moment.y-=torque;
    moment=moment-rate*(v.mass*a.damping);
    return {rotate(lift+tail+resistanceForce),rotate(moment)};
}
}
