// Player and offscreen checks share this presentation-only scene. Resolve all
// package links before queuing work. Never construct LocalClient or a campaign.
#pragma once
#include "../../range/content.hpp"
#include "../../range/vehicle_view.hpp"
#include "menu_events.hpp"
#include "menu_drive.hpp"
#include "../../range/sound.hpp"

namespace top::range::backdrop {
struct Definition {
    std::string id,name,preview;
    std::shared_ptr<const data::Mission> mission;
    int ticks{};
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
    Definition(const data::Library& library,const std::string& key) : mission(library.backgrounds.at(key)) {
        auto& catalog=library.catalog;
        auto& scene=catalog.lookup(key,"mission");
        using namespace data;
        id=scene.id;
        name=scene.require("name");
        auto value=[&](const char* key,float lo,float hi){return float(scene.number(key,lo,hi));};
        art=mission->paths;
        if(mission->hasVehicle) chassis=mission->fleet.front().config;
        if(!scene.get("tail").empty()) {
            rear=emission(catalog.link(scene,"tail","emitter"),"streak");
            tail={value("tail_x",0,20),value("tail_y",-20,20),value("tail_z",-30,30)};
            brakeGain=value("brake_gain",1,10);
        }
        if(scene.values.contains("exhaust_x"))
            exhaust={value("exhaust_x",-20,20),value("exhaust_y",-20,20),value("exhaust_z",-30,30)};
        sky={mission->hour,art.exposure,mission->azimuth};
        flakes=art.snowflakes;
        idle=value("idle",0,1); wind=value("wind",0,1);
        duration=value("loop_s",1,60);
        ticks=int(std::round((scene.values.contains("record_s")?value("record_s",.01f,duration):duration)*100));
        headlights=scene.values.contains("headlights") && flag(scene,"headlights");
        shadows=art.flareShadows;
        if(scene.values.contains("still_s")) stillTime=value("still_s",0,duration);
        for(auto& l:art.emitters.launches) content::check(l.tick<duration*100,id+" flare outside loop");
        for(auto& [key,v]:scene.values) if(key.starts_with("burst.") && !v.empty()) {
            content::check(chassis && bursts.size()<8 && !scene.get("effects").empty(),id+" burst requires vehicle, effects and at most eight groups");
            bursts.emplace_back(catalog,catalog.link(scene,key,"scene_burst"),duration);
        }
        for(auto& [key,v]:scene.values) if(key.starts_with("track.")) tracks.emplace(key.substr(6),v);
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
    PlaybackTracks sequence;
    Snapshot pin;
    std::unique_ptr<infantry::Model> person;
    Mesh ground;
    Forest forest;
    Player view;
    Score score{};
    Events events;
    Weather climate;
    Drive drive;
    size_t lastTick{};
    void place(float time) {
        lastTick=drive.tick(time);
        drive.apply(prop,lastTick);
    }
    Truck prop;
    std::unique_ptr<UtilityModel> model;
    std::vector<RigidDraw> parts;
    std::vector<infantry::BodyVertex> actors;
    std::uint64_t revision{};
    explicit Scene(Definition input,std::stop_token stop={}):spec(std::move(input)),sequence(spec.tracks,spec.duration) {
        pin=spec.mission->resolve();
        BindingScope scope(pin);
        top::range::Scene stage(spec.mission->layout,true,stop);
        if(stop.stop_requested()) return;
        spec.mission->prepare(stage);
        ground=std::move(stage.mesh);
        forest=stage.world.forest;
        climate.begin(stage.world.soilArea.climate);
        view.riding=true;
        if(!sequence.person.keys.empty()) person=std::make_unique<infantry::Model>(false);
        drive.record(stage.world,spec.ticks,sequence.camera,stop);
        if(stop.stop_requested()) return;
        if(spec.chassis) {
            prop=stage.world.initialVehicle;
            prop.panels={};
            model=std::make_unique<UtilityModel>(prop.type,spec.art,spec.chassis.get());
            prop.running=spec.headlights;
            events.prepare(spec.bursts,prop,stage,[&](float t){place(t);});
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
        if(!revision || drive.tick(poseTime)!=lastTick || person) {
            actors.clear();
            parts.clear();
            if(model) {
                place(poseTime);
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
        auto sky=spec.sky;
        sky.hour=std::fmod(sky.hour+poseTime*spec.mission->rate,24.f);
        events.flow=sky.environment(&climate,eye.position,spec.art.wind);
        auto& fx=events.sample(poseTime,prop);
        float intensity=sequence.lamps.value(poseTime,1);
        if(model && intensity>0 && spec.rear && spec.rear->enabled) {
            float brake=drive.samples.empty()?0:drive.samples[lastTick].brake;
            for(float sign:{-1.f,1.f})
                fx.luminous(prop.body.pose.point({sign*spec.tail.x,spec.tail.y,spec.tail.z}),{},
                            *spec.rear,intensity*std::lerp(1.f,spec.brakeGain,brake));
        }
        weather(fx,poseTime,motor(poseTime));
        Headlamps lamps;
        if(model && intensity>0 && spec.headlights) {
            lamps.add(prop);
            if(lamps.count) lamps.vectors[0][3]*=intensity;
        }
        sky.finish(fx,eye.position,sequence.light.value(poseTime,1),spec.shadows);
        RenderFrame frame{view,{},score,false,false,0,0,actors,{},revision,0,fx,sky,lamps,parts};
        frame.rigidRevision=revision;
        return frame;
    }
    void weather(EffectFrame& fx,float time,float motor) {
        if(climate.layout) fx.snowfall(climate,view.camera(),int(time*100),spec.flakes);
        else fx.ambientSnow(view,time,spec.duration,spec.flakes);
        auto frac=[](float v){return v-std::floor(v);};
        float phase=time/spec.duration;
        if(model && motor>0) for(int i=0;i<24;++i) {
            float a=frac(phase*std::max(1.f,std::round(spec.duration*.41f))+i/24.f);
            auto& origin=drive.samples.empty()?prop.body.pose:
                drive.poses[drive.tick(time-a*.85f)*(1+prop.wheels.size())];
            Vec p=origin.point(spec.exhaust)+events.flow*(a*.85f)+Vec{0,a*a*1.7f,0};
            float r=.11f+.55f*a;
            fx.particles.push_back({p,{},{},{r,r,motor*.16f*(1-a)},{10,a,0}});
        }
    }
};
}
