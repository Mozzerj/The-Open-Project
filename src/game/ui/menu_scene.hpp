// Player and offscreen checks share this presentation-only scene. Resolve all
// package links before queuing work. Never construct LocalClient or a campaign.
#pragma once
#include "../../range/content.hpp"
#include "../../range/vehicle_view.hpp"
#include "menu_events.hpp"
#include "../../range/loose_view.hpp"
#include "../../range/first_person.hpp"
#include "../../range/fire_view.hpp"
#include "../../range/soil_view.hpp"
#include "../../range/landscape.hpp"
#include "../../range/sound.hpp"

namespace top::range::backdrop {
struct Definition {
    std::string id,name,preview;
    std::shared_ptr<const data::Mission> mission;

    SessionAssets art;
    Lighting sky;
    std::shared_ptr<const VehicleSpec> chassis;
    int flakes{};
    float idle{},wind{},duration{};
    content::Fields tracks;
    std::vector<Burst> bursts;
    bool headlights{},shadows{};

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
        headlights=scene.values.contains("headlights") && flag(scene,"headlights");
        shadows=art.flareShadows;
        if(scene.values.contains("still_s")) (void)value("still_s",0,duration); // legacy preview metadata
        for(auto& l:art.emitters.launches) content::check(l.tick<duration*100,id+" flare outside loop");
        for(auto& [key,v]:scene.values) if(key.starts_with("burst.") && !v.empty()) {
            content::check(chassis && bursts.size()<8 && !scene.get("effects").empty(),id+" burst requires vehicle, effects and at most eight groups");
            auto& b=bursts.emplace_back(catalog,catalog.link(scene,key,"scene_burst"),duration);
            content::check(b.vehicle<mission->fleet.size(),id+" missing burst vehicle");
            art.emitters.ammunition.push_back(b.tracer);
            b.profile=unsigned(art.emitters.ammunition.size());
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
    std::unique_ptr<top::range::Scene> stage;
    std::unique_ptr<RangeState> state;
    std::unique_ptr<island::Landscape> landscape;
    SoilView soil;
    Mesh ground;
    Forest forest;
    Player view;
    Events events;
    struct People {
        infantry::Model patrol{true},guard{false};
        infantry::FirstPerson body{patrol};
    };
    std::unique_ptr<People> people;
    std::vector<UtilityModel> models;
    std::vector<RigidDraw> parts;
    std::vector<ActorSurface> actorSurfaces;
    DynamicMesh actors;
    uint64_t revision{};
    explicit Scene(Definition input,std::stop_token stop={}):spec(std::move(input)),sequence(spec.tracks,spec.duration) {
        if(stop.stop_requested()) return;
        pin=spec.mission->resolve(0,&spec.art);
        BindingScope scope(pin);
        if(stop.stop_requested()) return;
        stage=std::make_unique<top::range::Scene>(spec.mission->layout,true,stop);
        if(stop.stop_requested()) return;
        spec.mission->prepare(*stage);
        ground=std::move(stage->mesh);
        auto& world=stage->world;
        forest=world.forest;
        if(world.terrain.streamed) landscape=std::make_unique<island::Landscape>();
        if(world.rangeActors || !sequence.person.keys.empty()) people=std::make_unique<People>();
        view.riding=true;
        restart();
        for(size_t i=0;i<state->vehicles.size();++i) {
            if(stop.stop_requested()) return;
            auto& v=state->vehicles.at(i);
            models.emplace_back(v.type,i?spec.art.fleet.at(i-1):spec.art,&v.spec());
        }
    }
    Scene(const Scene&)=delete;
    Truck& prop() const {return state->vehicles.truck;}
    void restart() {
        auto& world=stage->world;
        state=std::make_unique<RangeState>(nullptr,world.casualty);
        state->initialise(world);
        state->cameraHost.emplace().vehicles.resize(state->vehicles.size());
        state->script.advance(*world.script,state->scriptInput(&world));
        state->scriptReady=true;
        content::check(state->cameraHost->cameraChanged,"Call mission.camera on start");
        if(!state->script.seats.empty()) {
            content::check(world.rangeActors,"Initial seats require actors");
            startCrew(state->script,state->actors,state->vehicles,world);
        }
        events.sounds.clear();
        events.lastAudio=-1;
        events.fired=0;
        soil={};
    }
    float motor(float t) const {
        if(!spec.chassis) return 0;
        return sequence.motor.value(t,spec.idle)*(.55f+.45f*saturate(prop().rpm/spec.chassis->maxRpm));
    }
    void advance(float t) {
        auto target=int64_t(std::round(t*100));
        if(target<state->contacts.tick) restart();
        while(state->contacts.tick<target) {
            auto first=state->contacts.total();
            events.launch(spec.bursts,*state);
            if(!state->tick(stage->world,stage->collision,{})) throw std::runtime_error("Background tick rejected");
            events.impacts(state->contacts,first);
        }
        auto& camera=*state->cameraHost;
        view.passengerEye={camera.x,camera.y,camera.z};
        view.yaw=camera.yaw;
        view.pitch=camera.pitch;
    }
    const island::Pages* stream(int w,int h) {
        return &landscape->update(view.camera(),view.gaze(),view.earAxis(),float(w)/h,h/1.24f,
            spec.art.landscapeRange,spec.art.landscapePixels,1,&state->soil,0);
    }
    RenderFrame frame(float t,bool motion=true,int w=1280,int h=720) {
        if(!motion) t=state->contacts.tick*.01f;
        advance(t);
        auto& s=*state;
        auto& fleet=s.vehicles;
        auto eye=view.camera();
        actors.clear();
        parts.clear();
        actorSurfaces.clear();
        Headlamps lamps;
        float power=sequence.lamps.value(t,1);
        for(size_t i=0;i<fleet.size();++i) {
            auto& v=fleet.at(i);
            models[i].append(actors,v,false,&parts,&actorSurfaces);
            if(spec.headlights && power>0) lamps.add(v);
        }
        for(int i=0;i<int(lamps.count);++i) lamps.vectors[3*i][3]*=power;
        if(people) for(auto& b:s.actors.view().bodies)
            soldierModel(actors,b.role==infantry::Role::patrol?people->patrol:people->guard,b,s.inventory,people->body.undershirt);
        // Older creator packages can still pose one decorative extra.
        if(!sequence.person.keys.empty()) {
            auto k=sequence.person.at(t);
            infantry::Motion m{};
            m.root=infantry::Frame{k.position}.turn(k.yaw);
            m.breathing=std::sin(t*2);
            float step=std::sin(t*6)*saturate(infantry::length(sequence.person.at(t+.02f).position-k.position)*40);
            for(int i:{0,1}) {
                float sign=i?1.f:-1.f;
                m.boots[i]=m.root.at({sign*.14f,.09f+std::max(0.f,sign*step)*.1f,sign*step*.31f});
            }
            auto pose=infantry::solvePose(m,{});
            people->guard.baseLayer(pose,actors);
            infantry::appendSection(actors,people->guard.sections[1],pose.chest);
            infantry::appendSection(actors,people->guard.sections[3],pose.head);
        }
        ++revision;
        auto sky=spec.sky;
        sky.hour=std::fmod(sky.hour+t*spec.mission->rate,24.f);
        auto flow=sky.environment(&s.soil.weather,eye,spec.art.wind,s.contacts.tick+s.soil.environmentTicks,spec.art.overcast);
        sky.waves={float(std::fmod(t*spec.art.ripple,2*std::numbers::pi)),spec.art.waterAbsorption,spec.art.foam};
        auto primary=fleet.enabled?&prop():nullptr;
        auto& fx=events.effects.update(s.contacts.view(),&stage->world.terrain,flow,s.objects,primary,fleet.others);
        drawAir(fx,s.contacts.view(),eye,flow,primary,fleet.others);
        s.flight.streaks([&](const Streak& r){fx.luminous(r.tip,r.segment,spec.art.emitters.round(r.profile),r.fade);});
        if(power>0 && spec.rear && spec.rear->enabled) for(size_t i=0;i<fleet.size();++i) {
            const auto& v=fleet.at(i);
            if(!v.running || (i && spec.art.fleet[i-1].vehicle!=spec.art.vehicle)) continue;
            for(float sign:{-1.f,1.f})
                fx.luminous(v.body.pose.point({sign*spec.tail.x,spec.tail.y,spec.tail.z}),{},
                            *spec.rear,power*std::lerp(1.f,spec.brakeGain,s.cameraHost->vehicles[i].brake));
        }
        if(s.soil.weather.layout) fx.snowfall(s.soil.weather,eye,int(s.contacts.tick),spec.flakes);
        else fx.ambientSnow(view,t,spec.duration,spec.flakes);
        if(primary && primary->running) for(int i=0;i<24;++i) {
            float a=std::fmod(t+i/24.f,1.f);
            Vec p=primary->body.pose.point(spec.exhaust)+(flow-primary->body.velocity)*(a*.85f)+Vec{0,a*a*1.7f,0};
            float r=.11f+.55f*a;
            fx.particles.push_back({p,{},{},{r,r,motor(t)*.16f*(1-a)},{10,a,0}});
        }
        sky.finish(fx,eye,sequence.light.value(t,1),spec.shadows);
        soil.update(&s.soil,eye);
        return {view,{},s.score,false,false,0,0,actors,{},revision,0,fx,sky,lamps,parts,soil.sections,0,
                landscape?stream(w,h):nullptr,landscape?landscape->waiting():0,
                landscape?&landscape->understory():nullptr,&s.soil,landscape?landscape->coverRevision():0,revision,s.contacts.tick,
                {},actorSurfaces};
    }
};
}
