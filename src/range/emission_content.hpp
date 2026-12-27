// Included by content.hpp inside range::data. The normal catalogue resolves
// inherited package links and permissions before these typed values are used.
inline Emission emission(const Record& r,std::string_view expected) {
    check(r.require("shape")==expected,r.id+" wrong emitter shape for "+std::string(expected));
    Emission e;
    auto number=[&](const char* key,float& field,double lo,double hi) {
        if(r.values.contains(key)) field=float(r.number(key,lo,hi));
    };
    e.enabled=flag(r,"enabled");
    e.duration=r.integer("duration_ticks",1,60000);
    e.delay=r.integer("delay_ticks",0,60000);
    e.rgb={float(r.number("red",0,1)),float(r.number("green",0,1)),float(r.number("blue",0,1))};
    e.radius=float(r.number("radius_m",.0001,5));
    e.power=float(r.number("radiance",0,1024));
    e.halo=float(r.number("halo",1,24));
    e.shutter=float(r.number("shutter_s",0,.05));
    number("light",e.light,0,10000);
    number("range_m",e.range,.1,1000);
    number("gravity",e.gravity,0,100);
    number("drag",e.drag,0,100);
    number("wind",e.drift,0,4);
    number("speed_mps",e.speed,0,200);
    number("bounce",e.bounce,0,1);
    number("spread",e.spread,0,2);
    number("interval_s",e.interval,.01,1);
    number("smoke_m",e.smoke,.001,5);
    if(r.values.contains("trail_samples")) e.trails=r.integer("trail_samples",0,64);
    if(expected=="burst")
        check(e.duration<=1000 && e.delay<=1000 && r.integer("count",0,256)*r.integer("capacity",1,4096)<=131072,
              r.id+" excessive spark budget");
    return e;
}
inline void compileEmitters(EmitterSet& out,const Catalog& c,const Record& fx,const Record& mission,
                            const StockPlan& stock,int legacyCount) {
    auto& table=out.impacts;
    if(fx.values.contains("chips")) table.chips=fx.integer("chips",0,6);
    if(fx.values.contains("clouds")) table.clouds=fx.integer("clouds",0,32);
    if(fx.values.contains("mark_ticks")) {
        table.lifetime=fx.integer("mark_ticks",0,360000);
        table.capacity=fx.integer("mark_capacity",1,8192);
        table.cellLimit=fx.integer("marks_per_cell",1,512);
        table.snow=float(fx.number("snow_mm",.01,500));
        table.water=float(fx.number("water_mm",.01,500));
        table.ice=float(fx.number("ice_mm",.01,500));
        table.mud=float(fx.number("mud_fraction",0,1));
    }
    for(auto& [key,id]:fx.values) if(key.starts_with("material.")) {
        auto slot=impactRole(key.substr(9));
        check(slot!=Skin::automatic,fx.id+" reserved material role");
        auto& r=c.link(fx,key,"impact_material");
        auto& a=table.rows[int(slot)];
        a.tint={float(r.number("red",0,1)),float(r.number("green",0,1)),float(r.number("blue",0,1))};
        a.cloud=float(r.number("cloud_m",0,2));
        a.chip=float(r.number("chip_m",0,.2));
        a.stretch=float(r.number("stretch",.1,10));
        a.bounce=float(r.number("restitution",0,.95));
        a.speed=float(r.number("speed_mps",.1,20));
        a.mark=float(r.number("mark_m",0,.25));
        a.gain=float(r.number("gain",0,2));
        a.pitch=float(r.number("pitch",.25,3));
        a.ring=flag(r,"ring");
        a.sparks=flag(r,"sparks");
    }
    out.sparkCount=legacyCount;
    if(!fx.get("sparks").empty()) {
        auto& r=c.link(fx,"sparks","emitter");
        out.sparks=emission(r,"burst");
        out.sparkCount=r.integer("count",0,256);
        out.burstLimit=r.integer("capacity",1,4096);
        out.vehicleMetal=flag(fx,"vehicle_metal");
        out.wheelMetal=flag(fx,"wheel_metal");
    }
    for(auto& p:stock.rounds) {
        auto& r=c.lookup(p.key,"ammunition");
        out.ammunition.push_back(r.get("emitter").empty()?out.tracer:emission(c.link(r,"emitter","emitter"),"streak"));
    }
    for(auto& [key,value]:mission.values) if(key.starts_with("flare.") && !value.empty()) {
        auto& r=c.link(mission,key,"flare_launch");
        auto vector=[&](std::string prefix) {
            auto v=[&](char axis){return float(r.number(prefix+axis,-100000,100000));};
            return Vec{v('x'),v('y'),v('z')};
        };
        auto e=emission(c.link(r,"emitter","emitter"),"flare");
        check(out.launches.size()<256,mission.id+" too many scheduled flares");
        out.launches.push_back({e,vector("position_"),vector("velocity_"),r.integer("tick",0,2147483647)});
    }
    std::stable_sort(out.launches.begin(),out.launches.end(),[](auto& a,auto& b){return a.tick<b.tick;});
}
