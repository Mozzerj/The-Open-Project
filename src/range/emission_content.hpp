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
    auto& air=out.air;
    air.enabled=fx.values.contains("atmosphere") && flag(fx,"atmosphere");
    if(air.enabled) {
        auto colour=[](const Record& r) {
            return Vec{float(r.number("red",0,1)),float(r.number("green",0,1)),float(r.number("blue",0,1))};
        };
        int i=0;
        for(auto role:{"screen","dust","soot"}) {
            auto& r=c.link(fx,role,"smoke_profile");
            air.media[i++]={colour(r),float(r.number("radius_m",.1,3)),float(r.number("growth_mps",0,3)),
                float(r.number("drift",0,2)),float(r.number("rise_mps",-4,5)),float(r.number("decay",.05,5)),
                float(r.number("extinction",.01,12)),float(r.number("turbulence",0,1))};
        }
        auto& b=c.link(fx,"combustion","combustion_profile");
        air.fuel=float(b.number("fuel",.1,3600)); air.burn=float(b.number("burn",.01,10));
        air.heat=float(b.number("heat",0,5)); air.interval=b.integer("interval_ticks",10,500);
        check(air.interval%10==0,b.id+" interval must be a multiple of ten ticks");
        auto& f=c.link(fx,"flames","flame_profile");
        air.flame=colour(f); air.power=float(f.number("power",0,60));
        air.size=float(f.number("size_m",.05,6)); air.embers=f.integer("embers",0,16);
        auto& h=c.link(fx,"heat","heat_profile");
        air.melt=float(h.number("melt_mm_s",0,100));
        air.cool=float(h.number("cool",.01,5)); air.injury=float(h.number("injury",0,1));
        air.inhalation=float(h.number("inhalation",0,1)); air.haze=float(h.number("haze",0,1));
        auto& s=c.link(fx,"spread","spread_profile");
        air.spread=flag(s,"enabled"); air.wide=flag(s,"wide");
        air.ignition=float(s.number("ignition_s",.1,120)); air.distance=float(s.number("distance_m",.5,6));
        for(auto& [key,value]:s.values) if(key.starts_with("fuel.")) {
            auto role=impactRole(key.substr(5));
            check(role!=Skin::automatic,s.id+" invalid fuel material");
            air.fuels[int(role)]=flag(s,key);
        }
        air.wet=float(s.number("wet_limit",0,1));
        auto& v=c.link(fx,"sensors","sensor_response");
        air.visible=float(v.number("visible",.1,10)); air.infrared=float(v.number("infrared",0,10));
        air.laser=float(v.number("laser",0,10)); air.cutoff=float(v.number("cutoff",.001,.5));
        for(auto& [key,value]:mission.values) if(key.starts_with("air.") && !value.empty()) {
            auto& r=c.link(mission,key,"air_source");
            auto type=r.require("medium");
            check(type=="smoke" || type=="dust" || type=="soot" || type=="fire",r.id+" unknown medium");
            auto pos=[&](const char* axis){return float(r.number(axis,-100000,100000));};
            check(air.releases.size()<128,mission.id+" excessive simultaneous sources");
            air.releases.push_back({{pos("x"),pos("y"),pos("z")},type=="smoke"?Medium::smoke:
                type=="dust"?Medium::dust:type=="soot"?Medium::soot:Medium::fire,
                r.integer("tick",0,2147483647),r.integer("duration_ticks",1,360000)});
        }
    }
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
