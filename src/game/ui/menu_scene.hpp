// Player and offscreen checks share this presentation-only scene. Resolve all
// package links before queuing work. Never construct LocalClient or a campaign.
#pragma once
#include "../../range/content.hpp"
#include "../../range/vehicle_view.hpp"
#include "scenic_track.hpp"
#include "sequence.hpp"
#include "../../range/sound.hpp"

namespace top::range::backdrop {
struct Definition {
    std::string id,name,script,preview;
    Track terrain{};
    SessionAssets art;
    Lighting sky;
    std::shared_ptr<const VehicleSpec> chassis;
    int flakes{};
    float idle{},wind{},duration{};
    content::Fields tracks;
    Definition(const content::Catalog& catalog,const content::Record& scene) {
        using namespace data;
        id=scene.id;
        name=scene.require("name");
        auto value=[&](const char* key,float lo,float hi){return float(scene.number(key,lo,hi));};
        terrain={value("road_half_m",1,10),value("bend_m",-15,15),value("rut_m",0,.4f),
                 value("snow",0,1),value("relief_m",0,2),scene.integer("extent_m",32,160),
                 unsigned(scene.integer("seed",1,1000000))};
        art.terrain=resource(catalog,scene,"terrain");
        art.trees=resource(catalog,scene,"trees",true);
        if(!scene.get("vehicle").empty()) {
            auto& v=catalog.link(scene,"vehicle","vehicle");
            bool walk=v.require("entry")=="walk";
            chassis=std::make_shared<VehicleSpec>(vehicle(v,walk,&art));
            art.walkable=walk;
            art.vehicle=v.get("model").empty()?"":resource(catalog,v,"model");
        }
        sky.hour=value("hour",0,24);
        sky.exposure=value("exposure",.01f,4);
        sky.azimuth=value("sun_rotation",-7,7);
        art.overcast=value("overcast",0,1);
        art.visibilityMetres=value("visibility_m",10,5000);
        flakes=scene.integer("flakes",0,4096);
        idle=value("idle",0,1); wind=value("wind",0,1);
        duration=value("loop_s",1,1800);
        for(auto& [key,v]:scene.values) if(key.starts_with("track.")) tracks.emplace(key.substr(6),v);
        if(!scene.get("sequence").empty()) script=resource(catalog,scene,"sequence");
        if(!scene.get("preview").empty()) preview=resource(catalog,scene,"preview");
    }
};

// XAudio2 consumes the same short stereo blocks used by normal play. State is
// local to the backdrop, including wind noise and engine phase.
struct Ambience {
    unsigned seed=137;
    float air{},tone{},gain{};
    void mix(Mixer::Block& samples,float wind,float motor,float level) {
        for(int i=0;i<Mixer::frames;++i) {
            seed=seed*1664525u+1013904223u;
            air+=.017f*((seed>>8)*(1.f/8388608)-1-air);
            gain+=.002f*(motor-gain);
            tone+=2*infantry::pi*26/sampleRate;
            if(tone>2*infantry::pi) tone-=2*infantry::pi;
            float idle=(std::sin(tone)+.58f*std::sin(tone*2)+.25f*std::sin(tone*5))*gain;
            auto value=std::clamp((air*wind*30000+idle*4600)*level,-32767.f,32767.f);
            samples[i*2]=samples[i*2+1]=std::int16_t(value);
        }
    }
};

struct Scene {
    Definition spec;
    Sequence sequence;
    Snapshot pin;
    std::unique_ptr<infantry::Model> person;
    Mesh ground;
    Forest forest;
    Player view;
    Score score{};
    EffectFrame fx;
    Truck prop;
    std::unique_ptr<UtilityModel> model;
    std::vector<RigidDraw> parts;
    std::vector<infantry::BodyVertex> actors;
    std::uint64_t revision{};
    explicit Scene(Definition input,std::stop_token stop={}):spec(std::move(input)),sequence(spec.tracks,spec.script,spec.duration) {
        auto resources=std::make_shared<Bindings>();
        resources->assets=std::make_shared<SessionAssets>(spec.art);
        pin=resources;
        BindingScope scope(pin);
        auto trees=std::make_shared<std::vector<Tree>>();
        spec.terrain.build(ground,*trees,stop);
        if(stop.stop_requested()) return;
        forest=trees;
        view.riding=true;
        if(!sequence.person.keys.empty()) person=std::make_unique<infantry::Model>(false);
        content::check(!spec.chassis || !sequence.vehicle.keys.empty(),"Missing vehicle track");
        if(spec.chassis) {
            prop.definition=spec.chassis;
            prop.type=prop.spec().walkable ? VehicleType::walk : VehicleType::direct;
            prop.wheels.resize(prop.spec().count);
            model=std::make_unique<UtilityModel>(prop.type,spec.art,spec.chassis.get());
        }
        fx.particles.reserve(spec.flakes+24);
    }
    Scene(const Scene&)=delete;
    RenderFrame frame(float t,bool motion=true) {
        float poseTime=motion?t:0;
        auto eye=sequence.camera.at(poseTime);
        view.passengerEye=eye.position;
        view.yaw=eye.yaw; view.pitch=eye.pitch;
        if(!revision || (motion && (sequence.vehicle.keys.size()>1 || person))) {
            actors.clear();
            parts.clear();
            if(model) {
                auto k=sequence.vehicle.at(poseTime);
                auto f=infantry::Frame{k.position}.turn(k.yaw).pitch(k.pitch);
                prop.body.pose=f;
                for(int i=0;i<prop.spec().count;++i) {
                    auto wheel=f.at(prop.spec().mounts[i]);
                    wheel.o.y=spec.terrain.sample(wheel.o.x,wheel.o.z).y+prop.spec().radius;
                    prop.wheels[i].pose=wheel.pitch(-infantry::length(k.position-sequence.vehicle.keys.front().position)/prop.spec().radius);
                }
                model->append(actors,prop,false,&parts);
            }
            if(person) {
                auto k=sequence.person.at(poseTime);
                infantry::Motion m{};
                m.root=infantry::Frame{k.position}.turn(k.yaw);
                m.breathing=std::sin(poseTime*2);
                float step=std::sin(poseTime*6)*saturate(infantry::length(sequence.person.at(poseTime+.02f).position-k.position)*40);
                for(int i:{0,1}) {
                    float sign=i?1.f:-1.f;
                    m.boots[i]=m.root.at({sign*.14f,.09f+std::max(0.f,sign*step)*.1f,sign*step*.31f});
                }
                auto pose=infantry::solvePose(m,{});
                person->baseLayer(pose,actors);
                infantry::appendSection(actors,person->sections[1],pose.chest);
                infantry::appendSection(actors,person->sections[3],pose.head);
            }
            ++revision;
        }
        weather(poseTime,sequence.motor.value(poseTime,spec.idle));
        auto sky=spec.sky;
        sky.exposure*=sequence.light.value(poseTime,1);
        return {view,{},score,false,false,0,0,actors,{},revision,0,fx,sky,{},parts};
    }
    void weather(float time,float motor) {
        fx.particles.clear();
        auto frac=[](float v){return v-std::floor(v);};
        // Integer cycle counts keep the flake pattern continuous at wrap.
        float phase=time/spec.duration;
        float fall=phase*std::max(1.f,std::round(spec.duration*.088f));
        float drift=phase*std::round(spec.duration*.011f);
        float sway=phase*6.283185f*std::round(spec.duration/6.283185f);
        auto camera=infantry::Frame{view.camera()}.turn(view.yaw).pitch(view.pitch);
        for(int i=1;i<=spec.flakes;++i) {
            float depth=.8f+frac(i*.381966f)*23;
            float a=frac(i*.7821f-fall);
            float x=(frac(i*.32713f+drift)-.5f)*2.45f;
            float r=.0035f+.0013f*depth;
            Vec p=camera.point({x*depth+.26f*std::sin(i+sway), (a-.5f)*1.65f*depth,-depth});
            fx.particles.push_back({p,{},{},{r,r,.56f},{9,0,0}});
        }
        if(model && motor>0) for(int i=0;i<24;++i) {
            float a=frac(phase*std::max(1.f,std::round(spec.duration*.41f))+i/24.f);
            Vec p=prop.body.pose.point({1.1f,.75f,-3.6f})+Vec{a*1.5f,a*a*1.7f,.35f*a};
            float r=.11f+.55f*a;
            fx.particles.push_back({p,{},{},{r,r,motor*.16f*(1-a)},{10,a,0}});
        }
    }
};
}
