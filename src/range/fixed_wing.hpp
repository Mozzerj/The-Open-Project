// VehiclePhysics combines these aerodynamic loads with propulsion and Jolt
// contacts. The airframe stays dynamic throughout taxi, flight and landing.
#pragma once
#include "rotorcraft.hpp"

namespace top::range {
// Same 100 Hz control tick and atmosphere convention as flightLoads().
// Local +Z is forward, +X left, +Y up. All angles are radians.
inline AirLoads wingLoads(Truck& v,DriveInput in,const World& world) {
    const auto& spec=*v.spec().wing;
    auto& flight=v.flight;
    float step=.01f*spec.rate;
    auto slew=[step](float& actual,float demand) {
        actual+=std::clamp(std::clamp(demand,-1.f,1.f)-actual,-step,step);
    };
    slew(flight.elevator,in.elevator);
    slew(flight.aileron,in.aileron);
    slew(flight.rudder,in.pedal);

    const auto& f=v.body.pose;
    Vec wind=world.breeze;
    float temp=v.spec().ambientC;
    if(auto soil=world.terrain.soil;soil && soil->weather.layout) {
        auto weather=soil->weather.air(f.o.x,f.o.z);
        wind={weather.windX,0,weather.windZ};
        temp=weather.temperature;
    }
    float rho=1.225f*std::exp(-std::max(0.f,f.o.y)/8500.f)*288.15f/std::max(180.f,273.15f+temp);
    auto project=[&](Vec u){return Vec{infantry::dot(u,f.x),infantry::dot(u,f.y),infantry::dot(u,f.z)};};
    auto rotate=[&](Vec u){return f.x*u.x+f.y*u.y+f.z*u.z;};
    Vec air=project(v.body.velocity-wind),spin=project(v.body.spin);
    flight.airspeed=infantry::length(air);
    flight.alpha=flight.airspeed>0?std::atan2(-air.y,air.z):0;
    float drag=spec.dragArea+spec.gearArea*(1-saturate(flight.retraction));
    Vec force=air*(-.5f*rho*flight.airspeed*drag),moment{};
    auto liftLaw=v.spec().curve(sim::lift);
    for(const auto& panel:spec.surfaces) {
        // Only chordwise and normal velocity load the panel. Local angular
        // velocity gives each side its own incidence and produces rate damping.
        const bool lost=!v.loose.empty() && panel.section>=0 && v.missing(panel.section);
        if(lost && panel.retainedArea==0) continue;
        Vec arm=panel.centre-v.centre;
        Vec flow=air+infantry::cross(spin,arm);
        float normal=panel.vertical?flow.x:flow.y;
        float speed=std::sqrt(flow.z*flow.z+normal*normal);
        if(speed==0) continue;
        float incidence=lost ? panel.incidence : panel.incidence+panel.pitch*flight.elevator+
                        panel.roll*flight.aileron+panel.yaw*flight.rudder;
        float angle=std::atan2(-normal,std::abs(flow.z))+(flow.z<0?-incidence:incidence);
        float magnitude=std::abs(angle);
        // Linear lift to the authored stall angle, then decay to broadside
        // drag. The signed chord projection also removes lift in pure heave.
        float separated=saturate((magnitude-panel.stall)/(.5f*infantry::pi-panel.stall));
        float demand=saturate(magnitude/panel.stall);
        float lift=panel.slope*panel.stall*(liftLaw?(*liftLaw)(demand):demand);
        lift=std::copysign(lift,angle)*(1-separated)*(1-separated)*flow.z/speed;
        float resistance=panel.induced*lift*lift+separated*separated;
        // The basis vectors have length speed. Multiplying by one more
        // factor of speed supplies dynamic pressure without normalisation.
        float scale=.5f*rho*panel.area*speed;
        if(lost) scale*=panel.retainedArea;
        float across=scale*(lift*flow.z-resistance*normal);
        float along=scale*(-lift*normal-resistance*flow.z);
        Vec load=panel.vertical?Vec{across,0,along}:Vec{0,across,along};
        force=force+load;
        moment=moment+infantry::cross(arm,load);
    }
    return {rotate(force),rotate(moment)};
}
}
