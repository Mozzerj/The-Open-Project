// Player and offscreen checks share this presentation-only scene. Resolve all
// package links before queuing work. Never construct LocalClient or a campaign.
#pragma once
#include "../../range/content.hpp"
#include "../../range/vehicle_view.hpp"
#include "scenic_track.hpp"
#include "menu_events.hpp"
#include "menu_drive.hpp"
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
    std::vector<Burst> bursts;
    bool headlights{},shadows{};
    float stillTime{};
    Vec exhaust{1.1f,.75f,-3.6f},tail{};
    std::optional<Emission> rear;
    float brakeGain=1;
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
        if(!scene.get("tail").empty()) {
            rear=emission(catalog.link(scene,"tail","emitter"),"streak");
            tail={value("tail_x",0,20),value("tail_y",-20,20),value("tail_z",-30,30)};
            brakeGain=value("brake_gain",1,10);
        }
        if(scene.values.contains("exhaust_x"))
            exhaust={value("exhaust_x",-20,20),value("exhaust_y",-20,20),value("exhaust_z",-30,30)};
        sky.hour=value("hour",0,24);
        sky.exposure=value("exposure",.01f,4);
        sky.azimuth=value("sun_rotation",-7,7);
        art.overcast=value("overcast",0,1);
        art.visibilityMetres=value("visibility_m",10,5000);
        flakes=scene.integer("flakes",0,4096);
        idle=value("idle",0,1); wind=value("wind",0,1);
        duration=value("loop_s",1,1800);
        headlights=scene.values.contains("headlights") && flag(scene,"headlights");
        shadows=scene.values.contains("flare_shadows") && flag(scene,"flare_shadows");
        if(scene.values.contains("still_s")) stillTime=value("still_s",0,duration);
        if(scene.values.contains("wind_x")) art.wind.x=value("wind_x",-100,100);
        if(scene.values.contains("wind_z")) art.wind.z=value("wind_z",-100,100);
        if(!scene.get("effects").empty()) presentationProfiles(catalog,scene,art,StockPlan{});
        for(auto& l:art.emitters.launches) content::check(l.tick<duration*100,id+" flare outside loop");
        for(auto& [key,v]:scene.values) if(key.starts_with("burst.") && !v.empty()) {
            content::check(chassis && bursts.size()<8 && !scene.get("effects").empty(),id+" burst requires vehicle, effects and at most eight groups");
            bursts.emplace_back(catalog,catalog.link(scene,key,"scene_burst"),duration);
        }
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
    void mix(Mixer::Block& samples,float wind,float motor,float level,Ears engine) {
        for(int i=0;i<Mixer::frames;++i) {
            seed=seed*1664525u+1013904223u;
            air+=.017f*((seed>>8)*(1.f/8388608)-1-air);
            gain+=.002f*(motor-gain);
            tone+=2*infantry::pi*(22+motor*13)/sampleRate;
            if(tone>2*infantry::pi) tone-=2*infantry::pi;
            float idle=(std::sin(tone)+.58f*std::sin(tone*2)+.25f*std::sin(tone*5))*gain;
            for(int ch=0;ch<2;++ch) {
                float value=samples[i*2+ch]+air*wind*30000+idle*6500*engine.gain[ch];
                samples[i*2+ch]=std::int16_t(std::clamp(value*level,-32767.f,32767.f));
            }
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
    Events events;
    Key lastPose{};
    std::vector<float> travel;
    Drive drive;
    size_t lastTick{};
    void place(Key k,float time) {
        if(!drive.samples.empty()) {
            lastTick=drive.tick(time);
            drive.apply(prop,lastTick);
            return;
        }
        auto f=infantry::Frame{k.position}.turn(k.yaw).pitch(k.pitch);
        prop.body.pose=f;
        auto& keys=sequence.vehicle.keys;
        auto next=std::upper_bound(keys.begin(),keys.end(),k.time,[](float t,const Key& a){return t<a.time;});
        size_t i=size_t(next-keys.begin()-1);
        float distance=travel[i];
        if(next!=keys.end()) distance=std::lerp(distance,travel[i+1],(k.time-keys[i].time)/(next->time-keys[i].time));
        for(int j=0;j<prop.spec().count;++j) {
            auto wheel=f.at(prop.spec().mounts[j]);
            wheel.o.y=spec.terrain.sample(wheel.o.x,wheel.o.z).y+prop.spec().radius;
            prop.wheels[j].pose=wheel.pitch(-distance/prop.spec().radius);
        }
    }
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
        std::vector<std::array<Vec,3>> road;
        spec.terrain.build(ground,*trees,stop,sequence.drive.keys.empty()?nullptr:&road);
        if(stop.stop_requested()) return;
        forest=trees;
        view.riding=true;
        if(!sequence.person.keys.empty()) person=std::make_unique<infantry::Model>(false);
        content::check(!spec.chassis || !sequence.vehicle.keys.empty(),"Missing vehicle track");
        content::check(sequence.drive.keys.empty() || spec.chassis,"Drive requires a vehicle");
        if(spec.chassis) {
            // Construct every component slot from this package's chassis,
            // including those queried by the impact tracer.
            prop=Truck(spec.chassis->walkable?VehicleType::walk:VehicleType::direct,{},spec.chassis);
            prop.panels={};
            model=std::make_unique<UtilityModel>(prop.type,spec.art,spec.chassis.get());
            prop.running=spec.headlights;
            if(!sequence.drive.keys.empty()) {
                drive.record(prop,sequence.vehicle.keys.front(),sequence.drive,std::move(road),stop);
                if(stop.stop_requested()) return;
            }
            float distance=0;
            auto previous=sequence.vehicle.keys.front().position;
            for(auto k:sequence.vehicle.keys) {
                auto d=k.position-previous;
                distance+=std::copysign(infantry::length(d),infantry::dot(d,infantry::Frame{}.turn(k.yaw).z));
                travel.push_back(distance);
                previous=k.position;
            }
            events.prepare(spec.bursts,prop,[&](float t){place(sequence.vehicle.at(t),t);});
        }
    }
    Scene(const Scene&)=delete;
    float motor(float t) const {
        float level=sequence.motor.value(t,spec.idle);
        if(drive.samples.empty()) return level;
        float revs=drive.samples[drive.tick(t)].rpm;
        return level*(.55f+.45f*saturate(revs/spec.chassis->maxRpm));
    }
    RenderFrame frame(float t,bool motion=true) {
        float poseTime=motion?t:spec.stillTime;
        auto eye=sequence.camera.at(poseTime);
        view.passengerEye=eye.position;
        view.yaw=eye.yaw; view.pitch=eye.pitch;
        auto k=sequence.vehicle.at(poseTime);
        if(!revision || drive.tick(poseTime)!=lastTick || person || (model && (k.position!=lastPose.position || k.yaw!=lastPose.yaw || k.pitch!=lastPose.pitch))) {
            actors.clear();
            parts.clear();
            if(model) {
                place(k,poseTime);
                lastPose=k;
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
        auto& fx=events.sample(poseTime,prop);
        float intensity=sequence.lamps.value(poseTime,1);
        if(model && intensity>0 && spec.rear && spec.rear->enabled) {
            float brake=drive.samples.empty()?0:drive.samples[lastTick].brake;
            for(float sign:{-1.f,1.f})
                fx.luminous(prop.body.pose.point({sign*spec.tail.x,spec.tail.y,spec.tail.z}),{},
                            *spec.rear,intensity*std::lerp(1.f,spec.brakeGain,brake));
        }
        weather(fx,poseTime,motor(poseTime));
        auto sky=spec.sky;
        sky.exposure*=sequence.light.value(poseTime,1);
        Headlamps lamps;
        if(model && intensity>0 && spec.headlights) {
            lamps.add(prop);
            if(lamps.count) lamps.vectors[0][3]*=intensity;
        }
        if(spec.shadows && fx.brightestFlare.intensity>0 && sky.sunlight().y<0) {
            auto& l=*std::max_element(fx.lights.begin(),fx.lights.end(),[](auto& a,auto& b){return a.intensity<b.intensity;});
            auto d=l.point-eye.position;
            if(l.point==fx.brightestFlare.point && d.y>0 && d.x*d.x+d.z*d.z>.01f)
                sky.nightCaster=infantry::unit(d);
        }
        RenderFrame frame{view,{},score,false,false,0,0,actors,{},revision,0,fx,sky,lamps,parts};
        frame.rigidRevision=revision;
        return frame;
    }
    void weather(EffectFrame& fx,float time,float motor) {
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
            auto& origin=drive.samples.empty()?prop.body.pose:
                drive.poses[drive.tick(time-a*.85f)*(1+prop.wheels.size())];
            Vec p=origin.point(spec.exhaust)+spec.art.wind*(a*.85f)+Vec{0,a*a*1.7f,0};
            float r=.11f+.55f*a;
            fx.particles.push_back({p,{},{},{r,r,motor*.16f*(1-a)},{10,a,0}});
        }
    }
};
}
