// particles.hpp and smoke.hpp use this file to describe a rendered frame independently of the graphics backend.
// Mesh references and SoilView spans let the renderer borrow geometry without copying it.
#pragma once
#include "player.hpp"
#include "../content/model.hpp"
#include "animation.hpp"
#include <span>
#include <numbers>
#include "mesh.hpp"
#include "rigid_surface.hpp"
#include "landscape.hpp"
#include "score.hpp"
#include "soil_view.hpp"
#include "moon.hpp"
#include "atmosphere.hpp"

namespace top::range {
enum class ParticleKind { dust=1, smoke, spray, clod, flash, spark, mark, soil, luminous=11, trail=12, volume=14 };
// One immutable instance per live particle, shared by both projections.
struct ParticleSprite {
    Vec point,variation,velocity;
    Vec extent; // half width, half height, opacity
    Vec style;  // material, age in seconds, soft depth flag
    bool operator==(const ParticleSprite&) const = default;
};
// Reserve three lampData vectors per pair in uniforms.glsl.
struct Headlamps {
    static constexpr int capacity=32;
    std::array<std::array<float,4>,3*capacity> vectors{};
    int count{};
    void add(const Truck& vehicle) {
        if(!vehicle.running || count==capacity) return;
        const auto& f=vehicle.body.pose;
        const auto& spec=vehicle.spec();
        if(spec.lampPower<=0) return;
        auto l=spec.lamp;
        auto left=f.point({-l.x,l.y,l.z}),right=f.point(l);
        auto axis=infantry::unit(f.z-f.y*spec.lampDip);
        vectors[3*count]={left.x,left.y,left.z,spec.lampPower};
        vectors[3*count+1]={right.x,right.y,right.z,spec.lampOuter};
        vectors[3*count+2]={axis.x,axis.y,axis.z,spec.lampInner};
        ++count;
    }
};
struct Light {
    Vec point; float intensity;
    Vec colour{2.9f,1.65f,.69f};
    float inverseRange2{};
};
struct LightBatch {
    std::array<std::array<float,4>,4> position{},tint{};
    int count{};
    explicit LightBatch(std::span<const Light> input) {
        std::array<Light,4> top{};
        for(auto l:input) for(auto& slot:top) if(l.intensity>slot.intensity) std::swap(l,slot);
        for(auto& l:top) if(l.intensity>0) {
            position[count]={l.point.x,l.point.y,l.point.z,l.intensity};
            tint[count++]={l.colour.x,l.colour.y,l.colour.z,l.inverseRange2};
        }
    }
};
struct EffectFrame {
    std::vector<ParticleSprite> particles;
    // One immutable 5-vec3 instance per burst. In tick order, modulo 65536.
    std::vector<ParticleSprite> bursts,debris;
    Vec wind{};
    std::array<float,4> hot{};
    // Clouds follow the reserved chip vertices in the shared shader.
    static constexpr int cloudStart=72;
    float clock{};
    // Only a flare can borrow the directional cascades in a night preview.
    Light brightestFlare{};
    unsigned overflow{};
    std::array<std::array<float,4>,4> burstParameters() const {
        const auto& e=assets().emitters.sparks;
        return {{{e.rgb.x,e.rgb.y,e.rgb.z,e.power*assets().opacityScale},{e.radius*assets().sizeScale,e.halo,e.shutter,e.speed},
            {e.gravity,e.bounce,e.spread,e.duration*.01f},{e.drift,float(e.delay),wind.x,wind.z}}};
    }
    void illuminate(Vec at,const Emission& e,float fade) {
        if(e.light*fade>0) lights.push_back({at,e.light*fade,e.rgb,1/(e.range*e.range)});
    }
    void luminous(Vec at,Vec segment,const Emission& e,float fade) {
        if(fade<=0) return;
        particles.push_back({at,e.rgb,segment,{e.radius,e.halo,e.power*fade},
                             {float(ParticleKind::luminous),0,0}});
        illuminate(at,e,fade);
    }
    bool soft{};
    Vec flow{};
    std::vector<Light> lights;
    // Environments without a calendar can author a repeating snow shower.
    void ambientSnow(const Player& view,float time,float period,int budget) {
        if(!budget) return;
        auto frac=[](float v){return v-std::floor(v);};
        // Integer cycle counts keep the flake pattern continuous at wrap.
        float phase=time/period;
        float fall=phase*std::max(1.f,std::round(period*.088f));
        float drift=phase*std::round(period*.011f);
        float sway=phase*6.283185f*std::round(period/6.283185f);
        auto camera=infantry::Frame{view.camera()}.turn(view.yaw).pitch(view.pitch);
        for(int i=1;i<=budget;++i) {
            float depth=.8f+frac(i*.381966f)*23;
            float a=frac(i*.7821f-fall);
            float x=(frac(i*.32713f+drift)-.5f)*2.45f;
            float r=.0035f+.0013f*depth;
            Vec p=camera.point({x*depth+.26f*std::sin(i+sway), (a-.5f)*1.65f*depth,-depth});
            particles.push_back({p,{},{},{r,r,.56f},{9,0,0}});
        }
    }
    // A world-aligned repeating volume stays stationary through camera
    // rotation. One bounded sprite stream serves both the lens and main view.
    void snowfall(const Weather& weather,Vec eye,std::int64_t tick,int budget) {
        if(!weather.layout || !budget) return;
        auto air=weather.air(eye.x,eye.z);
        float cold=saturate(.5f-.5f*(air.temperature-weather.layout->freezingPoint));
        int count=int(budget*cold*saturate(air.precip/3));
        if(!count) return;
        double t=tick*.01;
        auto wrap=[](double v) {return float(v-32*std::floor(v/32+.5));};
        float dx=wrap(t*.24*air.windX-eye.x),dz=wrap(t*.24*air.windZ-eye.z);
        float dy=wrap(-t*1.3-eye.y);
        for(int i=1;i<=count;++i) {
            Vec delta{wrap(i*13.477+dx),wrap(i*9.771+dy),wrap(i*23.149+dz)};
            float d2=infantry::dot(delta,delta);
            if(d2<.25f || d2>=256) continue;
            float r=.0045f+.0011f*std::sqrt(d2);
            particles.push_back({eye+delta,{},{},{r,r,.7f*saturate((256-d2)/108)},{9,0,0}});
        }
    }
};

struct WeaponView {
    int ammo,reserve,shots;
    float reload,flash;
    bool showMagazine=true;
    Fittings fittings{};
};

// Mission lighting sampled at the completed simulation tick. Solar hours
// use an idealised equinox path, independent of camera and frame rate.
struct Lighting {
    float hour=12;
    float exposure=1;
    float azimuth{};
    // Two 12-bit samples per exact integer float keep the shared fragment
    // uniform block small. These are presentation samples, never contacts.
    Vec weatherMap{},waves{0,1,0};
    // Downwind octant, bounded phase, surface strength and crest limit.
    // A negative strength retains the original preset and pond behaviour.
    std::array<float,4> lakeMotion{0,0,-1,0};
    void water(const SessionAssets& art,const Weather* weather,std::int64_t tick,std::int64_t offset) {
        constexpr double tau=2*std::numbers::pi;
        double t=tick*.01*art.ripple;
        waves={float(std::fmod(t,tau)),art.waterAbsorption,art.foam};
        lakeMotion={0,0,-1,0};
        if(art.waterMotion==WaterMotion::legacy) return;
        Vec wind=art.wind;
        float strength=0;
        switch(art.waterMotion) {
        case WaterMotion::weather:
            // Sample the shared mission focus, never the camera. A short
            // trailing window softens fronts without history or frame lag.
            if(weather && weather->layout && weather->layout->fronts.empty()) {
                wind={weather->layout->breezeX,0,weather->layout->breezeZ};
            } else if(weather && weather->layout) {
                wind={};
                for(int dt:{0,100,200,300}) {
                    auto air=weather->layout->observer({},std::max<std::int64_t>(0,tick+offset-dt));
                    wind.x+=air.windX*.25f;
                    wind.z+=air.windZ*.25f;
                }
            }
            strength=saturate(std::hypot(wind.x,wind.z)/11.f);
            break;
        case WaterMotion::calm: strength=.045f; break;
        case WaterMotion::breeze: strength=.22f; break;
        case WaterMotion::moderate: strength=.56f; break;
        case WaterMotion::chop: strength=1.f; break;
        default: break;
        }
        float direction=std::atan2(wind.z,wind.x)*float(8/tau);
        lakeMotion={direction<0 ? direction+8 : direction,float(std::fmod(.1*t,tau)),
                    strength*art.waveScale,art.waveHeight};
    }
    Vec grassMotion{}; // Maximum X/Z bend in prototype metres and phase.
    static constexpr float maxGrassBend=.075f;
    // The fourth component holds six independent 4-bit ice samples.
    std::array<std::array<float,4>,24> seasons{};
    // Only take the constant branch when every decoded snow sample
    // agrees. Keep the full interpolation as soon as a front arrives.
    float foliageSnow() const {
        if(weatherMap.z<=0) return 1;
        int value=-1;
        for(auto sample:seasons) for(float pair:{sample[0],sample[1],sample[2]}) {
            for(int bits:{4,16}) {
                int code=std::min(9,(int(pair)>>bits)&15);
                if(value>=0 && code!=value) return -1;
                value=code;
            }
        }
        return value/9.f;
    }
    // Use the mission clock for celestial motion. Only the ground samples
    // below need the slower water simulation.
    void seasonalHour(const Climate& m,double t) {
        float span=12+m.daySwing*float(m.clock.season(t,m.peakDay));
        float offset=hour-12;
        float duration=std::abs(offset)<=span*.5f ? 12*std::abs(offset)/span :
            6+12*(std::abs(offset)-span*.5f)/(24-span);
        hour=12+std::copysign(duration,offset);
    }
    void conditions(const Weather& weather) {
        if(!weather.layout) return;
        auto& m=*weather.layout;
        weatherMap={m.originX,m.originZ,6/m.half};
        auto code=[&](int i,int& ice) {
            int x=(2*(i%12)+1)*m.side/24,z=(2*(i/12)+1)*m.side/24;
            auto& w=weather.cells[z*m.side+x];
            auto nibble=[](float v){return int(saturate(v)*15+.5f);};
            int wet=nibble(w.soil/m.capacity);
            // Keep centimetre steps at thaw and 5 cm steps in deep
            // snow without enlarging the shared weather uniform.
            float mm=w.snow*m.snowRatio;
            int cover=std::min(15,int(std::min(mm*.1f,9.f)+std::max(0.f,mm-90)*.02f+.5f));
            // Separate ice from liquid so thaw never flips a whole cell
            // between the two finishes. Both fit in the existing std140 slot.
            int pool=nibble(std::sqrt(saturate(w.pond/12)));
            ice|=nibble(std::sqrt(saturate(w.ice/12)))<<(4*(i%6));
            return wet+16*cover+256*pool;
        };
        for(int i=0;i<24;++i) {
            int ice=0;
            for(int j=0;j<3;++j) {
                int a=6*i+2*j,first=code(a,ice);
                seasons[i][j]=float(first+4096*code(a+1,ice));
            }
            seasons[i][3]=float(ice);
        }
    }
    // Only a local flare can use the second projection alongside moonlight.
    static constexpr float nearShadow=24,farShadow=160;
    Vec nightCaster{};
    Moon moon{};
    float front{};
    Vec environment(const Weather* weather,Vec eye,Vec wind,std::int64_t ticks=0,float cover=0) {
        moon={};
        front=0;
        // Drive both views from the same fixed clock. One phase per frame
        // keeps the instance buffer static through gusts and on pause.
        auto motion=[&](Vec flow) {
            float speed=std::hypot(flow.x,flow.z);
            float gain=std::min(.017f*assets().grassSway,maxGrassBend/std::max(.001f,speed));
            grassMotion={flow.x*gain,flow.z*gain,float(ticks%400)*.01570796327f};
            return flow;
        };
        const Climate* clock=assets().skyOnly.get();
        if(weather && weather->layout) {
            conditions(*weather);
            clock=weather->layout.get();
            auto air=weather->layout->observer(eye,ticks);
            front=air.cloud;
            wind={air.windX,0,air.windZ};
        }
        if(!clock) return motion(wind);
        const auto& m=*clock;
        double elapsed=m.clock.elapsed(ticks);
        seasonalHour(m,elapsed);
        float dusk=saturate(-sunlight().y*12);
        if(dusk>0 && m.moonGain>0) {
            moon=Moon::sample(m,elapsed,azimuth,std::max(cover,front));
            moon.light*=dusk;
            moon.disc*=dusk;
        }
        return motion(wind);
    }
    // LightBatch keeps the strongest local light in slot zero.
    void finish(const EffectFrame& fx,Vec eye,float gain,bool shadows) {
        exposure*=gain;
        nightCaster={};
        if(!shadows || fx.brightestFlare.intensity<=0 || fx.lights.empty() || sunlight().y>=0) return;
        auto& first=*std::max_element(fx.lights.begin(),fx.lights.end(),
            [](auto& a,auto& b){return a.intensity<b.intensity;});
        Vec d=first.point-eye;
        if(first.inverseRange2>0) {
            float reach=(moon.light>0 ? nearShadow : farShadow)+1/std::sqrt(first.inverseRange2);
            if(infantry::dot(d,d)>reach*reach) return;
        }
        if(first.point==fx.brightestFlare.point && d.y>0 && d.x*d.x+d.z*d.z>.01f)
            nightCaster=infantry::unit(d);
    }
    bool lunarShadows() const { return moon.light>0; }
    bool sharedShadows() const { return lunarShadows() && nightCaster.y>0; }
    Vec caster() const { return lunarShadows() ? moon.direction : nightCaster.y>0 ? nightCaster : sunlight(); }
    // RGB is incident sunlight in linear space. W is the simple sky's
    // cover. A volumetric cloud field already projects its own shadow.
    std::array<float,4> daylight(float height) const {
        const auto& s=assets();
        float rise=saturate(height/.055f);
        rise*=rise*(3-2*rise);
        float cover=s.volume.clouds() ? 0.f : std::max(s.overcast,front*rise);
        if(height<=0) return {0,0,0,cover};
        // Evaluate the low-sun optical path once for both projections.
        // Broken cover admits shafts of sun. Full cover leaves a weak key.
        float path=-1.f/std::max(.033f,height);
        float key=rise*(1-.90f*cover*cover);
        return {1.22f*std::exp(.066f*path)*key,1.20f*std::exp(.12f*path)*key,
                1.18f*std::exp(.20f*path)*key,cover};
    }
    Vec sunlight() const {
        float a=(hour-12)*infantry::pi/12;
        Vec s=infantry::unit(Vec{-.74f,.68f,.38f}*std::cos(a)+Vec{-.38f,0,-.74f}*std::sin(a));
        float c=std::cos(azimuth),r=std::sin(azimuth);
        return {c*s.x+r*s.z,s.y,c*s.z-r*s.x};
    }
};
// Borrowed from one presentation instance through the synchronous draw.
struct RigidDraw {
    const Mesh* mesh;
    infantry::Frame pose;
    const RigidSurface* surface{};
    Vec pattern(size_t index) const {
        if(surface) return surface->pattern[index];
        auto& v=(*mesh)[index];
        return v.material==5.25f ? Vec{} : v.pos;
    }
};
// A borrowed pose describes both colour and shadow passes. Only the
// observer's own head and gripping hands are replaced in first person.
struct Dressed {
    infantry::Pose joints;
    unsigned layers{},hidden{};
    model::Look look{};
    // Zero means immediate (first person, previews and unscheduled callers).
    struct Sample {
        std::uint64_t world{},slot{},generation{},period{};
        int rate{};
        bool operator==(const Sample&) const = default;
    } sample;
    bool operator==(const Dressed&) const = default;
};
struct RenderFrame {
    const Player& player;
    WeaponView gun;
    const Score& score;
    bool pip,review;
    float bearing,distance;
    std::span<const infantry::BodyVertex> actors,local;
    std::uint64_t actorRevision;
    int lowerCount;
    const EffectFrame& fx;
    Lighting lighting{};
    Headlamps lamps{};
    std::span<const RigidDraw> rigid{};
    std::span<const SoilView::Section> soil{};
    unsigned modelVersion{};
    const island::Pages* scenery{};
    unsigned pending{};
    const island::Understory* understory{};
    const Soil* marks{};
    uint64_t coverRevision{},rigidRevision{};
    std::int64_t animationTick{};
    std::span<const Dressed> characters{};
    std::span<const ActorSurface> actorSurfaces{};
    // Both projections share the eye's extinction. Sample the moving
    // front at the eye instead of snapping between weather cell centres.
    Atmosphere atmosphereView() const {
        return atmosphere(lighting.front,animationTick+(marks?marks->environmentTicks:0));
    }
    // The range is a mission property, independent of view distance or zoom.
    std::array<std::array<float,4>,4> volumeUniforms() const {
        auto w=atmosphereView();
        if(!w.enabled()) return {};
        auto& v=*w.profile;
        return {{{v.base,v.height,1/v.period,v.field ? v.extinction : 0},
                 {w.offset.x,w.offset.z,v.range,float(v.steps)},
                 {v.mistLevel,1/v.mistHeight,v.mistExtinction,v.shadow},
                 {v.scattering,v.detail,assets().emitters.air.visible,1}}};
    }
    Vec airProfile() const {
        const auto& s=assets();
        bool enabled=s.volume.enabled || scenery || s.overcast>0;
        return {enabled ? airExtinction(lighting.front) : 0,s.upperHaze,1.f/s.fogHeight};
    }
};
} // namespace top::range
