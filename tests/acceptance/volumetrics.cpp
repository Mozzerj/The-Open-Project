// The Linux and Windows regression runners use the public catalogue and a
// temporary mod to compare the volume bake, sight paths and view invalidation.
#include "../../src/range/content.hpp"
#include "../../src/range/surface_data.hpp"
#include "../../src/range/smoke.hpp"
#include <chrono>
#include <iostream>
using namespace top::range;
using top::content::check;
namespace fs=std::filesystem;

int main() try {
    using Clock=std::chrono::steady_clock;
    auto path=fs::temp_directory_path()/("top-vol-"+std::to_string(Clock::now().time_since_epoch().count()));
    check(fs::create_directory(path),"Cannot create volume fixture");
    struct Remove { fs::path path; ~Remove(){std::error_code error;fs::remove_all(path,error);} } cleanup{path};
    std::ofstream(path/"weather.json")<<R"({
      "id":"public","version":"1","requires":{"core":"1"},"definitions":{
        "field":{"preset":"core.layered_weather"},
        "local":{"preset":"core.winter","volumetrics":"public.field"},
        "stock":{"preset":"core.winter","volumetrics":"core.layered_weather"},
        "same":{"preset":"core.grid","environment":"public.stock"},
        "probe":{"preset":"core.grid","environment":"public.local"},
        "off":{"preset":"public.probe","provider.weather":"disabled"},
        "winter":{"preset":"public.local","calendar_year":2028,"calendar_month":1,
                  "calendar_day":11,"latitude_deg":60.2,"longitude_deg":20.4,
                  "snowflakes":100,"daylight_swing_h":8,"overcast":0},
        "fixed":{"preset":"public.off","environment":"public.winter","hour":21,"hours_per_second":1}
      }})";
    data::Library library("assets/package.json",path,false);
    auto& config=library.missions.at("public.probe");
    check(!config.paths.volume.field,"Discovery allocated the field");
    library.missions.at("public.off").install();
    check(!atmosphere(nullptr,0,{}).enabled() && !assets().volume.field,"Provider disable");
    auto& fixed=library.missions.at("public.fixed");
    fixed.install();
    check(assets().skyOnly && !fixed.climate.clock.year && !assets().snowflakes &&
          !assets().volume.enabled && assets().wind==Vec{},"Disabled weather started simulation");
    Lighting night{21},laterNight{22},afternoon{16};
    night.environment(nullptr,{},assets().wind);
    laterNight.environment(nullptr,{},assets().wind,100);
    afternoon.environment(nullptr,{},assets().wind,1900);
    check(night.moon.light>.7f && night.moon.direction!=laterNight.moon.direction &&
          afternoon.sunlight().y<0 && !night.weatherMap.z,"Lost moving moon or short winter day");
    library.missions.at("public.same").install();
    auto stock=assets().volume.field;
    auto start=Clock::now();
    config.install();
    double bake=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    auto& v=assets().volume;
    check(v.field && stock && *stock==*v.field && v.field->size()==2*1024*1024,"Provider parity");
    Lighting open,front;
    front.front=1;
    check(!assets().skyOnly && open.daylight(.6f)==front.daylight(.6f),
          "Leaked calendar or second attenuation on volumetric clouds");
    for(auto [name,value]:{std::pair{"samples","49"},{"mist_height_m","0"},{"coverage","-1"},
                           {"thickness_m","10001"},{"seed","3.14"}}) {
        auto bad=library.catalog.records.at("public.field");
        bad.values[name]=value;
        bool rejected=false;
        try {(void)data::compileVolume(bad);} catch(const std::exception& e) {
            rejected=std::string(e.what()).find(name)!=std::string::npos;
        }
        check(rejected,"Invalid field accepted or no field name");
    }
    auto air=atmosphere(nullptr,0,{});
    check(air.transmission({},{})==1 && air.transmission({},{0,1,0},0)==1,"Zero response");
    check(std::abs(Atmosphere::mistMean(-1,1)-(1-std::exp(-1.f)))<.00001f,"Cross valley plane");
    float peak=0;
    Vec sample;
    for(int i=0;i<32;++i) for(int j=0;j<32;++j) {
        Vec at{(i-16)*v.period/32,v.base+.5f*v.height,(j-16)*v.period/32};
        float density=air.cloudDensity(at);
        if(density>peak){peak=density;sample=at;}
    }
    check(peak>.35f && std::abs(air.cloudDensity(sample+Vec{v.period,0,-v.period})-peak)<.0001f,
          "Periodic field or density");
    auto later=atmosphere(nullptr,1000,sample);
    check(std::abs(later.cloudDensity(sample+assets().wind*(10*v.drift))-peak)<.0001f,"Wind drift");
    Vec a=sample-Vec{0,v.height,0},b=sample+Vec{0,v.height,0};
    check(air.cloudDepth(a,{1,0,0},200)==0 && air.cloudDepth(b,{1,0,0},200)==0,"Outside layer");
    float t=air.transmission(a,b);
    check(t<.9f && std::abs(air.transmission(b,a)-t)<.0001f,"Reversed column");
    check(air.transmission(a,b,.35f)>t && air.transmission(a,b,1.1f)<t,"Sensor response");
    check(air.cloudDepth(sample,{1,0,0},25)>0,"Inside layer");
    double reference=0;
    for(int i=0;i<4096;++i) reference+=air.cloudDensity(a+Vec{0,v.height*2*(i+.5f)/4096,0});
    reference*=v.height*2*v.extinction/4096;
    check(std::abs(t-air.transmission(a,b)*std::exp(air.cloudDepth(a,{0,1,0},2*v.height)-reference))<.01,
          "High-resolution column comparison");
    Player player;
    Score score;
    EffectFrame fx;
    RenderFrame frame{player,{},score,false,false,0,-1,{},{},0,0,fx};
    SmokeGrid grid;
    Vec centre=player.renderEye()+player.gaze()*150;
    fx.particles.push_back({centre,{},{},{1,1,1},{14,2,.4f}});
    grid.prepare(frame,1);
    check(grid.cells.size()==1 && grid.cells[0].style.y==2 && fx.particles[0].velocity.x==0 &&
          std::abs(grid.cells[0].velocity.x+air.transmission(player.renderEye(),centre,assets().emitters.air.visible)-1)<.00001f,
          "Foreground air must tint the local plume without changing its optical depth");
    SurfaceData::SkyHistory history;
    auto update=[&]{return history.update(frame,1920,1080,air.air);};
    check(update()==1 && update()>1,"Stationary reuse");
    player.yaw+=.02f;
    check(update()==1,"Camera turn retained history");
    player.observing=true;
    check(update()==1 && update()==1,"Lens retained history");
    player.observing=false;
    frame.animationTick+=50;
    check(update()==1,"Clock jump retained history");
    fx.lights.push_back({{0,0,0},37});
    check(update()==1 && update()==1,"Flash retained history");
    auto bench=[&](Vec from){
        double result=0;
        auto then=Clock::now();
        for(int i=0;i<100000;++i) result+=air.transmission(from,from+Vec{10.f+i%801,0,float((i*97)%300)});
        auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-then).count();
        std::cout<<"100000 sight paths "<<elapsed<<" ms checksum "<<result<<'\n';
    };
    std::cout<<"Mission resolve including "<<v.field->size()<<" field bytes "<<bake<<" ms\n";
    bench({});bench(sample);
    std::cout<<"PASS public profiles, disabled provider, wind, inside, outside, sensors and sky reuse\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
